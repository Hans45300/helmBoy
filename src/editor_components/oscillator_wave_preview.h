#pragma once

#include "fixed_point_wave.h"
#include "oscillator_shaper.h"

#include <span>

namespace helmBoy::ui {

  /** @brief Sample an instantaneous oscillator cycle with shared Bend/Fold math.
   * Uses the full-band table, not a reconstruction of unison or cross-modulated audio.
   * The endpoint is excluded from the DC mean; the renderer closes the cycle.
   */
  inline void sampleOscillatorPreview(std::span<double> points, int waveform,
                                      double phase_offset, double stretch,
                                      const mopo::OscillatorShaper::Frame& shape) {
    const auto* wave = mopo::FixedPointWave::getBuffer(waveform, 1);
    const unsigned int offset = mopo::utils::phaseToFixedPoint(phase_offset);
    constexpr double turn = static_cast<double>(UINT_MAX) + 1.0;
    constexpr double normalize = 1.0 / UINT_MAX;
    double sum = 0.0;
    for (std::size_t i = 0; i < points.size(); ++i) {
      const auto phase = static_cast<unsigned int>(i * turn / points.size()) + offset;
      const auto warped = static_cast<unsigned int>(
          mopo::utils::remapPhase(phase * normalize, stretch) * UINT_MAX);
      points[i] = shape.fold(mopo::FixedPointWave::interpretWave(waveform, wave, warped,
                                                                 shape.bend_exponent));
      sum += points[i];
    }

    if (shape.fold_amount > 0.0 && !points.empty()) {
      const double mean = sum / points.size();
      for (double& value : points)
        value -= mean;
    }
  }
} // namespace helmBoy::ui
