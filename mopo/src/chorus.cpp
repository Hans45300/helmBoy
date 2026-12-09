/* Copyright 2026 Marc Scheffer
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

 #include "chorus.h"

#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>

namespace mopo {
  namespace {
    constexpr size_t kLfoLookupTableSize = 256;
    constexpr float kFeedbackHighpassHz = 100.0f;
    constexpr float kFeedbackLowpassHz = 6000.0f;

    float boundedChorusValue(double value, float minimum, float maximum, float fallback) {
      const float float_val = static_cast<float>(value);
      return std::isfinite(float_val) ? std::clamp(float_val, minimum, maximum) : fallback;
    }
  } // namespace

  struct Chorus::State {
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> delay;
    juce::dsp::FirstOrderTPTFilter<float> feedback_highpass;
    juce::dsp::FirstOrderTPTFilter<float> feedback_lowpass;
    juce::dsp::Oscillator<float> left_lfo { [](float phase) { return std::sin(phase); }, kLfoLookupTableSize };
    juce::dsp::Oscillator<float> right_lfo { [](float phase) { return std::cos(phase); }, kLfoLookupTableSize };
    juce::SmoothedValue<float> mix;
    juce::SmoothedValue<float> feedback;
    juce::SmoothedValue<float> width;
    float last_left = 0.0f;
    float last_right = 0.0f;
  };

  Chorus::Chorus() : Processor(static_cast<int>(Inputs::NumInputs), 2),
                     state_(std::make_unique<State>()) {
    setSampleRate(sample_rate_);
  }

  Chorus::Chorus(const Chorus& other) : Processor(other),
                                        state_(std::make_unique<State>()) {
    setSampleRate(sample_rate_);
  }

  Chorus::~Chorus() = default;

  void Chorus::setSampleRate(int sample_rate) {
    if (prepared_ && sample_rate == sample_rate_)
      return;

    Processor::setSampleRate(sample_rate);
    prepared_ = false;
    if (sample_rate <= 0)
      return;

    try {
      // Max delay is 100ms center + 10ms excursion = 110ms; 115ms provides a safe margin for Lagrange3rd.
      state_->delay.setMaximumDelayInSamples(static_cast<int>(std::ceil(sample_rate * 0.115)) + 4);
      const juce::dsp::ProcessSpec spec {
        static_cast<double>(sample_rate),
        static_cast<juce::uint32>(MAX_BUFFER_SIZE),
        2
      };

      state_->delay.prepare(spec);
      state_->feedback_highpass.prepare(spec);
      state_->feedback_lowpass.prepare(spec);

      state_->feedback_highpass.setType(juce::dsp::FirstOrderTPTFilterType::highpass);
      state_->feedback_highpass.setCutoffFrequency(kFeedbackHighpassHz);

      state_->feedback_lowpass.setType(juce::dsp::FirstOrderTPTFilterType::lowpass);
      state_->feedback_lowpass.setCutoffFrequency(kFeedbackLowpassHz);

      state_->left_lfo.prepare(spec);
      state_->right_lfo.prepare(spec);

      state_->mix.reset(sample_rate, 0.02);
      state_->feedback.reset(sample_rate, 0.02);
      state_->width.reset(sample_rate, 0.02);

      reset();
      prepared_ = true;
    }
    catch (...) {
      prepared_ = false;
    }
  }

  void Chorus::reset() {
    if (!state_)
      return;

    state_->delay.reset();
    state_->feedback_highpass.reset();
    state_->feedback_lowpass.reset();
    state_->left_lfo.reset();
    state_->right_lfo.reset();

    state_->mix.setCurrentAndTargetValue(0.0f);
    state_->feedback.setCurrentAndTargetValue(0.0f);
    state_->width.setCurrentAndTargetValue(1.0f);

    state_->last_left = 0.0f;
    state_->last_right = 0.0f;
  }

void Chorus::process() {
    if (buffer_size_ <= 0 || buffer_size_ > MAX_BUFFER_SIZE)
      return;

    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::Audio)));
    const auto* audio_left = input(static_cast<int>(Inputs::Audio))->source->buffer;
    const auto* right_in = input(static_cast<int>(Inputs::AudioRight));
    const auto* audio_right = (right_in != nullptr && right_in->source != nullptr)
                                  ? right_in->source->buffer
                                  : audio_left;

    auto* left = output(0)->buffer;
    auto* right = output(1)->buffer;

    if (!prepared_) {
      for (int sample = 0; sample < buffer_size_; ++sample) {
        left[sample] = std::isfinite(audio_left[sample]) ? audio_left[sample] : 0.0;
        right[sample] = std::isfinite(audio_right[sample]) ? audio_right[sample] : 0.0;
      }
      return;
    }

    const auto parameter = [this](Inputs index, float minimum, float maximum, float fallback) {
      return boundedChorusValue(input(static_cast<int>(index))->at(0), minimum, maximum, fallback);
    };

    const float rate = parameter(Inputs::Rate, 0.05f, 10.0f, 0.8f);
    const float depth = parameter(Inputs::Depth, 0.0f, 1.0f, 0.25f);
    const float centre_delay = parameter(Inputs::Delay, 1.0f, 100.0f, 8.0f);
    const float excursion = std::min(10.0f * depth, centre_delay - 1.0f);
    const float samples_per_ms = static_cast<float>(sample_rate_) * 0.001f;
    const bool on = parameter(Inputs::On, 0.0f, 1.0f, 0.0f) >= 0.5f;

    state_->mix.setTargetValue(on ? parameter(Inputs::Mix, 0.0f, 1.0f, 0.5f) : 0.0f);
    state_->feedback.setTargetValue(parameter(Inputs::Feedback, -0.95f, 0.95f, 0.0f));
    state_->width.setTargetValue(parameter(Inputs::StereoWidth, 0.0f, 1.0f, 1.0f));
    state_->left_lfo.setFrequency(rate);
    state_->right_lfo.setFrequency(rate);

    for (int sample = 0; sample < buffer_size_; ++sample) {
      const float dry_left = std::isfinite(audio_left[sample]) ? static_cast<float>(audio_left[sample]) : 0.0f;
      const float dry_right = std::isfinite(audio_right[sample]) ? static_cast<float>(audio_right[sample]) : 0.0f;
      const float feedback = state_->feedback.getNextValue();

      const float left_delay = (centre_delay + excursion * state_->left_lfo.processSample(0.0f)) * samples_per_ms;
      const float right_delay = (centre_delay + excursion * state_->right_lfo.processSample(0.0f)) * samples_per_ms;

      float fb_left = state_->feedback_highpass.processSample(0, state_->last_left);
      fb_left = state_->feedback_lowpass.processSample(0, fb_left);

      float fb_right = state_->feedback_highpass.processSample(1, state_->last_right);
      fb_right = state_->feedback_lowpass.processSample(1, fb_right);

      const float left_input = dry_left + feedback * fb_left;
      const float right_input = dry_right + feedback * fb_right;

      state_->delay.pushSample(0, std::isfinite(left_input) ? left_input : 0.0f);
      state_->delay.pushSample(1, std::isfinite(right_input) ? right_input : 0.0f);

      state_->last_left = state_->delay.popSample(0, left_delay);
      state_->last_right = state_->delay.popSample(1, right_delay);

      if (!std::isfinite(state_->last_left) || !std::isfinite(state_->last_right)) {
        state_->delay.reset();
        state_->feedback_highpass.reset();
        state_->feedback_lowpass.reset();
        state_->last_left = 0.0f;
        state_->last_right = 0.0f;
      }

      const float wet_mid = 0.5f * (state_->last_left + state_->last_right);
      const float wet_side = 0.5f * (state_->last_left - state_->last_right) * state_->width.getNextValue();
      const float mix = state_->mix.getNextValue();

      const float result_left = dry_left + mix * (wet_mid + wet_side - dry_left);
      const float result_right = dry_right + mix * (wet_mid - wet_side - dry_right);

      left[sample] = static_cast<double>(std::isfinite(result_left) ? result_left : dry_left);
      right[sample] = static_cast<double>(std::isfinite(result_right) ? result_right : dry_right);
    }
  }
} // namespace mopo
