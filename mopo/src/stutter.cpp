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

#include "stutter.h"

#include <algorithm>
#include <cmath>

#define MIN_SOFTNESS 0.00001

namespace mopo {

  namespace {
    inline double computeAmplitude(double offset, double period, double softness) {
      double progress = offset / period;
      double phase_setup = std::fabs(utils::interpolate(-softness, softness, progress));
      double phase = utils::clamp(phase_setup - softness + PI, 0.0, PI);
      return 0.5 * cos(phase) + 0.5;
    }
  } // namespace

  Stutter::Stutter(int size)
    : Processor(static_cast<int>(Inputs::NumInputs), 1),
      memory_(nullptr),
      size_(size),
      offset_(0.0),
      memory_offset_(0.0),
      resample_countdown_(0.0),
      last_stutter_period_(0.0),
      last_amplitude_(0.0),
      resampling_(true),
      repeat_count_(0),
      read_pos_(0.0)
  {
  }

  Stutter::~Stutter() {
    delete memory_;
  }

  Stutter::Stutter(const Stutter& other)
    : Processor(other),
      memory_(nullptr),
      size_(other.size_),
      offset_(other.offset_),
      memory_offset_(0.0),
      resample_countdown_(other.resample_countdown_),
      last_stutter_period_(other.last_stutter_period_),
      last_amplitude_(0.0),
      resampling_(other.resampling_),
      repeat_count_(0),
      read_pos_(0.0)
  {
  }

  void Stutter::process() {
    const Input* audio_input = input(static_cast<int>(Inputs::Audio));
    if (audio_input == nullptr || audio_input->source == nullptr ||
        audio_input->source->buffer == nullptr ||
        audio_input->source->buffer_size < buffer_size_) {
      utils::zeroBuffer(std::span<double>(output()->buffer, buffer_size_));
      output()->clearTrigger();
      return;
    }

    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::Audio)));

    if (memory_ == nullptr)
      memory_ = new Memory(size_);

    double max_memory_write = memory_->getSize();
    auto audio = std::span<const double>(audio_input->source->buffer, buffer_size_);
    auto dest = std::span<double>(output()->buffer, buffer_size_);

    constexpr double kMinFrequency = 1.0e-4;
    double resample_frequency = input(static_cast<int>(Inputs::ResampleFrequency))->at(0);
    double stutter_frequency = input(static_cast<int>(Inputs::StutterFrequency))->at(0);
    if (!std::isfinite(resample_frequency) || resample_frequency < kMinFrequency)
      resample_frequency = kMinFrequency;
    if (!std::isfinite(stutter_frequency) || stutter_frequency < kMinFrequency)
      stutter_frequency = kMinFrequency;

    const Output* type_source = input(static_cast<int>(Inputs::StutterType))->source;
    const double raw_type = (type_source == &null_source_)
        ? 0.0
        : input(static_cast<int>(Inputs::StutterType))->at(0);
    const int stutter_type = static_cast<int>(
        utils::clamp(std::isfinite(raw_type) ? std::round(raw_type) : 0.0, 0.0, 2.0));

    const Output* pitch_source = input(static_cast<int>(Inputs::StutterPitch))->source;
    const double raw_pitch = (pitch_source == &null_source_)
        ? 0.0
        : input(static_cast<int>(Inputs::StutterPitch))->at(0);
    const double pitch_drift = std::isfinite(raw_pitch)
        ? utils::clamp(raw_pitch, -1.0, 1.0)
        : 0.0;

    double sample_period = sample_rate_ / resample_frequency;
    double end_stutter_period = sample_rate_ / stutter_frequency;
    if (!std::isfinite(sample_period) || sample_period < 1.0)
      sample_period = 1.0;
    if (!std::isfinite(end_stutter_period) || end_stutter_period < 1.0)
      end_stutter_period = 1.0;
    end_stutter_period = utils::min(sample_period, end_stutter_period);
    end_stutter_period = utils::min(max_memory_write, end_stutter_period);
    double stutter_period = end_stutter_period;
    if (last_stutter_period_)
      stutter_period = last_stutter_period_;
    double stutter_period_diff = (end_stutter_period - stutter_period) / buffer_size_;

    double read_softness = utils::max(input(static_cast<int>(Inputs::WindowSoftness))->at(0), MIN_SOFTNESS);
    double end_softness = PI * utils::max(1.0, 1.0 / read_softness);

    int buffer_size = buffer_size_;
    if (input(static_cast<int>(Inputs::Reset))->source->triggered) {
      startResampling(sample_period);

      stutter_period = end_stutter_period;
      stutter_period_diff = 0.0;
    }
    else if (resample_countdown_ > sample_period)
      resample_countdown_ = sample_period;

    int i = 0;
    while (i < buffer_size_) {
      MOPO_ASSERT(stutter_period >= 0);
      int max_samples = static_cast<int>(std::ceil(stutter_period - offset_));

      if (!resampling_)
        max_samples = static_cast<int>(std::ceil(std::min(stutter_period - offset_, resample_countdown_)));

      MOPO_ASSERT(max_samples >= 0);

      int samples = std::min(buffer_size, i + max_samples);
      int num_samples = samples - i;

      MOPO_ASSERT(samples >= 0);
      MOPO_ASSERT(num_samples >= 0);

      if (num_samples <= 0) {
        startResampling(sample_period);
        stutter_period = end_stutter_period;
        stutter_period_diff = 0.0;
        continue;
      }

      // N'enregistre dans memory_ QUE pendant la phase de capture (resampling_ == true)
      if (resampling_ && memory_offset_ < max_memory_write) {
        int mem_samples = std::min<int>(static_cast<int>(max_memory_write - memory_offset_), num_samples);
        MOPO_ASSERT(buffer_size_ - i >= mem_samples);
        memory_->pushBlock(audio.data() + i, std::max<int>(0, mem_samples));
        memory_offset_ += mem_samples;
      }

      stutter_period += num_samples * stutter_period_diff;
      resample_countdown_ -= num_samples;
      double next_offset = offset_ + num_samples;

      double softness_offset = std::min(stutter_period - next_offset, next_offset);
      softness_offset = std::min(softness_offset, resample_countdown_);

      double end_amplitude = computeAmplitude(softness_offset, stutter_period, end_softness);
      double amplitude = last_amplitude_;
      double amplitude_diff = (end_amplitude - amplitude) / num_samples;

      if (resampling_) {
        for (; i < samples; ++i) {
          amplitude += amplitude_diff;
          dest[i] = amplitude * audio[i];
        }
      }
      else {
        // Chaque répétition décale la hauteur de (12.0 * pitch_drift) demi-tons
        // (ou 7.0 * pitch_drift si vous préférez une plage de -7 st à +7 st par répétition)
        const double semitones_per_repeat = 12.0 * pitch_drift;
        const double step_factor = std::pow(2.0, (semitones_per_repeat * repeat_count_) / 12.0);
        const double speed = utils::clamp(step_factor, 0.15, 4.0);

        const bool reverse_read = (stutter_type == 1) ||
                                  (stutter_type == 2 && (repeat_count_ % 2 == 1));

        double* playback_dest = dest.data() + i;
        const double captured_len = std::max(2.0, std::min(memory_offset_, stutter_period));

        for (int s = 0; s < num_samples; ++s) {
          amplitude += amplitude_diff;

          const double wrapped_pos = std::fmod(read_pos_, captured_len);
          const double delay_samples = reverse_read
              ? utils::clamp(1.0 + wrapped_pos, 1.0, memory_offset_ - 1.0)
              : utils::clamp(memory_offset_ - wrapped_pos, 1.0, memory_offset_ - 1.0);

          playback_dest[s] = amplitude * memory_->get(delay_samples);
          read_pos_ += speed;
        }
      }

      i = samples;
      offset_ = next_offset;
      last_amplitude_ = end_amplitude;

    if (offset_ >= stutter_period) {
      if (resampling_) {
        repeat_count_ = 1; // La tranche 0 (capture) était à l'endroit, donc la 1re répétition part à l'envers en Alternate !
      } else {
        repeat_count_++;
      }
      resampling_ = false;
      offset_ = 0.0;
      read_pos_ = 0.0;
    }

      if (resample_countdown_ <= 0.0)
        startResampling(sample_period);

      MOPO_ASSERT(stutter_period > 0);
      MOPO_ASSERT(offset_ >= 0);
      MOPO_ASSERT(samples >= 0 && samples <= buffer_size_);
    }

    last_stutter_period_ = end_stutter_period;
  }
} // namespace mopo
