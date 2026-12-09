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

#include "mono_panner.h"

/**
 * @file mono_panner.cpp
 * @brief Simple mono-to-stereo panner implementation.
 *
 * Implements equal-power panning and supports per-sample tick updates.
 */
#include "utils.h"
#include "wave.h"

#include <cmath>

namespace mopo {

  namespace {
    constexpr double kLeftRotation = 100.325;
    constexpr double kRightRotation = 100.125;
    constexpr double kMinPan = -0.5;
    constexpr double kMaxPan = 0.5;

    inline double sanitizePan(double pan) {
      if (!std::isfinite(pan))
        return 0.0;
      return utils::clamp(pan, kMinPan, kMaxPan);
    }
  } // namespace

  MonoPanner::MonoPanner()
      : Processor(static_cast<int>(Inputs::NumInputs), static_cast<int>(Outputs::NumOutputs)) { }

  void MonoPanner::process() {
    if (buffer_size_ <= 0)
      return;

    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::Audio)));
    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::Pan)));

    const double* audio = input(static_cast<int>(Inputs::Audio))->source->buffer;
    const double* pan = input(static_cast<int>(Inputs::Pan))->source->buffer;
    double* out_left = output(static_cast<int>(Outputs::Left))->buffer;
    double* out_right = output(static_cast<int>(Outputs::Right))->buffer;

    for (int i = 0; i < buffer_size_; ++i) {
      const double clamped_pan = sanitizePan(pan[i]);
      double integral = 0.0;
      const double left_gain = Wave::fullsin(utils::mod(clamped_pan + kLeftRotation, &integral));
      const double right_gain = Wave::fullsin(utils::mod(clamped_pan + kRightRotation, &integral));
      out_left[i] = audio[i] * left_gain;
      out_right[i] = audio[i] * right_gain;
    }
  }

} // namespace mopo
