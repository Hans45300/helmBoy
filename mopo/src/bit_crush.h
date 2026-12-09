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
 * @file bit_crush.h
 * @brief Processeur de distorsion bit crush avec gestion wet/dry.
 */

#pragma once

#include "processor.h"
#include "utils.h"

namespace mopo {

  /**
   * @brief Processeur de distorsion bit crush avec gestion wet/dry.
   */
  class BitCrush : public Processor {
    public:
      /// Énumération des entrées du processeur BitCrush
      enum class Inputs {
        Audio,
        Wet,
        Bits,
        NumInputs
      };

      /** @brief Construct a BitCrush processor. */
      BitCrush();

      /** @brief Clone the BitCrush processor. */
      [[nodiscard]] Processor* clone() const override { return new BitCrush(*this); }

      /** @brief Process the buffer applying bit-crush distortion. */
      void process() override;

      /**
       * @brief Applique le traitement bit crush sur un échantillon.
       * @param i Indice de l'échantillon.
       */
      void tick(int i) {
        double audio = input(static_cast<int>(Inputs::Audio))->at(i);
        double wet = input(static_cast<int>(Inputs::Wet))->at(i);

        double out = std::floor(magnification_ * (1.0 + audio) + 0.5) / magnification_ - 1.0;

        output(0)->buffer[i] = utils::interpolate(audio, out, wet);
      }

    protected:
      double magnification_;
  };
} // namespace mopo
