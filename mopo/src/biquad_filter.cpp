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

/**
 * @file biquad_filter.cpp
 * @brief Implementation of the biquad filter processing used by the synth.
 */

#include "biquad_filter.h"
#include <algorithm>
#include <cmath>

#if defined(HELMBOY_DEBUG_BIQUAD_ROUTING)
#include <cstdio>
#endif

namespace mopo {

  namespace {
    constexpr double kMinResonance = 0.1;
    constexpr double kMaxResonance = 16.0;
    constexpr double kMinCutoff = 1.0;
    constexpr double kMaxNyquistRatio = 0.49;
    constexpr double kMinSinDelta = 1e-9;
    constexpr double kMinGain = 1e-6;
  }

  bool BiquadFilter::hasDirectJuceIirEquivalent(Type type) {
    switch (type) {
      case Type::LowPass:
      case Type::HighPass:
      case Type::BandPass:
      case Type::Notch:
      case Type::AllPass:
      case Type::LowShelf:
      case Type::HighShelf:
        return true;
      case Type::BandShelf:
      case Type::GainedBandPass:
      case Type::NumTypes:
      default:
        return false;
    }
  }

  const char* BiquadFilter::getTypeName(Type type) {
    switch (type) {
      case Type::LowPass: return "LowPass";
      case Type::HighPass: return "HighPass";
      case Type::BandPass: return "BandPass";
      case Type::LowShelf: return "LowShelf";
      case Type::HighShelf: return "HighShelf";
      case Type::BandShelf: return "BandShelf";
      case Type::AllPass: return "AllPass";
      case Type::Notch: return "Notch";
      case Type::GainedBandPass: return "GainedBandPass";
      case Type::NumTypes: return "NumTypes";
      default: return "Unknown";
    }
  }

  bool BiquadFilter::shouldUseJucePath(Type type) const {
#if defined(HELMBOY_ENABLE_BIQUAD_JUCE_PATH)
    return hasDirectJuceIirEquivalent(type);
#else
    (void) type;
    return false;
#endif
  }

  BiquadFilter::Coefficients BiquadFilter::lowPassCoefficients(double cutoff,
                                                                double resonance,
                                                                double sample_rate) {
    MOPO_ASSERT(cutoff > 0.0);
    MOPO_ASSERT(resonance > 0.0);
    MOPO_ASSERT(sample_rate > 0.0);

    const double phase_delta = 2.0 * PI * cutoff / sample_rate;
    const double real_delta = std::cos(phase_delta);
    const double imag_delta = std::sin(phase_delta);
    const double alpha = imag_delta / (2.0 * resonance);
    const double norm = 1.0 + alpha;

    return {
      (1.0 - real_delta) / (2.0 * norm),
      (1.0 - real_delta) / norm,
      (1.0 - real_delta) / (2.0 * norm),
      -2.0 * real_delta / norm,
      (1.0 - alpha) / norm
    };
  }

  BiquadFilter::BiquadFilter() : Processor(static_cast<int>(Inputs::NumInputs), 1) {
    current_type_ = Type::NumTypes;
    current_cutoff_ = 0.0;
    current_resonance_ = 0.0;

    target_in_0_ = 1.0;
    target_in_1_ = target_in_2_ = 0.0;
    target_out_1_ = target_out_2_ = 0.0;

    in_0_ = 1.0;
    in_1_ = in_2_ = 0.0;
    out_1_ = out_2_ = 0.0;

    past_in_1_ = past_in_2_ = past_out_1_ = past_out_2_ = 0.0;
  }

  std::complex<double> BiquadFilter::getResponse(double frequency) {
    static const std::complex<double> one(1.0, 0.0);
    const double phase_delta = 2.0 * PI * frequency / sample_rate_;
    const std::complex<double> freq_tick1 = std::polar(1.0, -phase_delta);
    const std::complex<double> freq_tick2 = std::polar(1.0, -2.0 * phase_delta);

    return (target_in_0_ * one + target_in_1_ * freq_tick1 + target_in_2_ * freq_tick2) /
           (one + target_out_1_ * freq_tick1 + target_out_2_ * freq_tick2);
  }

  void BiquadFilter::process() {
    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::Audio)));

    current_type_ = static_cast<Type>(static_cast<int>(input(static_cast<int>(Inputs::Type))->at(0)));
    const double max_cutoff = sample_rate_ * kMaxNyquistRatio;
    double cutoff = utils::clamp(input(static_cast<int>(Inputs::Cutoff))->at(0), kMinCutoff, max_cutoff);
    double resonance = utils::clamp(input(static_cast<int>(Inputs::Resonance))->at(0),
                                    kMinResonance, kMaxResonance);
    double gain = std::max(kMinGain, input(static_cast<int>(Inputs::Gain))->at(0));
    const bool use_juce_path = shouldUseJucePath(current_type_);

#if defined(HELMBOY_DEBUG_BIQUAD_ROUTING)
    static Type last_logged_type = Type::NumTypes;
    static bool last_logged_route_juce = false;
    if (current_type_ != last_logged_type || use_juce_path != last_logged_route_juce) {
      std::fprintf(stderr,
                   "[HelmBoy][Biquad] type=%s route=%s\n",
                   getTypeName(current_type_),
                   use_juce_path ? "juce-compatible" : "legacy-fallback");
      last_logged_type = current_type_;
      last_logged_route_juce = use_juce_path;
    }
#endif

    if (use_juce_path)
      computeCoefficientsJucePath(current_type_, cutoff, resonance, gain);
    else
      computeCoefficients(current_type_, cutoff, resonance, gain);

    const double inv_buffer_size = 1.0 / buffer_size_;
    const double delta_in_0 = (target_in_0_ - in_0_) * inv_buffer_size;
    const double delta_in_1 = (target_in_1_ - in_1_) * inv_buffer_size;
    const double delta_in_2 = (target_in_2_ - in_2_) * inv_buffer_size;
    const double delta_out_1 = (target_out_1_ - out_1_) * inv_buffer_size;
    const double delta_out_2 = (target_out_2_ - out_2_) * inv_buffer_size;

    std::span<const double> audio_buffer(input(static_cast<int>(Inputs::Audio))->source->buffer, buffer_size_);
    std::span<double> dest(output()->buffer, buffer_size_);

    const auto* reset_source = input(static_cast<int>(Inputs::Reset))->source;
    if (reset_source->triggered &&
        reset_source->trigger_value == static_cast<double>(kVoiceReset)) {
      int trigger_offset = std::clamp(reset_source->trigger_offset, 0, buffer_size_);

      for (int idx = 0; idx < trigger_offset; ++idx) {
        in_0_ += delta_in_0;
        in_1_ += delta_in_1;
        in_2_ += delta_in_2;
        out_1_ += delta_out_1;
        out_2_ += delta_out_2;
        tick(idx, dest, audio_buffer);
      }

      reset();

      for (int idx = trigger_offset; idx < buffer_size_; ++idx) {
        tick(idx, dest, audio_buffer);
      }
    }
    else {
      for (int i = 0; i < buffer_size_; ++i) {
        in_0_ += delta_in_0;
        in_1_ += delta_in_1;
        in_2_ += delta_in_2;
        out_1_ += delta_out_1;
        out_2_ += delta_out_2;
        tick(i, dest, audio_buffer);
      }
    }
  }
  void BiquadFilter::computeCoefficients(Type type,
                                         double cutoff,
                                         double resonance,
                                         double gain) {
    MOPO_ASSERT(resonance > 0.0);
    MOPO_ASSERT(cutoff > 0.0);
    MOPO_ASSERT(gain > 0.0);

    const double phase_delta = 2.0 * PI * cutoff / sample_rate_;
    const double real_delta = std::cos(phase_delta);
    const double imag_delta = std::sin(phase_delta);

    switch (type) {
      case Type::LowPass: {
        const Coefficients coefficients = lowPassCoefficients(cutoff, resonance, sample_rate_);
        target_in_0_ = coefficients.in_0;
        target_in_1_ = coefficients.in_1;
        target_in_2_ = coefficients.in_2;
        target_out_1_ = coefficients.out_1;
        target_out_2_ = coefficients.out_2;
        break;
      }
      case Type::HighPass: {
        const double alpha = imag_delta / (2.0 * resonance);
        const double norm = 1.0 + alpha;
        target_in_0_ = (1.0 + real_delta) / (2.0 * norm);
        target_in_1_ = -(1.0 + real_delta) / norm;
        target_in_2_ = target_in_0_;
        target_out_1_ = -2.0 * real_delta / norm;
        target_out_2_ = (1.0 - alpha) / norm;
        break;
      }
      case Type::BandPass: {
        const double alpha = imag_delta / (2.0 * resonance);
        const double norm = 1.0 + alpha;
        target_in_0_ = (imag_delta / 2.0) / norm;
        target_in_1_ = 0.0;
        target_in_2_ = -target_in_0_;
        target_out_1_ = -2.0 * real_delta / norm;
        target_out_2_ = (1.0 - alpha) / norm;
        break;
      }
      case Type::LowShelf: {
        const double g = std::sqrt(gain);
        const double alpha = (imag_delta / 2.0) * std::sqrt((g + 1.0 / g) *
                                                            (1.0 / resonance - 1.0) + 2.0);
        const double sq = 2.0 * std::sqrt(g) * alpha;
        const double norm = (g + 1.0) + (g - 1.0) * real_delta + sq;

        target_in_0_ = ((g + 1.0) - (g - 1.0) * real_delta + sq) * (g / norm);
        target_in_1_ = 2.0 * ((g - 1.0) - (g + 1.0) * real_delta) * (g / norm);
        target_in_2_ = ((g + 1.0) - (g - 1.0) * real_delta - sq) * (g / norm);
        target_out_1_ = -2.0 * ((g - 1.0) + (g + 1.0) * real_delta) / norm;
        target_out_2_ = ((g + 1.0) + (g - 1.0) * real_delta - sq) / norm;
        break;
      }
      case Type::HighShelf: {
        const double g = std::sqrt(gain);
        const double alpha = (imag_delta / 2.0) * std::sqrt((g + 1.0 / g) *
                                                            (1.0 / resonance - 1.0) + 2.0);
        const double sq = 2.0 * std::sqrt(g) * alpha;
        const double norm = (g + 1.0) - (g - 1.0) * real_delta + sq;

        target_in_0_ = ((g + 1.0) + (g - 1.0) * real_delta + sq) * (g / norm);
        target_in_1_ = -2.0 * ((g - 1.0) + (g + 1.0) * real_delta) * (g / norm);
        target_in_2_ = ((g + 1.0) + (g - 1.0) * real_delta - sq) * (g / norm);
        target_out_1_ = 2.0 * ((g - 1.0) - (g + 1.0) * real_delta) / norm;
        target_out_2_ = ((g + 1.0) - (g - 1.0) * real_delta - sq) / norm;
        break;
      }
      case Type::BandShelf: {
        const double g = std::sqrt(gain);
        const double safe_imag = std::max(kMinSinDelta, imag_delta);
        const double alpha = imag_delta *
                             std::sinh(std::log(2.0) * resonance * phase_delta / (2.0 * safe_imag));
        const double norm = 1.0 + alpha / g;

        target_in_0_ = (1.0 + alpha * g) / norm;
        target_in_1_ = -2.0 * real_delta / norm;
        target_in_2_ = (1.0 - alpha * g) / norm;
        target_out_1_ = -2.0 * real_delta / norm;
        target_out_2_ = (1.0 - alpha / g) / norm;
        break;
      }
      case Type::AllPass: {
        const double alpha = imag_delta / (2.0 * resonance);
        const double norm = 1.0 + alpha;
        target_in_0_ = (1.0 - alpha) / norm;
        target_in_1_ = -2.0 * real_delta / norm;
        target_in_2_ = 1.0;
        target_out_1_ = -2.0 * real_delta / norm;
        target_out_2_ = (1.0 - alpha) / norm;
        break;
      }
      case Type::Notch: {
        const double alpha = imag_delta / (2.0 * resonance);
        const double norm = 1.0 + alpha;
        target_in_0_ = 1.0 / norm;
        target_in_1_ = -2.0 * real_delta / norm;
        target_in_2_ = target_in_0_;
        target_out_1_ = target_in_1_;
        target_out_2_ = (1.0 - alpha) / norm;
        break;
      }
      case Type::GainedBandPass: {
        const double alpha = imag_delta / (2.0 * resonance);
        const double norm = 1.0 + alpha;
        target_in_0_ = gain * alpha / norm;
        target_in_1_ = 0.0;
        target_in_2_ = -target_in_0_;
        target_out_1_ = -2.0 * real_delta / norm;
        target_out_2_ = (1.0 - alpha) / norm;
        break;
      }
      default: {
        target_in_0_ = 1.0;
        target_in_2_ = target_in_1_ = target_out_2_ = target_out_1_ = 0.0;
      }
    }

    current_cutoff_ = cutoff;
    current_resonance_ = resonance;
  }

  void BiquadFilter::computeCoefficientsJucePath(Type type,
                                                 double cutoff,
                                                 double resonance,
                                                 double gain) {
    computeCoefficients(type, cutoff, resonance, gain);
  }

  void BiquadFilter::reset() {
    past_in_1_ = past_in_2_ = past_out_1_ = past_out_2_ = 0.0;

    in_0_ = target_in_0_;
    in_1_ = target_in_1_;
    in_2_ = target_in_2_;
    out_1_ = target_out_1_;
    out_2_ = target_out_2_;
  }

} // namespace mopo
