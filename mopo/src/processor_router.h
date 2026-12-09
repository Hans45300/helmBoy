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
 * @file processor_router.h
 * @brief Graph management, routing, and topological scheduling of processors.
 */
#ifndef PROCESSOR_ROUTER_H
#define PROCESSOR_ROUTER_H

#include "feedback.h"
#include "processor.h"

#include <map>
#include <set>
#include <vector>

namespace mopo {

  class ProcessorRouter : public Processor {
    public:
      /**
       * @brief Construct a processor router capable of ordering and executing a graph.
       * @param num_inputs Initial number of input ports.
       * @param num_outputs Initial number of output ports.
       */
      ProcessorRouter(int num_inputs = 0, int num_outputs = 0);

      /**
       * @brief Copy constructor (creates a voice clone sharing topology metadata).
       */
      ProcessorRouter(const ProcessorRouter& original);

      /**
       * @brief Destructor.
       */
      virtual ~ProcessorRouter();

      [[nodiscard]] Processor* clone() const override {
        return new ProcessorRouter(*this);
      }

      /**
       * @brief Destroy and clean up shared internal resources of the router.
       */
      void destroy() override;

      /**
       * @brief Execute processing of child processors in topological order.
       */
      void process() override;

      /**
       * @brief Reset child processors and feedback buffers at the current block boundary.
       */
      void resetState() override;

      /**
       * @brief Set the sample rate for all child processors.
       * @param sample_rate Sample rate in Hz.
       */
      void setSampleRate(int sample_rate) override;

      /**
       * @brief Set the buffer size for all child processors.
       * @param buffer_size Buffer size in samples.
       */
      void setBufferSize(int buffer_size) override;

      /**
       * @brief Add a processor to the router graph.
       * @param processor Pointer to the processor to integrate.
       */
      virtual void addProcessor(Processor* processor);

      /**
       * @brief Add an idle processor (managed for lifetime/reset, not processed in main loop).
       */
      virtual void addIdleProcessor(Processor* processor);

      /**
       * @brief Remove a processor from the router and clean up its dependencies.
       * @param processor Pointer to the processor to remove.
       */
      virtual void removeProcessor(const Processor* processor);

      /**
       * @brief Connect a source output to a destination processor input.
       * @param destination Target processor.
       * @param source Source output port.
       * @param index Target input index on destination.
       */
      void connect(Processor* destination, const Output* source, int index);

      /**
       * @brief Disconnect a source output from a destination processor.
       * @param destination Target processor.
       * @param source Source output port to disconnect.
       */
      void disconnect(const Processor* destination, const Output* source);

      /**
       * @brief Check if `second` is downstream of `first` in the graph.
       */
      bool isDownstream(const Processor* first, const Processor* second) const;

      /**
       * @brief Check if two processors have a determined execution order.
       */
      bool areOrdered(const Processor* first, const Processor* second) const;

      /**
       * @brief Check if a processor is polyphonic within this router.
       */
      virtual bool isPolyphonic(const Processor* processor) const;

      /**
       * @brief Return the mono router associated with this hierarchy.
       */
      virtual ProcessorRouter* getMonoRouter();

      /**
       * @brief Return the polyphonic router associated with this hierarchy.
       */
      virtual ProcessorRouter* getPolyRouter();

    protected:
      virtual void addFeedback(Feedback* feedback);
      virtual void removeFeedback(Feedback* feedback);

      void reorder(Processor* processor);
      virtual void updateAllProcessors();

      const Processor* getContext(const Processor* processor) const;
      std::set<const Processor*> getDependencies(const Processor* processor) const;

      std::vector<const Processor*>* global_order_;
      std::vector<Processor*> local_order_;
      std::vector<Processor*> enabled_processors_;
      std::map<const Processor*, Processor*> processors_;
      std::vector<Processor*> idle_processors_;

      std::vector<const Feedback*>* global_feedback_order_;
      std::vector<Feedback*> local_feedback_order_;
      std::map<const Processor*, Feedback*> feedback_processors_;

      int* global_changes_;
      int local_changes_;
  };
} // namespace mopo

#endif // PROCESSOR_ROUTER_H
