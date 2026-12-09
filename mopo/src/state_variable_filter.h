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

#pragma once
#ifndef STATE_VARIABLE_FILTER_H
#define STATE_VARIABLE_FILTER_H

/**
 * @file state_variable_filter.h
 * @brief Filtre à variables d'état (SVF) multi-mode utilisé dans la chaîne DSP.
 *
 * Fournit des modes 12dB/24dB, shelf, notch et comb, avec gestion de la résonance,
 * du gain et du drive en temps réel.
 */

#include "processor.h"
#include "utils.h"

namespace mopo {

  /**
   * @brief Filtre à variables d'état (SVF) multi-mode, 12/24 dB/oct et shelf.
   */
  class StateVariableFilter : public Processor {
    public:
      /**
       * @brief Entrées du filtre SVF.
       */
      enum class Inputs : int {
        Audio,
        On,
        Style,
        PassBlend,
        ShelfChoice,
        Cutoff,
        Resonance,
        Gain,
        Drive,
        Reset,
        CombAudio,
        NumInputs
      };

      /**
       * @brief Styles de filtrage disponibles.
       */
      enum class Styles : int {
        dB12,
        dB24,
        Shelf,
        Notch,
        Comb,
        NumStyles
      };

      /**
       * @brief Types d'étagères pour le mode shelf.
       */
      enum class Shelves : int {
        LowShelf,
        BandShelf,
        HighShelf,
        NumShelves
      };

      StateVariableFilter();
      ~StateVariableFilter() override = default;

      [[nodiscard]] Processor* clone() const override {
        return new StateVariableFilter(*this);
      }

      void process() override;

      void process12db(const double* audio_buffer, double* dest);
      void process24db(const double* audio_buffer, double* dest);
      void processAllPass(const double* audio_buffer, double* dest);

      void computePassCoefficients(double blend,
                                   double cutoff,
                                   double resonance,
                                   bool db24);
      void computeNotchCoefficients(double cutoff,
                                    double resonance);
      void computePassCoefficientsJucePath(double blend,
                                           double cutoff,
                                           double resonance,
                                           bool db24);
      void computeShelfCoefficients(Shelves choice,
                                    double cutoff,
                                    double gain);

      void tick(int i, double* dest, const double* audio_buffer);
      void tick24db(int i, double* dest, const double* audio_buffer);

    private:
      void reset();
      [[nodiscard]] bool hasValidProcessingSpec() const;
      [[nodiscard]] bool shouldUseJucePath(Styles style, Shelves shelf) const;
      void processJucePath(const double* audio_buffer,
                           double* dest,
                           Styles style,
                           Shelves shelf);

      double a1_ = 0.0, a2_ = 0.0, a3_ = 0.0;
      double m0_ = 0.0, m1_ = 0.0, m2_ = 0.0;
      double target_m0_ = 0.0, target_m1_ = 0.0, target_m2_ = 0.0;
      double drive_ = 0.0, target_drive_ = 0.0;

      double ic1eq_a_ = 0.0, ic2eq_a_ = 0.0;
      double ic1eq_b_ = 0.0, ic2eq_b_ = 0.0;

      double last_in_ = 0.0, last_distort_ = 0.0;
      Styles last_style_ = Styles::NumStyles;
      Shelves last_shelf_ = Shelves::NumShelves;
  };
} // namespace mopo

#endif // STATE_VARIABLE_FILTER_H
