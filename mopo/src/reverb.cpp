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

#include "reverb.h"

#include "operators.h"

#include <cmath>
#include <cstdio>

namespace {
  inline bool isFiniteReverbValue(double value) {
    return std::isfinite(static_cast<double>(value));
  }
}

namespace mopo {

  namespace {
    class ReverbAudioInput : public Processor {
      public:
        ReverbAudioInput() : Processor(2, 2) { }
        Processor* clone() const override { return new ReverbAudioInput(*this); }
        void process() override {
          const Output* left = input(0)->source;
          const Output* right = input(1)->source;
          if (right == &null_source_)
            right = left;
          MOPO_ASSERT(left->buffer_size >= buffer_size_ && right->buffer_size >= buffer_size_);
          for (int sample = 0; sample < buffer_size_; ++sample) {
            output(0)->buffer[sample] = left->buffer[sample];
            output(1)->buffer[sample] = right->buffer[sample];
          }
        }
    };
  }

  void Reverb::processJucePath(const double* audio,
                               const double* audio_right,
                               double* dest_left,
                               double* dest_right,
                               double wet_in) {
    // Safety checks: ensure buffers and size are valid
    if (!audio || !audio_right || !dest_left || !dest_right || buffer_size_ <= 0 || sample_rate_ <= 0) {
      // Keep deterministic output even when preconditions are not met.
      if (audio && audio_right && dest_left && dest_right && buffer_size_ > 0) {
        for (int i = 0; i < buffer_size_; ++i) {
          dest_left[i] = audio[i];
          dest_right[i] = audio_right[i];
        }
      }
      return;
    }

    // Lazy initialization: create juce::Reverb on first call.
    if (!juce_reverb_) {
      try {
        juce_reverb_ = std::make_unique<juce::Reverb>();
      } catch (...) {
        // Allocation failed: fail safe with dry pass-through.
        for (int i = 0; i < buffer_size_; ++i) {
          dest_left[i] = audio[i];
          dest_right[i] = audio_right[i];
        }
        return;
      }
    }

    // (Re)initialize juce::Reverb when the sample rate changes.
    if (juce_last_sample_rate_ != sample_rate_ && sample_rate_ > 0.0) {
      juce_reverb_->setSampleRate(static_cast<double>(sample_rate_));
      juce_reverb_->reset();
      juce_last_sample_rate_ = sample_rate_;
    }

    // Resize float conversion buffers if the block size has changed.
    if (static_cast<int>(juce_left_buf_.size()) != buffer_size_) {
      try {
        juce_left_buf_.assign(buffer_size_, 0.0f);
        juce_right_buf_.assign(buffer_size_, 0.0f);
      } catch (...) {
        // Buffer resize failed: fail safe with dry pass-through.
        for (int i = 0; i < buffer_size_; ++i) {
          dest_left[i] = audio[i];
          dest_right[i] = audio_right[i];
        }
        return;
      }
    }

    // Read StereoWidth [0, 1]; stub default in engine is 1.0 (full stereo).
    const double sw_raw = input(static_cast<int>(Inputs::StereoWidth))->at(0);
    const float stereo_width = isFiniteReverbValue(sw_raw)
        ? static_cast<float>(utils::clamp(sw_raw, 0.0, 1.0))
        : 1.0f;

    // Read FreezeMode [0, 1]. 0 = normal, >=0.5 = infinite decay.
    const double fm_raw = input(static_cast<int>(Inputs::FreezeMode))->at(0);
    const float freeze_mode = isFiniteReverbValue(fm_raw)
        ? static_cast<float>(utils::clamp(fm_raw, 0.0, 1.0))
        : 0.0f;

    // Map feedback [-1, 1] -> roomSize [0, 1].
    const double fb_raw = input(static_cast<int>(Inputs::Feedback))->at(0);
    const double fb_safe = isFiniteReverbValue(fb_raw)
        ? utils::clamp(fb_raw, -1.0, 1.0) : 0.7;
    const float room_size = static_cast<float>((fb_safe + 1.0) * 0.5);

    // Map damping [0, 1].
    const double damp_raw = input(static_cast<int>(Inputs::Damping))->at(0);
    const float damping = isFiniteReverbValue(damp_raw)
        ? static_cast<float>(utils::clamp(damp_raw, 0.0, 1.0))
        : 0.5f;

    // Map wet_in to juce::Reverb parameters, compensating for internal scale factors
    // (juce applies x3 to wetLevel and x2 to dryLevel, so we pre-divide to match
    // the established equal-power wet/dry mix).
    const float wet_sqrt = static_cast<float>(std::sqrt(wet_in));
    const float dry_sqrt = static_cast<float>(std::sqrt(1.0 - wet_in));

    juce::Reverb::Parameters params;
    params.roomSize   = room_size;
    params.damping    = damping;
    params.wetLevel   = wet_sqrt / 3.0f;
    params.dryLevel   = dry_sqrt / 2.0f;
    params.width      = stereo_width;
    params.freezeMode = freeze_mode;
    juce_reverb_->setParameters(params);

    // Convert both input channels without collapsing the stereo image.
    for (int i = 0; i < buffer_size_; ++i) {
      juce_left_buf_[i]  = static_cast<float>(audio[i]);
      juce_right_buf_[i] = static_cast<float>(audio_right[i]);
    }

    // Safety check: ensure juce_reverb_ is valid before using it
    if (!juce_reverb_) {
      // Fallback: copy audio directly if reverb isn't initialized
      for (int i = 0; i < buffer_size_; ++i) {
        dest_left[i] = audio[i];
        dest_right[i] = audio_right[i];
      }
      return;
    }

    juce_reverb_->processStereo(juce_left_buf_.data(), juce_right_buf_.data(), buffer_size_);

    // float->double to output buffers.
    for (int i = 0; i < buffer_size_; ++i) {
      dest_left[i]  = static_cast<double>(juce_left_buf_[i]);
      dest_right[i] = static_cast<double>(juce_right_buf_[i]);
    }
  }

  void Reverb::processDattoroPath(const double* audio,
                                  const double* audio_right,
                                  double* dest_left,
                                  double* dest_right,
                                  double wet_in) {
    // Safety checks: ensure buffers and size are valid
    if (!audio || !audio_right || !dest_left || !dest_right || buffer_size_ <= 0 || sample_rate_ <= 0) {
      if (audio && audio_right && dest_left && dest_right && buffer_size_ > 0) {
        for (int i = 0; i < buffer_size_; ++i) {
          dest_left[i] = audio[i];
          dest_right[i] = audio_right[i];
        }
      }
      return;
    }

    // Lazy initialization: create DattoroReverb on first call.
    if (!dattoro_reverb_) {
      try {
        dattoro_reverb_ = std::make_unique<DattoroReverb>();
      } catch (...) {
        for (int i = 0; i < buffer_size_; ++i) {
          dest_left[i] = audio[i];
          dest_right[i] = audio_right[i];
        }
        return;
      }
    }

    // (Re)initialize DattoroReverb when the sample rate changes.
    if (dattoro_last_sample_rate_ != sample_rate_ && sample_rate_ > 0.0) {
      dattoro_reverb_->setSampleRate(static_cast<double>(sample_rate_));
      dattoro_reverb_->reset();
      dattoro_last_sample_rate_ = sample_rate_;
    }

    // Resize float conversion buffers if the block size has changed.
    if (static_cast<int>(juce_left_buf_.size()) != buffer_size_) {
      try {
        juce_left_buf_.assign(buffer_size_, 0.0f);
        juce_right_buf_.assign(buffer_size_, 0.0f);
      } catch (...) {
        for (int i = 0; i < buffer_size_; ++i) {
          dest_left[i] = audio[i];
          dest_right[i] = audio_right[i];
        }
        return;
      }
    }

    // Read StereoWidth [0, 1]
    const double sw_raw = input(static_cast<int>(Inputs::StereoWidth))->at(0);
    const float stereo_width = isFiniteReverbValue(sw_raw)
        ? static_cast<float>(utils::clamp(sw_raw, 0.0, 1.0))
        : 1.0f;

    // Read FreezeMode [0, 1]
    const double fm_raw = input(static_cast<int>(Inputs::FreezeMode))->at(0);
    const float freeze_mode = isFiniteReverbValue(fm_raw)
        ? static_cast<float>(utils::clamp(fm_raw, 0.0, 1.0))
        : 0.0f;

    // Map feedback [-1, 1] -> roomSize [0, 1]
    const double fb_raw = input(static_cast<int>(Inputs::Feedback))->at(0);
    const double fb_safe = isFiniteReverbValue(fb_raw)
        ? utils::clamp(fb_raw, -1.0, 1.0) : 0.7;
    const float room_size = static_cast<float>((fb_safe + 1.0) * 0.5);

    // Map damping [0, 1]
    const double damp_raw = input(static_cast<int>(Inputs::Damping))->at(0);
    const float damping = isFiniteReverbValue(damp_raw)
        ? static_cast<float>(utils::clamp(damp_raw, 0.0, 1.0))
        : 0.5f;

    const float wet_sqrt = static_cast<float>(std::sqrt(wet_in));
    const float dry_sqrt = static_cast<float>(std::sqrt(1.0 - wet_in));

    DattoroReverb::Parameters params;
    params.roomSize   = room_size;
    params.damping    = damping;
    params.wetLevel   = wet_sqrt / 3.0f;
    params.dryLevel   = dry_sqrt / 2.0f;
    params.width      = stereo_width;
    params.freezeMode = freeze_mode;
    params.preDelayMs = 0.0f;
    dattoro_reverb_->setParameters(params);

    // Convert double -> float input buffers
    for (int i = 0; i < buffer_size_; ++i) {
      juce_left_buf_[i]  = static_cast<float>(audio[i]);
      juce_right_buf_[i] = static_cast<float>(audio_right[i]);
    }

    dattoro_reverb_->processStereo(juce_left_buf_.data(), juce_right_buf_.data(), buffer_size_);

    // Convert float -> double output buffers
    for (int i = 0; i < buffer_size_; ++i) {
      dest_left[i]  = static_cast<double>(juce_left_buf_[i]);
      dest_right[i] = static_cast<double>(juce_right_buf_[i]);
    }
  }

  void Reverb::processFdnPath(const double* audio,
                            const double* audio_right,
                            double* dest_left,
                            double* dest_right,
                            double wet_in) {
    // Safety checks: ensure buffers and size are valid
    if (!audio || !audio_right || !dest_left || !dest_right || buffer_size_ <= 0 || sample_rate_ <= 0) {
      if (audio && audio_right && dest_left && dest_right && buffer_size_ > 0) {
        for (int i = 0; i < buffer_size_; ++i) {
          dest_left[i] = audio[i];
          dest_right[i] = audio_right[i];
        }
      }
      return;
    }

    // Lazy initialization: create FdnReverb on first call.
    if (!fdn_reverb_) {
      try {
        fdn_reverb_ = std::make_unique<FdnReverb>();
      } catch (...) {
        for (int i = 0; i < buffer_size_; ++i) {
          dest_left[i] = audio[i];
          dest_right[i] = audio_right[i];
        }
        return;
      }
    }

    // (Re)initialize FdnReverb when the sample rate changes.
    if (fdn_last_sample_rate_ != sample_rate_ && sample_rate_ > 0.0) {
      fdn_reverb_->setSampleRate(static_cast<double>(sample_rate_));
      fdn_reverb_->reset();
      fdn_last_sample_rate_ = sample_rate_;
    }

    // Resize float conversion buffers if the block size has changed.
    if (static_cast<int>(juce_left_buf_.size()) != buffer_size_) {
      try {
        juce_left_buf_.assign(buffer_size_, 0.0f);
        juce_right_buf_.assign(buffer_size_, 0.0f);
      } catch (...) {
        for (int i = 0; i < buffer_size_; ++i) {
          dest_left[i] = audio[i];
          dest_right[i] = audio_right[i];
        }
        return;
      }
    }

    // Read StereoWidth [0, 1]
    const double sw_raw = input(static_cast<int>(Inputs::StereoWidth))->at(0);
    const float stereo_width = isFiniteReverbValue(sw_raw)
        ? static_cast<float>(utils::clamp(sw_raw, 0.0, 1.0))
        : 1.0f;

    // Read FreezeMode [0, 1]
    const double fm_raw = input(static_cast<int>(Inputs::FreezeMode))->at(0);
    const float freeze_mode = isFiniteReverbValue(fm_raw)
        ? static_cast<float>(utils::clamp(fm_raw, 0.0, 1.0))
        : 0.0f;

    // Map feedback [-1, 1] -> roomSize [0, 1]
    const double fb_raw = input(static_cast<int>(Inputs::Feedback))->at(0);
    const double fb_safe = isFiniteReverbValue(fb_raw)
        ? utils::clamp(fb_raw, -1.0, 1.0) : 0.7;
    const float room_size = static_cast<float>((fb_safe + 1.0) * 0.5);

    // Map damping [0, 1]
    const double damp_raw = input(static_cast<int>(Inputs::Damping))->at(0);
    const float damping = isFiniteReverbValue(damp_raw)
        ? static_cast<float>(utils::clamp(damp_raw, 0.0, 1.0))
        : 0.5f;

    const float wet_sqrt = static_cast<float>(std::sqrt(wet_in));
    const float dry_sqrt = static_cast<float>(std::sqrt(1.0 - wet_in));

    FdnReverb::Parameters params;
    params.roomSize   = room_size;
    params.damping    = damping;
    params.wetLevel   = wet_sqrt / 3.0f;
    params.dryLevel   = dry_sqrt / 2.0f;
    params.width      = stereo_width;
    params.freezeMode = freeze_mode;
    params.preDelayMs = 0.0f;
    fdn_reverb_->setParameters(params);

    // Convert double -> float input buffers
    for (int i = 0; i < buffer_size_; ++i) {
      juce_left_buf_[i]  = static_cast<float>(audio[i]);
      juce_right_buf_[i] = static_cast<float>(audio_right[i]);
    }

    fdn_reverb_->processStereo(juce_left_buf_.data(), juce_right_buf_.data(), buffer_size_);

    // Convert float -> double output buffers
    for (int i = 0; i < buffer_size_; ++i) {
      dest_left[i]  = static_cast<double>(juce_left_buf_[i]);
      dest_right[i] = static_cast<double>(juce_right_buf_[i]);
    }
  }

  void Reverb::processShimmerPath(const double* audio,
                                  const double* audio_right,
                                  double* dest_left,
                                  double* dest_right,
                                  double wet_in) {
    // Safety checks: ensure buffers and size are valid
    if (!audio || !audio_right || !dest_left || !dest_right || buffer_size_ <= 0 || sample_rate_ <= 0) {
      if (audio && audio_right && dest_left && dest_right && buffer_size_ > 0) {
        for (int i = 0; i < buffer_size_; ++i) {
          dest_left[i] = audio[i];
          dest_right[i] = audio_right[i];
        }
      }
      return;
    }

    // Lazy initialization: create ShimmerReverb on first call.
    if (!shimmer_reverb_) {
      try {
        shimmer_reverb_ = std::make_unique<ShimmerReverb>();
      } catch (...) {
        for (int i = 0; i < buffer_size_; ++i) {
          dest_left[i] = audio[i];
          dest_right[i] = audio_right[i];
        }
        return;
      }
    }

    // (Re)initialize ShimmerReverb when the sample rate changes.
    if (shimmer_last_sample_rate_ != sample_rate_ && sample_rate_ > 0.0) {
      shimmer_reverb_->setSampleRate(static_cast<double>(sample_rate_));
      shimmer_reverb_->reset();
      shimmer_last_sample_rate_ = sample_rate_;
    }

    // Resize float conversion buffers if the block size has changed.
    if (static_cast<int>(juce_left_buf_.size()) != buffer_size_) {
      try {
        juce_left_buf_.assign(buffer_size_, 0.0f);
        juce_right_buf_.assign(buffer_size_, 0.0f);
      } catch (...) {
        for (int i = 0; i < buffer_size_; ++i) {
          dest_left[i] = audio[i];
          dest_right[i] = audio_right[i];
        }
        return;
      }
    }

    // Read StereoWidth [0, 1]
    const double sw_raw = input(static_cast<int>(Inputs::StereoWidth))->at(0);
    const float stereo_width = isFiniteReverbValue(sw_raw)
        ? static_cast<float>(utils::clamp(sw_raw, 0.0, 1.0))
        : 1.0f;

    // Read FreezeMode [0, 1]
    const double fm_raw = input(static_cast<int>(Inputs::FreezeMode))->at(0);
    const float freeze_mode = isFiniteReverbValue(fm_raw)
        ? static_cast<float>(utils::clamp(fm_raw, 0.0, 1.0))
        : 0.0f;

    // Map feedback [-1, 1] -> roomSize [0, 1]
    const double fb_raw = input(static_cast<int>(Inputs::Feedback))->at(0);
    const double fb_safe = isFiniteReverbValue(fb_raw)
        ? utils::clamp(fb_raw, -1.0, 1.0) : 0.7;
    const float room_size = static_cast<float>((fb_safe + 1.0) * 0.5);

    // Map damping [0, 1]
    const double damp_raw = input(static_cast<int>(Inputs::Damping))->at(0);
    const float damping = isFiniteReverbValue(damp_raw)
        ? static_cast<float>(utils::clamp(damp_raw, 0.0, 1.0))
        : 0.5f;

    const float wet_sqrt = static_cast<float>(std::sqrt(wet_in));
    const float dry_sqrt = static_cast<float>(std::sqrt(1.0 - wet_in));

    ShimmerReverb::Parameters params;
    params.roomSize      = room_size;
    params.damping       = damping;
    params.wetLevel      = wet_sqrt / 3.0f;
    params.dryLevel      = dry_sqrt / 2.0f;
    params.width         = stereo_width;
    params.freezeMode    = freeze_mode;
    params.shimmerAmount = 0.30f + 0.30f * room_size; // S'intensifie naturellement avec Size
    params.preDelayMs    = 0.0f;
    shimmer_reverb_->setParameters(params);

    // Convert double -> float input buffers
    for (int i = 0; i < buffer_size_; ++i) {
      juce_left_buf_[i]  = static_cast<float>(audio[i]);
      juce_right_buf_[i] = static_cast<float>(audio_right[i]);
    }

    shimmer_reverb_->processStereo(juce_left_buf_.data(), juce_right_buf_.data(), buffer_size_);

    // Convert float -> double output buffers
    for (int i = 0; i < buffer_size_; ++i) {
      dest_left[i]  = static_cast<double>(juce_left_buf_[i]);
      dest_right[i] = static_cast<double>(juce_right_buf_[i]);
    }
  }


  Reverb::Reverb() : ProcessorRouter(static_cast<int>(Inputs::NumInputs), 2) {
    ReverbAudioInput* audio_input = new ReverbAudioInput();
    LinearSmoothBuffer* feedback_input = new LinearSmoothBuffer();
    cr::Clamp* damping_clamp = new cr::Clamp(0.0f, 1.0f);
    LinearSmoothBuffer* damping_input = new LinearSmoothBuffer();
    LinearSmoothBuffer* stereo_width_input = new LinearSmoothBuffer();
    LinearSmoothBuffer* wet_input = new LinearSmoothBuffer();
    cr::Bypass* freeze_mode_input = new cr::Bypass();
    cr::Bypass* reverb_type_input = new cr::Bypass();

  registerInput(audio_input->input(), static_cast<int>(Inputs::Audio));
  registerInput(audio_input->input(1), static_cast<int>(Inputs::AudioRight));
  registerInput(feedback_input->input(), static_cast<int>(Inputs::Feedback));
  registerInput(damping_clamp->input(0), static_cast<int>(Inputs::Damping));
  registerInput(stereo_width_input->input(), static_cast<int>(Inputs::StereoWidth));
  registerInput(wet_input->input(), static_cast<int>(Inputs::Wet));
  registerInput(freeze_mode_input->input(), static_cast<int>(Inputs::FreezeMode));
  registerInput(reverb_type_input->input(), static_cast<int>(Inputs::ReverbType));
    damping_input->plug(damping_clamp);

    addProcessor(audio_input);
    addProcessor(feedback_input);
    addProcessor(damping_clamp);
    addProcessor(damping_input);
    addProcessor(stereo_width_input);
    addProcessor(wet_input);
    addProcessor(freeze_mode_input);
    addProcessor(reverb_type_input);
  }

  Reverb::Reverb(const Reverb& other)
      : ProcessorRouter(other)
        // juce_reverb_ left as nullptr for lazy initialization
  {
    // The unique_ptr juce_reverb_ is left empty; it will be created lazily
    // on the first call to processJucePath(). We don't copy it because
    // juce::Reverb has a deleted copy constructor.
  }

  void Reverb::resetState() {
    ProcessorRouter::resetState();
    if (juce_reverb_ != nullptr)
      juce_reverb_->reset();
    if (dattoro_reverb_ != nullptr)
      dattoro_reverb_->reset();
    if (fdn_reverb_ != nullptr)
      fdn_reverb_->reset();
    if (shimmer_reverb_ != nullptr)
      shimmer_reverb_->reset();
  }

  void Reverb::process() {
  MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::Audio)));

  const double* audio = input(static_cast<int>(Inputs::Audio))->source->buffer;
  const Output* right_source = input(static_cast<int>(Inputs::AudioRight))->source;
  if (right_source == &null_source_)
    right_source = input(static_cast<int>(Inputs::Audio))->source;
  MOPO_ASSERT(right_source->buffer_size >= buffer_size_);
  const double* audio_right = right_source->buffer;
  Output* out_left = output(0);
  Output* out_right = output(1);

  // Safety check: ensure outputs are valid and have buffers
  if (!out_left || !out_left->buffer || !out_right || !out_right->buffer) {
    // Fallback: silently return if outputs aren't ready
    return;
  }

  double* dest_left = out_left->buffer;
  double* dest_right = out_right->buffer;

  double wet_in = input(static_cast<int>(Inputs::Wet))->at(0);
#if defined(HELMBOY_DEBUG_REVERB)
    const double wet_in_raw = wet_in;
#endif
    if (!isFiniteReverbValue(wet_in)) {
#if defined(HELMBOY_DEBUG_REVERB)
      std::fprintf(stderr, "[HelmBoy][Reverb] non-finite wet_in=%g ? forced 0\n",
                   static_cast<double>(wet_in_raw));
#endif
      wet_in = 0.0;
    }
    wet_in = utils::clamp(wet_in, 0.0, 1.0);
#if defined(HELMBOY_DEBUG_REVERB)
    if (std::isfinite(static_cast<double>(wet_in_raw)) && wet_in_raw != wet_in)
      std::fprintf(stderr, "[HelmBoy][Reverb] wet_in clamped raw=%g ? %g\n",
                   static_cast<double>(wet_in_raw), static_cast<double>(wet_in));
#endif

    const double type_raw = input(static_cast<int>(Inputs::ReverbType))->at(0);
    const int reverb_type = isFiniteReverbValue(type_raw)
        ? static_cast<int>(std::round(type_raw))
        : 0;

    switch (reverb_type) {
      case 1:
        processDattoroPath(audio, audio_right, dest_left, dest_right, wet_in);
        break;
      case 2:
        processFdnPath(audio, audio_right, dest_left, dest_right, wet_in);
        break;
      case 3:
        processShimmerPath(audio, audio_right, dest_left, dest_right, wet_in);
        break;
      case 0:
      default:
        processJucePath(audio, audio_right, dest_left, dest_right, wet_in);
        break;
    }
  }
} // namespace mopo
