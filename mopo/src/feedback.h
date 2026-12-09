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

/**
 * @file feedback.h
 * @brief Processeur spécial pour la gestion des boucles de feedback audio.
 */

#ifndef FEEDBACK_H
#define FEEDBACK_H

#include "processor.h"
#include "utils.h"

#include <span>

namespace mopo {

  /**
   * @brief Processeur spécial pour la gestion des boucles de feedback dans le flux audio.
   *
   * Permet le feedback par bloc (buffer) ou échantillon par échantillon (tick)
   * afin d'éviter les dépendances cycliques et conditions de course dans le graphe DSP.
   */
  class Feedback : public Processor {
    public:
      /**
       * @brief Constructeur.
       * @param control_rate Indique si le processeur fonctionne au taux de contrôle.
       */
      explicit Feedback(bool control_rate = false)
        : Processor(1, 1, control_rate) {
        utils::zeroBuffer(std::span<double>(buffer_, MAX_BUFFER_SIZE));
      }

      ~Feedback() override = default;

      /**
       * @brief Clone le processeur Feedback.
       */
      [[nodiscard]] Processor* clone() const override {
        return new Feedback(*this);
      }

      /**
       * @brief Applique le traitement de feedback sur le bloc courant.
       */
      void process() override;

      /**
       * @brief Réinitialise l'état interne et le buffer de sortie à zéro.
       */
      void resetState() override {
        utils::zeroBuffer(std::span<double>(buffer_, MAX_BUFFER_SIZE));
        output(0)->clearBuffer();
      }

      /**
       * @brief Rafraîchit la sortie avec le contenu du buffer interne de feedback.
       */
      void refreshOutput();

      /**
       * @brief Copie un échantillon d'entrée dans le buffer interne.
       * @param i Indice de l'échantillon.
       */
      inline void tick(int i) {
        MOPO_ASSERT(i >= 0 && i < buffer_size_);
        const Output* src = input(0)->source;
        buffer_[i] = (src != nullptr) ? src->buffer[i] : 0.0;
      }

      /**
       * @brief Rafraîchit la sortie pour le premier échantillon du bloc (i = 0).
       */
      inline void tickBeginRefreshOutput() {
        MOPO_ASSERT(buffer_size_ > 0);
        output(0)->buffer[0] = (buffer_size_ > 0) ? buffer_[buffer_size_ - 1] : 0.0;
      }

      /**
       * @brief Rafraîchit la sortie pour un échantillon donné (i > 0).
       * @param i Indice de l'échantillon courant.
       */
      inline void tickRefreshOutput(int i) {
        MOPO_ASSERT(i > 0 && i < buffer_size_);
        output(0)->buffer[i] = buffer_[i - 1];
      }

    protected:
      double buffer_[MAX_BUFFER_SIZE]{};
  };

  namespace cr {
    /**
     * @brief Variante au taux de contrôle du processeur Feedback.
     */
    class Feedback : public ::mopo::Feedback {
      public:
        Feedback() : ::mopo::Feedback(true) {}
    };
  } // namespace cr
} // namespace mopo

#endif // FEEDBACK_H
