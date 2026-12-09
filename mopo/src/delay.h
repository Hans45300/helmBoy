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

#pragma once
#ifndef DELAY_H
#define DELAY_H

#include "biquad_filter.h"
#include "memory.h"
#include "processor.h"
#include "utils.h"

#include <vector>
#include <array>
#include <memory>

namespace mopo {
  /** Stereo delay with wet/dry, feedback, fractional delay, ping-pong,
   * and a low-pass filter applied to the delay taps. */
  class Delay : public Processor {
    public:
      enum class Inputs {
        Audio,
        Wet,
        SampleDelay,
        Feedback,
        AudioRight,
        PingPong,
        DelayLpCutoff,
        DelayType, // <-- 0 = Digital, 1 = Tape, 2 = Diffuse, 3 = Reverse
        NumInputs
      };

      explicit Delay(int size);
      Delay(const Delay& other);
      ~Delay() override = default;

      [[nodiscard]] Processor* clone() const override { return new Delay(*this); }
      void process() override;
      void setSampleRate(int sample_rate) override;
      void resetState() override;

    protected:
      struct FilterState {
        double past_in_1 = 0.0;
        double past_in_2 = 0.0;
        double past_out_1 = 0.0;
        double past_out_2 = 0.0;
      };

      void resetLowPassFilter();
      void updateLowPassTarget(double cutoff);
      void smoothLowPassCoefficients();
      double processLowPassSample(int channel, double sample);

      std::unique_ptr<Memory> memory_;
      std::unique_ptr<Memory> right_memory_;
      std::array<std::array<FilterState, 2>, 2> low_pass_state_{};
      std::array<BiquadFilter::Coefficients, 2> low_pass_coefficients_{};
      std::array<BiquadFilter::Coefficients, 2> low_pass_target_coefficients_{};
      double low_pass_target_cutoff_ = 20000.0;
      int low_pass_smoothing_samples_ = 1;
      int low_pass_smoothing_remaining_ = 0;
      double current_feedback_ = 0.0;
      double current_wet_ = 0.0;
      double current_dry_ = 0.0;
      double current_period_ = 100.0;

      struct AllpassStage {
        std::array<double, 4096> buffer{};
        int write_index = 0;

        void clear() {
          buffer.fill(0.0);
          write_index = 0;
        }

        double process(double input, int delay_samples, double gain) {
          constexpr int kMask = 4095;
          const int read_index = (write_index - delay_samples) & kMask;
          const double delayed = buffer[read_index];
          const double v = input - gain * delayed;
          buffer[write_index] = (std::abs(v) < 1.0e-20) ? 0.0 : v;
          write_index = (write_index + 1) & kMask;
          return delayed + gain * v;
        }
      };

      // États pour Tape (Wow & Flutter + coupe-bas)
      double tape_wow_phase_ = 0.0;
      double tape_flutter_phase_ = 0.0;
      std::array<double, 2> tape_hp_state_{};

      // États pour Diffuse (4 diffuseurs Allpass par canal)
      std::array<std::array<AllpassStage, 4>, 2> diffuse_allpass_{};

      // État pour Reverse (double tampon d'enregistrement / lecture inversée)
      std::array<std::vector<double>, 2> reverse_buffers_{};
      int reverse_write_pos_ = 0;
      int reverse_active_bank_ = 0;
  };
} // namespace mopo

#endif // DELAY_H
