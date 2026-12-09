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

#include "lfo_section.h"
#include "utils.h"

#include "colors.h"
#include "modulation_look_and_feel.h"
#include "oscillator_shape_controls.h"
#include "text_look_and_feel.h"

#define WAVE_VIEWER_RESOLUTION 128
#define SLIDER_WIDTH 10
#define TEXT_HEIGHT 16
#define TEXT_WIDTH 42

/**
 * @file lfo_section.cpp
 * @brief Implementation of the LfoSection UI.
 *
 * Handles layout, painting and JUCE CPU waveform viewer integration for LFOs.
 */

LfoSection::LfoSection(String name, std::string value_prepend, bool retrigger, bool can_animate) :
    SynthSection(name), can_animate_(can_animate) {
  static const int TEMPO_DRAG_SENSITIVITY = 150;

  retrigger_ = std::make_unique<RetriggerSelector>(value_prepend + "_retrigger");
  retrigger_->setSliderStyle(Slider::LinearBar);
  retrigger_->setStringLookup(mopo::strings::freq_retrigger_styles);
  if (retrigger)
      addSlider(retrigger_.get());

  addSlider((amplitude_ = std::make_unique<SynthSlider>(value_prepend + "_amplitude")).get());
  amplitude_->setSliderStyle(Slider::LinearBarVertical);
  amplitude_->setBipolar();
  amplitude_->snapToValue(true, 0.0);
  amplitude_->setTooltip(TRANS("Amplitude"));

  addSlider((frequency_ = std::make_unique<SynthSlider>(value_prepend + "_frequency")).get());
  frequency_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  frequency_->setLookAndFeel(TextLookAndFeel::instance());
  frequency_->setTooltip(TRANS("Frequency"));

  addSlider((tempo_ = std::make_unique<SynthSlider>(value_prepend + "_tempo")).get());
  tempo_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  tempo_->setStringLookup(mopo::strings::lfo_synced_frequencies);
  tempo_->setLookAndFeel(TextLookAndFeel::instance());
  tempo_->setMouseDragSensitivity(TEMPO_DRAG_SENSITIVITY);
  tempo_->setTooltip(TRANS("Tempo"));

  addSlider((sync_ = std::make_unique<TempoSelector>(value_prepend + "_sync")).get());
  sync_->setSliderStyle(Slider::LinearBar);
  sync_->setTempoSlider(tempo_.get());
  sync_->setFreeSlider(frequency_.get());
  sync_->setStringLookup(mopo::strings::freq_sync_styles);
  sync_->setTooltip(TRANS("Sync"));

  shape_controls_ = std::make_unique<OscillatorShapeControls>(String(value_prepend));
  for (const auto& slider : shape_controls_->sliders())
    addSlider(slider.get());

    addSlider((wave_selector_ = std::make_unique<WaveSelector>(
      value_prepend + "_waveform", WaveSelectorKind::Lfo)).get());
  wave_selector_->setSliderStyle(Slider::LinearBar);
  wave_selector_->setStringLookup(mopo::strings::lfo_waveforms);
  wave_selector_->setTooltip(TRANS("Waveform"));

  addAndMakeVisible((wave_viewer_ = std::make_unique<WaveViewer>(WAVE_VIEWER_RESOLUTION)).get());
  wave_viewer_->setAmplitudeSlider(amplitude_.get());
  wave_viewer_->setWaveSlider(wave_selector_.get());
  wave_viewer_->setPhaseStretchSlider(shape_controls_->phaseStretch());
  wave_viewer_->setPhaseOffsetSlider(shape_controls_->phaseOffset());
  wave_viewer_->setName(value_prepend);
  wave_viewer_->setControlRate(true);
  const auto& shaping_sliders = shape_controls_->sliders();
  wave_viewer_->setShapingSliders(shaping_sliders[2].get(), shaping_sliders[3].get(),
                                 shaping_sliders[4].get());
  wave_viewer_->showRealtimeFeedback(can_animate_);

  addModulationButton((modulation_button_ = std::make_unique<ModulationButton>(value_prepend)).get());
  modulation_button_->setLookAndFeel(ModulationLookAndFeel::instance());
}

/**
 * @file lfo_section.cpp
 * @brief Implementation of LFO UI section.
 */

LfoSection::~LfoSection() {
  retrigger_ = nullptr;
  wave_viewer_ = nullptr;
  wave_selector_ = nullptr;
  frequency_ = nullptr;
  tempo_ = nullptr;
  sync_ = nullptr;
  amplitude_ = nullptr;
  shape_controls_ = nullptr;
}

void LfoSection::paintBackground(Graphics& g) {
  static const DropShadow component_shadow(Colour(Colors::Color_88000000), 2, Point<int>(0, 1));

  SynthSection::paintBackground(g);
  component_shadow.drawForRectangle(g, wave_viewer_->getBounds());
}

void LfoSection::paint(Graphics& g) {
  shape_controls_->paintIcons(g);
}

void LfoSection::resized() {
  int mod_button_width = getModButtonWidth();
  int text_width = size_ratio_ * TEXT_WIDTH;
  int text_height = size_ratio_ * TEXT_HEIGHT;
  int slider_width = size_ratio_ * SLIDER_WIDTH;
  if (slider_width < 1)
    slider_width = 1;
  int title_width = getTitleWidth();

  const int bottom = getHeight() - static_cast<int>(size_ratio_ * 4.0f);
  const int modulation_y = bottom - (mod_button_width * .75f);
  const int frequency_y = modulation_y + (mod_button_width / 2) - (text_height / 2);
  const int shape_height = OscillatorShapeControls::preferredHeight(size_ratio_);
  const int shape_y = jmax(title_width + slider_width * 2, modulation_y - shape_height);
  const int viewer_height = jmax(0, shape_y - title_width - slider_width * 2);
  wave_selector_->setBounds(0, title_width, getWidth(), slider_width * 2);
  wave_viewer_->setBounds(slider_width, title_width + slider_width * 2,
                          getWidth() - slider_width, viewer_height);

  amplitude_->setBounds(0, title_width + slider_width * 2, slider_width, viewer_height);

  const int knob_size = static_cast<int>(getStandardKnobSize() / 2);
  shape_controls_->setBounds({0, shape_y, getWidth(), shape_height});
  int mod_button_x = mod_button_width / 4;

  modulation_button_->setBounds(mod_button_x, modulation_y, mod_button_width, mod_button_width);
  int frequency_group_width = text_width + text_height;
  if (retrigger_->isVisible())
    frequency_group_width += text_height;
  int frequency_x = (getWidth() - frequency_group_width) / 2;
  if (retrigger_->isVisible())
    frequency_x += text_height;
  retrigger_->setBounds(frequency_x - text_height, frequency_y, text_height, text_height);

  frequency_->setBounds(frequency_x, frequency_y, text_width, text_height);
  sync_->setBounds(frequency_->getBounds().getX() + text_width, frequency_->getBounds().getY(),
                   text_height, text_height);

  tempo_->setBounds(frequency_->getBounds());

  SynthSection::resized();
  frequency_->setPopupDisplayEnabled(false, false, nullptr);
  tempo_->setPopupDisplayEnabled(false, false, nullptr);
}

void LfoSection::reset() {
  if (wave_viewer_) {
    wave_viewer_->resetWavePath();
    wave_viewer_->repaint();
  }

  SynthSection::reset();
}
