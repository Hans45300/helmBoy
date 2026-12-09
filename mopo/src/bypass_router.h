#pragma once
#ifndef BYPASS_ROUTER_H
#define BYPASS_ROUTER_H

#include "processor_router.h"

/**
 * @file bypass_router.h
 * @brief Simple router with a bypass option controlled by an "On" input.
 *
 * Routes or bypasses the audio signal depending on the state of a control input.
 */

namespace mopo {

  /**
   * @brief Router with bypass capability based on the "On" control input.
   */
  class BypassRouter : public ProcessorRouter {
    public:
      enum class Inputs {
        Audio,
        On,
        AudioRight,
        NumInputs
      };

      /**
       * @brief Construct a bypass router.
       * @param num_inputs Number of input channels (minimum 2: Audio and On).
       * @param num_outputs Number of output channels.
       */
      BypassRouter(int num_inputs = static_cast<int>(Inputs::NumInputs), int num_outputs = 0);

      /** @brief Clone the bypass router. */
      [[nodiscard]] Processor* clone() const override {
        return new BypassRouter(*this);
      }

      /**
       * @brief Route or bypass the audio signal based on the `On` input.
       *
       * If `On` is non-zero, the signal is processed through the internal chain.
       * Otherwise, the input audio is copied directly to the outputs.
       */
      void process() override;
  };
} // namespace mopo

#endif // BYPASS_ROUTER_H
