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
 * @file wave.h
 * @brief Génération de formes d'onde et tables de lookup band-limited pour mopo.
 */

#pragma once
#ifndef WAVE_H
#define WAVE_H

#include "common.h"
#include "utils.h"

#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <cstdlib>

namespace mopo {
  constexpr int LOOKUP_SIZE = 2048;
  constexpr int HIGH_FREQUENCY = 20000;
  constexpr int MAX_HARMONICS = 100;

  /**
   * @brief Table de recherche pour les formes d'onde (sinus, carré, triangle, etc.).
   * @details Génère et stocke les tables de lookup pour les formes d'onde de base et harmoniques.
   */
  class WaveLookup {
    public:
      WaveLookup() {
        // Table sinus
        for (int i = 0; i < LOOKUP_SIZE + 1; ++i)
          sin_[i] = std::sin((2.0 * PI * i) / LOOKUP_SIZE);

        // Table carré
        for (int i = 0; i < LOOKUP_SIZE + 1; ++i) {
          int p = i;
          constexpr double scale = 4.0 / PI;
          square_[0][i] = scale * sin_[p];
          for (int h = 1; h < MAX_HARMONICS; ++h) {
            p = (p + i) % LOOKUP_SIZE;
            square_[h][i] = square_[h - 1][i];
            if (h % 2 == 0)
              square_[h][i] += scale * sin_[p] / static_cast<double>(h + 1);
          }
        }

        // Table dent de scie
        for (int i = 0; i < LOOKUP_SIZE + 1; ++i) {
          int index = (i + (LOOKUP_SIZE / 2)) % LOOKUP_SIZE;
          int p = i;
          constexpr double scale = 2.0 / PI;
          saw_[0][index] = scale * sin_[p];
          for (int h = 1; h < MAX_HARMONICS; ++h) {
            p = (p + i) % LOOKUP_SIZE;
            double harmonic = scale * sin_[p] / static_cast<double>(h + 1);
            if (h % 2 == 0)
              saw_[h][index] = saw_[h - 1][index] + harmonic;
            else
              saw_[h][index] = saw_[h - 1][index] - harmonic;
          }
        }

        // Table triangle
        for (int i = 0; i < LOOKUP_SIZE + 1; ++i) {
          int p = i;
          constexpr double scale = 8.0 / (PI * PI);
          triangle_[0][i] = scale * sin_[p];
          for (int h = 1; h < MAX_HARMONICS; ++h) {
            p = (p + i) % LOOKUP_SIZE;
            triangle_[h][i] = triangle_[h - 1][i];
            double harmonic = scale * sin_[p] / (static_cast<double>((h + 1) * (h + 1)));
            if (h % 4 == 0)
              triangle_[h][i] += harmonic;
            else if (h % 2 == 0)
              triangle_[h][i] -= harmonic;
          }
        }
      }
      /**
       * @brief Accès singleton à l'instance de lookup.
       */
      [[nodiscard]] static inline const WaveLookup* instance() {
        static const WaveLookup lookup;
        return &lookup;
      }

      /**
       * @brief Sinus interpolé sur la table de lookup.
       */
      [[nodiscard]] inline double fullsin(double t) const {
        double integral;
        double fractional = utils::mod(t * LOOKUP_SIZE, &integral);
        int index = static_cast<int>(integral) & (LOOKUP_SIZE - 1);
        return utils::interpolate(sin_[index], sin_[index + 1], fractional);
      }

      /**
       * @brief Onde carrée à N harmoniques.
       */
      [[nodiscard]] inline double square(double t, int harmonics) const {
        harmonics = std::clamp(harmonics, 0, MAX_HARMONICS - 1);
        double integral;
        double fractional = utils::mod(t * LOOKUP_SIZE, &integral);
        int index = static_cast<int>(integral) & (LOOKUP_SIZE - 1);
        return utils::interpolate(square_[harmonics][index],
                                  square_[harmonics][index + 1], fractional);
      }

      /**
       * @brief Onde dent de scie montante à N harmoniques.
       */
      [[nodiscard]] inline double upsaw(double t, int harmonics) const {
        harmonics = std::clamp(harmonics, 0, MAX_HARMONICS - 1);
        double integral;
        double fractional = utils::mod(t * LOOKUP_SIZE, &integral);
        int index = static_cast<int>(integral) & (LOOKUP_SIZE - 1);
        return utils::interpolate(saw_[harmonics][index],
                                  saw_[harmonics][index + 1], fractional);
      }

      /**
       * @brief Onde dent de scie descendante à N harmoniques.
       */
      [[nodiscard]] inline double downsaw(double t, int harmonics) const {
        return -upsaw(t, harmonics);
      }

      /**
       * @brief Onde triangle à N harmoniques.
       */
      [[nodiscard]] inline double triangle(double t, int harmonics) const {
        harmonics = std::clamp(harmonics, 0, MAX_HARMONICS - 1);
        double integral;
        double fractional = utils::mod(t * LOOKUP_SIZE, &integral);
        int index = static_cast<int>(integral) & (LOOKUP_SIZE - 1);
        return utils::interpolate(triangle_[harmonics][index],
                                  triangle_[harmonics][index + 1], fractional);
      }

      /**
       * @brief Onde en escalier (step) à N harmoniques.
       */
      template<size_t steps> requires (steps > 1)
      [[nodiscard]] inline double step(double t, int harmonics) const {
        constexpr double step_size = static_cast<double>(steps) / (steps - 1);
        return step_size * (upsaw(t, harmonics) +
           downsaw(steps * t, harmonics / static_cast<int>(steps)) / steps);
      }

      /**
       * @brief Onde pyramidale à N harmoniques.
       */
      template<size_t steps> requires (steps > 1)
      [[nodiscard]] inline double pyramid(double t, int harmonics) const {
        constexpr size_t squares = steps - 1;
        constexpr double phase_increment = 1.0 / (2.0 * squares);

        double phase = 0.75 + t;
        double out = 0.0;

        double integral;
        for (size_t i = 0; i < squares; ++i) {
          out += square(utils::mod(phase, &integral), harmonics);
          phase += phase_increment;
        }
        return out / static_cast<double>(squares);
      }

    private:
      static_assert((LOOKUP_SIZE & (LOOKUP_SIZE - 1)) == 0,
                    "LOOKUP_SIZE doit être une puissance de 2");

      double sin_[LOOKUP_SIZE + 1];
      double square_[MAX_HARMONICS][LOOKUP_SIZE + 1];
      double saw_[MAX_HARMONICS][LOOKUP_SIZE + 1];
      double triangle_[MAX_HARMONICS][LOOKUP_SIZE + 1];
  };

  /**
   * @brief Générateur de formes d'onde mathématiques et BL (band-limited).
   */
  class Wave {
    public:
      [[nodiscard]] static inline double nextRandomValue(std::uint32_t& state) {
        if (state == 0)
          state = 0x9e3779b9U;
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return 2.0 * static_cast<double>(state) /
            static_cast<double>(UINT32_MAX) - 1.0;
      }

      /**
       * @brief Types de formes d'onde supportées.
       */
      enum class Type : int {
        Sin,
        Triangle,
        Square,
        DownSaw,
        UpSaw,
        ThreeStep,
        FourStep,
        EightStep,
        ThreePyramid,
        FivePyramid,
        NinePyramid,
        WhiteNoise,
        SampleAndGlide,
        SmoothRandom,
        NumWaveforms
      };
      /**
       * @brief Génère une onde band-limited (BL) selon le type et la fréquence.
       * @param waveform Type de forme d'onde.
       * @param t Phase temporelle [0..1).
       * @param frequency Fréquence en Hz.
       * @return Valeur d'échantillon calculée.
       */
      [[nodiscard]] static inline double blwave(Type waveform, double t,
                                                double frequency) {
        const double abs_freq = std::fabs(frequency);
        if (abs_freq < 1.0)
          return Wave::wave(waveform, t);

        const int harmonics = std::max(0, HIGH_FREQUENCY / static_cast<int>(abs_freq) - 1);
        if (harmonics >= MAX_HARMONICS)
          return Wave::wave(waveform, t);

        const WaveLookup* lookup = WaveLookup::instance();
        switch (waveform) {
          case Type::Sin:
            return lookup->fullsin(t);
          case Type::Triangle:
            return lookup->triangle(t, harmonics);
          case Type::Square:
            return lookup->square(t, harmonics);
          case Type::DownSaw:
            return lookup->downsaw(t, harmonics);
          case Type::UpSaw:
            return lookup->upsaw(t, harmonics);
          case Type::ThreeStep:
            return lookup->step<3>(t, harmonics);
          case Type::FourStep:
            return lookup->step<4>(t, harmonics);
          case Type::EightStep:
            return lookup->step<8>(t, harmonics);
          case Type::ThreePyramid:
            return lookup->pyramid<3>(t, harmonics);
          case Type::FivePyramid:
            return lookup->pyramid<5>(t, harmonics);
          case Type::NinePyramid:
            return lookup->pyramid<9>(t, harmonics);
          default:
            return Wave::wave(waveform, t);
        }
      }

      /**
       * @brief Génère une onde mathématique selon le type (non BL).
       */
      [[nodiscard]] static inline double wave(Type waveform, double t) {
        switch (waveform) {
          case Type::Sin:
            return fullsin(t);
          case Type::Square:
            return square(t);
          case Type::Triangle:
            return triangle(t);
          case Type::DownSaw:
            return downsaw(t);
          case Type::UpSaw:
            return upsaw(t);
          case Type::ThreeStep:
            return step<3>(t);
          case Type::FourStep:
            return step<4>(t);
          case Type::EightStep:
            return step<8>(t);
          case Type::ThreePyramid:
            return pyramid<3>(t);
          case Type::FivePyramid:
            return pyramid<5>(t);
          case Type::NinePyramid:
            return pyramid<9>(t);
          case Type::WhiteNoise:
            return whitenoise();
          default:
            return 0.0;
        }
      }

      [[nodiscard]] static inline double sampleAndGlideValue(
          double from, double to, double phase) {
        const double interpolation = (1.0 - std::cos(PI * phase)) / 2.0;
        return utils::interpolate(from, to, interpolation);
      }

      [[nodiscard]] static inline double sampleAndHoldValue(
          double held, double next, double phase) {
        constexpr double transition_start = 0.9;
        if (phase < transition_start)
          return held;
        const double transition_phase = (phase - transition_start) /
            (1.0 - transition_start);
        return sampleAndGlideValue(held, next, transition_phase);
      }

      [[nodiscard]] static inline double smoothRandomValue(
          const double* points, double phase) {
        const double position = phase * 4.0;
        const int index = utils::iclamp(static_cast<int>(position), 0, 3);
        return sampleAndGlideValue(points[index], points[index + 1], position - index);
      }

      [[nodiscard]] static inline double nullwave() { return 0.0; }

      [[nodiscard]] static inline double whitenoise() {
        thread_local std::uint32_t seed = 0x12345678U;
        return nextRandomValue(seed);
      }

      [[nodiscard]] static inline double fullsin(double t) { return utils::quickSin1(t); }
      [[nodiscard]] static inline double square(double t) { return t < 0.5 ? 1.0 : -1.0; }

      [[nodiscard]] static inline double triangle(double t) {
        double integral;
        return std::fabs(2.0 - 4.0 * utils::mod(t + 0.75, &integral)) - 1.0;
      }

      [[nodiscard]] static inline double downsaw(double t) { return -upsaw(t); }
      [[nodiscard]] static inline double upsaw(double t) { return t * 2.0 - 1.0; }

      [[nodiscard]] static inline double sawMobius(double phase) {
        constexpr double max_modulation = 1.0;
        const double modulation = max_modulation * (2.0 * phase - 1.0);
        return std::sin(2.0 * PI * phase + modulation * std::sin(4.0 * PI * phase));
      }

      [[nodiscard]] static inline double hannwave(double t) {
        return 0.5 * (1.0 - std::cos(2.0 * static_cast<double>(PI) * t));
      }

      template<size_t steps> requires (steps > 1)
      [[nodiscard]] static inline double step(double t) {
        double section = static_cast<double>(static_cast<int>(steps * t));
        return 2.0 * section / (steps - 1) - 1.0;
      }

      template<size_t steps> requires (steps > 1)
      [[nodiscard]] static inline double pyramid(double t) {
        constexpr size_t squares = steps - 1;
        constexpr double phase_increment = 1.0 / (2.0 * squares);

        double phase = 0.75 + t;
        double out = 0.0;

        double integral;
        for (size_t i = 0; i < squares; ++i) {
          out += square(utils::mod(phase, &integral));
          phase += phase_increment;
        }
        return out / static_cast<double>(squares);
      }
  };
} // namespace mopo

#endif // WAVE_H
