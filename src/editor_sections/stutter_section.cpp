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

#include "stutter_section.h"

#include "colors.h"
#include "fonts.h"
#include "text_look_and_feel.h"
#include "synth_button.h"

#define TEXT_Y 30
#define TEXT_HEIGHT 16
#define TEXT_WIDTH 42
#define SLIDER_HEIGHT 15

/**
 * @file stutter_section.cpp
 * @brief Implementation of the StutterSection UI.
 */

StutterSection::StutterSection(String name) : SynthSection(name) {
  static const int TEMPO_DRAG_SENSITIVITY = 150;

  addSlider((stutter_frequency_ = std::make_unique<SynthSlider>("stutter_frequency")).get());
  stutter_frequency_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  stutter_frequency_->setLookAndFeel(TextLookAndFeel::instance());
  stutter_frequency_->setTooltip(TRANS("Repeat Frequency"));

  addSlider((stutter_tempo_ = std::make_unique<SynthSlider>("stutter_tempo")).get());
  stutter_tempo_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  stutter_tempo_->setStringLookup(mopo::strings::synced_frequencies);
  stutter_tempo_->setLookAndFeel(TextLookAndFeel::instance());
  stutter_tempo_->setMouseDragSensitivity(TEMPO_DRAG_SENSITIVITY);
  stutter_tempo_->setTooltip(TRANS("Repeat Tempo"));

  addSlider((stutter_sync_ = std::make_unique<TempoSelector>("stutter_sync")).get());
  stutter_sync_->setSliderStyle(Slider::LinearBar);
  stutter_sync_->setTempoSlider(stutter_tempo_.get());
  stutter_sync_->setFreeSlider(stutter_frequency_.get());
  stutter_sync_->setStringLookup(mopo::strings::freq_sync_styles);
  stutter_sync_->setTooltip(TRANS("Repeat Sync"));

  addSlider((resample_frequency_ = std::make_unique<SynthSlider>("stutter_resample_frequency")).get());
  resample_frequency_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  resample_frequency_->setLookAndFeel(TextLookAndFeel::instance());
  resample_frequency_->setTooltip(TRANS("Capture Frequency"));

  addSlider((resample_tempo_ = std::make_unique<SynthSlider>("stutter_resample_tempo")).get());
  resample_tempo_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  resample_tempo_->setStringLookup(mopo::strings::synced_frequencies);
  resample_tempo_->setLookAndFeel(TextLookAndFeel::instance());
  resample_tempo_->setMouseDragSensitivity(TEMPO_DRAG_SENSITIVITY);
  resample_tempo_->setTooltip(TRANS("Capture Tempo"));

  addSlider((resample_sync_ = std::make_unique<TempoSelector>("stutter_resample_sync")).get());
  resample_sync_->setSliderStyle(Slider::LinearBar);
  resample_sync_->setTempoSlider(resample_tempo_.get());
  resample_sync_->setFreeSlider(resample_frequency_.get());
  resample_sync_->setStringLookup(mopo::strings::freq_sync_styles);
  resample_sync_->setTooltip(TRANS("Capture Sync"));

  addSlider((stutter_softness_ = std::make_unique<SynthSlider>("stutter_softness")).get());
  stutter_softness_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  stutter_softness_->setTooltip(TRANS("Stutter Softness"));

  addSlider((stutter_type_ = std::make_unique<TextSelector>("stutter_type")).get());
  stutter_type_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  stutter_type_->setLookAndFeel(TextLookAndFeel::instance());
  stutter_type_->setStringLookup(mopo::strings::stutter_type_short);
  stutter_type_->setLongStringLookup(mopo::strings::stutter_type_long);
  stutter_type_->setTooltip(TRANS("Playback direction"));

  addSlider((stutter_pitch_ = std::make_unique<SynthSlider>("stutter_pitch")).get());
  stutter_pitch_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  stutter_pitch_->setBipolar();
  stutter_pitch_->setTooltip(TRANS("Stutter pitch drift per repeat"));

  addButton((on_ = std::make_unique<SynthButton>("stutter_on")).get());
  setActivator(on_.get());
}

StutterSection::~StutterSection() {
  on_ = nullptr;

  stutter_frequency_ = nullptr;
  stutter_tempo_ = nullptr;
  stutter_sync_ = nullptr;

  resample_frequency_ = nullptr;
  resample_tempo_ = nullptr;
  resample_sync_ = nullptr;

  stutter_softness_ = nullptr;
  stutter_type_ = nullptr;
  stutter_pitch_ = nullptr;
}

void StutterSection::paintBackground(Graphics& g) {
  SynthSection::paintBackground(g);

  g.setColour(Colors::control_label_text);
  float font_size = size_ratio_ * 8.0f;
  g.setFont(Fonts::instance()->proportional_regular().withPointHeight(font_size));

  int text_height = size_ratio_ * TEXT_HEIGHT;

  int extra_bump = size_ratio_ * 5;
  int text_buffer = size_ratio_ * 4;
  g.drawText(TRANS("REPEAT"),
             stutter_frequency_->getBounds().getX() - extra_bump,
             stutter_frequency_->getBounds().getBottom() + text_buffer,
             stutter_frequency_->getBounds().getWidth() + text_height + 2 * extra_bump,
             font_size + 1, Justification::centred, false);
  g.drawText(TRANS("CAPTURE"),
             resample_frequency_->getBounds().getX() - extra_bump,
             resample_frequency_->getBounds().getBottom() + text_buffer,
             resample_frequency_->getBounds().getWidth() + text_height + 2 * extra_bump,
             font_size + 1, Justification::centred, false);
  drawTextForComponent(g, TRANS("TYPE"), stutter_type_.get());
  drawTextForComponent(g, TRANS("SOFTNESS"), stutter_softness_.get());
  drawTextForComponent(g, TRANS("PITCH"), stutter_pitch_.get());
}

void StutterSection::resized() {
  int text_width = size_ratio_ * TEXT_WIDTH;
  int text_height = size_ratio_ * TEXT_HEIGHT;
  int text_y = size_ratio_ * TEXT_Y;
  int slider_height = size_ratio_ * SLIDER_HEIGHT;

  float space = (getWidth() - 2.0f * (text_width + text_height)) / 3.0f;

  float title_width = getTitleWidth();
  on_->setBounds(size_ratio_ * 2.0f, 0, title_width, title_width);

  // Rangée du haut : Repeat & Capture
  stutter_frequency_->setBounds(space, text_y, text_width, text_height);
  stutter_tempo_->setBounds(stutter_frequency_->getBounds());
  stutter_sync_->setBounds(stutter_frequency_->getBounds().getRight(), text_y,
                           text_height, text_height);

  resample_frequency_->setBounds(stutter_sync_->getBounds().getRight() + space, text_y,
                                 text_width, text_height);
  resample_tempo_->setBounds(resample_frequency_->getBounds());
  resample_sync_->setBounds(resample_frequency_->getBounds().getRight(), text_y,
                            text_height, text_height);

  // Calcul de l'espace vertical restant sous la rangée du haut
  int top_row_bottom = text_y + text_height + text_height; // Inclut le label sous Repeat/Capture
  int row_height = getHeight() - top_row_bottom;
  
  int padding = size_ratio_ * 4;
  int label_height = size_ratio_ * 14;
  int gap = size_ratio_ * 2;

  const int knob_size = jmax(0, jmin(static_cast<int>(getSmallKnobSize()),
                                     getWidth() / 3 - 2 * padding,
                                     row_height - label_height - gap));

  // Position Y centrée dans l'espace disponible (en laissant la place du label en bas)
  int bottom_row_y = top_row_bottom + (row_height - knob_size - label_height) / 2;

  // Rangée du bas : 3 colonnes égales
  int col_width = getWidth() / 3;
  int type_y = bottom_row_y + (knob_size - slider_height) / 2;

  stutter_type_->setBounds(padding, type_y, col_width - 2 * padding, slider_height);

  int knob_offset_x = (col_width - knob_size) / 2;
  stutter_softness_->setBounds(col_width + knob_offset_x, bottom_row_y, knob_size, knob_size);
  stutter_pitch_->setBounds(col_width * 2 + knob_offset_x, bottom_row_y, knob_size, knob_size);

  SynthSection::resized();

  stutter_frequency_->setPopupDisplayEnabled(false, false, nullptr);
  stutter_tempo_->setPopupDisplayEnabled(false, false, nullptr);
  resample_frequency_->setPopupDisplayEnabled(false, false, nullptr);
  resample_tempo_->setPopupDisplayEnabled(false, false, nullptr);
}
