#pragma once

#include "common.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>

namespace mopo {

  /** @brief Per-voice smoothing and DC state for one oscillator's Bend and Fold. */
  class OscillatorShaper {
    public:
      struct Frame {
        double bend_exponent = 1.0;
        double fold_amount = 0.0;
        double fold_threshold = 1.0;
        double slew_step = 1.0;
        bool voice_reset = false;

        /** @brief Curve one monotonic segment without moving its endpoints or plateaus. */
        double bend(double from, double to, double value) const {
          if (bend_exponent == 1.0 || from == to)
            return value;
          const double span = to - from;
          const double progress = std::clamp((value - from) / span, 0.0, 1.0);
          return value + span * (std::pow(progress, bend_exponent) - progress);
        }

        double fold(double sample) const {
          if (fold_amount == 0.0)
            return sample;

          const double threshold = std::max(kMinimumThreshold,
              1.0 - fold_amount * (1.0 - fold_threshold));
          const double driven = sample * (1.0 + 7.0 * fold_amount) + 0.18 * fold_amount;
          double folded = driven;
          if (std::abs(driven) > threshold) {
            const double period = 4.0 * threshold;
            const double shifted = driven + threshold;
            const double wrapped = shifted - period * std::floor(shifted / period);
            folded = threshold - std::abs(wrapped - 2.0 * threshold);
            folded = std::clamp(folded, -threshold, threshold);
          }

          const double mix = foldMix();
          return mix == 1.0 ? folded : sample + mix * (folded - sample);
        }

        double foldMix() const {
          // Band-limited tables can overshoot +/-1, so a hard fold would jump at bypass.
          return std::min(1.0, fold_amount * 20.0);
        }
      };

      OscillatorShaper() { setSampleRate(DEFAULT_SAMPLE_RATE); }

      void setSampleRate(int sample_rate) {
        control_step_ = 1.0 / (0.005 * sample_rate);
        dc_step_ = -std::expm1(-2.0 * PI * 7.0 / sample_rate);
        slew_step_ = -std::expm1(-2.0 * PI * 6000.0 / sample_rate);
      }

      /** @brief Set block-rate targets after mono and poly modulation. */
      void setTargets(double bend, double amount, double threshold) {
        target_bend_ = sanitize(bend, -1.0, 1.0, 0.0);
        target_amount_ = sanitize(amount, 0.0, 1.0, 0.0);
        target_threshold_ = sanitize(threshold, kMinimumThreshold, 1.0, 1.0);
      }

      /** @brief Advance once per sample, snapping controls at a voice retrigger. */
      Frame next(bool voice_reset = false) {
        advanceControls(voice_reset);
        if (bend_ != cached_bend_) {
          cached_bend_ = bend_;
          bend_exponent_ = std::exp2(-2.0 * bend_);
        }
        return {bend_exponent_, fold_amount_, fold_threshold_, slew_step_, voice_reset};
      }

      double foldWithSlew(double sample, const Frame& frame, int unison_index = 0) {
        if (!std::isfinite(sample))
          return 0.0;
        if (frame.fold_amount == 0.0)
          return sample;

        const int idx = std::clamp(unison_index, 0, kMaxSlewVoices - 1);
        if (frame.voice_reset) {
          slew_states_[idx] = sample;
        }
        else {
          const double amount = std::min(1.0, frame.fold_amount * 2.0);
          const double coeff = 1.0 - amount * (1.0 - frame.slew_step);
          slew_states_[idx] += coeff * (sample - slew_states_[idx]);
        }
        return frame.fold(slew_states_[idx]);
      }

      void skipSilentBlock(int samples, bool voice_reset) {
        if (voice_reset)
          advanceControls(true);
        else {
          for (int i = 0; i < samples && (bend_ != target_bend_ ||
               fold_amount_ != target_amount_ || fold_threshold_ != target_threshold_); ++i)
            advanceControls(false);
        }
        resetDc();
        slew_states_.fill(0.0);
      }

      /** @brief DC-block the folded signal before amplitude or ring modulation. */
      double blockDc(double sample, const Frame& frame) {
        if (frame.fold_amount == 0.0) {
          resetDc();
          return sample;
        }

        // The running DC estimate realizes y[n] = x[n] - x[n-1] + R*y[n-1].
        const double result = sample - frame.foldMix() * dc_;
        dc_ += dc_step_ * (sample - dc_);
        if (std::abs(dc_) < 1.0e-20)
          dc_ = 0.0;
        return result;
      }

      void resetDc() { dc_ = 0.0; }

      void resetState() {
        bend_ = cached_bend_ = fold_amount_ = 0.0;
        bend_exponent_ = fold_threshold_ = 1.0;
        resetDc();
        slew_states_.fill(0.0);
      }

    private:
      static constexpr double kMinimumThreshold = 0.05;
      static constexpr int kMaxSlewVoices = 32;

      static double sanitize(double value, double minimum, double maximum, double fallback) {
        static_assert(sizeof(double) == sizeof(std::uint64_t) &&
                      std::numeric_limits<double>::is_iec559);
        constexpr std::uint64_t exponent_mask = 0x7ff0000000000000ULL;
        const auto bits = std::bit_cast<std::uint64_t>(value);
        return (bits & exponent_mask) == exponent_mask
            ? fallback
            : std::clamp(value, minimum, maximum);
      }

      void advanceControls(bool voice_reset) {
        if (voice_reset) {
          bend_ = target_bend_;
          fold_amount_ = target_amount_;
          fold_threshold_ = target_threshold_;
          return;
        }
        bend_ = std::clamp(target_bend_, bend_ - 2.0 * control_step_, bend_ + 2.0 * control_step_);
        fold_amount_ = std::clamp(target_amount_, fold_amount_ - control_step_, fold_amount_ + control_step_);
        fold_threshold_ = std::clamp(target_threshold_,
            fold_threshold_ - control_step_, fold_threshold_ + control_step_);
      }

      double control_step_;
      double dc_step_;
      double slew_step_ = 1.0;
      double target_bend_ = 0.0;
      double target_amount_ = 0.0;
      double target_threshold_ = 1.0;
      double bend_ = 0.0;
      double cached_bend_ = 0.0;
      double bend_exponent_ = 1.0;
      double fold_amount_ = 0.0;
      double fold_threshold_ = 1.0;
      double dc_ = 0.0;
      std::array<double, kMaxSlewVoices> slew_states_ {};
  };
} // namespace mopo
