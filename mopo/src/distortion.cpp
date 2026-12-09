/* Copyright 2025 Marc Scheffer
 *
 * mopo is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This work is based on bepzi's Helm project, <https://github.com>,
 * itself based on Matt Tytel's Helm <https://tytel.org>
 *
 * mopo is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with mopo.  If not, see <http://gnu.org>.
 */

/* Copyright 2025 Marc Scheffer
 *
 * mopo is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This work is based on bepzi's Helm project, <https://github.com>,
 * itself based on Matt Tytel's Helm <https://tytel.org>
 *
 * mopo is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with mopo.  If not, see <http://gnu.org>.
 */

#include "distortion.h"
#include "utils.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>

namespace mopo {

  namespace {
    /// Convertit un contrôle [0..1] en coefficient de filtre passe-bas 1 pôle
    /// tone = 1.0 -> coeff = 1.0 (bypass total), tone = 0.0 -> coupure douce (~300 Hz)
    inline double toneToCoeff(double tone, double sample_rate) {
      if (tone >= 0.999)
        return 1.0;
      const double cutoff = 300.0 * std::pow(60.0, utils::clamp(tone, 0.0, 1.0));
      const double omega = 2.0 * 3.14159265358979323846 * cutoff / std::max(1.0, sample_rate);
      return utils::clamp(omega / (1.0 + omega), 0.0, 1.0);
    }

    inline double linearFold(double t) {
      const double adjust = 0.25 * t + 0.75;
      const double range = adjust - std::floor(adjust);
      return std::fabs(2.0 - 4.0 * range) - 1.0;
    }

    inline double sinFold(double t) {
      const double adjust = -0.25 * t + 0.5;
      const double range = adjust - std::floor(adjust);
      return utils::quickSin1(range);
    }

    /// Saturation asymétrique type lampe (harmoniques paires + impaires)
    inline double tubeClip(double x) {
      constexpr double kBias = 0.2;
      static const double kBiasOffset = utils::quickTanh(kBias);
      return utils::quickTanh(x + kBias) - kBiasOffset;
    }

    /// Saturation cubique douce : f(x) = x - x^3 / 3 bornée sur [-1, 1]
    inline double cubicClip(double x) {
      const double clamped = utils::clamp(x, -1.5, 1.5);
      return clamped - (clamped * clamped * clamped) / 3.0;
    }

    /// Redressement double alternance centré (supprime la composante continue)
    inline double fullWaveRectifier(double x) {
      return utils::quickTanh(std::fabs(x) * 1.5 - 0.5);
    }

    inline double finiteOr(double value, double fallback) {
      return std::isfinite(value) ? value : fallback;
    }

    constexpr std::array<double, 2> kHalfBandCoeffsA = {
      0.07711507983241622, 0.4820706250610472
    };
    constexpr std::array<double, 2> kHalfBandCoeffsB = {
      0.2659685265210946, 0.7651646285626142
    };
  } // namespace

  Distortion::Distortion()
      : Processor(static_cast<int>(Inputs::NumInputs), 1) { }

  template <typename DistortFn>
  void Distortion::applyOversampledDistortion(DistortFn&& distort_fn) {
    if (buffer_size_ <= 0)
      return;

    const double* audio = input(static_cast<int>(Inputs::Audio))->source->buffer;
    const double next_drive = finiteOr(input(static_cast<int>(Inputs::Drive))->at(0), 0.0);
    const double next_mix = utils::clamp(
        finiteOr(input(static_cast<int>(Inputs::Mix))->at(0), 0.0), 0.0, 1.0);
    const double next_tone = utils::clamp(
        finiteOr(input(static_cast<int>(Inputs::Tone))->at(0), 1.0), 0.0, 1.0);

    const double inv_buffer_size = 1.0 / static_cast<double>(buffer_size_);
    const double mult_drive = (next_drive - last_drive_) * inv_buffer_size;
    const double mult_mix = (next_mix - last_mix_) * inv_buffer_size;
    const double mult_tone = (next_tone - last_tone_) * inv_buffer_size;
    const double sr = static_cast<double>(sample_rate_);

    double* dest = output()->buffer;

    for (int i = 0; i < buffer_size_; ++i) {
      const double mix = last_mix_ + i * mult_mix;
      const double drive = last_drive_ + i * mult_drive;
      const double tone = last_tone_ + i * mult_tone;

      // 1. Suréchantillonnage 1x -> 2x
      double up0 = 0.0;
      double up1 = 0.0;
      oversampler_.upsample(audio[i], up0, up1);

      // 2. Traitement non-linéaire à 2x
      const double drive_mid = drive + 0.5 * mult_drive;
      const double dist0 = distort_fn(drive * up0);
      const double dist1 = distort_fn(drive_mid * up1);

      // 3. Sous-échantillonnage 2x -> 1x
      const double wet = oversampler_.downsample(dist0, dist1);

      // 4. Filtrage 1 pôle post-distorsion (Tone)
      const double tone_coeff = toneToCoeff(tone, sr);
      tone_state_ += tone_coeff * (wet - tone_state_);
      if (std::abs(tone_state_) < 1e-15)
        tone_state_ = 0.0;

      // 5. Mixage Dry/Wet
      dest[i] = utils::interpolate(audio[i], tone_state_, mix);
    }

    last_mix_ = next_mix;
    last_drive_ = next_drive;
    last_tone_ = next_tone;
  }

  template <typename DistortFn>
  void Distortion::applyDirectDistortion(DistortFn&& distort_fn) {
    if (buffer_size_ <= 0)
      return;

    const double* audio = input(static_cast<int>(Inputs::Audio))->source->buffer;
    const double next_drive = finiteOr(input(static_cast<int>(Inputs::Drive))->at(0), 0.0);
    const double next_mix = utils::clamp(
        finiteOr(input(static_cast<int>(Inputs::Mix))->at(0), 0.0), 0.0, 1.0);
    const double next_tone = utils::clamp(
        finiteOr(input(static_cast<int>(Inputs::Tone))->at(0), 1.0), 0.0, 1.0);

    const double inv_buffer_size = 1.0 / static_cast<double>(buffer_size_);
    const double mult_drive = (next_drive - last_drive_) * inv_buffer_size;
    const double mult_mix = (next_mix - last_mix_) * inv_buffer_size;
    const double mult_tone = (next_tone - last_tone_) * inv_buffer_size;
    const double sr = static_cast<double>(sample_rate_);

    double* dest = output()->buffer;

    for (int i = 0; i < buffer_size_; ++i) {
      const double mix = last_mix_ + i * mult_mix;
      const double drive = last_drive_ + i * mult_drive;
      const double tone = last_tone_ + i * mult_tone;

      const double wet = distort_fn(audio[i], drive);

      const double tone_coeff = toneToCoeff(tone, sr);
      tone_state_ += tone_coeff * (wet - tone_state_);
      if (std::abs(tone_state_) < 1e-15)
        tone_state_ = 0.0;

      dest[i] = utils::interpolate(audio[i], tone_state_, mix);
    }

    last_mix_ = next_mix;
    last_drive_ = next_drive;
    last_tone_ = next_tone;
  }

  void Distortion::processSoftClip() {
    applyOversampledDistortion([](double x) {
      return utils::quickTanh(x);
    });
  }

  void Distortion::processHardClip() {
    applyOversampledDistortion([](double x) {
      return utils::clamp(x, -1.0, 1.0);
    });
  }

  void Distortion::processLinearFold() {
    applyOversampledDistortion([](double x) {
      return linearFold(x);
    });
  }

  void Distortion::processSinFold() {
    applyOversampledDistortion([](double x) {
      return sinFold(x);
    });
  }

  void Distortion::processTube() {
    applyOversampledDistortion([](double x) {
      return tubeClip(x);
    });
  }

  void Distortion::processCubic() {
    applyOversampledDistortion([](double x) {
      return cubicClip(x);
    });
  }

  void Distortion::processRectifier() {
    applyOversampledDistortion([](double x) {
      return fullWaveRectifier(x);
    });
  }

  void Distortion::processBitCrush() {
    applyDirectDistortion([](double sample, double drive) {
      const double safe_drive = std::max(1.0, drive);
      const double steps = std::max(2.0, 64.0 / safe_drive);
      const double clamped = utils::clamp(sample, -1.0, 1.0);
      return std::round(clamped * steps) / steps;
    });
  }

  void Distortion::processDownsample() {
    applyDirectDistortion([this](double sample, double drive) {
      const double factor = utils::clamp(drive, 1.0, 32.0);
      const double step = 1.0 / factor;
      hold_phase_ += step;
      if (hold_phase_ >= 1.0) {
        hold_phase_ -= std::floor(hold_phase_);
        hold_sample_ = utils::clamp(sample, -1.0, 1.0);
      }
      return hold_sample_;
    });
  }

  void Distortion::process() {
    if (buffer_size_ <= 0)
      return;

    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::Audio)));

    const double on_value = finiteOr(input(static_cast<int>(Inputs::On))->at(0), 0.0);
    if (on_value == 0.0) {
      const double* audio = input(static_cast<int>(Inputs::Audio))->source->buffer;
      double* dest = output()->buffer;
      utils::copyBuffer(
          std::span<double>(dest, buffer_size_),
          std::span<const double>(audio, buffer_size_));

      oversampler_.reset();
      hold_sample_ = 0.0;
      hold_phase_ = 0.0;
      tone_state_ = 0.0;

      last_drive_ = finiteOr(input(static_cast<int>(Inputs::Drive))->at(0), 0.0);
      last_mix_ = utils::clamp(
          finiteOr(input(static_cast<int>(Inputs::Mix))->at(0), 0.0), 0.0, 1.0);
      last_tone_ = utils::clamp(
          finiteOr(input(static_cast<int>(Inputs::Tone))->at(0), 1.0), 0.0, 1.0);
      return;
    }

    const int raw_type = static_cast<int>(
        finiteOr(input(static_cast<int>(Inputs::Type))->at(0), 0.0));
    const int clamped_type = utils::clamp(
        raw_type, 0, static_cast<int>(Type::NumTypes) - 1);

    switch (static_cast<Type>(clamped_type)) {
      case Type::SoftClip:
        processSoftClip();
        break;
      case Type::HardClip:
        processHardClip();
        break;
      case Type::LinearFold:
        processLinearFold();
        break;
      case Type::SinFold:
        processSinFold();
        break;
      case Type::Tube:
        processTube();
        break;
      case Type::Cubic:
        processCubic();
        break;
      case Type::Rectifier:
        processRectifier();
        break;
      case Type::BitCrush:
processBitCrush();
break;
case Type::Downsample:
processDownsample();
break;
default:
processSoftClip();
break;
}
}
double Distortion::Oversampler2x::processAllPass(AllPassStage& stage, double x, double c) {
double y = c * (x - stage.y1) + stage.x1;
if (std::abs(y) < 1e-15)
y = 0.0;
stage.x1 = x;
stage.y1 = y;
return y;
}
void Distortion::Oversampler2x::upsample(double in, double& out0, double& out1) {
double branch_a = in;
double branch_b = in;
for (size_t i = 0; i < 2; ++i) {
branch_a = processAllPass(up_a_[i], branch_a, kHalfBandCoeffsA[i]);
branch_b = processAllPass(up_b_[i], branch_b, kHalfBandCoeffsB[i]);
}
out0 = branch_a;
out1 = branch_b;
}
double Distortion::Oversampler2x::downsample(double in0, double in1) {
double branch_a = in0;
double branch_b = down_delay_;
down_delay_ = in1;
for (size_t i = 0; i < 2; ++i) {
branch_a = processAllPass(down_a_[i], branch_a, kHalfBandCoeffsA[i]);
branch_b = processAllPass(down_b_[i], branch_b, kHalfBandCoeffsB[i]);
}
return 0.5 * (branch_a + branch_b);
}
void Distortion::Oversampler2x::reset() {
up_a_ = {};
up_b_ = {};
down_a_ = {};
down_b_ = {};
down_delay_ = 0.0;
}
} // namespace mopo