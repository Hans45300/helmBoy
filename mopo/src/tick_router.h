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
 * @file tick_router.h
 * @brief Routage et traitement échantillon-par-échantillon (TickRouter).
 */

#ifndef TICK_ROUTER_H
#define TICK_ROUTER_H

#include "processor_router.h"

namespace mopo {

  /**
   * @brief Routeur de processeur spécialisé pour le traitement échantillon par échantillon.
   * @ingroup mopo_modules
   *
   * TickRouter étend ProcessorRouter pour fournir des capacités de traitement
   * à l'échantillon près (enveloppes, LFO, lissage de paramètres en temps réel).
   *
   * @section tick_implementation Modèle d'implémentation
   * ```cpp
   * class MyTickProcessor : public TickRouter {
   * public:
   *   void process() override {
   *     for (int i = 0; i < buffer_size_; ++i) {
   *       tick(i);
   *     }
   *   }
   *
   *   void tick(int i) override {
   *     double sample = processSample();
   *     output(0)->buffer[i] = sample;
   *   }
   * };
   * ```
   *
   * @see ProcessorRouter
   * @see Processor
   * @see HelmBoyModule
   */
  class TickRouter : public ProcessorRouter {
    public:
      /**
       * @brief Constructeur.
       * @param num_inputs Nombre d'entrées.
       * @param num_outputs Nombre de sorties.
       */
      TickRouter(int num_inputs = 0, int num_outputs = 0)
        : ProcessorRouter(num_inputs, num_outputs) {}

      /**
       * @brief Destructeur virtuel par défaut.
       */
      virtual ~TickRouter() = default;

      /**
       * @brief Traite le bloc courant (doit être redéfini).
       */
      void process() override = 0;

      /**
       * @brief Traite un échantillon (doit être redéfini).
       * @param i Index de l'échantillon.
       */
      virtual void tick(int i) = 0;
  };

} // namespace mopo

#endif // TICK_ROUTER_H
