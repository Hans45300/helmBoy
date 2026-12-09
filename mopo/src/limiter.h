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
/**
 * @file limiter.h
 * @brief Processeur limiteur st�r�o avec peak tracking coupl�.
 */
#ifndef LIMITER_H
#define LIMITER_H

#include "processor.h"
#include "utils.h"

namespace mopo {

  /**
   * @brief Processeur de limitation st�r�o l�ger et transparent.
   *
    * Peak tracking coupl� (max des deux canaux), plafond r�glable et rel�chement
    * progressif du gain. Aucun d�lai de lookahead n'est ajout�.
   */
  class Limiter : public Processor {
    public:
      /**
       * @brief �num�ration des entr�es du Limiter.
       */
      enum class Inputs {
        AudioLeft,   ///< Canal audio gauche
        AudioRight,  ///< Canal audio droit
        On,          ///< Switch on/off (seuil 0.5)
        Ceiling,     ///< Plafond de sortie en dBFS
        Release,     ///< Temps de rel�chement en millisecondes
        NumInputs
      };

      /**
       * @brief �num�ration des sorties du Limiter.
       */
      enum class Outputs {
        OutputLeft,  ///< Canal audio gauche limit�
        OutputRight, ///< Canal audio droit limit�
        NumOutputs
      };

      /**
       * @brief Constructeur par d�faut.
       */
      Limiter();

      /**
       * @brief Destructeur.
       */
      virtual ~Limiter() { }

      /**
       * @brief Clone le processeur Limiter.
       */
      [[nodiscard]] virtual Processor* clone() const override {
        return new Limiter(*this);
      }

      /**
       * @brief Applique la limitation st�r�o coupl�e sur le bloc courant.
       */
      virtual void process() override;
  /** Reset peak tracking and gain state at an audio-block boundary. */
  void resetState() override { peak_ = 0.0; current_gain_ = 1.0; }

    protected:
      double peak_;              ///< Valeur du peak coupl� (max(|L|, |R|))
      double current_gain_;      ///< Gain li� partag� entre les deux canaux
  };

} // namespace mopo

#endif // LIMITER_H
