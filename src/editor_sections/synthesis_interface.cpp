/* Copyright 2025 Marc Scheffer
 *
 * helmBoy is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 *
 * This work is based on bepzi's Helm project, <https://github.com/bepzi/helm>,
 * itself based on Matt Tytel's Helm <https://tytel.org/helm/>
 *
 * helmBoy is distributedin the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with helmBoy.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "synthesis_interface.h"

#include "colors.h"
#include "fonts.h"
#include "midi_keyboard.h"
#include "modulation_look_and_feel.h"
#include "synth_gui_interface.h"
#include "text_look_and_feel.h"
#include <iomanip>

#define DYNAMIC_WIDTH 220.0f

SynthesisInterface::SynthesisInterface(
    mopo::control_map controls, MidiKeyboardState* keyboard_state) : SynthSection("synthesis") {
  addSubSection((amplitude_envelope_section_ = std::make_unique<EnvelopeSection>("AMPLITUDE ENVELOPE", "amp")).get());
  addSubSection((chorus_section_ = std::make_unique<ChorusSection>("CHORUS")).get());
  addSubSection((delay_section_ = std::make_unique<DelaySection>("DELAY")).get());
  addSubSection((dynamic_section_ = std::make_unique<DynamicSection>("DYNAMICS")).get());
  addSubSection((extra_envelope_section_ = std::make_unique<EnvelopeSection>("MOD ENVELOPE 1", "mod", true)).get());
  addSubSection((mod_envelope_2_section_ = std::make_unique<EnvelopeSection>("MOD ENVELOPE 2", "mod_2", true)).get());
  addSubSection((mod_envelope_3_section_ = std::make_unique<EnvelopeSection>("MOD ENVELOPE 3", "mod_3", true)).get());
  addSubSection((mod_envelope_4_section_ = std::make_unique<EnvelopeSection>("MOD ENVELOPE 4", "mod_4", true)).get());
  addSubSection((extra_mod_section_ = std::make_unique<ExtraModSection>("KEYBOARD MOD")).get());
  addSubSection((feedback_section_ = std::make_unique<FeedbackSection>("FEEDBACK")).get());
  addSubSection((filter_envelope_section_ = std::make_unique<EnvelopeSection>("FILTER ENVELOPE", "fil")).get());
  addSubSection((filter_section_ = std::make_unique<FilterSection>("FILTER")).get());
  addSubSection((formant_section_ = std::make_unique<FormantSection>("FORMANT")).get());
  addSubSection((mono_lfo_1_section_ = std::make_unique<LfoSection>("MONO LFO 1", "mono_lfo_1", true, true)).get());
  addSubSection((mono_lfo_2_section_ = std::make_unique<LfoSection>("MONO LFO 2", "mono_lfo_2", true, true)).get());
  addSubSection((mono_lfo_3_section_ = std::make_unique<LfoSection>("MONO LFO 3", "mono_lfo_3", true, true)).get());
  addSubSection((mono_lfo_4_section_ = std::make_unique<LfoSection>("MONO LFO 4", "mono_lfo_4", true, true)).get());
  addSubSection((mono_lfo_5_section_ = std::make_unique<LfoSection>("MONO LFO 5", "mono_lfo_5", true, true)).get());
  addSubSection((mono_lfo_6_section_ = std::make_unique<LfoSection>("MONO LFO 6", "mono_lfo_6", true, true)).get());

  addAndMakeVisible((keyboard_ = std::make_unique<MidiKeyboard>(*keyboard_state, MidiKeyboardComponent::horizontalKeyboard)).get());
  keyboard_->setWantsKeyboardFocus(false);
  keyboard_->setMouseClickGrabsKeyboardFocus(false);

  addSubSection((mixer_section_ = std::make_unique<MixerSection>("MIXER")).get());
  addSubSection((oscillator_section_ = std::make_unique<OscillatorSection>("OSCILLATORS")).get());
  addSubSection((poly_lfo_1_section_ = std::make_unique<LfoSection>("POLY LFO 1", "poly_lfo_1", false)).get());
  addSubSection((poly_lfo_2_section_ = std::make_unique<LfoSection>("POLY LFO 2", "poly_lfo_2", false)).get());
  addSubSection((reverb_section_ = std::make_unique<ReverbSection>("REVERB")).get());
  addSubSection((distortion_section_ = std::make_unique<DistortionSection>("DISTORTION")).get());
  addSubSection((step_sequencer_section_ = std::make_unique<StepSequencerSection>("STEP SEQUENCER")).get());
  addSubSection((stutter_section_ = std::make_unique<StutterSection>("STUTTER")).get());
  addSubSection((sub_section_ = std::make_unique<SubSection>("SUB")).get());
  addSubSection((noise_section_ = std::make_unique<NoiseSection>("NOISE")).get());
  addSubSection((voice_section_ = std::make_unique<VoiceSection>("VOICE")).get());

  keyboard_->setColour(MidiKeyboardComponent::whiteNoteColourId, Colour(Colors::Color_ff888888));
  keyboard_->setColour(MidiKeyboardComponent::blackNoteColourId, Colour(Colors::Color_ff111111));
  keyboard_->setColour(MidiKeyboardComponent::keySeparatorLineColourId, Colour(Colors::Color_00000000));
  keyboard_->setColour(MidiKeyboardComponent::shadowColourId, Colour(Colors::Color_00000000));
  keyboard_->setColour(MidiKeyboardComponent::upDownButtonBackgroundColourId, Colour(Colors::Color_ff222222));
  keyboard_->setColour(MidiKeyboardComponent::keyDownOverlayColourId, Colors::orange.darker(0.5f));
  keyboard_->setColour(MidiKeyboardComponent::mouseOverKeyOverlayColourId, Colour(Colors::Color_ff888888.withAlpha(0.5f)));
  keyboard_->setLowestVisibleKey(36);

  setAllValues(controls);
  setOpaque(false);
}

/**
 * @file synthesis_interface.cpp
 * @brief Implementation of the SynthesisInterface UI orchestration.
 */

SynthesisInterface::~SynthesisInterface() {
  amplitude_envelope_section_ = nullptr;
  chorus_section_ = nullptr;
  delay_section_ = nullptr;
  distortion_section_ = nullptr;
  dynamic_section_ = nullptr;
  extra_envelope_section_ = nullptr;
  mod_envelope_2_section_ = nullptr;
  mod_envelope_3_section_ = nullptr;
  mod_envelope_4_section_ = nullptr;
  extra_mod_section_ = nullptr;
  feedback_section_ = nullptr;
  filter_envelope_section_ = nullptr;
  filter_section_ = nullptr;
  formant_section_ = nullptr;
  keyboard_ = nullptr;
  mono_lfo_1_section_ = nullptr;
  mono_lfo_2_section_ = nullptr;
  mono_lfo_3_section_ = nullptr;
  mono_lfo_4_section_ = nullptr;
  mono_lfo_5_section_ = nullptr;
  mono_lfo_6_section_ = nullptr;
  mixer_section_ = nullptr;
  oscillator_section_ = nullptr;
  poly_lfo_1_section_ = nullptr;
  poly_lfo_2_section_ = nullptr;
  reverb_section_ = nullptr;
  step_sequencer_section_ = nullptr;
  stutter_section_ = nullptr;
  sub_section_ = nullptr;
  noise_section_ = nullptr;
  voice_section_ = nullptr;
}

void SynthesisInterface::paintBackground(Graphics& g) {
  static const DropShadow section_shadow(Colour(Colors::Color_cc000000), 3, Point<int>(0, 1));
  static const DropShadow component_shadow(Colour(Colors::Color_cc000000), 5, Point<int>(0, 1));

  section_shadow.drawForRectangle(g, amplitude_envelope_section_->getBounds());
  section_shadow.drawForRectangle(g, chorus_section_->getBounds());
  section_shadow.drawForRectangle(g, delay_section_->getBounds());
  section_shadow.drawForRectangle(g, distortion_section_->getBounds());
  section_shadow.drawForRectangle(g, dynamic_section_->getBounds());
  section_shadow.drawForRectangle(g, extra_envelope_section_->getBounds());
  section_shadow.drawForRectangle(g, mod_envelope_2_section_->getBounds());
  section_shadow.drawForRectangle(g, mod_envelope_3_section_->getBounds());
  section_shadow.drawForRectangle(g, mod_envelope_4_section_->getBounds());
  section_shadow.drawForRectangle(g, extra_mod_section_->getBounds());
  section_shadow.drawForRectangle(g, feedback_section_->getBounds());
  section_shadow.drawForRectangle(g, filter_envelope_section_->getBounds());
  section_shadow.drawForRectangle(g, filter_section_->getBounds());
  section_shadow.drawForRectangle(g, formant_section_->getBounds());
  section_shadow.drawForRectangle(g, keyboard_->getBounds());
  section_shadow.drawForRectangle(g, mono_lfo_1_section_->getBounds());
  section_shadow.drawForRectangle(g, mono_lfo_2_section_->getBounds());
  section_shadow.drawForRectangle(g, mono_lfo_3_section_->getBounds());
  section_shadow.drawForRectangle(g, mono_lfo_4_section_->getBounds());
  section_shadow.drawForRectangle(g, mono_lfo_5_section_->getBounds());
  section_shadow.drawForRectangle(g, mono_lfo_6_section_->getBounds());
  section_shadow.drawForRectangle(g, mixer_section_->getBounds());
  section_shadow.drawForRectangle(g, oscillator_section_->getBounds());
  section_shadow.drawForRectangle(g, poly_lfo_1_section_->getBounds());
  section_shadow.drawForRectangle(g, poly_lfo_2_section_->getBounds());
  section_shadow.drawForRectangle(g, reverb_section_->getBounds());
  section_shadow.drawForRectangle(g, step_sequencer_section_->getBounds());
  section_shadow.drawForRectangle(g, stutter_section_->getBounds());
  section_shadow.drawForRectangle(g, sub_section_->getBounds());
  section_shadow.drawForRectangle(g, voice_section_->getBounds());

  paintChildrenBackgrounds(g);
}

void SynthesisInterface::resized() {
  int column_1_x = padding_;
  int column_2_x = column_1_x + padding_ + section_one_width_;
  int column_3_x = column_2_x + padding_ + section_two_width_;
  int section_three_left_width = (section_three_width_ - padding_) / 2;
  int section_three_right_width = section_three_width_ - padding_ - section_three_left_width;
  int column_4_x = column_3_x + padding_ + section_three_left_width;
  int column_5_x = column_3_x + padding_ + section_three_width_;
  int section_four_half_width = (section_four_width_ - padding_) / 2;

  int sub_width = 0.53125f * section_one_width_;
  int mixer_width = section_one_width_ - padding_ - sub_width;

  int oscillators_height = size_ratio_ * 180.0f;
  int envelopes_height = size_ratio_ * 105.0f;
  int step_lfo_height = size_ratio_ * 148.0f;
  int keyboard_padding = size_ratio_ * 5.0f;

  // 1. Alignement de audio_height sur le bas des mono LFO 3 et 4 (2 LFOs + 1 padding)
  int audio_height = 2 * step_lfo_height + padding_;
  int sub_mixer_height = audio_height - oscillators_height - padding_;
  int effect_height = (audio_height - 2 * padding_) / 3;
  int last_effect_gap = audio_height - 3 * effect_height - padding_;
  int feedback_height = effect_height;
  int filter_height = audio_height - feedback_height - padding_;

  // Placement des blocs supérieurs (colonnes 1 à 4)
  // Placement des blocs supérieurs (colonnes 1 à 4)
  oscillator_section_->setBounds(column_1_x, padding_, section_one_width_, oscillators_height);
  sub_section_->setBounds(column_1_x, oscillator_section_->getBottom() + padding_,
                          sub_width, sub_mixer_height);
  noise_section_->setBounds(sub_section_->getRight() + padding_, sub_section_->getY(),
                          mixer_width, sub_mixer_height);
  amplitude_envelope_section_->setBounds(column_1_x, sub_section_->getBottom() + padding_,
                                         section_one_width_, envelopes_height);

  feedback_section_->setBounds(column_2_x, padding_, section_two_width_, feedback_height);
  filter_section_->setBounds(column_2_x, feedback_section_->getBottom() + padding_,
                             section_two_width_, filter_height);
  filter_envelope_section_->setBounds(column_1_x, amplitude_envelope_section_->getBottom() + padding_,
                                      section_one_width_, envelopes_height);

  // 2. Hauteur du Step Sequencer et du Keyboard (compense automatiquement l'agrandissement du haut)
  int step_lfo_y = filter_envelope_section_->getBottom() + padding_;
  int available_height = getHeight() - step_lfo_y - 2 * padding_;
  int sequencer_height = ((available_height - padding_) * 2 / 3);
  int keyboard_height = ((available_height - padding_) / 3);

  // Step sequencer étendu sur 3 colonnes
  step_sequencer_section_->setBounds(column_1_x, step_lfo_y,
                                     column_3_x + section_three_width_ - column_1_x, sequencer_height);

  distortion_section_->setBounds(column_4_x, padding_,
                                 section_three_right_width, effect_height);
  delay_section_->setBounds(column_4_x, distortion_section_->getBottom() + padding_,
                            section_three_right_width, effect_height);
  reverb_section_->setBounds(column_4_x, delay_section_->getBottom() + last_effect_gap,
                             section_three_right_width, effect_height);

  // LFOs dans la colonne 5 (2 par ligne)
  mono_lfo_1_section_->setBounds(column_5_x, padding_,
                                 section_four_half_width, step_lfo_height);
  mono_lfo_2_section_->setBounds(mono_lfo_1_section_->getRight() + padding_, padding_,
                                 section_four_half_width, step_lfo_height);
  mono_lfo_3_section_->setBounds(column_5_x, mono_lfo_1_section_->getBottom() + padding_,
                                 section_four_half_width, step_lfo_height);
  mono_lfo_4_section_->setBounds(mono_lfo_3_section_->getRight() + padding_,
                                 mono_lfo_1_section_->getBottom() + padding_,
                                 section_four_half_width, step_lfo_height);
  mono_lfo_5_section_->setBounds(column_5_x, mono_lfo_3_section_->getBottom() + padding_,
                                 section_four_half_width, step_lfo_height);
  mono_lfo_6_section_->setBounds(mono_lfo_5_section_->getRight() + padding_,
                                 mono_lfo_5_section_->getY(),
                                 section_four_half_width, step_lfo_height);

  poly_lfo_1_section_->setBounds(column_5_x,
                                 mono_lfo_5_section_->getBottom() + padding_,
                                 section_four_half_width, step_lfo_height);
  poly_lfo_2_section_->setBounds(poly_lfo_1_section_->getRight() + padding_,
                                 poly_lfo_1_section_->getY(),
                                 section_four_half_width, step_lfo_height);

  stutter_section_->setBounds(column_3_x, distortion_section_->getY(),
                              distortion_section_->getWidth(), effect_height);
  chorus_section_->setBounds(column_3_x, delay_section_->getY(),
                             distortion_section_->getWidth(), effect_height);
  formant_section_->setBounds(column_3_x, reverb_section_->getY(),
                              distortion_section_->getWidth(), effect_height);

  extra_envelope_section_->setBounds(column_2_x, amplitude_envelope_section_->getY(),
                                     section_two_width_, envelopes_height);
  mod_envelope_2_section_->setBounds(column_3_x, amplitude_envelope_section_->getY(),
                                     section_three_width_, envelopes_height);
  int second_mod_envelope_y = extra_envelope_section_->getBottom() + padding_;
  mod_envelope_3_section_->setBounds(column_2_x, second_mod_envelope_y,
                                     section_two_width_, envelopes_height);
  mod_envelope_4_section_->setBounds(column_3_x, second_mod_envelope_y,
                                     section_three_width_, envelopes_height);

    // Mixer en bas à gauche, suivi du Keyboard raccourci sur les colonnes 1 à 3
  int bottom_row_y = step_sequencer_section_->getBottom() + padding_;
  int bottom_mixer_width = static_cast<int>(0.65f * section_one_width_);

  mixer_section_->setBounds(column_1_x, bottom_row_y,
                            bottom_mixer_width, keyboard_height);

  int keyboard_x = mixer_section_->getRight() + padding_;
  int keyboard_right = column_3_x + section_three_width_ - keyboard_padding;
  keyboard_->setBounds(keyboard_x, bottom_row_y + keyboard_padding,
                       std::max(0, keyboard_right - keyboard_x),
                       keyboard_height - 2 * keyboard_padding);
  keyboard_->setKeyWidth(size_ratio_ * 16.0f);

  // 3. Keyboard Mod (extra_mod_section_) placé juste sous les Poly LFO 1 et 2
  int extra_mod_y = poly_lfo_1_section_->getBottom() + padding_;
  int extra_mod_height = static_cast<int>(size_ratio_ * 84.0f);
  extra_mod_section_->setBounds(column_5_x, extra_mod_y,
                                section_four_width_, extra_mod_height);

  // 4. Portamento (voice) et Dynamic placés sous Keyboard Mod, alignés sur le bas du Mixer/Keyboard
  int voice_dynamic_y = extra_mod_section_->getBottom() + padding_;
  int bottom_target = std::max(voice_dynamic_y + static_cast<int>(size_ratio_ * 40.0f),
                               mixer_section_->getBottom());
  int aligned_dynamics_height = bottom_target - voice_dynamic_y;

  voice_section_->setBounds(column_5_x, voice_dynamic_y,
                            section_four_half_width, aligned_dynamics_height);
  dynamic_section_->setBounds(voice_section_->getRight() + padding_, voice_dynamic_y,
                              section_four_half_width, aligned_dynamics_height);
  SynthSection::resized();
}
