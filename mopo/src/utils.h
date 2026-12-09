/* Copyright 2025 Marc Scheffer - GNU GPL v3 */
#pragma once
#ifndef UTILS_H
#define UTILS_H

#include "common.h"
#include "value.h"
#include <xsimd/xsimd.hpp>
#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <cstdlib>
#include <ranges>
#include <span>
#include <type_traits>

#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
  #include <intrin.h>
#elif (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
  #include <x86intrin.h>
#endif

namespace mopo {

  inline constexpr double EPSILON = 1e-16;
  inline constexpr double DB_GAIN_CONVERSION_MULT = 20.0;
  inline constexpr double MIDI_0_FREQUENCY = 8.1757989156;
  inline constexpr int NOTES_PER_OCTAVE = 12;
  inline constexpr int CENTS_PER_NOTE = 100;
  inline constexpr int CENTS_PER_OCTAVE = NOTES_PER_OCTAVE * CENTS_PER_NOTE;
  inline constexpr int MAX_CENTS = MIDI_SIZE * CENTS_PER_NOTE;
  inline constexpr double MAX_Q_POW = 4.0;
  inline constexpr double MIN_Q_POW = -1.0;

  namespace utils {

    /** @brief Rule for converting a waveform value into a discrete index. */
    enum class WaveformIndexRounding {
      Nearest,
      Truncate
    };

    inline const Value value_zero(0.0);
    inline const Value value_one(1.0);
    inline const Value value_two(2.0);
    inline const Value value_half(0.5);
    inline const Value value_fifth(0.2);
    inline const Value value_tenth(0.1);
    inline const Value value_pi(PI);
    inline const Value value_2pi(2.0 * PI);
    inline const Value value_neg_one(-1.0);

    template <typename T>
    concept BufferLike = requires(T buf, std::size_t i) {
      { buf.size() } -> std::convertible_to<std::size_t>;
      { buf[i] } -> std::convertible_to<double>;
    };

    template <typename T>
    concept IntBufferLike = requires(T buf, std::size_t i) {
      { buf.size() } -> std::convertible_to<std::size_t>;
      { buf[i] } -> std::convertible_to<int>;
    };

    template <typename T>
    concept ProcessorLike = requires(T& proc) {
      { proc.process() } -> std::same_as<void>;
    };

    template <std::ranges::input_range Range>
      requires ProcessorLike<std::ranges::range_value_t<Range>>
    void processAll(Range&& processors) {
      for (auto& proc : processors)
        proc.process();
    }

    template <std::ranges::input_range Range>
      requires ProcessorLike<std::remove_pointer_t<std::ranges::range_value_t<Range>>>
    void processAllPtr(Range&& processors) {
      for (auto* proc : processors) {
        if (proc)
          proc->process();
      }
    }

    // --- GENERIC ARITHMETIC FUNCTIONS ---
    template <typename T1, typename T2>
    constexpr T1 min(T1 one, T2 two) {
      return (one < static_cast<T1>(two)) ? one : static_cast<T1>(two);
    }

    template <typename T1, typename T2>
    constexpr T1 max(T1 one, T2 two) {
      return (one > static_cast<T1>(two)) ? one : static_cast<T1>(two);
    }

    template <typename T1, typename T2, typename T3>
    constexpr T1 clamp(T1 value, T2 min_val, T3 max_val) {
      const T1 mn = static_cast<T1>(min_val);
      const T1 mx = static_cast<T1>(max_val);
      if (value < mn)
        return mn;
      return (value > mx) ? mx : value;
    }

    template <typename T1, typename T2>
    constexpr T1 imax(T1 one, T2 two) { return max(one, two); }

    template <typename T1, typename T2>
    constexpr T1 imin(T1 one, T2 two) { return min(one, two); }

    template <typename T1, typename T2, typename T3>
    constexpr T1 iclamp(T1 v, T2 mn, T3 mx) { return clamp(v, mn, mx); }

    inline int roundAndClampWaveformIndex(double value, int minimum, int maximum) {
      if (!std::isfinite(value))
        return minimum;
      return iclamp(static_cast<int>(std::llround(value)), minimum, maximum);
    }

    inline int truncateAndClampWaveformIndex(double value, int minimum, int maximum) {
      if (!std::isfinite(value))
        return minimum;
      return iclamp(static_cast<int>(value), minimum, maximum);
    }

    inline int waveformIndex(double value, int minimum, int maximum,
                             WaveformIndexRounding rounding) {
      return rounding == WaveformIndexRounding::Nearest
          ? roundAndClampWaveformIndex(value, minimum, maximum)
          : truncateAndClampWaveformIndex(value, minimum, maximum);
    }

#if defined(__SSE2__) || (defined(_MSC_VER) && defined(_M_X64))
    inline void enableDenormalFlushing(bool enable) {
      if (enable) {
        _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
        _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
      }
      else {
        _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_OFF);
        _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_OFF);
      }
    }
#elif defined(__aarch64__) && (defined(__clang__) || defined(__GNUC__))
    inline void enableDenormalFlushing(bool enable) {
      std::uint64_t fpcr = 0;
      asm volatile("mrs %0, fpcr" : "=r"(fpcr));
      if (enable)
        fpcr |= 0x01000000ULL;
      else
        fpcr &= 0xFFFFFFFFFEFFFFFFULL;
      asm volatile("msr fpcr, %0" : : "r"(fpcr));
    }
#else
    inline void enableDenormalFlushing(bool) { }
#endif
    // --- SIGNAL AND DSP UTILITIES ---
    inline double interpolate(double from, double to, double t) {
      return std::fma(t, to - from, from);
    }

    inline float interpolate(float from, float to, float t) {
      return std::fmaf(t, to - from, from);
    }

    inline double remapPhase(double phase, double stretch) {
      const double safe_stretch = std::clamp(stretch, EPSILON, 1.0 - EPSILON);
      if (phase < safe_stretch)
        return (phase / safe_stretch) * 0.5;
      return 0.5 + ((phase - safe_stretch) / (1.0 - safe_stretch)) * 0.5;
    }

    inline unsigned int phaseToFixedPoint(double degrees) {
      if (!std::isfinite(degrees))
        return 0;
      const double wrapped_degrees = std::fmod(degrees, 360.0);
      const auto phase = static_cast<std::int64_t>(wrapped_degrees * (4294967296.0 / 360.0));
      return static_cast<unsigned int>(phase);
    }

    inline double mod(double value, double* integral) { return std::modf(value, integral); }
    inline float mod(float value, float* integral) { return std::modf(value, integral); }

    inline bool closeToZero(double value) { return value <= EPSILON && value >= -EPSILON; }
    inline bool closeToZerof(float value) {
      constexpr float kFloatEpsilon = 1e-7f;
      return value <= kFloatEpsilon && value >= -kFloatEpsilon;
    }

    inline double gainToDb(double gain) {
      return DB_GAIN_CONVERSION_MULT * std::log10(std::max(gain, EPSILON));
    }

    inline double dbToGain(double decibels) {
      return std::pow(10.0, decibels / DB_GAIN_CONVERSION_MULT);
    }

    inline double centsToRatio(double cents) {
      return std::pow(2.0, cents / CENTS_PER_OCTAVE);
    }

    inline double midiCentsToFrequency(double cents) {
      return MIDI_0_FREQUENCY * centsToRatio(cents);
    }

    inline double midiNoteToFrequency(double note) {
      return midiCentsToFrequency(note * CENTS_PER_NOTE);
    }

    inline double frequencyToMidiNote(double frequency) {
      return NOTES_PER_OCTAVE * std::log2(std::max(frequency, EPSILON) / MIDI_0_FREQUENCY);
    }

    inline double frequencyToMidiCents(double frequency) {
      return CENTS_PER_NOTE * frequencyToMidiNote(frequency);
    }

    inline double magnitudeToQ(double magnitude) {
      return std::pow(2.0, interpolate(MIN_Q_POW, MAX_Q_POW, magnitude));
    }

    inline double qToMagnitude(double q) {
      return (std::log2(std::max(q, EPSILON)) - MIN_Q_POW) / (MAX_Q_POW - MIN_Q_POW);
    }

    inline int nextPowerOfTwo(double value) {
      if (value <= 1.0)
        return 1;
      return static_cast<int>(std::llround(std::pow(2.0, std::ceil(std::log2(value)))));
    }

    inline double quickerTanh(double value) {
      const double square = value * value;
      return value / (1.0 + square / (3.0 + square / 5.0));
    }

    inline double quickTanh(double value) {
      const double abs_value = std::fabs(value);
      const double square = value * value;
      const double num = value * (2.45550750702956 + 2.45550750702956 * abs_value +
                                  square * (0.893229853513558 + 0.821226666969744 * abs_value));
      const double den = 2.44506634652299 + (2.44506634652299 + square) *
                                            std::fabs(value + 0.814642734961073 * value * abs_value);
      return num / den;
    }

    inline double quickerSin(double phase) {
      return phase * (8.0 - 16.0 * std::fabs(phase));
    }

    inline double quickSin(double phase) {
      const double approx = quickerSin(phase);
      return approx * (0.776 + 0.224 * std::fabs(approx));
    }

    inline double quickerSin1(double phase) {
      phase = 0.5 - phase;
      return phase * (8.0 - 16.0 * std::fabs(phase));
    }

    inline double quickSin1(double phase) {
      const double approx = quickerSin1(phase);
      return approx * (0.776 + 0.224 * std::fabs(approx));
    }
    inline bool isSilent(std::span<const double> buffer) {
      for (double v : buffer) {
        if (!closeToZero(v))
          return false;
      }
      return true;
    }

    inline bool isSilentf(std::span<const float> buffer) {
      for (float v : buffer) {
        if (!closeToZerof(v))
          return false;
      }
      return true;
    }

    inline double rms(std::span<const double> buffer) {
      if (buffer.empty())
        return 0.0;
      double square_total = 0.0;
      for (double v : buffer)
        square_total += v * v;
      return std::sqrt(square_total / static_cast<double>(buffer.size()));
    }

    inline double peak(std::span<const double> buffer, int skip = 1) {
      if (buffer.empty())
        return 0.0;
      const std::size_t step = static_cast<std::size_t>(std::max(1, skip));
      double peak_val = 0.0;
      for (std::size_t i = 0; i < buffer.size(); i += step)
        peak_val = std::fmax(peak_val, std::fabs(buffer[i]));
      return peak_val;
    }

    template <IntBufferLike Buffer>
    inline void zeroBuffer(Buffer&& buffer) {
      for (auto& v : buffer)
        v = 0;
    }

    template <BufferLike Dest, BufferLike Src>
    inline void copyBuffer(Dest&& dest, Src&& source) {
      using batch = xsimd::batch<double>;
      constexpr std::size_t simd_size = batch::size;
      const std::size_t size = std::min(static_cast<std::size_t>(dest.size()),
                                        static_cast<std::size_t>(source.size()));
      const std::size_t simd_end = size - (size % simd_size);
      std::size_t i = 0;

      if constexpr (std::ranges::contiguous_range<Dest> && std::ranges::contiguous_range<Src>) {
        const double* src_ptr = std::ranges::data(source);
        double* dst_ptr = std::ranges::data(dest);
        for (; i < simd_end; i += simd_size) {
          batch data = batch::load_unaligned(src_ptr + i);
          data.store_unaligned(dst_ptr + i);
        }
      }

      for (; i < size; ++i)
        dest[i] = source[i];
    }

    inline void copyBufferf(std::span<float> dest, std::span<const float> source) {
      const std::size_t size = std::min(dest.size(), source.size());
      VECTORIZE_LOOP
      for (std::size_t i = 0; i < size; ++i)
        dest[i] = source[i];
    }

  } // namespace utils
} // namespace mopo

#endif // UTILS_H
