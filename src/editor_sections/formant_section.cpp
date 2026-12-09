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

#include "formant_section.h"
#include "colors.h"
#include "fonts.h"
#include "full_interface.h"
#include "synth_button.h"
#include "synth_slider.h"

#include <cmath>
#include <string>

#define SLIDER_WIDTH 10

/**
 * @file formant_section.cpp
 * @brief Implementation of the FormantSection UI.
 */

FormantSection::FormantSection(String name) : SynthSection(name) {
    addSlider((x_ = std::make_unique<SynthSlider>("formant_x")).get());
  x_->setSliderStyle(Slider::LinearBar);
  x_->setPopupPlacement(BubbleComponent::below, 0);

  addSlider((y_ = std::make_unique<SynthSlider>("formant_y")).get());
  y_->setSliderStyle(Slider::LinearBarVertical);
  y_->setPopupPlacement(BubbleComponent::right, 0);

  addAndMakeVisible((xy_pad_ = std::make_unique<XYPad>()).get());
  xy_pad_->setXSlider(x_.get());
  xy_pad_->setYSlider(y_.get());

  addButton((on_ = std::make_unique<SynthButton>("formant_on")).get());
  setActivator(on_.get());
  startTimerHz(30);

  addSlider((shift_ = std::make_unique<SynthSlider>("formant_shift")).get());
  shift_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  shift_->setBipolar();
  shift_->setTooltip(TRANS("Formant frequency shift (-12 to +12 semitones)"));

  addSlider((resonance_ = std::make_unique<SynthSlider>("formant_resonance")).get());
  resonance_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  resonance_->setTooltip(TRANS("Formant resonance / vocal sharpness"));
}

/**
 * @file formant_section.cpp
 * @brief Implementation of the FormantSection UI.
 */

FormantSection::~FormantSection() {
  stopTimer();
  on_ = nullptr;
  x_ = nullptr;
  y_ = nullptr;
  xy_pad_ = nullptr;
  shift_ = nullptr;
  resonance_ = nullptr;
}

void FormantSection::paintBackground(Graphics& g) {
  static const DropShadow component_shadow(Colour(Colors::Color_88000000), 2, Point<int>(0, 1));
  SynthSection::paintBackground(g);
  component_shadow.drawForRectangle(g, xy_pad_->getBounds());

  g.setColour(Colors::control_label_text);
  float font_size = size_ratio_ * 7.0f;
  g.setFont(Fonts::instance()->proportional_regular().withPointHeight(font_size));

  int label_h = static_cast<int>(size_ratio_ * 9.0f);
  int label_w = static_cast<int>(size_ratio_ * 32.0f);
  int center_x = shift_->getBounds().getCentreX() - label_w / 2;

  g.drawFittedText(TRANS("SHIFT"), center_x, shift_->getBottom() + static_cast<int>(size_ratio_ * 1.0f),
                   label_w, label_h, Justification::centred, 1, 0.65f);
  g.drawFittedText(TRANS("RES"), center_x, resonance_->getBottom() + static_cast<int>(size_ratio_ * 1.0f),
                   label_w, label_h, Justification::centred, 1, 0.65f);
}

void FormantSection::resized() {
  int title_width = getTitleWidth();
  on_->setBounds(size_ratio_ * 2.0f, 0, title_width, title_width);

  int slider_width = size_ratio_ * SLIDER_WIDTH;
  int label_height = static_cast<int>(size_ratio_ * 9.0f);
  int content_top = title_width + static_cast<int>(size_ratio_ * 2.0f);
  int bottom_margin = static_cast<int>(size_ratio_ * 2.0f);
  int usable_height = jmax(1, getHeight() - content_top - bottom_margin);
  int row_height = usable_height / 2;

  // Calcul dynamique façon FeedbackSection : max 22px (base 1x), borné à la hauteur de ligne
  int preferred_knob_size = jmax(1, static_cast<int>(size_ratio_ * 22.0f));
  int knob_size = jmax(1, jmin(preferred_knob_size, row_height - label_height));

  int margin = static_cast<int>(size_ratio_ * 4.0f);
  int right_col_width = knob_size + 2 * margin;
  int pad_area_width = jmax(0, getWidth() - right_col_width);

  // Pad X/Y + barres X et Y
  x_->setBounds(0, getHeight() - slider_width, pad_area_width - slider_width, slider_width);
  y_->setBounds(pad_area_width - slider_width, title_width, slider_width,
                getHeight() - title_width - slider_width);
  xy_pad_->setBounds(0, title_width, pad_area_width - slider_width,
                     getHeight() - title_width - slider_width);

  // Colonne de droite : SHIFT en haut, RES en bas
  int knob_x = pad_area_width + margin;
  int shift_y = content_top + jmax(0, (row_height - knob_size - label_height) / 2);
  int res_y = content_top + row_height + jmax(0, (row_height - knob_size - label_height) / 2);

  shift_->setBounds(knob_x, shift_y, knob_size, knob_size);
  resonance_->setBounds(knob_x, res_y, knob_size, knob_size);

  SynthSection::resized();
}

void FormantSection::setActive(bool active) {
  SynthSection::setActive(active);
  xy_pad_->setActive(active);
}

void FormantSection::timerCallback() {
  if (!isShowing())
    return;

  FullInterface* interface = findParentComponentOfClass<FullInterface>();
  if (interface == nullptr || !interface->isAnimating()) {
    effective_x_ = static_cast<float>(x_->getValue());
    effective_y_ = static_cast<float>(y_->getValue());
    effective_x_valid_ = true;
    effective_y_valid_ = true;
    xy_pad_->setEffectivePosition(Point<float>(effective_x_, effective_y_), false);
    return;
  }

  const auto updatePosition = [interface](SynthSlider* slider,
                                          const std::string& name,
                                          float previous,
                                          bool& position_valid) {
    if (!interface->isDestinationModulated(name)) {
      position_valid = true;
      return static_cast<float>(slider->getValue());
    }

    float effective_value = previous;
    if (interface->copyModulatedValue(name, effective_value) &&
        std::isfinite(effective_value)) {
      position_valid = true;
      return jlimit(0.0f, 1.0f, effective_value);
    }

    if (!position_valid) {
      position_valid = true;
      return static_cast<float>(slider->getValue());
    }
    return previous;
  };

  effective_x_ = updatePosition(x_.get(), "formant_x", effective_x_,
                                effective_x_valid_);
  effective_y_ = updatePosition(y_.get(), "formant_y", effective_y_,
                                effective_y_valid_);

  const bool modulated =
      interface->isDestinationModulated("formant_x") ||
      interface->isDestinationModulated("formant_y");
  xy_pad_->setEffectivePosition(Point<float>(effective_x_, effective_y_),
                                on_->getToggleState() && modulated);
}
