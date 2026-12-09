#pragma once

#include "processor.h"
#include <array>
#include <cstdint>

namespace mopo {

  class HaasWidener : public Processor {
    public:
      enum Inputs {
        kAudio,
        kWidth,
        kNumInputs
      };

      enum Outputs {
        kAudioLeft,
        kAudioRight,
        kNumOutputs
      };

      HaasWidener();
      ~HaasWidener() override { }

      Processor* clone() const override { return new HaasWidener(*this); }

      void process() override;
      void reset();
      void resetState() override { reset(); }

    private:
      static constexpr int kMaxBuffer = 8192;
      std::array<double, kMaxBuffer> buffer_ {};
      int write_index_ = 0;
      double lfo_phase_ = 0.0;
      double smoothed_delay_ = 1.0;
      double lp_state_ = 0.0;
      uint32_t rng_state_ = 0x12345678u;
      double random_drift_ = 0.0;
  };
} // namespace mopo
