#include "stereo_balance.h"
#include "utils.h"

#include <algorithm>
#include <cmath>

namespace mopo {

  StereoBalance::StereoBalance()
      : Processor(static_cast<int>(Inputs::NumInputs),
                  static_cast<int>(Outputs::NumOutputs)) { }

  void StereoBalance::process() {
    if (buffer_size_ <= 0)
      return;

    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::AudioLeft)));
    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::AudioRight)));
    MOPO_ASSERT(inputMatchesBufferSize(static_cast<int>(Inputs::Pan)));

    const double* left = input(static_cast<int>(Inputs::AudioLeft))->source->buffer;
    const double* right = input(static_cast<int>(Inputs::AudioRight))->source->buffer;
    const double* pan = input(static_cast<int>(Inputs::Pan))->source->buffer;
    double* out_left = output(static_cast<int>(Outputs::Left))->buffer;
    double* out_right = output(static_cast<int>(Outputs::Right))->buffer;

    VECTORIZE_LOOP
    for (int sample = 0; sample < buffer_size_; ++sample) {
      const double raw_pan = pan[sample];
      const double position = std::isfinite(raw_pan)
          ? std::clamp(raw_pan, -1.0, 1.0)
          : 0.0;
      const double left_gain = position > 0.0 ? 1.0 - position : 1.0;
      const double right_gain = position < 0.0 ? 1.0 + position : 1.0;
      out_left[sample] = left[sample] * left_gain;
      out_right[sample] = right[sample] * right_gain;
    }
  }

} // namespace mopo
