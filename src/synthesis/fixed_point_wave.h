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
#ifndef FIXED_POINT_WAVE_H
#define FIXED_POINT_WAVE_H

#include "common.h"
#include "wave.h"
#include "utils.h"
#include "oscillator_shaper.h"
#include <climits>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace mopo {

/**
 * @file fixed_point_wave.h
 * @brief Fixed-point waveform lookup utilities and helpers used by oscillators.
 */

  class FixedPointWaveLookup {
    public:
      enum Type {
        kSin,
        kTriangle,
        kSquare,
        kDownSaw,
        kUpSaw,
        kThreeStep,
        kFourStep,
        kEightStep,
        kThreePyramid,
        kFivePyramid,
        kNinePyramid,
        kSawMobius,
        kWhiteNoise,
        kNumFixedPointWaveforms
      };

      static const int FIXED_LOOKUP_BITS = 10;
      static const int FIXED_LOOKUP_SIZE = 1024;

      static const int FRACTIONAL_BITS = 22;
      static const int FRACTIONAL_SIZE = 4194304;
      constexpr static const int FRACTIONAL_MASK = FRACTIONAL_SIZE - 1;
      constexpr static const double FRACTIONAL_MULT = 1.0 / FRACTIONAL_SIZE;

      static const int HARMONICS = 63;

      typedef double (*wave_type)[2 * FIXED_LOOKUP_SIZE];

      FixedPointWaveLookup();

      void preprocessSin();
      void preprocessTriangle();
      void preprocessSquare();
      void preprocessDownSaw();
      void preprocessUpSaw();
      void preprocessSawMobius();
  template<size_t steps> requires (steps > 1)
  void preprocessStep(wave_type buffer);
  template<size_t steps> requires (steps > 1)
  void preprocessPyramid(wave_type buffer);
      void preprocessDiffs(wave_type wave);
      double bendShape(int waveform, int index) const;
      void preprocessBendSegments(int waveform, const double* shape, bool lfo = false);

      double sin_[HARMONICS + 1][2 * FIXED_LOOKUP_SIZE];
      double triangle_[HARMONICS + 1][2 * FIXED_LOOKUP_SIZE];
      double square_[HARMONICS + 1][2 * FIXED_LOOKUP_SIZE];
      double down_saw_[HARMONICS + 1][2 * FIXED_LOOKUP_SIZE];
      double up_saw_[HARMONICS + 1][2 * FIXED_LOOKUP_SIZE];
      double three_step_[HARMONICS + 1][2 * FIXED_LOOKUP_SIZE];
      double four_step_[HARMONICS + 1][2 * FIXED_LOOKUP_SIZE];
      double eight_step_[HARMONICS + 1][2 * FIXED_LOOKUP_SIZE];
      double three_pyramid_[HARMONICS + 1][2 * FIXED_LOOKUP_SIZE];
      double five_pyramid_[HARMONICS + 1][2 * FIXED_LOOKUP_SIZE];
      double nine_pyramid_[HARMONICS + 1][2 * FIXED_LOOKUP_SIZE];
      double saw_mobius_[HARMONICS + 1][2 * FIXED_LOOKUP_SIZE];

      wave_type waves_[kNumFixedPointWaveforms];

      // For each table interval of the ripple-free Bend shape: the signed height of the rising
      // or falling cycle part containing it, and the 0..1 progress through that part at the
      // interval's start and end points.
      double bend_span_[kWhiteNoise][FIXED_LOOKUP_SIZE];
      double bend_progress_[kWhiteNoise][FIXED_LOOKUP_SIZE];
      double bend_progress_end_[kWhiteNoise][FIXED_LOOKUP_SIZE];
      double lfo_bend_span_[kSawMobius][FIXED_LOOKUP_SIZE];
      double lfo_bend_progress_[kSawMobius][FIXED_LOOKUP_SIZE];
  };

  class FixedPointWave {
    public:
      static inline double harmonicWave(int waveform, unsigned int t, int harmonic) {
        return lookup_.waves_[waveform][harmonic][getIndex(t)];
      }

      static inline double wave(int waveform, unsigned int t, int phase_inc) {
        return lookup_.waves_[waveform][getHarmonicIndex(phase_inc)][getIndex(t)];
      }

      static inline double wave(int waveform, unsigned int t) {
        unsigned int index = getIndex(t);
        return lookup_.waves_[waveform][0][index];
      }

      static inline double* getBuffer(int waveform, int phase_inc) {
        int clamped_inc = mopo::utils::iclamp(phase_inc, 1, INT_MAX);
        return lookup_.waves_[waveform][getHarmonicIndex(clamped_inc)];
      }

      static inline int getHarmonicIndex(int phase_inc) {
        int ratio = INT_MAX / phase_inc;
        return mopo::utils::iclamp(FixedPointWaveLookup::HARMONICS + 1 - ratio,
                                   0, FixedPointWaveLookup::HARMONICS - 1);
      }

      static inline double interpretWave(const double* buffer, unsigned int t) {
        int index = getIndex(t);
        double mult = getFractional(t);
        double inc = mult * buffer[index + FixedPointWaveLookup::FIXED_LOOKUP_SIZE];
        return buffer[index] + inc;
      }

      /**
       * @brief Read @p buffer and apply cycle-level Bend; exponent 1 uses the legacy read.
       *
       * Every rising or falling part of the waveform cycle is curved as
       * start + span * pow(progress, exponent). Parts are delimited by every direction change
       * of the ripple-free waveform shape, however small; plateaus belong to the surrounding
       * part. Progress is measured on that shape, so band-limited rows receive the same offset,
       * stay continuous where parts meet, and Gibbs ripple is not amplified.
       * @p waveform must be 0..kWhiteNoise-1.
       */
      static inline double interpretWave(int waveform, const double* buffer,
                                         unsigned int t, double exponent) {
        const double value = interpretWave(buffer, t);
        if (exponent == 1.0)
          return value;
        return value + bendOffset(waveform, t, exponent);
      }

      static inline double bendOffset(int waveform, unsigned int t, double exponent) {
        if (waveform == FixedPointWaveLookup::kSquare) {
          const unsigned int half_size = FixedPointWaveLookup::FIXED_LOOKUP_SIZE / 2;
          const unsigned int index = getIndex(t);
          const unsigned int local_idx = index % half_size;
          const double raw_progress = (static_cast<double>(local_idx) +
                                       getFractional(t) * FixedPointWaveLookup::FRACTIONAL_MULT) /
                                      static_cast<double>(half_size);
          const double progress = std::clamp(raw_progress, 0.0, 1.0);
          const double sign = (index < half_size) ? -1.0 : 1.0;
          return sign * 0.65 * (std::pow(progress, exponent) - progress);
        }

        const unsigned int index = getIndex(t);
        const double span = lookup_.bend_span_[waveform][index];
        if (span == 0.0)
          return 0.0;

        const double start = lookup_.bend_progress_[waveform][index];
        const double end = lookup_.bend_progress_end_[waveform][index];
        const double progress = start + getFractional(t) *
            FixedPointWaveLookup::FRACTIONAL_MULT * (end - start);
        return span * (std::pow(progress, exponent) - progress);
      }

      /** @brief Bend the mathematical LFO shape using the shared cycle segmentation.
       * @p waveform must be 0..kSawMobius-1 and @p phase must be in [0,1].
       * The existing mathematical value is retained at neutral Bend.
       */
      static inline double bendLfo(int waveform, double phase, double value,
                                  const OscillatorShaper::Frame& shape) {
        if (shape.bend_exponent == 1.0)
          return value;
        // Phase remapping can round the last position up to the cycle endpoint.
        const int index = utils::iclamp(
            static_cast<int>(phase * FixedPointWaveLookup::FIXED_LOOKUP_SIZE),
            0, FixedPointWaveLookup::FIXED_LOOKUP_SIZE - 1);
        const double span = lookup_.lfo_bend_span_[waveform][index];
        const double from = Wave::wave(static_cast<Wave::Type>(waveform),
            static_cast<double>(index) / FixedPointWaveLookup::FIXED_LOOKUP_SIZE) -
            span * lookup_.lfo_bend_progress_[waveform][index];
        return shape.bend(from, from + span, value);
      }

      static inline unsigned int getIndex(unsigned int t) {
        return t >> FixedPointWaveLookup::FRACTIONAL_BITS;
      }

      static inline unsigned int getFractional(unsigned int t) {
        return t & FixedPointWaveLookup::FRACTIONAL_MASK;
      }

    protected:
      static const FixedPointWaveLookup lookup_;
  };
} // namespace mopo

#endif // FIXED_POINT_WAVE_H
