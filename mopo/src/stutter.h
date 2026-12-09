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
#ifndef STUTTER_H
#define STUTTER_H

#include "memory.h"
#include "processor.h"
#include "utils.h"

namespace mopo {

  class Stutter : public Processor {
    public:
      enum class Inputs : int {
        Audio,
        StutterFrequency,
        ResampleFrequency,
        WindowSoftness,
        Reset,
        StutterType,   // 0 = Forward, 1 = Reverse, 2 = Alternate
        StutterPitch,  // [-1.0, 1.0] : dérive de vitesse/hauteur par répétition
        NumInputs
      };

      explicit Stutter(int size);
      Stutter(const Stutter& other);
      ~Stutter() override;

      [[nodiscard]] Processor* clone() const override { return new Stutter(*this); }
      void process() override;

    protected:
      void startResampling(double sample_period) {
        resampling_ = true;
        resample_countdown_ = sample_period;
        offset_ = 0.0;
        memory_offset_ = 0.0;
        repeat_count_ = 0;
        read_pos_ = 0.0;
      }

      Memory* memory_ = nullptr;
      int size_ = 0;
      double offset_ = 0.0;
      double memory_offset_ = 0.0;
      double resample_countdown_ = 0.0;
      double last_stutter_period_ = 0.0;
      double last_amplitude_ = 0.0;
      bool resampling_ = true;

      int repeat_count_ = 0;
      double read_pos_ = 0.0;
  };
} // namespace mopo

#endif // STUTTER_H
