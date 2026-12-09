#include "haas_widener.h"
#include "utils.h"
#include <algorithm>
#include <cmath>

namespace mopo {

  HaasWidener::HaasWidener() : Processor(kNumInputs, kNumOutputs) {
    reset();
  }

  void HaasWidener::reset() {
    buffer_.fill(0.0);
    write_index_ = 0;
    lfo_phase_ = 0.0;
    smoothed_delay_ = 1.0;
    lp_state_ = 0.0;
    random_drift_ = 0.0;
  }

  void HaasWidener::process() {
    const double* audio = input(kAudio)->source->buffer;
    double width = utils::clamp(input(kWidth)->at(0), 0.0, 1.0);

    double* out_left  = output(kAudioLeft)->buffer;
    double* out_right = output(kAudioRight)->buffer;

    if (width <= 0.0001) {
      std::copy_n(audio, buffer_size_, out_left);
      std::copy_n(audio, buffer_size_, out_right);
      lp_state_ = 0.0;
      return;
    }

    const double sr = getSampleRate();
    const double max_delay_samples = 0.014 * sr;           // 14 ms max
    const double base_lfo_depth = 0.00045 * sr * width;    // +/- 0.45 ms
    const double base_lfo_inc = (2.0 * PI * 0.42) / sr;    // LFO lent à 0.42 Hz
    const double lp_coeff = 0.25 * width;

    for (int i = 0; i < buffer_size_; ++i) {
      double in = audio[i];
      buffer_[write_index_] = in;

      // Dérive aléatoire ultra-lente et lissée [-1.0 .. +1.0] (sans allocation)
      rng_state_ = rng_state_ * 1664525u + 1013904223u;
      double white = (static_cast<double>(rng_state_ >> 8) / 8388608.0) - 1.0;
      random_drift_ += 0.00008 * (white - random_drift_);

      // Modulation organique : vitesse (+/- 25%) et profondeur (+/- 20%) légèrement fluctuantes
      double current_inc = base_lfo_inc * (1.0 + 0.25 * random_drift_);
      double current_depth = base_lfo_depth * (1.0 + 0.20 * random_drift_);

      double lfo = std::sin(lfo_phase_);
      lfo_phase_ += current_inc;
      if (lfo_phase_ >= 2.0 * PI)
        lfo_phase_ -= 2.0 * PI;

      double target_delay = (width * max_delay_samples) + (lfo * current_depth);
      target_delay = utils::clamp(target_delay, 1.0, static_cast<double>(kMaxBuffer - 2));
      smoothed_delay_ += 0.002 * (target_delay - smoothed_delay_);

      double read_pos = static_cast<double>(write_index_) - smoothed_delay_;
      if (read_pos < 0.0)
        read_pos += kMaxBuffer;

      int idx0 = static_cast<int>(read_pos);
      int idx1 = (idx0 + 1) % kMaxBuffer;
      double frac = read_pos - idx0;

      double delayed = buffer_[idx0] + frac * (buffer_[idx1] - buffer_[idx0]);
      lp_state_ += (1.0 - lp_coeff) * (delayed - lp_state_);

      out_left[i]  = in;
      out_right[i] = lp_state_;

      write_index_ = (write_index_ + 1) % kMaxBuffer;
    }
  }
} // namespace mopo
