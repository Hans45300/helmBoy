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

#include "processor.h"
#include "processor_router.h"
#include <iostream>

namespace mopo {

  const Output Processor::null_source_;

  Processor::Processor(int num_inputs, int num_outputs, bool control_rate) :
      sample_rate_(DEFAULT_SAMPLE_RATE),
      buffer_size_(DEFAULT_BUFFER_SIZE),
      samples_to_process_(DEFAULT_BUFFER_SIZE),
      control_rate_(control_rate),
      enabled_(new bool(true)),
      inputs_(new std::vector<Input*>()),
      outputs_(new std::vector<Output*>()),
      router_(nullptr) {

    setControlRate(control_rate);
    for (int i = 0; i < num_inputs; ++i)
      addInput();

    for (int i = 0; i < num_outputs; ++i)
      addOutput();
  }

  void Processor::destroy() {
    for (auto* input : owned_inputs_)
      delete input;
    owned_inputs_.clear();

    for (auto* output : owned_outputs_)
      delete output;
    owned_outputs_.clear();

    delete inputs_;
    inputs_ = nullptr;

    delete outputs_;
    outputs_ = nullptr;

    delete enabled_;
    enabled_ = nullptr;
  }

  bool Processor::inputMatchesBufferSize(int input) {
    if (input < 0 || static_cast<std::size_t>(input) >= inputs_->size())
      return false;

    const Input* in = (*inputs_)[static_cast<std::size_t>(input)];
    if (!in || !in->source)
      return false;

    return in->source->buffer_size == 1 ||
           in->source->buffer_size >= buffer_size_;
  }

  bool Processor::isPolyphonic() const {
    if (router_)
      return router_->isPolyphonic(this);
    return false;
  }

  void Processor::plug(const Output* source) {
    plug(source, 0);
  }

  void Processor::plug(const Output* source, unsigned int input_index) {
    MOPO_ASSERT(input_index < inputs_->size());
    MOPO_ASSERT(source);
    MOPO_ASSERT((*inputs_)[input_index]);

    (*inputs_)[input_index]->source = source;

    if (router_)
      router_->connect(this, source, static_cast<int>(input_index));
  }

  void Processor::plug(const Processor* source) {
    plug(source, 0);
  }

  void Processor::plug(const Processor* source, unsigned int input_index) {
    MOPO_ASSERT(source);
    plug(source->output(), input_index);
  }

  void Processor::plugNext(const Output* source) {
    for (std::size_t i = 0; i < inputs_->size(); ++i) {
      Input* input = (*inputs_)[i];
      if (input && input->source == &Processor::null_source_) {
        plug(source, static_cast<unsigned int>(i));
        return;
      }
    }

    // If there are no empty inputs, create another.
    Input* input = new Input();
    owned_inputs_.push_back(input);
    input->source = source;
    registerInput(input);
  }

  void Processor::plugNext(const Processor* source) {
    MOPO_ASSERT(source);
    plugNext(source->output());
  }

  int Processor::connectedInputs() {
    int count = 0;
    for (const auto* input : *inputs_) {
      if (input && input->source && input->source != &Processor::null_source_)
        ++count;
    }
    return count;
  }

  void Processor::unplugIndex(unsigned int input_index) {
    if (input_index < inputs_->size() && (*inputs_)[input_index])
      (*inputs_)[input_index]->source = &Processor::null_source_;
  }

  void Processor::unplug(const Output* source) {
    if (router_)
      router_->disconnect(this, source);

    for (auto* input : *inputs_) {
      if (input && input->source == source)
        input->source = &Processor::null_source_;
    }
  }

  void Processor::unplug(const Processor* source) {
    if (!source)
      return;

    if (router_) {
      for (int i = 0; i < source->numOutputs(); ++i)
        router_->disconnect(this, source->output(static_cast<unsigned int>(i)));
    }
    for (auto* input : *inputs_) {
      if (input && input->source && input->source->owner == source)
        input->source = &Processor::null_source_;
    }
  }

  ProcessorRouter* Processor::getTopLevelRouter() const {
    ProcessorRouter* top_level = nullptr;
    ProcessorRouter* current_level = router_;

    while (current_level) {
      top_level = current_level;
      current_level = current_level->router();
    }
    return top_level;
  }

  void Processor::registerInput(Input* input) {
    inputs_->push_back(input);

    if (router_ && input && input->source != &Processor::null_source_)
      router_->connect(this, input->source, static_cast<int>(inputs_->size()) - 1);
  }

  Output* Processor::registerOutput(Output* output) {
    outputs_->push_back(output);
    return output;
  }

  void Processor::registerInput(Input* input, int index) {
    MOPO_ASSERT(index >= 0);
    if (index < 0)
      return;

    const std::size_t target_index = static_cast<std::size_t>(index);
    while (inputs_->size() <= target_index)
      inputs_->push_back(nullptr);

    (*inputs_)[target_index] = input;

    if (router_ && input && input->source != &Processor::null_source_)
      router_->connect(this, input->source, index);
  }

  Output* Processor::registerOutput(Output* output, int index) {
    MOPO_ASSERT(index >= 0);
    if (index < 0)
      return output;

    const std::size_t target_index = static_cast<std::size_t>(index);
    while (outputs_->size() <= target_index)
      outputs_->push_back(nullptr);

    (*outputs_)[target_index] = output;
    return output;
  }

  Output* Processor::addOutput() {
    Output* output = nullptr;
    if (control_rate_)
      output = new cr::Output();
    else
      output = new Output();

    owned_outputs_.push_back(output);

    // All outputs are owned by this Processor.
    output->owner = this;
    registerOutput(output);
    return output;
  }

  Input* Processor::addInput() {
    Input* input = new Input();
    owned_inputs_.push_back(input);

    // All inputs start off with null input.
    input->source = &Processor::null_source_;
    registerInput(input);
    return input;
  }
} // namespace mopo
