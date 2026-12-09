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

#include "processor_router.h"
#include "feedback.h"

#include <algorithm>
#include <ranges>
#include <vector>

namespace mopo {

  ProcessorRouter::ProcessorRouter(int num_inputs, int num_outputs) :
      Processor(num_inputs, num_outputs),
      global_order_(new std::vector<const Processor*>()),
      global_feedback_order_(new std::vector<const Feedback*>()),
      global_changes_(new int(0)),
      local_changes_(0) {
  }

  ProcessorRouter::ProcessorRouter(const ProcessorRouter& original) :
      Processor(original),
      global_order_(original.global_order_),
      global_feedback_order_(original.global_feedback_order_),
      global_changes_(original.global_changes_),
      local_changes_(original.local_changes_) {
    const std::size_t num_processors = global_order_->size();
    local_order_.assign(num_processors, nullptr);
    enabled_processors_.reserve(num_processors);

    for (std::size_t i = 0; i < num_processors; ++i) {
      const Processor* next = (*global_order_)[i];
      Processor* clone = next->clone();
      local_order_[i] = clone;
      processors_[next] = clone;
    }

    const std::size_t num_feedbacks = global_feedback_order_->size();
    local_feedback_order_.assign(num_feedbacks, nullptr);

    for (std::size_t i = 0; i < num_feedbacks; ++i) {
      const Feedback* next = (*global_feedback_order_)[i];
      Feedback* clone = new Feedback(*next);
      local_feedback_order_[i] = clone;
      feedback_processors_[next] = clone;
    }
  }

  ProcessorRouter::~ProcessorRouter() {
    for (auto* processor : local_order_)
      delete processor;
    for (auto* feedback : local_feedback_order_)
      delete feedback;

    for (auto* processor : idle_processors_) {
      if (processor) {
        processor->destroy();
        delete processor;
      }
    }
  }

  void ProcessorRouter::process() {
    updateAllProcessors();

    // First make sure all the Feedback loops are ready to be read.
    const std::size_t num_feedbacks = local_feedback_order_.size();
    for (std::size_t i = 0; i < num_feedbacks; ++i)
      local_feedback_order_[i]->refreshOutput();

    // Reuse pre-allocated member vector to avoid real-time heap allocations.
    enabled_processors_.clear();
    for (auto* proc : local_order_) {
      if (proc && proc->enabled())
        enabled_processors_.push_back(proc);
    }
    mopo::utils::processAllPtr(enabled_processors_);

    // Store the outputs into the Feedback objects for next time.
    for (std::size_t i = 0; i < num_feedbacks; ++i) {
      if ((*global_feedback_order_)[i]->enabled())
        local_feedback_order_[i]->process();
    }
  }

  void ProcessorRouter::resetState() {
    for (auto* processor : local_order_) {
      if (processor != nullptr)
        processor->resetState();
    }
    for (auto* processor : idle_processors_) {
      if (processor != nullptr)
        processor->resetState();
    }
    for (auto* feedback : local_feedback_order_) {
      if (feedback != nullptr)
        feedback->resetState();
    }
  }

  void ProcessorRouter::destroy() {
    for (Processor* processor : local_order_) {
      if (processor)
        processor->destroy();
    }

    delete global_order_;
    global_order_ = nullptr;

    delete global_feedback_order_;
    global_feedback_order_ = nullptr;

    delete global_changes_;
    global_changes_ = nullptr;

    Processor::destroy();
  }

  void ProcessorRouter::setSampleRate(int sample_rate) {
    Processor::setSampleRate(sample_rate);
    updateAllProcessors();

    for (auto* processor : local_order_)
      processor->setSampleRate(sample_rate);

    for (auto* feedback : local_feedback_order_)
      feedback->setSampleRate(sample_rate);
  }

  void ProcessorRouter::setBufferSize(int buffer_size) {
    Processor::setBufferSize(buffer_size);
    updateAllProcessors();

    for (auto* processor : local_order_)
      processor->setBufferSize(buffer_size);

    for (auto* feedback : local_feedback_order_)
      feedback->setBufferSize(buffer_size);
  }

  void ProcessorRouter::addProcessor(Processor* processor) {
    MOPO_ASSERT(processor);
    MOPO_ASSERT(processor->router() == nullptr || processor->router() == this);
    (*global_changes_)++;
    local_changes_++;

    processor->router(this);
    processor->setBufferSize(getBufferSize());
    global_order_->push_back(processor);
    processors_[processor] = processor;
    local_order_.push_back(processor);
    enabled_processors_.reserve(local_order_.size());

    for (int i = 0; i < processor->numInputs(); ++i)
      connect(processor, processor->input(static_cast<unsigned int>(i))->source, i);
  }

  void ProcessorRouter::addIdleProcessor(Processor* processor) {
    idle_processors_.push_back(processor);
  }

  void ProcessorRouter::removeProcessor(const Processor* processor) {
    if (!processor)
      return;

    for (int i = 0; i < processor->numInputs(); ++i)
      disconnect(processor, processor->input(static_cast<unsigned int>(i))->source);

    MOPO_ASSERT(processor->router() == this);
    (*global_changes_)++;
    local_changes_++;

    auto pos = std::ranges::find(*global_order_, processor);
    MOPO_ASSERT(pos != global_order_->end());
    global_order_->erase(pos);

    auto local_pos = std::ranges::find(local_order_, processor);
    MOPO_ASSERT(local_pos != local_order_.end());
    local_order_.erase(local_pos);

    processors_.erase(processor);
  }

  void ProcessorRouter::connect(Processor* destination,
                                const Output* source, int index) {
    if (!destination || !source || !source->owner)
      return;

    if (isDownstream(destination, source->owner)) {
      // We are introducing a cycle so insert a Feedback node.
      Feedback* feedback = nullptr;
      if (source->owner->isControlRate() || destination->isControlRate())
        feedback = new cr::Feedback();
      else
        feedback = new Feedback();

      feedback->plug(source);
      destination->plug(feedback, static_cast<unsigned int>(index));
      addFeedback(feedback);
    }
    else {
      // Not introducing a cycle so just make sure _destination_ is in order.
      reorder(destination);
    }
  }

  void ProcessorRouter::disconnect(const Processor* destination,
                                   const Output* source) {
    if (!destination || !source || !source->owner)
      return;

    if (isDownstream(destination, source->owner)) {
      // We are fine unless there is a cycle and need to delete a Feedback node.
      for (int i = 0; i < destination->numInputs(); ++i) {
        Input* in = destination->input(static_cast<unsigned int>(i));
        if (!in || !in->source)
          continue;

        const Processor* owner = in->source->owner;
        auto it = feedback_processors_.find(owner);
        if (it != feedback_processors_.end()) {
          Feedback* feedback = it->second;
          if (feedback->input()->source == source)
            removeFeedback(feedback);
          in->source = &Processor::null_source_;
        }
      }
    }
  }

  void ProcessorRouter::reorder(Processor* processor) {
    (*global_changes_)++;
    local_changes_++;

    // Get all the dependencies inside this router.
    std::set<const Processor*> dependencies = getDependencies(processor);

    // Stably reorder putting dependencies first.
    std::vector<const Processor*> new_order;
    new_order.reserve(global_order_->size());
    const std::size_t num_processors = global_order_->size();

    // First put the dependencies.
    for (std::size_t i = 0; i < num_processors; ++i) {
      const Processor* candidate = (*global_order_)[i];
      if (candidate != processor && dependencies.find(candidate) != dependencies.end())
        new_order.push_back(candidate);
    }

    // Then the processor if it is in this router.
    if (processors_.find(processor) != processors_.end())
      new_order.push_back(processor);

    // Then the remaining processors.
    for (std::size_t i = 0; i < num_processors; ++i) {
      const Processor* candidate = (*global_order_)[i];
      if (candidate != processor && dependencies.find(candidate) == dependencies.end())
        new_order.push_back(candidate);
    }

    MOPO_ASSERT(new_order.size() == processors_.size());
    (*global_order_) = std::move(new_order);

    // Make sure our parent is ordered as well.
    if (router_)
      router_->reorder(processor);
  }

  bool ProcessorRouter::isDownstream(const Processor* first,
                                     const Processor* second) const {
    if (!first || !second)
      return false;

    std::set<const Processor*> dependencies = getDependencies(second);
    return dependencies.find(first) != dependencies.end();
  }

  bool ProcessorRouter::areOrdered(const Processor* first,
                                   const Processor* second) const {
    const Processor* first_context = getContext(first);
    const Processor* second_context = getContext(second);

    if (first_context && second_context) {
      const std::size_t num_processors = global_order_->size();
      for (std::size_t i = 0; i < num_processors; ++i) {
        if ((*global_order_)[i] == first_context)
          return true;
        else if ((*global_order_)[i] == second_context)
          return false;
      }
    }
    else if (router_)
      return router_->areOrdered(first, second);

    return true;
  }

  bool ProcessorRouter::isPolyphonic(const Processor*) const {
    if (router_)
      return router_->isPolyphonic(this);
    return false;
  }

  ProcessorRouter* ProcessorRouter::getMonoRouter() {
    if (isPolyphonic(this))
      return router_->getMonoRouter();
    return this;
  }

  ProcessorRouter* ProcessorRouter::getPolyRouter() {
    return this;
  }

  void ProcessorRouter::addFeedback(Feedback* feedback) {
    feedback->router(this);
    global_feedback_order_->push_back(feedback);
    local_feedback_order_.push_back(feedback);
    feedback_processors_[feedback] = feedback;
  }

  void ProcessorRouter::removeFeedback(Feedback* feedback) {
    auto pos = std::ranges::find(*global_feedback_order_, feedback);
    MOPO_ASSERT(pos != global_feedback_order_->end());
    global_feedback_order_->erase(pos);

    auto local_pos = std::ranges::find(local_feedback_order_, feedback);
    MOPO_ASSERT(local_pos != local_feedback_order_.end());
    local_feedback_order_.erase(local_pos);

    feedback_processors_.erase(feedback);
  }

  void ProcessorRouter::updateAllProcessors() {
    if (local_changes_ == *global_changes_)
      return;

    const std::size_t num_processors = global_order_->size();
    local_order_.assign(num_processors, nullptr);
    enabled_processors_.reserve(num_processors);

    for (std::size_t i = 0; i < num_processors; ++i) {
      const auto* next = (*global_order_)[i];
      if (processors_.count(next) == 0)
        processors_[next] = next->clone();
      local_order_[i] = processors_[next];
    }

    const std::size_t num_feedbacks = global_feedback_order_->size();
    local_feedback_order_.assign(num_feedbacks, nullptr);

    for (std::size_t i = 0; i < num_feedbacks; ++i) {
      const auto* next = (*global_feedback_order_)[i];
      if (feedback_processors_.count(next) == 0)
        feedback_processors_[next] = new Feedback(*next);
      local_feedback_order_[i] = feedback_processors_[next];
    }

    local_changes_ = *global_changes_;
  }

  const Processor* ProcessorRouter::getContext(const Processor* processor) const {
    const Processor* context = processor;
    while (context && processors_.find(context) == processors_.end())
      context = context->router();

    return context;
  }

  std::set<const Processor*> ProcessorRouter::getDependencies(
      const Processor* processor) const {
    std::vector<const Processor*> inputs;
    std::set<const Processor*> visited;
    std::set<const Processor*> dependencies;
    const Processor* context = getContext(processor);

    inputs.push_back(processor);
    for (std::size_t i = 0; i < inputs.size(); ++i) {
      const Processor* dependency = getContext(inputs[i]);

      if (dependency) {
        dependencies.insert(dependency);

        for (int j = 0; j < inputs[i]->numInputs(); ++j) {
          const Input* input = inputs[i]->input(static_cast<unsigned int>(j));
          if (input && input->source && input->source->owner &&
              visited.find(input->source->owner) == visited.end()) {
            inputs.push_back(input->source->owner);
            visited.insert(input->source->owner);
          }
        }
      }
    }

    dependencies.erase(context);
    return dependencies;
  }
} // namespace mopo
