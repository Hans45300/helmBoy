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
 * @file bit_crush.cpp
 * @brief Bit crusher effect: reduces effective bit depth.
 *
 * The bit crusher quantizes the amplitude of the sample stream to produce
 * lo-fi digital distortion textures.
 */

#include "bit_crush.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <xsimd/xsimd.hpp>

namespace mopo {

  namespace {
    constexpr double kMinBits = 1.0;
    constexpr double kMaxBits = 32.0;
  }

  BitCrush::BitCrush() : Processor(static_cast<int>(Inputs::NumInputs), 1),
                         magnification_(1.0) { }

  void BitCrush::process() {
    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::Audio)));
    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::Wet)));

    const double bits = std::clamp(input(static_cast<int>(Inputs::Bits))->at(0), kMinBits, kMaxBits);
    magnification_ = std::pow(2.0, bits / 2.0);
    const double inv_magnification = 1.0 / magnification_;

    using batch = xsimd::batch<double>;
    constexpr int simd_size = static_cast<int>(batch::size);
    const int simd_end = buffer_size_ - (buffer_size_ % simd_size);

    std::span<const double> audio(input(static_cast<int>(Inputs::Audio))->source->buffer, buffer_size_);
    std::span<const double> wet(input(static_cast<int>(Inputs::Wet))->source->buffer, buffer_size_);
    std::span<double> dest(output(0)->buffer, buffer_size_);

    const batch magnif(magnification_);
    const batch inv_magnif(inv_magnification);
    const batch one(1.0);
    const batch half(0.5);

    for (int i = 0; i < simd_end; i += simd_size) {
      batch a = batch::load_unaligned(audio.data() + i);
      batch w = batch::load_unaligned(wet.data() + i);
      batch out = xsimd::floor(magnif * (one + a) + half) * inv_magnif - one;
      batch result = a + w * (out - a);
      result.store_unaligned(dest.data() + i);
    }

    for (int i = simd_end; i < buffer_size_; ++i) {
      double a = audio[i];
      double out = std::floor(magnification_ * (1.0 + a) + 0.5) * inv_magnification - 1.0;
      dest[i] = utils::interpolate(a, out, wet[i]);
    }
  }
} // namespace mopo
