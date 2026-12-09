#include "noise_oscillator.h"

#include <algorithm>
#include <cmath>

namespace mopo {
  namespace {
    constexpr double kNoiseColorNeutral = 0.5;
    constexpr double kNoiseColorFilterCutoff = 1000.0;
    constexpr double kMinSampleRateHz = 150.0;
  }

  NoiseOscillator::NoiseOscillator() : Processor(kNumInputs, 1) {
    current_noise_value_ = NOISE_CONSTANT;
    current_color_ = kNoiseColorNeutral;
    target_color_ = kNoiseColorNeutral;
    rate_phase_ = 1.0;
    held_white_sample_ = 0.0;
    resetColorFilter();
  }

  void NoiseOscillator::setSampleRate(int sample_rate) {
    Processor::setSampleRate(sample_rate);
    resetColorFilter();
  }

  void NoiseOscillator::resetColorFilter() {
    const double safe_sample_rate = std::max(1, sample_rate_);
    color_filter_coefficient_ =
        1.0 - std::exp(-2.0 * PI * kNoiseColorFilterCutoff / safe_sample_rate);
    color_filter_state_ = 0.0;
    color_bandpass_state_ = 0.0;
    color_smoothing_samples_ = std::max(1, sample_rate_ / 100);
    color_smoothing_remaining_ = 0;
    rate_phase_ = 1.0;
    held_white_sample_ = 0.0;
  }

  void NoiseOscillator::process() {
    double amplitude = input(kAmplitude)->source->buffer[0];
    auto dest = std::span<double>(output()->buffer, buffer_size_);

    if (amplitude == 0.0) {
      if (dest[0] != 0.0 || dest[dest.size() - 1] != 0.0)
        utils::zeroBuffer(dest);
      return;
    }

    const Output* color_source = input(kColor)->source;
    const double requested_color =
        color_source == &null_source_ ? kNoiseColorNeutral : input(kColor)->at(0);
    const double target_color = std::isfinite(requested_color)
                                    ? utils::clamp(requested_color, 0.0, 1.0)
                                    : kNoiseColorNeutral;

    const Output* rate_source = input(kRate)->source;
    const double requested_rate =
        rate_source == &null_source_ ? 1.0 : input(kRate)->at(0);
    const double safe_rate = std::isfinite(requested_rate)
                                 ? utils::clamp(requested_rate, 0.0, 1.0)
                                 : 1.0;

    const Output* density_source = input(kDensity)->source;
    const double requested_density =
        density_source == &null_source_ ? 1.0 : input(kDensity)->at(0);
    const double safe_density = std::isfinite(requested_density)
                                    ? utils::clamp(requested_density, 0.0, 1.0)
                                    : 1.0;

    const Output* res_source = input(kResonance)->source;
    const double requested_res =
        res_source == &null_source_ ? 0.0 : input(kResonance)->at(0);
    const double safe_res = std::isfinite(requested_res)
                                ? utils::clamp(requested_res, 0.0, 1.0)
                                : 0.0;

    const Output* drive_source = input(kDrive)->source;
    const double requested_drive =
        drive_source == &null_source_ ? 0.0 : input(kDrive)->at(0);
    const double safe_drive = std::isfinite(requested_drive)
                                  ? utils::clamp(requested_drive, 0.0, 1.0)
                                  : 0.0;

    // Courbe de fréquence SVF résonant : de 180 Hz (Color=0) à 6500 Hz (Color=1)
    const double safe_sr = std::max(1.0, static_cast<double>(sample_rate_));
    const double svf_cutoff = 180.0 * std::pow(6500.0 / 180.0, current_color_);
    const double svf_g = std::tan(PI * std::min(svf_cutoff, safe_sr * 0.45) / safe_sr);
    const double svf_k = 2.0 * (1.0 - 0.94 * safe_res); // Amortissement : de 2.0 (plat) à 0.12 (très résonant)
    const double svf_a1 = 1.0 / (1.0 + svf_g * (svf_g + svf_k));
    const double svf_a2 = svf_g * svf_a1;
    const double svf_a3 = svf_g * svf_a2;
    const double res_norm = 1.0 / (1.0 + 2.2 * safe_res); // Compense le pic de résonance

    // Pré-gain de drive (1x à 6x) avec compensation de volume de sortie
    const double drive_gain = 1.0 + 5.0 * safe_drive;
    const double drive_comp = (safe_drive > 0.001) ? (1.0 / std::tanh(drive_gain)) : 1.0;

    const double phase_inc = (safe_rate >= 0.999)
        ? 1.0
        : std::pow(kMinSampleRateHz / safe_sr, 1.0 - safe_rate);

    const double trigger_prob = (safe_density >= 0.999)
        ? 1.0
        : std::pow(safe_density, 3.0);

    const double brown_gain = std::sqrt((2.0 - color_filter_coefficient_) /
                                        color_filter_coefficient_);
    const double low_pass_variance = color_filter_coefficient_ /
                                     (2.0 - color_filter_coefficient_);
    const double violet_variance = 1.0 + low_pass_variance -
                                   2.0 * color_filter_coefficient_;
    const double violet_gain = 1.0 / std::sqrt(std::max(violet_variance, 1.0e-9));

    if (target_color != target_color_) {
      target_color_ = target_color;
      color_smoothing_remaining_ = color_smoothing_samples_;
    }

    auto computeSample = [&]() -> double {
      if (color_smoothing_remaining_ > 0) {
        current_color_ += (target_color_ - current_color_) / color_smoothing_remaining_;
        if (--color_smoothing_remaining_ == 0)
          current_color_ = target_color_;
      }

      rate_phase_ += phase_inc;
      if (rate_phase_ >= 1.0) {
        rate_phase_ -= std::floor(rate_phase_);
        if (trigger_prob >= 1.0) {
          held_white_sample_ = nextWhiteSample();
        } else {
          const double gate = nextUniformRandom();
          held_white_sample_ = (gate < trigger_prob) ? nextWhiteSample() : 0.0;
        }
      }

      const double white = held_white_sample_;

      // Filtre 1-pôle historique (garantit la rétrocompatibilité exacte à res=0)
      color_filter_state_ += color_filter_coefficient_ * (white - color_filter_state_);
      double colored = colorSample(white, color_filter_state_, 0.0, current_color_, 0.0,
                                   brown_gain, violet_gain);

      // Si Resonance > 0, mélange vers un filtre SVF résonant accordé sur Color
      if (safe_res > 0.001) {
        const double v3 = white - color_bandpass_state_;
        const double v1 = svf_a1 * color_filter_state_ + svf_a2 * v3;
        const double v2 = color_bandpass_state_ + svf_a2 * color_filter_state_ + svf_a3 * v3;
        color_filter_state_ = 2.0 * v1 - color_filter_state_;
        color_bandpass_state_ = 2.0 * v2 - color_bandpass_state_;

        // Mélange passe-bas -> passe-bande -> passe-haut selon Color
        const double hp = white - svf_k * v1 - v2;
        double svf_out = 0.0;
        if (current_color_ < 0.5) {
          const double t = current_color_ * 2.0;
          svf_out = v2 * (1.0 - t) + v1 * t;
        } else {
          const double t = (current_color_ - 0.5) * 2.0;
          svf_out = v1 * (1.0 - t) + hp * t;
        }
        svf_out *= res_norm;
        colored = colored * (1.0 - safe_res) + svf_out * safe_res;
      }

      // Application du Drive compensé
      if (safe_drive > 0.001) {
        colored = std::tanh(colored * drive_gain) * drive_comp;
      }

      return amplitude * colored;
    };

    int i = 0;
    if (input(kReset)->source->triggered) {
      int trigger_offset = input(kReset)->source->trigger_offset;
      trigger_offset = std::clamp(trigger_offset, 0, buffer_size_);
      for (; i < trigger_offset; ++i) {
        dest[i] = computeSample();
      }

      current_noise_value_ = rand() / double(RAND_MAX);
      color_filter_state_ = 0.0;
      color_bandpass_state_ = 0.0;
      rate_phase_ = 1.0;
      held_white_sample_ = 0.0;
    }

    for (; i < buffer_size_; ++i) {
      dest[i] = computeSample();
    }
  }

  double NoiseOscillator::colorSample(double white, double lowpass, double /*bandpass*/,
                                      double color, double /*resonance*/,
                                      double brown_gain, double violet_gain) const {
    if (color == kNoiseColorNeutral)
      return white;

    const double brown = lowpass * brown_gain;
    const double violet = (white - lowpass) * violet_gain;
    if (color < kNoiseColorNeutral) {
      const double position = color * 2.0;
      const double blend = position * position * (3.0 - 2.0 * position);
      return brown * (1.0 - blend) + white * blend;
    }

    const double position = (color - kNoiseColorNeutral) * 2.0;
    const double blend = position * position * (3.0 - 2.0 * position);
    return white * (1.0 - blend) + violet * blend;
  }
} // namespace mopo
