/* Copyright 2025 Marc Scheffer
 *
 * helmBoy is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 *
 * This work is based on bepzi's Helm project, <https://github.com/bepzi/helm>,
 * itself based on Matt Tytel's Helm <https://tytel.org/helm/>
 *
 * helmBoy is distributedin the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with helmBoy.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "fixed_point_oscillator.h"
#include <ranges>
#include <algorithm>
#include <numeric>

namespace mopo {

/**
 * @file fixed_point_oscillator.cpp
 * @brief Fixed-point oscillator implementation using precomputed wave buffers.
 */

  FixedPointOscillator::FixedPointOscillator() : Processor(kNumInputs, 1), phase_(0) { }

  void FixedPointOscillator::setSampleRate(int sample_rate) {
    Processor::setSampleRate(sample_rate);
    shaper_.setSampleRate(sample_rate);
  }

  void FixedPointOscillator::process() {
  auto amplitude = std::span<const double>(input(kAmplitude)->source->buffer, buffer_size_);
  auto dest = std::span<double>(output()->buffer, buffer_size_);

    int phase_inc = UINT_MAX * input(kPhaseInc)->at(0);
    if (input(kLowOctave)->at(0))
      phase_inc /= 2.0;

    const auto* reset = input(kReset)->source;
    const int reset_offset = reset->triggered ? reset->trigger_offset : -1;
    shaper_.setTargets(input(kBend)->at(0), input(kFoldAmount)->at(0), input(kFoldThreshold)->at(0));

    if (amplitude[0] == 0.0 && amplitude[amplitude.size() - 1] == 0.0) {
      phase_ += phase_inc * buffer_size_;
      shaper_.skipSilentBlock(buffer_size_, reset->triggered);
      utils::zeroBuffer(dest);
      return;
    }

    double shuffle = utils::clamp(1.0 - input(kShuffle)->source->buffer[0], 0.0, 1.0);
    double stretch = input(kPhaseStretch)->source->buffer[0];
    const unsigned int phase_offset =
      utils::phaseToFixedPoint(input(kPhaseOffset)->at(0));
    unsigned int shuffle_index = INT_MAX * shuffle;

    int waveform = utils::roundAndClampWaveformIndex(
      input(kWaveform)->source->buffer[0], 0, FixedPointWaveLookup::kWhiteNoise - 1);
    double* wave_buffer = FixedPointWave::getBuffer(waveform, 2.0 * phase_inc);

    double first_adjust = bool(shuffle) * 2.0 / shuffle;
    double second_adjust = 1.0 / (1.0 - 0.5 * shuffle);

    if (reset->triggered)
      phase_ = 0;

    const auto render = [&](unsigned int idx, unsigned int phase) {
      const bool voice_reset = static_cast<int>(idx) == reset_offset;
      if (voice_reset)
        shaper_.resetDc();
      const auto shape = shaper_.next(voice_reset);
      const auto warped_phase = remapPhase(phase + phase_offset, stretch);
      const double wave = FixedPointWave::interpretWave(waveform, wave_buffer, warped_phase,
                                                        shape.bend_exponent);
      dest[idx] = amplitude[idx] * shaper_.blockDc(shape.fold(wave), shape);
    };

    unsigned int i = 0;
    unsigned int buffer_size = buffer_size_;
    while (i < buffer_size) {
      if (phase_ < shuffle_index) {
        unsigned int max_samples = (shuffle_index - phase_) / phase_inc + 1;
        unsigned int samples = std::min(buffer_size, i + max_samples);
        std::ranges::for_each(std::views::iota(static_cast<unsigned int>(i), static_cast<unsigned int>(samples)), [&](unsigned int idx) {
          phase_ += phase_inc;
          render(idx, phase_ * first_adjust);
        });
        i = samples;
      }

      unsigned int max_samples = -phase_ / phase_inc + 1;
      unsigned int samples = std::min(buffer_size, i + max_samples);
      std::ranges::for_each(std::views::iota(static_cast<unsigned int>(i), static_cast<unsigned int>(samples)), [&](unsigned int idx) {
        phase_ += phase_inc;
        render(idx, (phase_ - shuffle_index) * second_adjust);
      });
      i = samples;
    }
  }
} // namespace mopo
