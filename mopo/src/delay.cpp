/* Copyright 2025 Marc Scheffer
 *
 * mopo is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This work is based on bepzi's Helm project, <https://github.com/bepzi/helm>,
 * itself based on Matt Tytel's Helm <https://tytel.org/helm/>
 *
 * mopo is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with mopo.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "delay.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace mopo {
  namespace {
    constexpr double kDefaultPeriod = 100.0;
    constexpr double kMinimumDelaySamples = 2.0;
    constexpr double kMinimumLowPassCutoff = 20.0;
    constexpr double kMaximumLowPassCutoff = 20000.0;
    constexpr double kNyquistSafetyFactor = 0.45;
    constexpr double kMaximumFeedback = 0.99;
    constexpr double kFirstButterworthQ = 0.541196100146197;
    constexpr double kSecondButterworthQ = 1.306562964876377;

    double finiteOr(double value, double fallback) {
      return std::isfinite(value) ? value : fallback;
    }

    double clampDelay(double delay, int memory_size) {
      // Constructor guarantees memory_size >= 3.
      return utils::clamp(finiteOr(delay, kDefaultPeriod),
                          kMinimumDelaySamples,
                          static_cast<double>(memory_size - 1));
    }

    double saturateFeedback(double sample) {
      constexpr double kThreshold = 0.80;
      constexpr double kCeiling = 1.15;
      const double abs_val = std::abs(sample);
      if (abs_val <= kThreshold)
        return sample;

      const double headroom = kCeiling - kThreshold; // 0.35
      const double excess = abs_val - kThreshold;
      const double shaped = kThreshold + (headroom * excess) / (headroom + excess);
      return std::copysign(shaped, sample);
    }
  }

  Delay::Delay(int size)
      : Processor(static_cast<int>(Inputs::NumInputs), 2) {
    if (size < 3)
      throw std::invalid_argument("Delay buffer size must be at least 3 samples");

    memory_ = std::make_unique<Memory>(size);
    right_memory_ = std::make_unique<Memory>(size);
    reverse_buffers_[0].assign(size * 2,0.0);
    reverse_buffers_[1].assign(size * 2,0.0);
    current_period_ = clampDelay(kDefaultPeriod, size);
    resetLowPassFilter();
  }

  Delay::Delay(const Delay& other)
      : Processor(other),
        memory_(std::make_unique<Memory>(*other.memory_)),
        right_memory_(std::make_unique<Memory>(*other.right_memory_)) {
    // Copy delay-line contents, but reset smoothed controls and filter history.
    reverse_buffers_[0].assign(memory_->getSize() * 2, 0.0);
    reverse_buffers_[1].assign(memory_->getSize() * 2, 0.0);
    reverse_write_pos_ = 0;
    reverse_active_bank_ = 0;
    tape_wow_phase_ = 0.0;
    tape_flutter_phase_ = 0.0;
    tape_hp_state_ = {};
    for (auto& ch_apf : diffuse_allpass_) {
      for (auto& apf : ch_apf)
        apf.clear();
    }
    current_feedback_ = 0.0;
    current_wet_ = 0.0;
    current_dry_ = 0.0;
    current_period_ = clampDelay(kDefaultPeriod, memory_->getSize());
    resetLowPassFilter();
  }

  void Delay::setSampleRate(int sample_rate) {
    Processor::setSampleRate(sample_rate);
    resetLowPassFilter();
  }

  void Delay::resetState() {
    memory_->reset();
    right_memory_->reset();
    std::fill(reverse_buffers_[0].begin(), reverse_buffers_[0].end(), 0.0);
    std::fill(reverse_buffers_[1].begin(), reverse_buffers_[1].end(), 0.0);
    reverse_write_pos_ = 0;
    reverse_active_bank_ = 0;
    tape_wow_phase_ = 0.0;
    tape_flutter_phase_ = 0.0;
    tape_hp_state_ = {};
    for (auto& ch_apf : diffuse_allpass_) {
      for (auto& apf : ch_apf)
        apf.clear();
    }
    resetLowPassFilter();
    current_feedback_ = 0.0;
    current_wet_ = 0.0;
    current_dry_ = 0.0;
    current_period_ = clampDelay(kDefaultPeriod, memory_->getSize());
  }

  void Delay::resetLowPassFilter() {
    low_pass_coefficients_ = {};
    low_pass_target_coefficients_ = {};
    for (size_t i = 0; i < low_pass_coefficients_.size(); ++i) {
      low_pass_coefficients_[i].in_0 = 1.0;
      low_pass_target_coefficients_[i].in_0 = 1.0;
    }
    low_pass_target_cutoff_ = kMaximumLowPassCutoff;
    low_pass_state_ = {};
    low_pass_smoothing_samples_ = std::max(1, sample_rate_ / 100);
    low_pass_smoothing_remaining_ = 0;
  }

  void Delay::updateLowPassTarget(double cutoff) {
    const double safe_sample_rate = static_cast<double>(std::max(1, sample_rate_));
    const double max_cutoff = std::min(kMaximumLowPassCutoff,
                                      safe_sample_rate * kNyquistSafetyFactor);
    const double min_cutoff = std::min(kMinimumLowPassCutoff, max_cutoff);
    const double finite_cutoff = finiteOr(cutoff, kMaximumLowPassCutoff);
    const double safe_cutoff = utils::clamp(finite_cutoff, min_cutoff, max_cutoff);
    const bool fully_open = finite_cutoff >= kMaximumLowPassCutoff - 0.5;
    const double target_cutoff = fully_open ? kMaximumLowPassCutoff : safe_cutoff;
    if (target_cutoff == low_pass_target_cutoff_)
      return;

    if (fully_open) {
      low_pass_target_coefficients_ = {};
      for (auto& stage : low_pass_target_coefficients_)
        stage.in_0 = 1.0;
    }
    else {
      low_pass_target_coefficients_[0] =
          BiquadFilter::lowPassCoefficients(safe_cutoff, kFirstButterworthQ,
                                            safe_sample_rate);
      low_pass_target_coefficients_[1] =
          BiquadFilter::lowPassCoefficients(safe_cutoff, kSecondButterworthQ,
                                            safe_sample_rate);
    }

    low_pass_target_cutoff_ = target_cutoff;
    low_pass_smoothing_remaining_ = low_pass_smoothing_samples_;
  }

  void Delay::smoothLowPassCoefficients() {
    if (low_pass_smoothing_remaining_ <= 0)
      return;

    const double remaining = static_cast<double>(low_pass_smoothing_remaining_);
    for (size_t stage = 0; stage < low_pass_coefficients_.size(); ++stage) {
      auto& current = low_pass_coefficients_[stage];
      const auto& target = low_pass_target_coefficients_[stage];
      current.in_0 += (target.in_0 - current.in_0) / remaining;
      current.in_1 += (target.in_1 - current.in_1) / remaining;
      current.in_2 += (target.in_2 - current.in_2) / remaining;
      current.out_1 += (target.out_1 - current.out_1) / remaining;
      current.out_2 += (target.out_2 - current.out_2) / remaining;
    }

    if (--low_pass_smoothing_remaining_ == 0)
      low_pass_coefficients_ = low_pass_target_coefficients_;
  }

  double Delay::processLowPassSample(int channel, double sample) {
    if (low_pass_target_cutoff_ >= kMaximumLowPassCutoff &&
        low_pass_smoothing_remaining_ == 0) {
      // Track state while bypassed, preventing stale state when filtering resumes.
      for (auto& state : low_pass_state_[channel]) {
        state.past_in_2 = state.past_in_1;
        state.past_in_1 = sample;
        state.past_out_2 = state.past_out_1;
        state.past_out_1 = sample;
      }
      return sample;
    }

    for (size_t stage = 0; stage < low_pass_coefficients_.size(); ++stage) {
      auto& state = low_pass_state_[channel][stage];
      const auto& coefficients = low_pass_coefficients_[stage];
      const double filtered =
          sample * coefficients.in_0 +
          state.past_in_1 * coefficients.in_1 +
          state.past_in_2 * coefficients.in_2 -
          state.past_out_1 * coefficients.out_1 -
          state.past_out_2 * coefficients.out_2;
      state.past_in_2 = state.past_in_1;
      state.past_in_1 = sample;
      state.past_out_2 = state.past_out_1;
      state.past_out_1 = filtered;
      sample = filtered;
    }
    return sample;
  }

  void Delay::process() {
    if (buffer_size_ <= 0)
      return;

    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::Audio)));

    const Output* left_source = input(static_cast<int>(Inputs::Audio))->source;
    const double* left_audio = left_source->buffer;
    const Output* right_source = input(static_cast<int>(Inputs::AudioRight))->source;
    if (right_source == &null_source_)
      right_source = left_source;

    MOPO_ASSERT(right_source->buffer_size >= buffer_size_);
    const double* right_audio = right_source->buffer;
    double* left_dest = output()->buffer;
    double* right_dest = output(1)->buffer;

    const Output* cutoff_source = input(static_cast<int>(Inputs::DelayLpCutoff))->source;
    const double requested_cutoff = cutoff_source == &null_source_
        ? kMaximumLowPassCutoff
        : input(static_cast<int>(Inputs::DelayLpCutoff))->at(0);
    updateLowPassTarget(finiteOr(requested_cutoff, kMaximumLowPassCutoff));

    const double wet_control = utils::clamp(
        finiteOr(input(static_cast<int>(Inputs::Wet))->at(0), 0.0), 0.0, 1.0);
    const double new_wet = std::sqrt(wet_control);
    const double new_dry = std::sqrt(1.0 - wet_control);
    const double wet_inc = (new_wet - current_wet_) / buffer_size_;
    const double dry_inc = (new_dry - current_dry_) / buffer_size_;

    const double new_feedback = utils::clamp(
        finiteOr(input(static_cast<int>(Inputs::Feedback))->at(0), 0.0),
        0.0, kMaximumFeedback);
    const double feedback_inc = (new_feedback - current_feedback_) / buffer_size_;

    const double new_period = clampDelay(
        input(static_cast<int>(Inputs::SampleDelay))->at(0), memory_->getSize());
    const bool ping_pong =
        finiteOr(input(static_cast<int>(Inputs::PingPong))->at(0), 0.0) > 0.5;

    const Output* type_source = input(static_cast<int>(Inputs::DelayType))->source;
    const double raw_type = (type_source == &null_source_)
        ? 0.0
        : input(static_cast<int>(Inputs::DelayType))->at(0);
    const int delay_type = static_cast<int>(
        utils::clamp(std::round(finiteOr(raw_type, 0.0)), 0.0, 3.0));

    const double safe_sr = std::max(1.0, static_cast<double>(sample_rate_));
    const double period_coeff = 1.0 - std::exp(-1.0 / (safe_sr * 0.035));

    // Paramètres Tape affirmés (Wow ~0.55 Hz, Flutter ~6.5 Hz, Bande passante 300 Hz - 3.5 kHz)
    const double wow_inc = 0.55 / safe_sr;
    const double flutter_inc = 6.50 / safe_sr;
    const double wow_depth = safe_sr * 0.0012;      // ~1.2 ms (pleurage immédiatement audible)
    const double flutter_depth = safe_sr * 0.00025;  // ~0.25 ms
    const double tape_hp_coeff = 1.0 - std::exp(-2.0 * 3.14159265358979323846 * 300.0 / safe_sr);
    const double tape_lp_coeff = 1.0 - std::exp(-2.0 * 3.14159265358979323846 * 3500.0 / safe_sr);

    // Longueurs des 4 diffuseurs Allpass étagés (19 ms, 37 ms, 61 ms, 89 ms) -> montée progressive
    const double sr_ratio = safe_sr / 44100.0;
    const int apf_len0 = utils::iclamp(static_cast<int>(839.0 * sr_ratio), 16, 4000);
    const int apf_len1 = utils::iclamp(static_cast<int>(1637.0 * sr_ratio), 16, 4000);
    const int apf_len2 = utils::iclamp(static_cast<int>(2693.0 * sr_ratio), 16, 4000);
    const int apf_len3 = utils::iclamp(static_cast<int>(3923.0 * sr_ratio), 16, 4000);

    for (int i = 0; i < buffer_size_; ++i) {
      current_feedback_ += feedback_inc;
      current_wet_ += wet_inc;
      current_dry_ += dry_inc;
      current_period_ += (new_period - current_period_) * period_coeff;
      current_period_ = clampDelay(current_period_, memory_->getSize());

      double left_read = 0.0;
      double right_read = 0.0;

      if (delay_type == 1) {
        // --- MODE 1 : TAPE (Wow & Flutter marqués) ---
        const double mod = std::sin(2.0 * 3.14159265358979323846 * tape_wow_phase_) * wow_depth
                         + std::sin(2.0 * 3.14159265358979323846 * tape_flutter_phase_) * flutter_depth;
        tape_wow_phase_ += wow_inc;
        if (tape_wow_phase_ >= 1.0) tape_wow_phase_ -= 1.0;
        tape_flutter_phase_ += flutter_inc;
        if (tape_flutter_phase_ >= 1.0) tape_flutter_phase_ -= 1.0;

        const double mod_period = clampDelay(current_period_ + mod, memory_->getSize());
        left_read = memory_->get(mod_period);
        right_read = right_memory_->get(mod_period);
      }
      else if (delay_type == 3) {
        // --- MODE 3 : REVERSE (Vitesse -1x réelle : le retard croît de 2 samples par sample) ---
        const double max_win = static_cast<double>(memory_->getSize() - 4);
        const double win = utils::clamp(current_period_, 128.0, max_win);
        const double phase_inc = 2.0 / win; // <-- Facteur 2 indispensable pour lire à -1x !

        double p0 = tape_wow_phase_;
        double p1 = p0 + 0.5;
        if (p1 >= 1.0) p1 -= 1.0;

        tape_wow_phase_ += phase_inc;
        if (tape_wow_phase_ >= 1.0) tape_wow_phase_ -= 1.0;

        const double d0 = clampDelay(2.0 + p0 * (win - 2.0), memory_->getSize());
        const double d1 = clampDelay(2.0 + p1 * (win - 2.0), memory_->getSize());

        // Fenêtre sinusoïdale douce
        const double w0 = std::sin(3.14159265358979323846 * p0);
        const double w1 = std::sin(3.14159265358979323846 * p1);

        left_read = memory_->get(d0) * w0 + memory_->get(d1) * w1;
        right_read = right_memory_->get(d0) * w0 + right_memory_->get(d1) * w1;
      }
      else {
        // --- MODES 0 (DIGITAL) & 2 (DIFFUSE) ---
        left_read = memory_->get(current_period_);
        right_read = right_memory_->get(current_period_);
      }

      smoothLowPassCoefficients();
      double left_tap = processLowPassSample(0, left_read);
      double right_tap = processLowPassSample(1, right_read);

      if (delay_type == 1) {
        // Grain de bande magnétique appliqué DÈS LE PREMIER TAP :
        // 1) Coupe-bas à 300 Hz
        tape_hp_state_[0] += tape_hp_coeff * (left_tap - tape_hp_state_[0]);
        left_tap -= tape_hp_state_[0];
        tape_hp_state_[1] += tape_hp_coeff * (right_tap - tape_hp_state_[1]);
        right_tap -= tape_hp_state_[1];

        // 2) Saturation chaude + passe-bas doux à 3.5 kHz
        left_tap = std::tanh(left_tap * 2.8) / 1.7;
        right_tap = std::tanh(right_tap * 2.8) / 1.7;

        tape_flutter_phase_ += 0.0; // conserve la phase
        diffuse_allpass_[0][0].buffer[0] += tape_lp_coeff * (left_tap - diffuse_allpass_[0][0].buffer[0]);
        left_tap = diffuse_allpass_[0][0].buffer[0];
        diffuse_allpass_[1][0].buffer[0] += tape_lp_coeff * (right_tap - diffuse_allpass_[1][0].buffer[0]);
        right_tap = diffuse_allpass_[1][0].buffer[0];
      }
      else if (delay_type == 2) {
        // 4 étages Allpass progressifs (atténuent le transitoire initial et gonflent en nuage)
        left_tap = diffuse_allpass_[0][0].process(left_tap, apf_len0, 0.72);
        left_tap = diffuse_allpass_[0][1].process(left_tap, apf_len1, 0.74);
        left_tap = diffuse_allpass_[0][2].process(left_tap, apf_len2, 0.76);
        left_tap = diffuse_allpass_[0][3].process(left_tap, apf_len3, 0.75);

        right_tap = diffuse_allpass_[1][0].process(right_tap, apf_len0 + 53, 0.72);
        right_tap = diffuse_allpass_[1][1].process(right_tap, apf_len1 + 79, 0.74);
        right_tap = diffuse_allpass_[1][2].process(right_tap, apf_len2 + 107, 0.76);
        right_tap = diffuse_allpass_[1][3].process(right_tap, apf_len3 + 131, 0.75);
      }

      if (ping_pong) {
        const double mono_in = (left_audio[i] + right_audio[i]) * 0.5;
        memory_->push(saturateFeedback(mono_in + right_tap * current_feedback_));
        right_memory_->push(saturateFeedback(left_tap * current_feedback_));
      } else {
        memory_->push(saturateFeedback(left_audio[i] + left_tap * current_feedback_));
        right_memory_->push(saturateFeedback(right_audio[i] + right_tap * current_feedback_));
      }

      left_dest[i] = current_dry_ * left_audio[i] + current_wet_ * left_tap;
      right_dest[i] = current_dry_ * right_audio[i] + current_wet_ * right_tap;

      MOPO_ASSERT(std::isfinite(left_dest[i]));
      MOPO_ASSERT(std::isfinite(right_dest[i]));
    }

    current_feedback_ = new_feedback;
    current_wet_ = new_wet;
    current_dry_ = new_dry;
  }
} // namespace mopo
