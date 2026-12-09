/* Copyright 2025 Marc Scheffer
 *
 * mopo is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This work is based on bepzi's Helm project, <https://github.com>,
 * itself based on Matt Tytel's Helm <https://tytel.org>
 *
 * mopo is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with mopo.  If not, see <http://gnu.org>.
 */

#pragma once
/**
 * @file processor.h
 * @brief Definition of the `Processor` class and input/output ports.
 */
#ifndef PROCESSOR_H
#define PROCESSOR_H

#include "common.h"

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

namespace mopo {

  class Processor;
  class ProcessorRouter;

  // An output port from the Processor.
  struct Output {
    explicit Output(int size = MAX_BUFFER_SIZE) {
      if (size <= 0)
        size = 1;

      owner = nullptr;
      const std::size_t raw_bytes = static_cast<std::size_t>(size) * sizeof(double);

    #if MOPO_SIMD_AVAILABLE && defined(_MSC_VER)
      // AVX2 requires 32-byte alignment; new[] only guarantees 16-byte on MSVC x64.
      buffer = static_cast<double*>(_aligned_malloc(raw_bytes, 32));
    #elif MOPO_SIMD_AVAILABLE
      // C11/C++17 std::aligned_alloc requires allocation size to be a multiple of alignment (32).
      const std::size_t aligned_bytes = ((raw_bytes + 31) / 32) * 32;
      buffer = static_cast<double*>(std::aligned_alloc(32, aligned_bytes));
    #else
      buffer = new double[static_cast<std::size_t>(size)];
    #endif

      if (buffer == nullptr)
        throw std::bad_alloc();

      buffer_size = size;
      clearBuffer();
      clearTrigger();
    }

    Output(const Output&) = delete;
    Output& operator=(const Output&) = delete;

    virtual ~Output() {
    #if MOPO_SIMD_AVAILABLE && defined(_MSC_VER)
      _aligned_free(buffer);
    #elif MOPO_SIMD_AVAILABLE
      std::free(buffer);
    #else
      delete[] buffer;
    #endif
    }

    void trigger(double value, int offset = 0) {
      triggered = true;
      trigger_offset = offset;
      trigger_value = value;
    }

    void clearTrigger() {
      triggered = false;
      trigger_offset = 0;
      trigger_value = 0.0;
    }

    void clearBuffer() {
      VECTORIZE_LOOP
      for (int i = 0; i < buffer_size; ++i)
        buffer[i] = 0.0;
    }

    double* buffer;
    Processor* owner;

    int buffer_size;
    bool triggered;
    int trigger_offset;
    double trigger_value;
  };

  // An input port to the Processor. You can plug an Output into one of these inputs.
  struct Input {
    Input() : source(nullptr) { }

    const Output* source;

    inline double at(int i) const { return source->buffer[i]; }
    inline const double& operator[](std::size_t i) const {
      return source->buffer[i];
    }
  };

  namespace cr {
    struct Output : public ::mopo::Output {
      Output() : ::mopo::Output(1) { }
    };
  } // namespace cr

  class Processor {
    public:
      /**
       * @brief Construct a Processor.
       * @param num_inputs Number of input ports.
       * @param num_outputs Number of output ports.
       * @param control_rate If true, runs at control rate (buffer size = 1).
       */
      Processor(int num_inputs, int num_outputs, bool control_rate = false);

      virtual ~Processor() = default;

      [[nodiscard]] virtual Processor* clone() const = 0;

      /**
       * @brief Clean up shared memory and free owned ports.
       */
      virtual void destroy();

      /**
       * @brief Main audio/control processing method overridden by subclasses.
       */
      virtual void process() = 0;

      /**
       * @brief Reset persistent DSP state at an audio-block boundary.
       * Implementations must not allocate, lock, block, or access the GUI.
       */
      virtual void resetState() { }

      /**
       * @brief Set the audio sample rate.
       */
      virtual void setSampleRate(int sample_rate) {
        sample_rate_ = sample_rate;
      }

      virtual void setBufferSize(int buffer_size) {
        if (control_rate_)
          buffer_size_ = 1;
        else
          buffer_size_ = buffer_size;
        samples_to_process_ = buffer_size;
      }

      virtual void setControlRate(bool control_rate = true) {
        control_rate_ = control_rate;
        if (control_rate)
          buffer_size_ = 1;
      }

      inline bool enabled() const {
        return *enabled_;
      }

      inline void enable(bool enable) {
        *enabled_ = enable;
      }

      int getSampleRate() const {
        return sample_rate_;
      }

      int getBufferSize() const {
        return buffer_size_;
      }

      int getSamplesToProcess() const {
        return samples_to_process_;
      }

      bool isControlRate() const {
        return control_rate_;
      }

      bool inputMatchesBufferSize(int input = 0);

      virtual bool isPolyphonic() const;

      // Attaches an output to an input in this processor.
      void plug(const Output* source);
      void plug(const Output* source, unsigned int input_index);
      void plug(const Processor* source);
      void plug(const Processor* source, unsigned int input_index);

      // Attaches an output to the first available input in this processor.
      void plugNext(const Output* source);
      void plugNext(const Processor* source);

      // Count how many inputs are connected to processors.
      int connectedInputs();

      // Remove a connection between two processors.
      virtual void unplugIndex(unsigned int input_index);
      virtual void unplug(const Output* source);
      virtual void unplug(const Processor* source);

      // Sets the ProcessorRouter that will own this Processor.
      inline void router(ProcessorRouter* router) { router_ = router; }

      // Returns the ProcessorRouter that owns this Processor.
      inline ProcessorRouter* router() const { return router_; }

      // Returns the top-level ProcessorRouter in the hierarchy.
      ProcessorRouter* getTopLevelRouter() const;

      virtual void registerInput(Input* input, int index);
      virtual Output* registerOutput(Output* output, int index);
      virtual void registerInput(Input* input);
      virtual Output* registerOutput(Output* output);

      inline int numInputs() const { return static_cast<int>(inputs_->size()); }
      inline int numOutputs() const { return static_cast<int>(outputs_->size()); }

      // Input sample access.
      inline double getInputSample(int input, int sample) const {
        return (*inputs_)[static_cast<std::size_t>(input)]->at(sample);
      }

      // Output sample writing.
      inline void writeOutputSample(int output, int sample, double value) {
        (*outputs_)[static_cast<std::size_t>(output)]->buffer[sample] = value;
      }

      // Returns the Input port corresponding to the passed-in index.
      inline Input* input(unsigned int index = 0) const {
        MOPO_ASSERT(index < inputs_->size());
        return (*inputs_)[index];
      }

      // Returns the Output port corresponding to the passed-in index.
      inline Output* output(unsigned int index = 0) const {
        MOPO_ASSERT(index < outputs_->size());
        return (*outputs_)[index];
      }

    protected:
      Output* addOutput();
      Input* addInput();

      int sample_rate_;
      int buffer_size_;
      int samples_to_process_;
      bool control_rate_;
      bool* enabled_;

      std::vector<Input*> owned_inputs_;
      std::vector<Output*> owned_outputs_;

      std::vector<Input*>* inputs_;
      std::vector<Output*>* outputs_;

      ProcessorRouter* router_;

      static const Output null_source_;
  };
} // namespace mopo

#endif // PROCESSOR_H
