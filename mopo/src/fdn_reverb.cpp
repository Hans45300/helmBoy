#include "fdn_reverb.h"

#include <cmath>
#include <algorithm>

namespace {
  constexpr double kTwoPi = 6.28318530717958647692;
  constexpr float kInvSqrt8 = 0.35355339059327376220f; // 1 / sqrt(8) pour matrice Hadamard unitaire

  inline float flushDenormal(float x) {
    return (std::abs(x) < 1.0e-20f) ? 0.0f : x;
  }

  inline float clampFloat(float v, float lo, float hi) {
    return std::max(lo, std::min(v, hi));
  }

  // Transformée rapide de Walsh-Hadamard 8x8 orthogonale (préserve l'énergie)
  inline void hadamard8(std::array<float, 8>& x) {
    // Étape 1 : paires adjacentes
    float a0 = x[0] + x[1], a1 = x[0] - x[1];
    float a2 = x[2] + x[3], a3 = x[2] - x[3];
    float a4 = x[4] + x[5], a5 = x[4] - x[5];
    float a6 = x[6] + x[7], a7 = x[6] - x[7];

    // Étape 2 : blocs de 2
    float b0 = a0 + a2, b1 = a1 + a3;
    float b2 = a0 - a2, b3 = a1 - a3;
    float b4 = a4 + a6, b5 = a5 + a7;
    float b6 = a4 - a6, b7 = a5 - a7;

    // Étape 3 : blocs de 4 + normalisation unitaire (1 / sqrt(8))
    x[0] = (b0 + b4) * kInvSqrt8;
    x[1] = (b1 + b5) * kInvSqrt8;
    x[2] = (b2 + b6) * kInvSqrt8;
    x[3] = (b3 + b7) * kInvSqrt8;
    x[4] = (b0 - b4) * kInvSqrt8;
    x[5] = (b1 - b5) * kInvSqrt8;
    x[6] = (b2 - b6) * kInvSqrt8;
    x[7] = (b3 - b7) * kInvSqrt8;
  }
}

namespace mopo {

  // --- DelayLine ---

  void FdnReverb::DelayLine::resize(int min_length) {
    int size = 1;
    while (size < min_length + 4) {
      size <<= 1;
    }
    buffer.assign(size, 0.0f);
    mask = size - 1;
    write_index = 0;
  }

  void FdnReverb::DelayLine::clear() {
    std::fill(buffer.begin(), buffer.end(), 0.0f);
    write_index = 0;
  }

  inline void FdnReverb::DelayLine::write(float sample) {
    buffer[write_index] = sample;
    write_index = (write_index + 1) & mask;
  }

  inline float FdnReverb::DelayLine::readLinear(float delay_samples) const {
    const int int_part = static_cast<int>(delay_samples);
    const float frac = delay_samples - static_cast<float>(int_part);

    const int idx0 = (write_index - 1 - int_part) & mask;
    const int idx1 = (idx0 - 1) & mask;

    return buffer[idx0] + frac * (buffer[idx1] - buffer[idx0]);
  }

  // --- FdnReverb ---

  FdnReverb::FdnReverb() {
    setSampleRate(44100.0);
    setParameters(params_);
  }

  void FdnReverb::setSampleRate(double sample_rate) {
    if (sample_rate <= 0.0)
      return;

    sample_rate_ = sample_rate;
    updateDelayLengths();
    updateDecayGains();
    reset();
  }

  void FdnReverb::updateDelayLengths() {
    // Pre-delay max 250 ms
    pre_delay_.resize(static_cast<int>(sample_rate_ * 0.25) + 8);

    // Filtre coupe-bas d'entrée autour de 90 Hz pour nettoyer les graves de la salle
    hp_coeff_ = clampFloat(static_cast<float>(1.0 - std::exp(-kTwoPi * 90.0 / sample_rate_)), 0.001f, 0.5f);

    // Temps de retard en millisecondes choisis selon des rapports premiers entre eux
    // (s'étalent de ~31 ms à ~83 ms pour un Hall riche et dense)
    constexpr double kDelayTimesMs[kNumChannels] = {
      31.13, 36.77, 43.39, 50.81, 58.69, 66.89, 75.23, 83.63
    };

    // Modulation très douce (~0.35 ms max) pour éviter tout effet de chœur marqué
    lfo_depth_samples_ = static_cast<float>(0.00035 * sample_rate_);
    const int margin = static_cast<int>(lfo_depth_samples_) + 16;

    for (int ch = 0; ch < kNumChannels; ++ch) {
      base_delay_samples_[ch] = static_cast<float>((kDelayTimesMs[ch] * 0.001) * sample_rate_);
      delays_[ch].resize(static_cast<int>(base_delay_samples_[ch]) + margin);

      // Fréquences de LFO légèrement étagées entre 0.45 Hz et 1.15 Hz
      const double lfo_hz = 0.45 + 0.10 * ch;
      lfo_incs_[ch] = lfo_hz / sample_rate_;
    }

    pre_delay_samples_ = clampFloat(params_.preDelayMs, 0.0f, 250.0f)
                         * 0.001f * static_cast<float>(sample_rate_);
  }

  void FdnReverb::updateDecayGains() {
    // Calcul exact du gain par ligne pour obtenir le RT60 souhaité :
    // gain = 10^(-3 * delay_seconds / RT60)
    const double safe_rt60 = std::max(0.15, static_cast<double>(rt60_seconds_));
    for (int ch = 0; ch < kNumChannels; ++ch) {
      const double delay_sec = static_cast<double>(base_delay_samples_[ch]) / sample_rate_;
      const double g = std::pow(10.0, (-3.0 * delay_sec) / safe_rt60);
      feedback_gains_[ch] = clampFloat(static_cast<float>(g), 0.0f, 0.9995f);
    }
  }

  void FdnReverb::reset() {
    pre_delay_.clear();
    input_hpf_.clear();

    for (int ch = 0; ch < kNumChannels; ++ch) {
      delays_[ch].clear();
      damp_filters_[ch].clear();
      lfo_phases_[ch] = static_cast<double>(ch) / static_cast<double>(kNumChannels);
    }
  }

  void FdnReverb::setParameters(const Parameters& params) {
    params_ = params;

    const float room = clampFloat(params_.roomSize, 0.0f, 1.0f);
    const float damp = clampFloat(params_.damping, 0.0f, 1.0f);

    // Courbe musicale du RT60 : de 0.30 s (petite pièce) jusqu'à ~9.5 s (grande cathédrale)
    rt60_seconds_ = 0.30f + 9.20f * std::pow(room, 1.8f);
    updateDecayGains();

    // Fréquence de coupure du damping : de 14 kHz (brillant) à 1.2 kHz (sombre)
    const double cutoff_hz = 14000.0 * std::pow(1200.0 / 14000.0, static_cast<double>(damp));
    damp_coeff_ = clampFloat(static_cast<float>(1.0 - std::exp(-kTwoPi * cutoff_hz / sample_rate_)), 0.02f, 0.99f);

    pre_delay_samples_ = clampFloat(params_.preDelayMs, 0.0f, 250.0f)
                         * 0.001f * static_cast<float>(sample_rate_);
  }

  void FdnReverb::processStereo(float* left, float* right, int num_samples) {
    if (!left || !right || num_samples <= 0)
      return;

    const bool frozen = (params_.freezeMode >= 0.5f);
    const float active_damp = frozen ? 1.0f : damp_coeff_;
    const float input_gain  = frozen ? 0.0f : 0.35f;

    // Équilibrage de gain cohérent avec Classic et Plate
    const float wet_gain = params_.wetLevel * 2.2f;
    const float dry_gain = params_.dryLevel * 2.0f;

    const float width = clampFloat(params_.width, 0.0f, 1.0f);
    const float wet1 = wet_gain * (width * 0.5f + 0.5f);
    const float wet2 = wet_gain * ((1.0f - width) * 0.5f);

    std::array<float, kNumChannels> tank_out{};

    for (int i = 0; i < num_samples; ++i) {
      const float in_l = left[i];
      const float in_r = right[i];

      // 1. Pre-delay + coupe-bas sur l'entrée mono
      const float mono_in = (in_l + in_r) * 0.5f;
      pre_delay_.write(mono_in);
      float x = (pre_delay_samples_ > 0.5f)
                  ? pre_delay_.readLinear(pre_delay_samples_)
                  : mono_in;
      x = flushDenormal(input_hpf_.process(x, hp_coeff_)) * input_gain;

      // 2. Lecture des 8 lignes de retard modulées + filtre d'amortissement
      for (int ch = 0; ch < kNumChannels; ++ch) {
        const float mod = static_cast<float>(std::sin(kTwoPi * lfo_phases_[ch])) * lfo_depth_samples_;
        lfo_phases_[ch] += lfo_incs_[ch];
        if (lfo_phases_[ch] >= 1.0)
          lfo_phases_[ch] -= 1.0;

        float delayed = delays_[ch].readLinear(base_delay_samples_[ch] + mod);
        delayed = flushDenormal(damp_filters_[ch].process(delayed, active_damp));

        const float gain = frozen ? 1.0f : feedback_gains_[ch];
        tank_out[ch] = delayed * gain;
      }

      // 3. Extraction stéréo avant mélange (canaux pairs -> gauche, impairs -> droite, signes alternés)
      const float wet_l = (tank_out[0] - tank_out[2] + tank_out[4] - tank_out[6]) * 0.55f;
      const float wet_r = (tank_out[1] - tank_out[3] + tank_out[5] - tank_out[7]) * 0.55f;

      // 4. Mélange orthogonal Hadamard 8x8 + réinjection de l'entrée répartie en signes alternés
      hadamard8(tank_out);

      for (int ch = 0; ch < kNumChannels; ++ch) {
        const float sign = (ch & 1) ? -1.0f : 1.0f;
        delays_[ch].write(flushDenormal(tank_out[ch] + x * sign));
      }

      // 5. Mixage final Dry / Wet + Stereo Width
      left[i]  = in_l * dry_gain + wet_l * wet1 + wet_r * wet2;
      right[i] = in_r * dry_gain + wet_r * wet1 + wet_l * wet2;
    }
  }

} // namespace mopo
