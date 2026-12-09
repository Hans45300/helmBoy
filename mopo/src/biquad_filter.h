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
 * @file biquad_filter.h
 * @brief Implémentation de filtres Biquad (RBJ) pour mopo.
 */

#pragma once

#include "processor.h"
#include "utils.h"

#include <complex>
#include <span>

namespace mopo {

  // Implements RBJ biquad filters of different types.
  class BiquadFilter : public Processor {
    public:
      struct Coefficients {
        double in_0 = 1.0;
        double in_1 = 0.0;
        double in_2 = 0.0;
        double out_1 = 0.0;
        double out_2 = 0.0;
      };

      /// Entrées du filtre biquad
      enum class Inputs {
        Audio,
        Type,
        Cutoff,
        Resonance,
        Gain,
        Reset,
        NumInputs
      };

      /// Types de filtres biquad
      enum class Type {
        LowPass,
        HighPass,
        BandPass,
        LowShelf,
        HighShelf,
        BandShelf,
        AllPass,
        Notch,
        GainedBandPass,
        NumTypes,
      };

      [[nodiscard]] static bool hasDirectJuceIirEquivalent(Type type);
      [[nodiscard]] static const char* getTypeName(Type type);
      [[nodiscard]] static Coefficients lowPassCoefficients(double cutoff,
                                                              double resonance,
                                                              double sample_rate);

      BiquadFilter();
      ~BiquadFilter() override = default;

      [[nodiscard]] std::complex<double> getResponse(double frequency);

      [[nodiscard]] double getAmplitudeResponse(double frequency) {
        return std::abs(getResponse(frequency));
      }

      [[nodiscard]] double getPhaseResponse(double frequency) {
        return std::arg(getResponse(frequency));
      }

      Processor* clone() const override { return new BiquadFilter(*this); }
      void process() override;

      void computeCoefficients(Type type,
                               double cutoff,
                               double resonance,
                               double gain);

      /**
       * @brief Traite un échantillon individuel du filtre.
       */
      inline void tick(int i, std::span<double> dest, std::span<const double> audio_buffer) {
        double audio = audio_buffer[i];
        double out = audio * in_0_ +
                     past_in_1_ * in_1_ +
                     past_in_2_ * in_2_ -
                     past_out_1_ * out_1_ -
                     past_out_2_ * out_2_;
        past_in_2_ = past_in_1_;
        past_in_1_ = audio;
        past_out_2_ = past_out_1_;
        past_out_1_ = out;
        dest[i] = out;
      }

    private:
      void reset();
      [[nodiscard]] bool shouldUseJucePath(Type type) const;
      void computeCoefficientsJucePath(Type type,
                                       double cutoff,
                                       double resonance,
                                       double gain);

      Type current_type_;
      double current_cutoff_, current_resonance_;

      // Current biquad coefficients.
      double in_0_, in_1_, in_2_;
      double out_1_, out_2_;

      // Target biquad coefficients.
      double target_in_0_, target_in_1_, target_in_2_;
      double target_out_1_, target_out_2_;

      // Past input and output values.
      double past_in_1_, past_in_2_;
      double past_out_1_, past_out_2_;
  };
} // namespace mopo
