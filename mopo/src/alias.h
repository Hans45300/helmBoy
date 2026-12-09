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

/**
 * @file alias.h
 * @brief Simple aliasing processor (sample-rate reducer / sample & hold).
 */

#pragma once

#include "processor.h"

namespace mopo {

  /**
   * @brief A signal aliasing processor with wet/dry and target frequency controls.
   *
   * Reduces the effective sample rate using a sample-and-hold algorithm to
   * introduce digital aliasing artefacts.
   */
  class Alias : public Processor {
    public:
      enum class Inputs {
        Audio,
        Wet,
        Frequency,
        NumInputs
      };

      /** @brief Constructeur par défaut du processeur Alias. */
      Alias();

      Processor* clone() const override { return new Alias(*this); }
      void process() override;

    protected:
      double current_sample_;
      double static_samples_;
  };
} // namespace mopo
