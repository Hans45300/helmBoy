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
#ifndef COMMON_H
#define COMMON_H

/**
 * @file common.h
 * @brief Core definitions and constants for the mopo synthesis library
 * @ingroup mopo_modules
 */

// Utilities.
#define UNUSED(x) (void)(x)

// SIMD detection and optimization hints
#if defined(_MSC_VER) && defined(_M_X64)
  #include <intrin.h>
  #define MOPO_SIMD_AVAILABLE 1
#elif defined(__GNUC__) || defined(__clang__)
  #if defined(__AVX2__)
    #include <immintrin.h>
    #define MOPO_SIMD_AVAILABLE 1
  #elif defined(__SSE4_1__)
    #include <smmintrin.h>
    #define MOPO_SIMD_AVAILABLE 1
  #elif defined(__ARM_NEON) || defined(__aarch64__)
    #include <arm_neon.h>
    #define MOPO_SIMD_AVAILABLE 1
  #endif
#elif defined(_MSC_VER) && defined(_M_ARM64)
  #include <arm64_neon.h>
  #define MOPO_SIMD_AVAILABLE 1
#endif

#ifndef MOPO_SIMD_AVAILABLE
  #define MOPO_SIMD_AVAILABLE 0
#endif

// Debugging (standard NDEBUG check + explicit DEBUG flags).
#if !defined(NDEBUG) || defined(DEBUG) || defined(_DEBUG)
  #include <cassert>
  #define MOPO_ASSERT(x) assert(x)
#else
  #define MOPO_ASSERT(x) ((void)0)
#endif

// Vectorization hints - enhanced for better SIMD generation
#if defined(__clang__)
  #define VECTORIZE_LOOP _Pragma("clang loop vectorize(enable) interleave(enable) unroll(enable)")
#elif defined(_MSC_VER)
  #define VECTORIZE_LOOP __pragma(loop(hint_parallel(8))) __pragma(loop(ivdep))
#elif defined(__GNUC__)
  #define VECTORIZE_LOOP _Pragma("GCC ivdep")
#else
  #define VECTORIZE_LOOP
#endif

// Additional optimization hints for critical audio loops
#define AUDIO_RATE_LOOP VECTORIZE_LOOP
#define CONTROL_RATE_LOOP

// Memory alignment for SIMD-friendly data structures
#if MOPO_SIMD_AVAILABLE
  #define MOPO_ALIGN_SIMD alignas(32)  // AVX2 / cache-friendly alignment
  #define MOPO_ALIGN_SSE alignas(16)   // SSE / NEON 128-bit alignment
#else
  #define MOPO_ALIGN_SIMD
  #define MOPO_ALIGN_SSE
#endif

namespace mopo {

  inline constexpr double PI = 3.1415926535897932384626433832795;
  inline constexpr int MAX_BUFFER_SIZE = 256;
  inline constexpr int DEFAULT_BUFFER_SIZE = 256;
  inline constexpr int DEFAULT_SAMPLE_RATE = 44100;
  inline constexpr int MAX_SAMPLE_RATE = 192000;
  inline constexpr int MIDI_SIZE = 128;
  inline constexpr int MAX_POLYPHONY = 33;

  inline constexpr int PPQ = 960; // Pulses per quarter note.
  inline constexpr double VOICE_KILL_TIME = 0.02;
  inline constexpr int MAX_DELAY_SAMPLES = 300000;
  inline constexpr int NUM_MIDI_CHANNELS = 16;

  // Common types of events across different Processors.
  enum VoiceEvent {
    kVoiceOff,     // Stop. (e.g. release in an envelope)
    kVoiceOn,      // Start. (e.g. start attack in an envelope)
    kVoiceReset,   // Reset. Immediately reset to initial state and play.
    kVoiceKill,    // Kill. Silence voice as fast as possible.
  };
} // namespace mopo

#endif // COMMON_H
