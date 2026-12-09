#include "limiter.h"
#include <span>
#include <algorithm>
#include <cmath>

namespace {
  // Soft-clipper à coude doux (C1 continu) :
  // - 100 % linéaire (transparent) sous 85 % du plafond
  // - Compression asymptotique douce jusqu'au plafond exact au-delà
  inline double softKneeClip(double sample, double ceiling) {
    if (ceiling <= 1.0e-6)
      return 0.0;

    const double norm = sample / ceiling;
    const double abs_norm = std::abs(norm);
    constexpr double kKneeStart = 0.85;

    if (abs_norm <= kKneeStart) {
      return sample; // Zone 100 % pure, zéro coloration
    }

    const double headroom = 1.0 - kKneeStart; // 0.15
    const double excess = abs_norm - kKneeStart;
    const double shaped = kKneeStart + (headroom * excess) / (headroom + excess);

    return std::copysign(shaped * ceiling, sample);
  }
}

namespace mopo {

  Limiter::Limiter()
      : Processor(static_cast<int>(Inputs::NumInputs),
                  static_cast<int>(Outputs::NumOutputs)),
        peak_(0.0),
        current_gain_(1.0) { }

  void Limiter::process() {
    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::AudioLeft)));
    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::AudioRight)));

    auto audio_left = std::span<const double>(
        input(static_cast<int>(Inputs::AudioLeft))->source->buffer, buffer_size_);
    auto audio_right = std::span<const double>(
        input(static_cast<int>(Inputs::AudioRight))->source->buffer, buffer_size_);

    const double on = input(static_cast<int>(Inputs::On))->at(0);
    double ceiling_db = input(static_cast<int>(Inputs::Ceiling))->at(0);
    double release_ms = input(static_cast<int>(Inputs::Release))->at(0);

    if (!std::isfinite(ceiling_db))
      ceiling_db = 0.0;
    if (!std::isfinite(release_ms))
      release_ms = 100.0;

    ceiling_db = std::clamp(ceiling_db, -12.0, 0.0);
    release_ms = std::clamp(release_ms, 5.0, 500.0);

    auto dest_left = std::span<double>(
        output(static_cast<int>(Outputs::OutputLeft))->buffer, buffer_size_);
    auto dest_right = std::span<double>(
        output(static_cast<int>(Outputs::OutputRight))->buffer, buffer_size_);

    if (on > 0.5) {
      const double ceiling = std::pow(10.0, ceiling_db / 20.0);
      const double safe_sr = std::max(1.0, static_cast<double>(sample_rate_));

      // Attaque ultra-rapide (0.3 ms) pour éviter les clics de discontinuité
      const double attack_samples = std::max(1.0, safe_sr * 0.0003);
      const double attack_coeff = std::exp(-1.0 / attack_samples);

      // Relâchement réglable (5 à 500 ms)
      const double release_samples = std::max(1.0, safe_sr * release_ms * 0.001);
      const double release_coeff = std::exp(-1.0 / release_samples);

      for (int i = 0; i < buffer_size_; ++i) {
        const double in_l = audio_left[i];
        const double in_r = audio_right[i];
        const double sample_peak = std::max(std::abs(in_l), std::abs(in_r));

        // Suiveur d'enveloppe de crête couplé stéréo
        if (sample_peak > peak_) {
          peak_ = sample_peak + (peak_ - sample_peak) * attack_coeff;
        } else {
          peak_ = sample_peak + (peak_ - sample_peak) * release_coeff;
        }

        // Calcul du gain cible : 1.0 tant qu'on est sous le plafond
        const double target_gain = (peak_ > ceiling) ? (ceiling / peak_) : 1.0;

        // Lissage du gain (attaque rapide, relâchement doux)
        if (target_gain < current_gain_) {
          current_gain_ = target_gain + (current_gain_ - target_gain) * attack_coeff;
        } else {
          current_gain_ = target_gain + (current_gain_ - target_gain) * release_coeff;
        }

        const double out_l = in_l * current_gain_;
        const double out_r = in_r * current_gain_;

        // Protection soft-knee transparente sur le plafond
        dest_left[i] = softKneeClip(out_l, ceiling);
        dest_right[i] = softKneeClip(out_r, ceiling);
      }
    } else {
      for (int i = 0; i < buffer_size_; ++i) {
        dest_left[i] = audio_left[i];
        dest_right[i] = audio_right[i];
      }
      peak_ = 0.0;
      current_gain_ = 1.0;
    }
  }

} // namespace mopo
