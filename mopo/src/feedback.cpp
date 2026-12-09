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

#include "feedback.h"

/**
 * @file feedback.cpp
 * @brief Implémentation des utilitaires de gestion des boucles de feedback.
 */

#include <span>

namespace mopo {

  void Feedback::process() {
    MOPO_ASSERT(inputMatchesBufferSize());

    refreshOutput();

    if (control_rate_) [[unlikely]] {
      buffer_[0] = input(0)->at(0);
    }
    else [[likely]] {
      const Output* src = input(0)->source;
      if (src != nullptr) {
        utils::copyBuffer(
          std::span<double>(buffer_, buffer_size_),
          std::span<const double>(src->buffer, buffer_size_)
        );
      }
      else {
        utils::zeroBuffer(std::span<double>(buffer_, buffer_size_));
      }
    }
  }

  void Feedback::refreshOutput() {
    if (control_rate_) [[unlikely]] {
      output(0)->buffer[0] = buffer_[0];
    }
    else [[likely]] {
      utils::copyBuffer(
        std::span<double>(output(0)->buffer, buffer_size_),
        std::span<const double>(buffer_, buffer_size_)
      );
    }
  }

} // namespace mopo
