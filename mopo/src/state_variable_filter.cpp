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

#include "state_variable_filter.h"
#include "utils.h"

/**
 * @file state_variable_filter.cpp
 * @brief Implémentation du filtre à variables d'état (12/24 dB, shelf, notch, comb).
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <span>

namespace {
  constexpr double kMinResonance = 0.1;
  constexpr double kMaxResonance = 16.0;
  constexpr double kMinCutoff = 1.0;
  constexpr double kMinShelfGain = 1.0e-4;
  constexpr double kMaxNormalizedCutoff = 0.49;

  inline bool isFiniteValue(double value) {
    return std::isfinite(value);
  }
}

namespace mopo {

  bool StateVariableFilter::hasValidProcessingSpec() const {
    return sample_rate_ > 0.0 && buffer_size_ > 0;
  }

  bool StateVariableFilter::shouldUseJucePath(Styles style, Shelves shelf) const {
#if defined(HELMBOY_ENABLE_SVF_JUCE_PATH)
    (void) shelf;
    return style == Styles::dB12 || style == Styles::dB24;
#else
    (void) style;
    (void) shelf;
    return false;
#endif
  }

  void StateVariableFilter::processJucePath(const double* audio_buffer,
                                            double* dest,
                                            Styles style,
                                            Shelves shelf) {
    (void) shelf;
    if (style == Styles::dB24)
      process24db(audio_buffer, dest);
    else
      process12db(audio_buffer, dest);
  }

  StateVariableFilter::StateVariableFilter()
    : Processor(static_cast<int>(Inputs::NumInputs), 1) {
    reset();
  }

  void StateVariableFilter::process() {
    using enum Inputs;
    using enum Styles;
    using enum Shelves;
    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Audio)));

#if HELMBOY_DEBUG_DSP_PREP
    static bool warned_invalid_spec = false;
    if (!hasValidProcessingSpec() && !warned_invalid_spec) {
      std::fprintf(stderr,
                   "[HELMBOY_DEBUG_DSP_PREP] StateVariableFilter invalid spec: sr=%f bs=%d\n",
                   static_cast<double>(sample_rate_), buffer_size_);
      warned_invalid_spec = true;
    }
#endif

    const Output* audio_src = input(static_cast<int>(Audio))->source;
    if (audio_src == nullptr)
      return;

    if (!hasValidProcessingSpec()) {
      processAllPass(audio_src->buffer, output()->buffer);
      return;
    }

    auto audio_buffer = std::span<const double>(audio_src->buffer, buffer_size_);
    auto dest = std::span<double>(output()->buffer, buffer_size_);

    if (input(static_cast<int>(On))->at(0) == 0.0) {
      processAllPass(audio_buffer.data(), dest.data());
      return;
    }

    const int style_raw = static_cast<int>(input(static_cast<int>(Style))->at(0));
    const int style_index = std::clamp(style_raw, 0, static_cast<int>(Styles::NumStyles) - 1);
#if defined(HELMBOY_DEBUG_SVF_TRANSITIONS)
    if (style_raw != style_index) {
      std::fprintf(stderr,
                   "[HelmBoy][SVF] style clamp raw=%d clamped=%d\n",
                   style_raw,
                   style_index);
    }
#endif
    const Styles style = static_cast<Styles>(style_index);
    const bool db24 = (style == Styles::dB24);

    double cutoff_in = input(static_cast<int>(Cutoff))->at(0);
    double resonance_in = input(static_cast<int>(Resonance))->at(0);
    double drive_in = input(static_cast<int>(Drive))->at(0);

    if (!isFiniteValue(cutoff_in))
      cutoff_in = kMinCutoff;
    if (!isFiniteValue(resonance_in))
      resonance_in = kMinResonance;
    if (!isFiniteValue(drive_in))
      drive_in = 1.0;

    const double cutoff = utils::clamp(cutoff_in, kMinCutoff, sample_rate_ * kMaxNormalizedCutoff);
    const double resonance = utils::clamp(resonance_in, kMinResonance, kMaxResonance);
    target_drive_ = drive_in;
    if (style == Styles::Comb) {
      if (style != last_style_) {
        reset();
        last_style_ = style;
      }

      const Output* comb_audio = input(static_cast<int>(CombAudio))->source;
      if (comb_audio == nullptr) {
        processAllPass(audio_buffer.data(), dest.data());
        return;
      }

      const double delta_drive = (target_drive_ - drive_) / buffer_size_;
      for (int sample = 0; sample < buffer_size_; ++sample) {
        drive_ += delta_drive;
        dest[sample] = utils::quickTanh(drive_ * comb_audio->buffer[sample]);
      }
      return;
    }

    Shelves shelf_choice = Shelves::LowShelf;
    const bool use_juce_path = shouldUseJucePath(style, shelf_choice);

    if (style == Styles::Shelf) {
      const int shelf_raw = static_cast<int>(input(static_cast<int>(ShelfChoice))->at(0));
      const int shelf_index = std::clamp(shelf_raw, 0, static_cast<int>(Shelves::NumShelves) - 1);
#if defined(HELMBOY_DEBUG_SVF_TRANSITIONS)
      if (shelf_raw != shelf_index) {
        std::fprintf(stderr,
                     "[HelmBoy][SVF] shelf clamp raw=%d clamped=%d\n",
                     shelf_raw,
                     shelf_index);
      }
#endif
      shelf_choice = static_cast<Shelves>(shelf_index);

      double gain_in = input(static_cast<int>(Gain))->at(0);
      if (!isFiniteValue(gain_in) || gain_in < kMinShelfGain)
        gain_in = kMinShelfGain;

      computeShelfCoefficients(shelf_choice, cutoff, gain_in);
    }
    else if (style == Styles::Notch) {
      computeNotchCoefficients(cutoff, resonance);
    }
    else {
      double blend = input(static_cast<int>(PassBlend))->at(0);
      if (!isFiniteValue(blend))
        blend = 1.0;
      if (use_juce_path)
        computePassCoefficientsJucePath(blend, cutoff, resonance, db24);
      else
        computePassCoefficients(blend, cutoff, resonance, db24);
    }

    if (style != last_style_) {
#if defined(HELMBOY_DEBUG_SVF_TRANSITIONS)
      std::fprintf(stderr,
                   "[HelmBoy][SVF] style transition old=%d new=%d (sr=%f bs=%d)\n",
                   static_cast<int>(last_style_),
                   static_cast<int>(style),
                   static_cast<double>(sample_rate_),
                   buffer_size_);
#endif
      reset();
      last_style_ = style;
    }

#if defined(HELMBOY_DEBUG_SVF_TRANSITIONS)
    static Styles last_route_style = Styles::NumStyles;
    static bool last_route_juce = false;
    if (style != last_route_style || use_juce_path != last_route_juce) {
      std::fprintf(stderr,
                   "[HelmBoy][SVF] route style=%d mode=%s\n",
                   static_cast<int>(style),
                   use_juce_path ? "juce-path" : "legacy-path");
      last_route_style = style;
      last_route_juce = use_juce_path;
    }
#endif

    if (use_juce_path)
      processJucePath(audio_buffer.data(), dest.data(), style, shelf_choice);
    else if (db24)
      process24db(audio_buffer.data(), dest.data());
    else
      process12db(audio_buffer.data(), dest.data());
  }

  void StateVariableFilter::process12db(const double* audio_buffer, double* dest) {
    using enum Inputs;
    const double delta_m0 = (target_m0_ - m0_) / buffer_size_;
    const double delta_m1 = (target_m1_ - m1_) / buffer_size_;
    const double delta_m2 = (target_m2_ - m2_) / buffer_size_;
    const double delta_drive = (target_drive_ - drive_) / buffer_size_;

    const Output* reset_src = input(static_cast<int>(Reset))->source;
    if (reset_src != nullptr && reset_src->triggered &&
        reset_src->trigger_value == static_cast<double>(kVoiceReset)) {
      const int trigger_offset_raw = reset_src->trigger_offset;
      const int trigger_offset = std::clamp(trigger_offset_raw, 0, buffer_size_);
#if defined(HELMBOY_DEBUG_SVF_TRANSITIONS)
      if (trigger_offset_raw != trigger_offset) {
        std::fprintf(stderr,
                     "[HelmBoy][SVF] reset offset clamp raw=%d clamped=%d bs=%d\n",
                     trigger_offset_raw,
                     trigger_offset,
                     buffer_size_);
      }
#endif
      int i = 0;
      for (; i < trigger_offset; ++i) {
        m0_ += delta_m0;
        m1_ += delta_m1;
        m2_ += delta_m2;
        drive_ += delta_drive;
        tick(i, dest, audio_buffer);
      }

      reset();

      for (; i < buffer_size_; ++i)
        tick(i, dest, audio_buffer);
    }
    else {
      for (int i = 0; i < buffer_size_; ++i) {
        m0_ += delta_m0;
        m1_ += delta_m1;
        m2_ += delta_m2;
        drive_ += delta_drive;
        tick(i, dest, audio_buffer);
      }
    }
  }

  void StateVariableFilter::process24db(const double* audio_buffer, double* dest) {
    using enum Inputs;
    const double delta_m0 = (target_m0_ - m0_) / buffer_size_;
    const double delta_m1 = (target_m1_ - m1_) / buffer_size_;
    const double delta_m2 = (target_m2_ - m2_) / buffer_size_;
    const double delta_drive = (target_drive_ - drive_) / buffer_size_;

    const Output* reset_src = input(static_cast<int>(Reset))->source;
    if (reset_src != nullptr && reset_src->triggered &&
        reset_src->trigger_value == static_cast<double>(kVoiceReset)) {
      const int trigger_offset_raw = reset_src->trigger_offset;
      const int trigger_offset = std::clamp(trigger_offset_raw, 0, buffer_size_);
#if defined(HELMBOY_DEBUG_SVF_TRANSITIONS)
      if (trigger_offset_raw != trigger_offset) {
        std::fprintf(stderr,
                     "[HelmBoy][SVF] reset24 offset clamp raw=%d clamped=%d bs=%d\n",
                     trigger_offset_raw,
                     trigger_offset,
                     buffer_size_);
      }
#endif
      int i = 0;
      for (; i < trigger_offset; ++i) {
        m0_ += delta_m0;
        m1_ += delta_m1;
        m2_ += delta_m2;
        drive_ += delta_drive;
        tick24db(i, dest, audio_buffer);
      }

      reset();

      for (; i < buffer_size_; ++i)
        tick24db(i, dest, audio_buffer);
    }
    else {
      for (int i = 0; i < buffer_size_; ++i) {
        m0_ += delta_m0;
        m1_ += delta_m1;
        m2_ += delta_m2;
        drive_ += delta_drive;
        tick24db(i, dest, audio_buffer);
      }
    }
  }

  void StateVariableFilter::processAllPass(const double* audio_buffer, double* dest) {
    reset();
    utils::copyBuffer(
      std::span<double>(dest, buffer_size_),
      std::span<const double>(audio_buffer, buffer_size_)
    );
  }
  void StateVariableFilter::computePassCoefficients(double blend,
                                                    double cutoff,
                                                    double resonance,
                                                    bool db24) {
    MOPO_ASSERT(resonance > 0.0);
    MOPO_ASSERT(cutoff > 0.0);

    if (db24)
      resonance = std::sqrt(resonance);

    const double g = std::tan(PI * utils::min(cutoff / sample_rate_, kMaxNormalizedCutoff));
    const double k = 1.0 / resonance;

    const double low_pass_amount = std::sqrt(utils::clamp(1.0 - blend, 0.0, 1.0));
    const double band_pass_amount = std::sqrt(utils::clamp(1.0 - std::fabs(blend - 1.0), 0.0, 1.0));
    const double high_pass_amount = std::sqrt(utils::clamp(blend - 1.0, 0.0, 1.0));

    target_m0_ = high_pass_amount;
    target_m1_ = band_pass_amount - k * high_pass_amount;
    target_m2_ = low_pass_amount - high_pass_amount;

    a1_ = 1.0 / (1.0 + g * (g + k));
    a2_ = g * a1_;
    a3_ = g * a2_;
  }

  void StateVariableFilter::computeNotchCoefficients(double cutoff,
                                                     double resonance) {
    MOPO_ASSERT(resonance > 0.0);
    MOPO_ASSERT(cutoff > 0.0);

    const double g = std::tan(PI * utils::min(cutoff / sample_rate_, kMaxNormalizedCutoff));
    const double k = 1.0 / resonance;
    target_m0_ = 1.0;
    target_m1_ = -k;
    target_m2_ = 0.0;

    a1_ = 1.0 / (1.0 + g * (g + k));
    a2_ = g * a1_;
    a3_ = g * a2_;
  }

  void StateVariableFilter::computePassCoefficientsJucePath(double blend,
                                                            double cutoff,
                                                            double resonance,
                                                            bool db24) {
    const double safe_cutoff = utils::clamp(cutoff, kMinCutoff, sample_rate_ * kMaxNormalizedCutoff);
    double safe_resonance = utils::clamp(resonance, kMinResonance, kMaxResonance);
    if (db24)
      safe_resonance = std::sqrt(safe_resonance);

    const double normalized_cutoff = utils::min(safe_cutoff / sample_rate_, kMaxNormalizedCutoff);
    const double g = std::tan(PI * normalized_cutoff);
    const double k = 1.0 / safe_resonance;

    const double low_pass_amount = std::sqrt(utils::clamp(1.0 - blend, 0.0, 1.0));
    const double band_pass_amount = std::sqrt(utils::clamp(1.0 - std::fabs(blend - 1.0), 0.0, 1.0));
    const double high_pass_amount = std::sqrt(utils::clamp(blend - 1.0, 0.0, 1.0));

    target_m0_ = high_pass_amount;
    target_m1_ = band_pass_amount - k * high_pass_amount;
    target_m2_ = low_pass_amount - high_pass_amount;

    a1_ = 1.0 / (1.0 + g * (g + k));
    a2_ = g * a1_;
    a3_ = g * a2_;
  }

  void StateVariableFilter::computeShelfCoefficients(Shelves choice,
                                                     double cutoff,
                                                     double gain) {
    MOPO_ASSERT(gain > 0.0);
    MOPO_ASSERT(cutoff > 0.0);

    const double safe_gain = std::max(gain, kMinShelfGain);
    const double sqrt_gain = std::sqrt(safe_gain);

    double g = std::tan(PI * utils::min(cutoff / sample_rate_, kMaxNormalizedCutoff));
    double k = 1.0;

    switch (choice) {
      case Shelves::LowShelf: {
        g /= std::sqrt(sqrt_gain);
        target_m0_ = 1.0;
        target_m1_ = k * (sqrt_gain - 1.0);
        target_m2_ = safe_gain - 1.0;
        break;
      }
      case Shelves::BandShelf: {
        k /= sqrt_gain;
        target_m0_ = 1.0;
        target_m1_ = k * (safe_gain - 1.0);
        target_m2_ = 0.0;
        break;
      }
      case Shelves::HighShelf: {
        g *= std::sqrt(sqrt_gain);
        target_m0_ = safe_gain;
        target_m1_ = k * sqrt_gain * (1.0 - sqrt_gain);
        target_m2_ = 1.0 - safe_gain;
        break;
      }
      default: {
        target_m0_ = 0.0;
        target_m1_ = 0.0;
        target_m2_ = 0.0;
      }
    }

    a1_ = 1.0 / (1.0 + g * (g + k));
    a2_ = g * a1_;
    a3_ = g * a2_;

    if (last_shelf_ != choice) {
      reset();
      last_shelf_ = choice;
    }
  }

  void StateVariableFilter::tick(int i, double* dest, const double* audio_buffer) {
    const double audio = utils::quickTanh(drive_ * audio_buffer[i]);

    const double v3_a = audio - ic2eq_a_;
    const double v1_a = a1_ * ic1eq_a_ + a2_ * v3_a;
    const double v2_a = ic2eq_a_ + a2_ * ic1eq_a_ + a3_ * v3_a;
    ic1eq_a_ = 2.0 * v1_a - ic1eq_a_;
    ic2eq_a_ = 2.0 * v2_a - ic2eq_a_;

    dest[i] = m0_ * audio + m1_ * v1_a + m2_ * v2_a;
  }

  void StateVariableFilter::tick24db(int i, double* dest,
                                     const double* audio_buffer) {
    const double audio = drive_ * audio_buffer[i];

    const double v3_a = audio - ic2eq_a_;
    const double v1_a = a1_ * ic1eq_a_ + a2_ * v3_a;
    const double v2_a = ic2eq_a_ + a2_ * ic1eq_a_ + a3_ * v3_a;
    ic1eq_a_ = 2.0 * v1_a - ic1eq_a_;
    ic2eq_a_ = 2.0 * v2_a - ic2eq_a_;
    const double out_a = m0_ * audio + m1_ * v1_a + m2_ * v2_a;

    const double distort = utils::quickTanh(out_a);

    const double v3_b = distort - ic2eq_b_;
    const double v1_b = a1_ * ic1eq_b_ + a2_ * v3_b;
    const double v2_b = ic2eq_b_ + a2_ * ic1eq_b_ + a3_ * v3_b;
    ic1eq_b_ = 2.0 * v1_b - ic1eq_b_;
    ic2eq_b_ = 2.0 * v2_b - ic2eq_b_;

    dest[i] = m0_ * distort + m1_ * v1_b + m2_ * v2_b;
  }

  void StateVariableFilter::reset() {
    ic1eq_a_ = 0.0;
    ic2eq_a_ = 0.0;
    ic1eq_b_ = 0.0;
    ic2eq_b_ = 0.0;
    m0_ = target_m0_;
    m1_ = target_m1_;
    m2_ = target_m2_;
    drive_ = target_drive_;
    last_in_ = last_distort_ = 0.0;
  }

} // namespace mopo
