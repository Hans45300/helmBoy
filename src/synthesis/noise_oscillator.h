#pragma once
#ifndef NOISE_OSCILLATOR_H
#define NOISE_OSCILLATOR_H

#include "mopo.h"

namespace mopo {

  constexpr double NOISE_CONSTANT = 9.19191919191919191919191919191919191919191919;
  constexpr int NOISE_INT_CONSTANT = static_cast<int>(NOISE_CONSTANT);

  class NoiseOscillator : public Processor {
    public:
      enum Inputs {
        kReset,
        kAmplitude,
        kColor,
        kRate,
        kDensity,
        kResonance, // [0.0, 1.0] : 0.0 = filtre plat, > 0 = résonance du filtre de coloration
        kDrive,     // [0.0, 1.0] : 0.0 = pur, > 0 = saturation analogique compensée
        kNumInputs
      };

      NoiseOscillator();

      virtual void process();
      virtual Processor* clone() const { return new NoiseOscillator(*this); }
      void setSampleRate(int sample_rate) override;

    protected:
      [[nodiscard]] double colorSample(double white, double lowpass, double bandpass,
                                       double color, double resonance,
                                       double brown_gain, double violet_gain) const;

      inline double nextUniformRandom() {
        current_noise_value_ *= current_noise_value_;
        current_noise_value_ = current_noise_value_ - floor(current_noise_value_);
        const double u = current_noise_value_;
        current_noise_value_ += NOISE_INT_CONSTANT;
        return u;
      }

      inline double nextWhiteSample() {
        return 2.0 * nextUniformRandom() - 1.0;
      }

      void resetColorFilter();

      double current_noise_value_ = NOISE_CONSTANT;
      double color_filter_state_ = 0.0;
      double color_bandpass_state_ = 0.0;
      double color_filter_coefficient_ = 0.0;
      double current_color_ = 0.5;
      double target_color_ = 0.5;
      int color_smoothing_remaining_ = 0;
      int color_smoothing_samples_ = 1;

      double rate_phase_ = 1.0;
      double held_white_sample_ = 0.0;
  };
} // namespace mopo

#endif // NOISE_OSCILLATOR_H
