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
 * @file arpeggiator.h
 * @brief Arpégiateur connecté à un `NoteHandler` pour émettre des notes ordonnées.
 */

#pragma once

#include "circular_queue.h"
#include "note_handler.h"
#include "processor.h"
#include "value.h"

#include <utility>
#include <vector>

namespace mopo {

  class Arpeggiator : public Processor, public NoteHandler {
    public:
      /// Motifs d'arpégiateur
      enum class Pattern {
        Up,
        Down,
        UpDown,
        AsPlayed,
        Random,
        NumTypes
      };

      /// Entrées de l'arpégiateur
      enum class Inputs {
        Frequency,
        Gate,
        Pattern,
        Octaves,
        On,
        NumInputs
      };

      /**
       * @brief Constructeur.
       * @param note_handler Pointeur vers le `NoteHandler` utilisé pour émettre les notes.
       */
      explicit Arpeggiator(NoteHandler* note_handler);

      Processor* clone() const override {
        MOPO_ASSERT(false);
        return nullptr;
      }

      /**
       * @brief Traite l'arpégiateur sur le bloc courant et émet les notes.
       */
      void process() override;

      /**
       * @brief Retourne le nombre de notes actuellement actives dans l'arpégiateur.
       */
      [[nodiscard]] int getNumNotes() const { return static_cast<int>(active_notes_.size()); }

      /**
       * @brief Accès à la file circulaire des notes enfoncées.
       */
      [[nodiscard]] CircularQueue<double>& getPressedNotes();

      /**
       * @brief Retourne la prochaine note à jouer (note, vélocité).
       */
      [[nodiscard]] std::pair<double, double> getNextNote();

      void addNoteToPatterns(double note);
      void removeNoteFromPatterns(double note);

      void allNotesOff(int sample = 0) override;
      void resetState() override;
      void noteOn(double note, double velocity = 1,
                  int sample = 0, int channel = 0) override;
      VoiceEvent noteOff(double note, int sample = 0) override;
      void sustainOn();
      void sustainOff();

    private:
      Arpeggiator() : Processor(0, 0), note_handler_(nullptr), sustain_(false),
                      phase_(1.0), note_index_(-1), current_octave_(0),
                      octave_up_(true), last_played_note_(-1.0) { }

      void removeActiveNote(double note);

      NoteHandler* note_handler_;

      bool sustain_;
      double phase_;
      int note_index_;
      int current_octave_;
      int trigger_offset_ = -1;
      bool octave_up_;
      double last_played_note_;

      std::vector<double> as_played_;
      std::vector<double> ascending_;
      std::vector<double> decending_;

      std::vector<std::pair<double, double>> active_notes_;
      CircularQueue<double> pressed_notes_;
      CircularQueue<double> sustained_notes_;
  };
} // namespace mopo
