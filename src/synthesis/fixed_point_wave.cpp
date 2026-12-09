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

#include "fixed_point_wave.h"

#include <algorithm>
#include <iterator>

/**
 * @file fixed_point_wave.cpp
 * @brief Lookup table generation for fixed-point waveforms used by oscillators.
 */

namespace mopo {

  FixedPointWaveLookup::FixedPointWaveLookup() {
    preprocessSin();
    preprocessTriangle();
    preprocessSquare();
    preprocessUpSaw();
    preprocessDownSaw();
    preprocessStep<3>(three_step_);
    preprocessStep<4>(four_step_);
    preprocessStep<8>(eight_step_);
    preprocessPyramid<3>(three_pyramid_);
    preprocessPyramid<5>(five_pyramid_);
    preprocessPyramid<9>(nine_pyramid_);
    preprocessSawMobius();

    wave_type waves[kNumFixedPointWaveforms] =
        { sin_, triangle_, square_, down_saw_, up_saw_,
          three_step_, four_step_, eight_step_,
          three_pyramid_, five_pyramid_, nine_pyramid_, saw_mobius_, nullptr };

    memcpy(waves_, waves, kNumFixedPointWaveforms * sizeof(wave_type));

    double shape[FIXED_LOOKUP_SIZE];
    for (int waveform = 0; waveform < kWhiteNoise; ++waveform) {
      for (int i = 0; i < FIXED_LOOKUP_SIZE; ++i)
        shape[i] = bendShape(waveform, i);
      preprocessBendSegments(waveform, shape);
    }
    for (int waveform = 0; waveform < kSawMobius; ++waveform) {
      for (int i = 0; i < FIXED_LOOKUP_SIZE; ++i)
        shape[i] = Wave::wave(static_cast<Wave::Type>(waveform),
                             static_cast<double>(i) / FIXED_LOOKUP_SIZE);
      preprocessBendSegments(waveform, shape, true);
    }
  }

  void FixedPointWaveLookup::preprocessSin() {
    for (auto h = 0; h < HARMONICS + 1; ++h) {
      for (auto i = 0; i < FIXED_LOOKUP_SIZE; ++i)
        sin_[h][i] = sin((2 * PI * i) / FIXED_LOOKUP_SIZE);
    }

    preprocessDiffs(sin_);
  }

  void FixedPointWaveLookup::preprocessTriangle() {
  for (auto i = 0; i < FIXED_LOOKUP_SIZE; ++i) {
      triangle_[0][i] = Wave::triangle((1.0 * i) / FIXED_LOOKUP_SIZE);

      int p = i;
      double scale = 8.0 / (PI * PI);
      triangle_[HARMONICS][i] = scale * sin_[0][p];

  for (auto h = 1; h < HARMONICS; ++h) {
        p = (p + i) % FIXED_LOOKUP_SIZE;
        triangle_[HARMONICS - h][i] = triangle_[HARMONICS - h + 1][i];
        double harmonic = scale * sin_[0][p] / ((h + 1) * (h + 1));

        if (h % 4 == 0)
          triangle_[HARMONICS - h][i] += harmonic;
        else if (h % 2 == 0)
          triangle_[HARMONICS - h][i] -= harmonic;
      }
    }

    preprocessDiffs(triangle_);
  }

  void FixedPointWaveLookup::preprocessSquare() {
  for (auto i = 0; i < FIXED_LOOKUP_SIZE; ++i) {
      square_[0][i] = Wave::square((1.0 * i) / FIXED_LOOKUP_SIZE);

      int p = i;
      double scale = 4.0 / PI;
      square_[HARMONICS][i] = scale * sin_[0][p];

  for (auto h = 1; h < HARMONICS; ++h) {
        p = (p + i) % FIXED_LOOKUP_SIZE;
        square_[HARMONICS - h][i] = square_[HARMONICS - h + 1][i];

        if (h % 2 == 0)
          square_[HARMONICS - h][i] += scale * sin_[0][p] / (h + 1);
      }
    }

    preprocessDiffs(square_);
  }

  void FixedPointWaveLookup::preprocessDownSaw() {
    for (auto h = 0; h < HARMONICS + 1; ++h) {
      for (auto i = 0; i < FIXED_LOOKUP_SIZE; ++i)
        down_saw_[h][i] = -up_saw_[h][i];
    }

    preprocessDiffs(down_saw_);
  }

  void FixedPointWaveLookup::preprocessUpSaw() {
  for (auto i = 0; i < FIXED_LOOKUP_SIZE; ++i) {
      up_saw_[0][i] = Wave::upsaw((1.0 * i) / FIXED_LOOKUP_SIZE);

      int index = (i + (FIXED_LOOKUP_SIZE / 2)) % FIXED_LOOKUP_SIZE;
      int p = i;
      double scale = 2.0 / PI;
      up_saw_[HARMONICS][index] = scale * sin_[0][p];

  for (auto h = 1; h < HARMONICS; ++h) {
        p = (p + i) % FIXED_LOOKUP_SIZE;
        double harmonic = scale * sin_[0][p] / (h + 1);

        if (h % 2 == 0)
          up_saw_[HARMONICS - h][index] = up_saw_[HARMONICS - h + 1][index] + harmonic;
        else
          up_saw_[HARMONICS - h][index] = up_saw_[HARMONICS - h + 1][index] - harmonic;
      }
    }

    preprocessDiffs(up_saw_);
  }

  void FixedPointWaveLookup::preprocessSawMobius() {
    constexpr int sample_count = FIXED_LOOKUP_SIZE;
    constexpr int maximum_harmonic = HARMONICS + 1;
    double cosine_coefficients[maximum_harmonic + 1] {};
    double sine_coefficients[maximum_harmonic + 1] {};
    double dc_component = 0.0;

    for (int sample = 0; sample < sample_count; ++sample) {
      const double phase = static_cast<double>(sample) / sample_count;
      dc_component += Wave::sawMobius(phase);
    }
    dc_component /= sample_count;

    // Build Fourier partial sums so each lookup row is band-limited by harmonic count.
    for (int harmonic = 1; harmonic <= maximum_harmonic; ++harmonic) {
      double cosine_sum = 0.0;
      double sine_sum = 0.0;
      for (int sample = 0; sample < sample_count; ++sample) {
        const double phase = static_cast<double>(sample) / sample_count;
        const double value = Wave::sawMobius(phase);
        const double angle = 2.0 * PI * harmonic * phase;
        cosine_sum += value * std::cos(angle);
        sine_sum += value * std::sin(angle);
      }
      cosine_coefficients[harmonic] = 2.0 * cosine_sum / sample_count;
      sine_coefficients[harmonic] = 2.0 * sine_sum / sample_count;
    }

    for (int sample = 0; sample < sample_count; ++sample) {
      const double phase = static_cast<double>(sample) / sample_count;
      const double angle = 2.0 * PI * phase;
      const double cosine_step = std::cos(angle);
      const double sine_step = std::sin(angle);
      double cosine_harmonic = cosine_step;
      double sine_harmonic = sine_step;
      double value = dc_component;

      for (int harmonic = 1; harmonic <= maximum_harmonic; ++harmonic) {
        value += cosine_coefficients[harmonic] * cosine_harmonic +
                 sine_coefficients[harmonic] * sine_harmonic;
        const int row = HARMONICS + 1 - harmonic;
        saw_mobius_[row][sample] = value;

        const double next_cosine = cosine_harmonic * cosine_step -
                                       sine_harmonic * sine_step;
        sine_harmonic = sine_harmonic * cosine_step +
                        cosine_harmonic * sine_step;
        cosine_harmonic = next_cosine;
      }
    }

    preprocessDiffs(saw_mobius_);
  }

  template<size_t steps> requires (steps > 1)
  void FixedPointWaveLookup::preprocessStep(wave_type buffer) {
    static int num_steps = steps;
    static const double step_size = num_steps / (num_steps - 1.0);

  for (auto h = 0; h < HARMONICS + 1; ++h) {
      int base_num_harmonics = HARMONICS + 1 - h;
      int harmony_num_harmonics = base_num_harmonics / num_steps;
      int harmony_h = HARMONICS + 1 - harmony_num_harmonics;

  for (auto i = 0; i < FIXED_LOOKUP_SIZE; ++i) {
        buffer[h][i] = step_size * up_saw_[h][i];

        if (harmony_num_harmonics) {
          int harm_index = (num_steps * i) % FIXED_LOOKUP_SIZE;
          buffer[h][i] += step_size * down_saw_[harmony_h][harm_index] / num_steps;
        }
      }
    }

    preprocessDiffs(buffer);
  }

  template<size_t steps> requires (steps > 1)
  void FixedPointWaveLookup::preprocessPyramid(wave_type buffer) {
    static const int squares = steps - 1;
    static const int offset = 3 * FIXED_LOOKUP_SIZE / 4;

    for (int h = 0; h < HARMONICS + 1; ++h) {
      for (int i = 0; i < FIXED_LOOKUP_SIZE; ++i) {
        buffer[h][i] = 0;

  for (auto s = 0u; s < squares; ++s) {
          int square_offset = (s * FIXED_LOOKUP_SIZE) / (2 * squares);
          int phase = (i + offset + square_offset) % FIXED_LOOKUP_SIZE;
          buffer[h][i] += square_[h][phase] / squares;
        }
      }
    }

    preprocessDiffs(buffer);
  }

  void FixedPointWaveLookup::preprocessDiffs(wave_type wave) {
    for (auto h = 0; h < HARMONICS + 1; ++h) {
      for (auto i = 0; i < FIXED_LOOKUP_SIZE - 1; ++i)
        wave[h][i + FIXED_LOOKUP_SIZE] = FRACTIONAL_MULT * (wave[h][i + 1] - wave[h][i]);

      double last_delta = wave[h][0] - wave[h][FIXED_LOOKUP_SIZE - 1];
      wave[h][2 * FIXED_LOOKUP_SIZE - 1] = FRACTIONAL_MULT * last_delta;
    }
  }

  // Ripple-free shape used only to locate Bend parts. Row 0 of the step and Saw Mobius
  // tables is a Fourier sum whose Gibbs ripple is not part of the designed waveform.
  double FixedPointWaveLookup::bendShape(int waveform, int index) const {
    int steps = 0;
    if (waveform == kThreeStep)
      steps = 3;
    else if (waveform == kFourStep)
      steps = 4;
    else if (waveform == kEightStep)
      steps = 8;

    if (steps) {
      const double step_size = steps / (steps - 1.0);
      return step_size * up_saw_[0][index] +
             step_size * down_saw_[0][(steps * index) % FIXED_LOOKUP_SIZE] / steps;
    }
    if (waveform == kSawMobius)
      return Wave::sawMobius(static_cast<double>(index) / FIXED_LOOKUP_SIZE);
    return waves_[waveform][0][index];
  }

  void FixedPointWaveLookup::preprocessBendSegments(int waveform, const double* shape, bool lfo) {
    auto& spans = lfo ? lfo_bend_span_[waveform] : bend_span_[waveform];
    auto& progresses = lfo ? lfo_bend_progress_[waveform] : bend_progress_[waveform];
    double* progress_ends = lfo ? nullptr : bend_progress_end_[waveform];
    std::fill(std::begin(spans), std::end(spans), 0.0);
    std::fill(std::begin(progresses), std::end(progresses), 0.0);
    if (progress_ends != nullptr)
      std::fill(progress_ends, progress_ends + FIXED_LOOKUP_SIZE, 0.0);

    int minimum = 0;
    double low = shape[0];
    double high = shape[0];
    for (int i = 1; i < FIXED_LOOKUP_SIZE; ++i) {
      if (shape[i] < low) {
        low = shape[i];
        minimum = i;
      }
      high = std::max(high, shape[i]);
    }

    // Every direction change starts a new part; the tolerance only absorbs rounding jitter
    // on plateaus. Plateaus belong to the surrounding rising or falling part.
    const double tolerance = 1.0e-9 * (high - low);
    int extrema[FIXED_LOOKUP_SIZE + 1];
    int count = 0;
    extrema[count++] = minimum;
    bool rising = true;
    int candidate = minimum;
    for (int step = 1; step <= FIXED_LOOKUP_SIZE; ++step) {
      const int i = (minimum + step) % FIXED_LOOKUP_SIZE;
      if (rising ? shape[i] >= shape[candidate] : shape[i] <= shape[candidate])
        candidate = i;
      else if (std::abs(shape[i] - shape[candidate]) > tolerance) {
        extrema[count++] = candidate;
        rising = !rising;
        candidate = i;
      }
    }

    // The cycle closes by falling into the global minimum, so a trailing minimum merges into it.
    if (count % 2)
      --count;
    if (count < 2)
      return;

    // Progress within tolerance of either end snaps to it, so plateaus stay exactly flat
    // instead of amplifying rounding jitter through the steep start of pow(p, exponent < 1).
    const auto progressAt = [&](int i, int start, int end) {
      if (std::abs(shape[i] - shape[start]) <= tolerance)
        return 0.0;
      if (std::abs(shape[i] - shape[end]) <= tolerance)
        return 1.0;
      return std::clamp((shape[i] - shape[start]) / (shape[end] - shape[start]), 0.0, 1.0);
    };

    for (int k = 0; k < count; ++k) {
      const int start = extrema[k];
      const int end = extrema[(k + 1) % count];
      for (int i = start; i != end; i = (i + 1) % FIXED_LOOKUP_SIZE) {
        spans[i] = shape[end] - shape[start];
        progresses[i] = progressAt(i, start, end);
        if (progress_ends != nullptr)
          progress_ends[i] = progressAt((i + 1) % FIXED_LOOKUP_SIZE, start, end);
      }
    }
  }

  const FixedPointWaveLookup FixedPointWave::lookup_;
} // namespace mopo
