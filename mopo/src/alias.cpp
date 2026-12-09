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
 * @file alias.cpp
 * @brief Simple aliasing processor (used to produce aliasing artefacts).
 *
 * Implements a basic alias effect for educational/testing purposes. The
 * processing is intentionally straightforward and demonstrates a per-sample
 * tick-based operator implementation.
 */

#include "alias.h"
#include "utils.h"
#include <algorithm>

namespace mopo {

  namespace {
    constexpr double kMinFrequency = 1.0;
  }

  Alias::Alias() : Processor(static_cast<int>(Alias::Inputs::NumInputs), 1),
                   current_sample_(0.0), static_samples_(0.0) { }

  void Alias::process() {
    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::Audio)));
    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::Wet)));
    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::Frequency)));

    // Récupération des pointeurs bruts une seule fois par bloc
    const double* audio_in = input(static_cast<int>(Inputs::Audio))->source->buffer;
    const double* wet_in = input(static_cast<int>(Inputs::Wet))->source->buffer;
    const double* freq_in = input(static_cast<int>(Inputs::Frequency))->source->buffer;
    double* audio_out = output(0)->buffer;

    // Copie des variables membres en registres locaux pour la boucle
    double current_sample = current_sample_;
    double static_samples = static_samples_;
    const double sample_rate = sample_rate_;

    for (int i = 0; i < buffer_size_; ++i) {
      double frequency = std::max(kMinFrequency, freq_in[i]);
      double period = sample_rate / frequency;

      static_samples += 1.0;
      if (static_samples >= period) {
        static_samples -= period;
        if (static_samples >= period) {
          static_samples = 0.0;
        }
        current_sample = audio_in[i];
      }

      audio_out[i] = utils::interpolate(audio_in[i], current_sample, wet_in[i]);
    }

    // Sauvegarde de l'état pour le prochain bloc audio
    current_sample_ = current_sample;
    static_samples_ = static_samples;
  }

} // namespace mopo
