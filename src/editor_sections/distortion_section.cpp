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

#include "distortion_section.h"

#include "colors.h"
#include "fonts.h"
#include "synth_button.h"
#include "text_look_and_feel.h"

#define TEXT_WIDTH 58
#define TEXT_HEIGHT 16

/**
 * @file distortion_section.cpp
 * @brief Implementation of DistortionSection UI.
 */

DistortionSection::DistortionSection(String name) : SynthSection(name) {
  addSlider((type_ = std::make_unique<TextSelector>("distortion_type")).get());
  type_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  type_->setStringLookup(mopo::strings::distortion_types_short);
  type_->setLookAndFeel(TextLookAndFeel::instance());
  type_->setLongStringLookup(mopo::strings::distortion_types_long);

  addSlider((drive_ = std::make_unique<SynthSlider>("distortion_drive")).get());
  drive_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);

  addSlider((mix_ = std::make_unique<SynthSlider>("distortion_mix")).get());
  mix_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);

  addSlider((tone_ = std::make_unique<SynthSlider>("distortion_tone")).get());
  tone_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);

  addButton((on_ = std::make_unique<SynthButton>("distortion_on")).get());
  setActivator(on_.get());
}

DistortionSection::~DistortionSection() {
  on_ = nullptr;
  type_ = nullptr;
  drive_ = nullptr;
  mix_ = nullptr;
}

void DistortionSection::paintBackground(Graphics& g) {
  SynthSection::paintBackground(g);

  g.setColour(Colors::control_label_text);
  g.setFont(Fonts::instance()->proportional_regular().withPointHeight(size_ratio_ * 8.0f));

  drawTextForComponent(g, TRANS("DRIVE"), drive_.get());
  drawTextForComponent(g, TRANS("TONE"), tone_.get());
  drawTextForComponent(g, TRANS("MIX"), mix_.get());
}

void DistortionSection::resized() {
  int title_width = getTitleWidth();
  int knob_width = getSmallKnobSize(); // Ou static_cast<int>(getStandardKnobSize() * 0.75f) si getSmallKnobSize() n'existe pas
  int text_width = size_ratio_ * 76;   // Un peu plus large pour accueillir "DOWNSAMPLE" / "BIT CRUSH"
  int text_height = size_ratio_ * TEXT_HEIGHT;

  on_->setBounds(size_ratio_ * 2.0f, 0, title_width, title_width);

  // Ligne 1 : Sélecteur de type centré juste sous la barre de titre
  int type_y = title_width + size_ratio_ * 2;
  int type_x = (getWidth() - text_width) / 2;
  type_->setBounds(type_x, type_y, text_width, text_height);

  // Ligne 2 : Les 3 potentiomètres répartis équitablement en dessous
  float space = (getWidth() - 3.0f * knob_width) / 4.0f;
  int knobs_y = type_y + text_height + size_ratio_ * 4;

  drive_->setBounds(space, knobs_y, knob_width, knob_width);
  tone_->setBounds(knob_width + 2.0f * space, knobs_y, knob_width, knob_width);
  mix_->setBounds(2.0f * knob_width + 3.0f * space, knobs_y, knob_width, knob_width);

  SynthSection::resized();
}
