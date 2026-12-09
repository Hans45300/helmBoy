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

/**
 * @file arpeggiator.cpp
 * @brief Implementation of an arpeggiator that schedules note on/off events
 * for a NoteHandler.
 */

#include "arpeggiator.h"
#include "utils.h"

#include <algorithm>
#include <cstdlib>
#include <ranges>

namespace mopo {

  namespace {
    constexpr double kMinVoiceTime = 0.01;
  } // namespace

  Arpeggiator::Arpeggiator(NoteHandler* note_handler)
      : Processor(static_cast<int>(Inputs::NumInputs), 1),
        note_handler_(note_handler),
        sustain_(false),
        phase_(1.0),
        note_index_(-1),
        current_octave_(0),
        octave_up_(true),
        last_played_note_(-1.0) {
    MOPO_ASSERT(note_handler);
    pressed_notes_.reserve(MIDI_SIZE);
    sustained_notes_.reserve(MIDI_SIZE);
    active_notes_.reserve(MIDI_SIZE);
    as_played_.reserve(MIDI_SIZE);
    ascending_.reserve(MIDI_SIZE);
    decending_.reserve(MIDI_SIZE);
  }

  void Arpeggiator::process() {
    if (input(static_cast<int>(Inputs::On))->at(0) == 0.0)
      return;

    double frequency = input(static_cast<int>(Inputs::Frequency))->at(0);
    if (frequency <= 0.0 || sample_rate_ <= 0.0)
      return;

    // Si aucune note n'est active ni en cours de lecture, on garde l'arpégiateur armé à 1.0
    if (getNumNotes() == 0 && last_played_note_ < 0.0) {
      phase_ = 1.0;
      trigger_offset_ = -1;
      return;
    }

    double min_gate = (kMinVoiceTime + VOICE_KILL_TIME) * frequency;
    double gate = utils::interpolate(min_gate, 1.0, input(static_cast<int>(Inputs::Gate))->at(0));

    double delta_phase = frequency / sample_rate_;

    // Déclenchement immédiat à l'échantillon exact du MIDI noteOn pour la première note
    if (trigger_offset_ >= 0 && getNumNotes() > 0) {
      int offset = utils::iclamp(trigger_offset_, 0, buffer_size_ - 1);
      trigger_offset_ = -1;

      if (last_played_note_ >= 0.0) {
        note_handler_->noteOff(last_played_note_, offset);
        last_played_note_ = -1.0;
      }

      std::pair<double, double> note = getNextNote();
      note_handler_->noteOn(note.first, note.second, offset);
      last_played_note_ = note.first;
      phase_ = (buffer_size_ - offset) * delta_phase;

      // Vérifie si le gate se termine déjà dans ce même bloc
      if (phase_ >= gate && last_played_note_ >= 0.0) {
        int off_offset = utils::iclamp(offset + static_cast<int>(gate / delta_phase), offset, buffer_size_ - 1);
        note_handler_->noteOff(last_played_note_, off_offset);
        last_played_note_ = -1.0;
      }
      return;
    }

    double new_phase = phase_ + buffer_size_ * delta_phase;

    // If we're past the gate phase and we're playing a note, turn it off.
    if (new_phase >= gate && last_played_note_ >= 0.0) {
      int offset = utils::iclamp(static_cast<int>((gate - phase_) / delta_phase), 0, buffer_size_ - 1);
      note_handler_->noteOff(last_played_note_, offset);
      last_played_note_ = -1.0;
    }

    // Check if it's time to play the next note.
    if (getNumNotes() > 0 && new_phase >= 1.0) {
      int offset = utils::iclamp(static_cast<int>((1.0 - phase_) / delta_phase), 0, buffer_size_ - 1);
      std::pair<double, double> note = getNextNote();
      note_handler_->noteOn(note.first, note.second, offset);
      last_played_note_ = note.first;
      phase_ = new_phase - 1.0;
    }
    else {
      phase_ = new_phase;
    }
  }

  std::pair<double, double> Arpeggiator::getNextNote() {
    MOPO_ASSERT(!active_notes_.empty());
    if (active_notes_.empty())
      return { 0.0, 0.0 };

    int octaves = utils::imax(1, static_cast<int>(input(static_cast<int>(Inputs::Octaves))->at(0)));
    Pattern type = static_cast<Pattern>(static_cast<int>(input(static_cast<int>(Inputs::Pattern))->at(0)));
    std::vector<double>* pattern = &as_played_;

    note_index_++;

    switch (type) {
      case Pattern::Up:
        pattern = &ascending_;
        octave_up_ = true;
        break;
      case Pattern::Down:
        pattern = &decending_;
        octave_up_ = false;
        break;
      case Pattern::Random:
        pattern = &ascending_;
        note_index_ = std::rand() % static_cast<int>(ascending_.size());
        current_octave_ = std::rand() % octaves;
        break;
      case Pattern::UpDown:
        if (note_index_ >= static_cast<int>(ascending_.size()) - 1) {
          if ((current_octave_ == 0 && !octave_up_) ||
              (current_octave_ >= octaves - 1 && octave_up_)) {
            note_index_ = 0;
            octave_up_ = !octave_up_;
          }
        }
        pattern = octave_up_ ? &ascending_ : &decending_;
        break;
      case Pattern::AsPlayed:
        pattern = &as_played_;
        break;
      default:
        break;
    }

    if (note_index_ >= static_cast<int>(pattern->size())) {
      note_index_ = 0;
      if (octave_up_)
        current_octave_ = (current_octave_ + 1) % octaves;
      else
        current_octave_ = (current_octave_ + octaves - 1) % octaves;
    }

    double base_note = pattern->at(note_index_);
    double note = base_note + mopo::NOTES_PER_OCTAVE * current_octave_;
    const auto active = std::find_if(active_notes_.begin(), active_notes_.end(),
      [base_note](const auto& entry) { return entry.first == base_note; });
    MOPO_ASSERT(active != active_notes_.end());
    double velocity = active != active_notes_.end() ? active->second : 0.0;
    return { note, velocity };
  }

  CircularQueue<double>& Arpeggiator::getPressedNotes() {
    return pressed_notes_;
  }

  void Arpeggiator::addNoteToPatterns(double note) {
    as_played_.push_back(note);
    ascending_.push_back(note);
    std::ranges::sort(ascending_);
    decending_.push_back(note);
    std::ranges::sort(decending_, std::greater<>());
  }

  void Arpeggiator::removeNoteFromPatterns(double note) {
    std::erase(as_played_, note);
    std::erase(ascending_, note);
    std::erase(decending_, note);
  }

  void Arpeggiator::removeActiveNote(double note) {
    std::erase_if(active_notes_, [note](const auto& entry) { return entry.first == note; });
    removeNoteFromPatterns(note);
  }

  void Arpeggiator::sustainOn() {
    sustain_ = true;
  }

  void Arpeggiator::sustainOff() {
    sustain_ = false;
    for (const auto& note : sustained_notes_) {
      if (pressed_notes_.count(note) == 0)
        removeActiveNote(note);
    }
    sustained_notes_.clear();
  }

  void Arpeggiator::allNotesOff(int sample) {
    active_notes_.clear();
    pressed_notes_.clear();
    sustained_notes_.clear();
    ascending_.clear();
    decending_.clear();
    as_played_.clear();
    last_played_note_ = -1.0;
    phase_ = 1.0;
    trigger_offset_ = -1;
    note_handler_->allNotesOff(sample);
  }

  void Arpeggiator::resetState() {
    active_notes_.clear();
    pressed_notes_.clear();
    sustained_notes_.clear();
    ascending_.clear();
    decending_.clear();
    as_played_.clear();
    sustain_ = false;
    phase_ = 1.0;
    trigger_offset_ = -1;
    note_index_ = -1;
    current_octave_ = 0;
    octave_up_ = true;
    last_played_note_ = -1.0;
    output()->clearTrigger();
    output()->clearBuffer();
  }

  void Arpeggiator::noteOn(double note, double velocity, int sample, int channel) {
    (void) sample;
    (void) channel;

    // Si la note était déjà soutenue, on met simplement à jour sa vélocité et on la re-presse
    auto existing = std::find_if(active_notes_.begin(), active_notes_.end(),
                                 [note](const auto& entry) { return entry.first == note; });
    if (existing != active_notes_.end()) {
      existing->second = velocity;
      if (pressed_notes_.count(note) == 0)
        pressed_notes_.push_back(note);
      sustained_notes_.removeAll(note);
      return;
    }

    if (active_notes_.empty()) {
      note_index_ = -1;
      current_octave_ = 0;
      phase_ = 1.0;
      trigger_offset_ = sample;
    }

    active_notes_.emplace_back(note, velocity);
    pressed_notes_.push_back(note);
    addNoteToPatterns(note);
  }

  VoiceEvent Arpeggiator::noteOff(double note, int sample) {
    (void) sample;

    if (pressed_notes_.count(note) == 0)
      return kVoiceOff;

    pressed_notes_.removeAll(note);

    if (sustain_) {
      if (sustained_notes_.count(note) == 0)
        sustained_notes_.push_back(note);
    }
    else {
      removeActiveNote(note);
    }

    return kVoiceOff;
  }
} // namespace mopo
