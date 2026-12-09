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

#include "sub_section.h"

#include "colors.h"
#include "fonts.h"
#include "synth_button.h"
#include "text_look_and_feel.h"

/**
 * @file sub_section.cpp
 * @brief Implementation of the sub-oscillator editor subsection.
 */

#define WAVE_VIEWER_RESOLUTION 80
#define WAVE_SELECTOR_WIDTH 10
#define WAVE_SECTION_WIDTH 100

SubSection::SubSection(String name) : SynthSection(name) {
  addSlider((wave_selector_ = std::make_unique<WaveSelector>(
      "sub_waveform", WaveSelectorKind::Oscillator)).get());
  wave_selector_->setSliderStyle(Slider::LinearBar);
  wave_selector_->setStringLookup(mopo::strings::oscillator_waveforms);
  wave_selector_->setTooltip(TRANS("Sub Oscillator Waveform"));

  addAndMakeVisible((wave_viewer_ = std::make_unique<WaveViewer>(WAVE_VIEWER_RESOLUTION)).get());
  wave_viewer_->setWaveSlider(wave_selector_.get());

  addSlider((shuffle_ = std::make_unique<SynthSlider>("sub_shuffle")).get());
  shuffle_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  shuffle_->setTooltip(TRANS("Sub Oscillator Shuffle"));

  addButton((sub_octave_ = std::make_unique<SynthButton>("sub_octave")).get());
  sub_octave_->setLookAndFeel(TextLookAndFeel::instance());
  sub_octave_->setButtonText("-OCT");
  sub_octave_->setTooltip(TRANS("Sub Oscillator Octave"));

  for (const auto& slider : shape_controls_.sliders())
    addSlider(slider.get());
  wave_viewer_->setPhaseStretchSlider(shape_controls_.phaseStretch());
  wave_viewer_->setPhaseOffsetSlider(shape_controls_.phaseOffset());
  wave_viewer_->setShapingSliders(shape_controls_.sliders()[2].get(),
                                 shape_controls_.sliders()[3].get(),
                                 shape_controls_.sliders()[4].get());
}

SubSection::~SubSection() {
  wave_viewer_ = nullptr;
  wave_selector_ = nullptr;
}

void SubSection::paint(Graphics& g) {
  shape_controls_.paintIcons(g);
}

void SubSection::paintBackground(Graphics& g) {
  SynthSection::paintBackground(g);

  g.setColour(Colors::control_label_text);
  g.setFont(Fonts::instance()->proportional_regular().withPointHeight(size_ratio_ * 10.0f));
  drawTextForComponent(g, TRANS("SHUFFLE"), shuffle_.get());
}

void SubSection::resized() {
  int knob_y = size_ratio_ * 24;
  int knob_width = getStandardKnobSize();
  int title_width = getTitleWidth();
  int wave_selector_width = size_ratio_ * WAVE_SELECTOR_WIDTH;
  int margin = size_ratio_ * 6.0f;

  // Réserve la largeur pour le potentiomètre Shuffle + marges symétriques à droite
  int right_column_width = knob_width + 2 * margin;
  int wave_section_width = jmax(static_cast<int>(size_ratio_ * WAVE_SECTION_WIDTH),
                                getWidth() - right_column_width);

  wave_selector_->setBounds(0, title_width, wave_section_width, wave_selector_width * 2);
  const int available_height = jmax(0, getHeight() - wave_selector_->getBottom());
  const int shape_height = jmin(available_height, OscillatorShapeControls::preferredHeight(size_ratio_));
  const int viewer_height = available_height - shape_height;
  wave_viewer_->setBounds(0, wave_selector_->getBottom(),
                          wave_section_width, viewer_height);
  shape_controls_.setBounds({0, wave_viewer_->getBottom(), wave_section_width, shape_height});

  // Centre Shuffle et -OCT dans la colonne de droite
  int right_x = wave_section_width + margin;
  shuffle_->setBounds(right_x, knob_y, knob_width, knob_width);

  int button_y = size_ratio_ * 82;
  sub_octave_->setBounds(right_x, button_y, knob_width, size_ratio_ * 16);

  SynthSection::resized();
}

void SubSection::reset() {
  wave_viewer_->resetWavePath();
  wave_viewer_->repaint();
  SynthSection::reset();
}
