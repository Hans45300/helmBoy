#include "shimmer_reverb.h"

#include <cmath>
#include <algorithm>

namespace {
  constexpr double kReferenceSampleRate = 29761.0;
  constexpr double kTwoPi = 6.28318530717958647692;

  inline float flushDenormal(float x) {
    return (std::abs(x) < 1.0e-20f) ? 0.0f : x;
  }

  inline float clampFloat(float v, float lo, float hi) {
    return std::max(lo, std::min(v, hi));
  }
}

namespace mopo {

  // --- DelayLine ---

  void ShimmerReverb::DelayLine::resize(int min_length) {
    int size = 1;
    while (size < min_length + 4) {
      size <<= 1;
    }
    buffer.assign(size, 0.0f);
    mask = size - 1;
    write_index = 0;
  }

  void ShimmerReverb::DelayLine::clear() {
    std::fill(buffer.begin(), buffer.end(), 0.0f);
    write_index = 0;
  }

  inline void ShimmerReverb::DelayLine::write(float sample) {
    buffer[write_index] = sample;
    write_index = (write_index + 1) & mask;
  }

  inline float ShimmerReverb::DelayLine::readLinear(float delay_samples) const {
    const int int_part = static_cast<int>(delay_samples);
    const float frac = delay_samples - static_cast<float>(int_part);

    const int idx0 = (write_index - 1 - int_part) & mask;
    const int idx1 = (idx0 - 1) & mask;

    return buffer[idx0] + frac * (buffer[idx1] - buffer[idx0]);
  }

  // --- AllpassFilter ---

  void ShimmerReverb::AllpassFilter::resize(int min_length) {
    delay.resize(min_length);
  }

  void ShimmerReverb::AllpassFilter::clear() {
    delay.clear();
  }

  inline float ShimmerReverb::AllpassFilter::process(float input, float delay_samples) {
    const float delayed = delay.readLinear(delay_samples);
    const float v = flushDenormal(input - gain * delayed);
    delay.write(v);
    return delayed + gain * v;
  }

  // --- OctavePitchShifter (+12 demi-tons) ---

  void ShimmerReverb::OctavePitchShifter::setup(double sample_rate) {
    // Fenêtre granulaire de ~65 ms : excellent compromis entre douceur et réactivité
    window_samples = static_cast<float>(0.065 * sample_rate);
    delay.resize(static_cast<int>(window_samples) + 16);
    // Pour monter d'une octave (vitesse de lecture x2), le délai diminue de 1 sample par sample
    phase_inc = 1.0f / window_samples;
    phase = 0.0f;
  }

  void ShimmerReverb::OctavePitchShifter::clear() {
    delay.clear();
    phase = 0.0f;
  }

  inline float ShimmerReverb::OctavePitchShifter::process(float input) {
    delay.write(flushDenormal(input));

    // Deux têtes de lecture déphasées de 0.5 (180°)
    float p0 = phase;
    float p1 = phase + 0.5f;
    if (p1 >= 1.0f) p1 -= 1.0f;

    // Position de lecture décroissante (du fond de la fenêtre vers 0 -> pitch x2)
    const float d0 = (1.0f - p0) * window_samples;
    const float d1 = (1.0f - p1) * window_samples;

    // Enveloppe triangulaire symétrique (somme des poids = 1.0 en permanence)
    const float w0 = 1.0f - std::abs(2.0f * p0 - 1.0f);
    const float w1 = 1.0f - std::abs(2.0f * p1 - 1.0f);

    const float out = delay.readLinear(d0) * w0 + delay.readLinear(d1) * w1;

    phase += phase_inc;
    if (phase >= 1.0f) phase -= 1.0f;

    return out;
  }

  // --- ShimmerReverb ---

  ShimmerReverb::ShimmerReverb() {
    in_apf_[0].gain = 0.75f;
    in_apf_[1].gain = 0.75f;
    in_apf_[2].gain = 0.625f;
    in_apf_[3].gain = 0.625f;

    tank_apf1_[0].gain = -0.70f;
    tank_apf1_[1].gain = -0.70f;
    tank_apf2_[0].gain = 0.50f;
    tank_apf2_[1].gain = 0.50f;

    setSampleRate(44100.0);
    setParameters(params_);
  }

  void ShimmerReverb::setSampleRate(double sample_rate) {
    if (sample_rate <= 0.0)
      return;

    sample_rate_ = sample_rate;
    updateDelayLengths();
    reset();
  }

  void ShimmerReverb::updateDelayLengths() {
    const double ratio = sample_rate_ / kReferenceSampleRate;

    pre_delay_.resize(static_cast<int>(sample_rate_ * 0.25) + 8);

    constexpr double kInLengths[4] = { 142.0, 107.0, 379.0, 277.0 };
    for (int i = 0; i < 4; ++i) {
      in_apf_len_[i] = static_cast<float>(kInLengths[i] * ratio);
      in_apf_[i].resize(static_cast<int>(in_apf_len_[i]) + 8);
    }

    constexpr double kTankApf1[2]   = { 672.0, 908.0 };
    constexpr double kTankDelay1[2] = { 4453.0, 4217.0 };
    constexpr double kTankApf2[2]   = { 1800.0, 2656.0 };
    constexpr double kTankDelay2[2] = { 3720.0, 3163.0 };

    lfo_depth_samples_ = static_cast<float>(10.0 * ratio);
    lfo_inc_[0] = 0.65 / sample_rate_;
    lfo_inc_[1] = 0.89 / sample_rate_;

    const int margin = static_cast<int>(lfo_depth_samples_) + 16;

    for (int i = 0; i < 2; ++i) {
      tank_apf1_len_[i]   = static_cast<float>(kTankApf1[i] * ratio);
      tank_delay1_len_[i] = static_cast<float>(kTankDelay1[i] * ratio);
      tank_apf2_len_[i]   = static_cast<float>(kTankApf2[i] * ratio);
      tank_delay2_len_[i] = static_cast<float>(kTankDelay2[i] * ratio);

      tank_apf1_[i].resize(static_cast<int>(tank_apf1_len_[i]) + margin);
      tank_delay1_[i].resize(static_cast<int>(tank_delay1_len_[i]) + margin);
      tank_apf2_[i].resize(static_cast<int>(tank_apf2_len_[i]) + margin);
      tank_delay2_[i].resize(static_cast<int>(tank_delay2_len_[i]) + margin);

      pitch_shifter_[i].setup(sample_rate_);
    }

    constexpr double kOutTapsL[7] = { 266.0, 2974.0, 1913.0, 1996.0, 1990.0, 187.0, 1066.0 };
    constexpr double kOutTapsR[7] = { 353.0, 3627.0, 1228.0, 2673.0, 2111.0, 335.0, 121.0 };

    for (int i = 0; i < 7; ++i) {
      out_taps_l_[i] = static_cast<float>(kOutTapsL[i] * ratio);
      out_taps_r_[i] = static_cast<float>(kOutTapsR[i] * ratio);
    }

    pre_delay_samples_ = clampFloat(params_.preDelayMs, 0.0f, 250.0f)
                         * 0.001f * static_cast<float>(sample_rate_);
  }

  void ShimmerReverb::reset() {
    pre_delay_.clear();
    input_lpf_.clear();

    for (int i = 0; i < 4; ++i) {
      in_apf_[i].clear();
    }

    for (int i = 0; i < 2; ++i) {
      tank_apf1_[i].clear();
      tank_delay1_[i].clear();
      tank_apf2_[i].clear();
      tank_delay2_[i].clear();
      tank_lpf_[i].clear();
      pitch_shifter_[i].clear();
      tank_state_[i] = 0.0f;
      shimmer_lpf_[i].clear();
      shimmer_dc_x1_[i] = 0.0f;
      shimmer_dc_y1_[i] = 0.0f;
    }

    lfo_phase_[0] = 0.0;
    lfo_phase_[1] = 0.25;
  }

  void ShimmerReverb::setParameters(const Parameters& params) {
    params_ = params;

    const float room = clampFloat(params_.roomSize, 0.0f, 1.0f);
    const float damp = clampFloat(params_.damping, 0.0f, 1.0f);

    // Le shimmer est naturellement plus généreux sur les queues longues
    decay_ = 0.35f + 0.60f * std::pow(room, 0.60f);

    // Damping : contrôle la brillance de la montée d'octave (évite l'agressivité dans les suraigus)
    const float base_damp = 0.90f - 0.80f * damp;
    const double sr_scale = kReferenceSampleRate / sample_rate_;
    damp_coeff_ = clampFloat(1.0f - std::pow(1.0f - base_damp, static_cast<float>(sr_scale)), 0.01f, 0.99f);

    input_bandwidth_ = clampFloat(1.0f - std::pow(1.0f - 0.85f, static_cast<float>(sr_scale)), 0.05f, 0.99f);

    pre_delay_samples_ = clampFloat(params_.preDelayMs, 0.0f, 250.0f)
                         * 0.001f * static_cast<float>(sample_rate_);
  }

  void ShimmerReverb::processStereo(float* left, float* right, int num_samples) {
    if (!left || !right || num_samples <= 0)
    return;

    const bool frozen = (params_.freezeMode >= 0.5f);
    const float active_decay = frozen ? 1.0f : decay_;
    const float active_damp  = frozen ? 1.0f : damp_coeff_;
    const float input_gain   = frozen ? 0.0f : 0.45f;

    // En mode freeze, on coupe l'injection de nouvelle octave
    // On plafonne shimmer_mix à 0.45f max pour éviter toute divergence énergétique
    const float shimmer_mix  = frozen ? 0.0f : clampFloat(params_.shimmerAmount, 0.0f, 0.45f);
    const float direct_fb    = 1.0f - (shimmer_mix * 0.75f);

    // Filtre de sécurité sur l'octave : coupe-bas DC (~120 Hz) + passe-bas anti-ultrasons (~9.5 kHz)
    const float shimmer_lp_coeff = clampFloat(static_cast<float>(1.0 - std::exp(-kTwoPi * 9500.0 / sample_rate_)), 0.05f, 0.95f);
    const float dc_r = 0.995f;

    const float wet_gain = params_.wetLevel * 1.8f;
    const float dry_gain = params_.dryLevel * 2.0f;

    const float width = clampFloat(params_.width, 0.0f, 1.0f);
    const float wet1 = wet_gain * (width * 0.5f + 0.5f);
    const float wet2 = wet_gain * ((1.0f - width) * 0.5f);

    for (int i = 0; i < num_samples; ++i) {
        const float in_l = left[i];
        const float in_r = right[i];

        const float mono_in = (in_l + in_r) * input_gain;

        // 1. Pre-delay + filtre d'entrée
        pre_delay_.write(mono_in);
        float x = (pre_delay_samples_ > 0.5f)
                    ? pre_delay_.readLinear(pre_delay_samples_)
                    : mono_in;
        x = flushDenormal(input_lpf_.process(x, input_bandwidth_));

        // 2. Diffuseurs d'entrée
        x = in_apf_[0].process(x, in_apf_len_[0]);
        x = in_apf_[1].process(x, in_apf_len_[1]);
        x = in_apf_[2].process(x, in_apf_len_[2]);
        x = in_apf_[3].process(x, in_apf_len_[3]);

        // 3. Modulation LFO
        const float mod0 = static_cast<float>(std::sin(kTwoPi * lfo_phase_[0])) * lfo_depth_samples_;
        const float mod1 = static_cast<float>(std::sin(kTwoPi * lfo_phase_[1])) * lfo_depth_samples_;
        lfo_phase_[0] += lfo_inc_[0];
        if (lfo_phase_[0] >= 1.0) lfo_phase_[0] -= 1.0;
        lfo_phase_[1] += lfo_inc_[1];
        if (lfo_phase_[1] >= 1.0) lfo_phase_[1] -= 1.0;

      // 4. Rétroaction croisée avec transposition +1 octave sécurisée
      float oct0 = pitch_shifter_[0].process(tank_state_[1]);
      float oct1 = pitch_shifter_[1].process(tank_state_[0]);

      // Blocage DC (empêche le décalage continu qui étouffe le limiteur)
      const float dc0 = oct0 - shimmer_dc_x1_[0] + dc_r * shimmer_dc_y1_[0];
      shimmer_dc_x1_[0] = oct0;
      shimmer_dc_y1_[0] = flushDenormal(dc0);
      oct0 = dc0;

      const float dc1 = oct1 - shimmer_dc_x1_[1] + dc_r * shimmer_dc_y1_[1];
      shimmer_dc_x1_[1] = oct1;
      shimmer_dc_y1_[1] = flushDenormal(dc1);
      oct1 = dc1;

      // Passe-bas anti-ultrasons à 9.5 kHz
      oct0 = flushDenormal(shimmer_lpf_[0].process(oct0, shimmer_lp_coeff));
      oct1 = flushDenormal(shimmer_lpf_[1].process(oct1, shimmer_lp_coeff));

      const float fb_right = tank_state_[1] * direct_fb + oct0 * shimmer_mix;
      const float fb_left  = tank_state_[0] * direct_fb + oct1 * shimmer_mix;

      // --- Branche 0 (Gauche) ---
      float b0 = x + active_decay * fb_right;
      b0 = tank_apf1_[0].process(b0, tank_apf1_len_[0] + mod0);
      tank_delay1_[0].write(flushDenormal(b0));
      b0 = tank_delay1_[0].readLinear(tank_delay1_len_[0]);
      b0 = flushDenormal(tank_lpf_[0].process(b0, active_damp));
      b0 *= active_decay;
      b0 = tank_apf2_[0].process(b0, tank_apf2_len_[0]);
      tank_delay2_[0].write(flushDenormal(b0));
      // Soft-clipping de sécurité dans le tank : impossible de dépasser +/- 1.0
      tank_state_[0] = std::tanh(tank_delay2_[0].readLinear(tank_delay2_len_[0]));

      // --- Branche 1 (Droite) ---
      float b1 = x + active_decay * fb_left;
      b1 = tank_apf1_[1].process(b1, tank_apf1_len_[1] + mod1);
      tank_delay1_[1].write(flushDenormal(b1));
      b1 = tank_delay1_[1].readLinear(tank_delay1_len_[1]);
      b1 = flushDenormal(tank_lpf_[1].process(b1, active_damp));
      b1 *= active_decay;
      b1 = tank_apf2_[1].process(b1, tank_apf2_len_[1]);
      tank_delay2_[1].write(flushDenormal(b1));
      tank_state_[1] = std::tanh(tank_delay2_[1].readLinear(tank_delay2_len_[1]));
      // 5. Extraction stéréo multi-taps
      float wet_l = 0.0f;
      wet_l += tank_delay1_[1].readLinear(out_taps_l_[0]);
      wet_l += tank_delay1_[1].readLinear(out_taps_l_[1]);
      wet_l -= tank_apf2_[1].delay.readLinear(out_taps_l_[2]);
      wet_l += tank_delay2_[1].readLinear(out_taps_l_[3]);
      wet_l -= tank_delay1_[0].readLinear(out_taps_l_[4]);
      wet_l -= tank_apf2_[0].delay.readLinear(out_taps_l_[5]);
      wet_l -= tank_delay2_[0].readLinear(out_taps_l_[6]);
      float wet_r = 0.0f;
      wet_r += tank_delay1_[0].readLinear(out_taps_r_[0]);
      wet_r += tank_delay1_[0].readLinear(out_taps_r_[1]);
      wet_r -= tank_apf2_[0].delay.readLinear(out_taps_r_[2]);
      wet_r += tank_delay2_[0].readLinear(out_taps_r_[3]);
      wet_r -= tank_delay1_[1].readLinear(out_taps_r_[4]);
      wet_r -= tank_apf2_[1].delay.readLinear(out_taps_r_[5]);
      wet_r -= tank_delay2_[1].readLinear(out_taps_r_[6]);
      wet_l *= 0.6f;
      wet_r *= 0.6f;
      // 6. Mixage final Dry / Wet + Stereo Width
      left[i]  = in_l * dry_gain + wet_l * wet1 + wet_r * wet2;
      right[i] = in_r * dry_gain + wet_r * wet1 + wet_l * wet2;
      }
    }
} // namespace mopo