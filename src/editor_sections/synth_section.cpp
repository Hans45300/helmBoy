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

#include "synth_section.h"
#include <algorithm>

#include "colors.h"
#include "fonts.h"
#include "synth_gui_interface.h"
#include "synth_slider.h"

#define TITLE_WIDTH 20
#define SHADOW_WIDTH 3
#define KNOB_SIZE 40
#define SMALL_KNOB_SIZE 32
#define MODULATION_BUTTON_WIDTH 32

/**
 * @file synth_section.cpp
 * @brief Implementation of the SynthSection base UI class.
 *
 * Provides painting, layout helpers, and component management used by
 * all specific synth UI sections (oscillators, filters, LFOs, etc.).
 */

void SynthSection::reset() {
  for (auto& [name, sub_section] : sub_sections_)
    sub_section->reset();
}

void SynthSection::resized() {
  Component::resized();
}

void SynthSection::paint(Graphics& g) { }

void SynthSection::paintBackground(Graphics& g) {
  static const DropShadow button_shadow(Colour(Colors::Color_ff000000), size_ratio_ * 3.0f, Point<int>(0, 0));

  paintContainer(g);
  // Draw shadow divider.
  float shadow_top = size_ratio_ * (TITLE_WIDTH - SHADOW_WIDTH);
  int title_width = getTitleWidth();

  ColourGradient title_grad(Colour(0x28000000), 0.0f, 0.0f,
                            Colour(0x88000000), 0.0f, title_width, false);
  title_grad.addColour(shadow_top / static_cast<float>(title_width), Colour(0x48000000));

  g.setGradientFill(title_grad);
  g.fillRoundedRectangle(0, 0, getWidth(), title_width, 1.0f);

  // Draw text title.
  const float font_height = size_ratio_ * 14.0f;
  const float text_top = (title_width - font_height) * 0.5f;
  const float text_bottom = text_top + font_height;

  Colour base_title_colour = Colors::tab_heading_text;
  g.setGradientFill(ColourGradient::vertical(
      base_title_colour.brighter(0.25f), text_top,
      base_title_colour.darker(0.25f), text_bottom));

  g.setFont(Fonts::instance()->proportional_light().withPointHeight(font_height));
  g.drawText(TRANS(getName()), 0, 0, getWidth(), title_width,
            Justification::centred, true);
  
  paintKnobShadows(g);
  paintChildrenBackgrounds(g);
}

void SynthSection::paintContainer(Graphics& g) {
  g.setColour(Colour(Colors::Color_ff303030));
  g.fillRoundedRectangle(0, 0, getWidth(), getHeight(), size_ratio_ * 3.0f);
}

void SynthSection::setSizeRatio(float ratio) {
  size_ratio_ = ratio;

  for (auto& [name, sub_section] : sub_sections_)
    sub_section->setSizeRatio(ratio);
}

void SynthSection::paintKnobShadows(Graphics& g) {
  for (auto& [name, slider] : slider_lookup_) {
    if (slider == nullptr)
      continue;
    if (!slider->isVisible() || slider->getWidth() <= 0 || slider->getHeight() <= 0)
      continue;
    slider->drawShadow(g);
  }
}

void SynthSection::paintChildrenBackgrounds(Graphics& g) {
  for (auto& [name, sub_section] : sub_sections_)
    paintChildBackground(g, sub_section);

}

void SynthSection::paintChildBackground(Graphics& g, SynthSection* child) {
  g.saveState();
  g.reduceClipRegion(child->getBounds());
  g.setOrigin(child->getPosition());
  child->paintBackground(g);
  g.restoreState();
}

void SynthSection::sliderValueChanged(Slider* moved_slider) {
  std::string name = moved_slider->getName().toStdString();
  SynthGuiInterface* parent = findParentComponentOfClass<SynthGuiInterface>();
  if (parent)
    parent->getSynth()->valueChangedInternal(name, moved_slider->getValue());
}

void SynthSection::buttonClicked(juce::Button *clicked_button) {
  std::string name = clicked_button->getName().toStdString();
  SynthGuiInterface* parent = findParentComponentOfClass<SynthGuiInterface>();
  if (parent)
    parent->getSynth()->valueChangedInternal(name, clicked_button->getToggleState() ? 1.0 : 0.0);
}

void SynthSection::guiChanged(SynthButton* button) {
  if (button == activator_)
    setActive(activator_->getToggleStateValue().getValue());
}

void SynthSection::addButton(Button* button, bool show) {
  button_lookup_[button->getName().toStdString()] = button;
  all_buttons_[button->getName().toStdString()] = button;
  button->addListener(this);
  if (show)
    addAndMakeVisible(button);
}

void SynthSection::addModulationButton(ModulationButton* button, bool show) {
  modulation_buttons_[button->getName().toStdString()] = button;
  all_modulation_buttons_[button->getName().toStdString()] = button;
  if (show)
    addAndMakeVisible(button);
}

void SynthSection::addSlider(SynthSlider* slider, bool show) {
  slider_lookup_[slider->getName().toStdString()] = slider;
  all_sliders_[slider->getName().toStdString()] = slider;
  slider->addListener(this);
  if (show)
    addAndMakeVisible(slider);
}

void SynthSection::addSubSection(SynthSection* sub_section, bool show) {
  sub_sections_[sub_section->getName().toStdString()] = sub_section;

  std::map<std::string, SynthSlider*> sub_sliders = sub_section->getAllSliders();
  all_sliders_.insert(sub_sliders.begin(), sub_sliders.end());

  std::map<std::string, Button*> sub_buttons = sub_section->getAllButtons();
  all_buttons_.insert(sub_buttons.begin(), sub_buttons.end());

  std::map<std::string, ModulationButton*> sub_mod_buttons = sub_section->getAllModulationButtons();
  all_modulation_buttons_.insert(sub_mod_buttons.begin(), sub_mod_buttons.end());

  if (show)
    addAndMakeVisible(sub_section);
}

void SynthSection::setActivator(SynthButton* activator) {
  activator_ = activator;
  setActive(activator_->getToggleStateValue().getValue());
  activator->addButtonListener(this);
}

float SynthSection::getTitleWidth() {
  return size_ratio_ * TITLE_WIDTH;
}

float SynthSection::getStandardKnobSize() {
  return size_ratio_ * KNOB_SIZE;
}

float SynthSection::getSmallKnobSize() {
  return size_ratio_ * SMALL_KNOB_SIZE;
}

float SynthSection::getModButtonWidth() {
  return size_ratio_ * MODULATION_BUTTON_WIDTH;
}

void SynthSection::drawTextForComponent(Graphics &g, String text, Component *component, int space) {
  float room = size_ratio_ * 30.0f;
  float height = size_ratio_ * 10.0f;
  float adjust_space = size_ratio_ * space;
  g.drawText(text, component->getX() - room,
             component->getY() + component->getHeight() + adjust_space,
             component->getWidth() + 2 * room, height, Justification::centred, false);
}

void SynthSection::setActive(bool active) {
  for (auto& [name, slider] : slider_lookup_)
    slider->setActive(active);
  for (auto& [name, sub_section] : sub_sections_)
    sub_section->setActive(active);
}

void SynthSection::animate(bool animate) {
  for (auto& [name, sub_section] : sub_sections_)
    sub_section->animate(animate);
}

void SynthSection::setAllValues(mopo::control_map& controls) {
  for (auto& slider : all_sliders_) {
    if (controls.count(slider.first)) {
      slider.second->setValue(controls[slider.first]->value(),
                              NotificationType::dontSendNotification);
      slider.second->valueChanged();
    }
  }

  for (auto& button : all_buttons_) {
    if (controls.count(button.first)) {
      bool toggle = controls[button.first]->value();
      button.second->setToggleState(toggle, NotificationType::dontSendNotification);
    }
  }

  repaint();
}

void SynthSection::setAllValues(
    const std::vector<std::pair<std::string, double>>& values) {
  auto findValue = [&values](const std::string& name) -> const double* {
    auto value = std::lower_bound(values.begin(), values.end(), name,
        [](const auto& entry, const std::string& key) { return entry.first < key; });
    return value != values.end() && value->first == name ? &value->second : nullptr;
  };

  for (auto& [name, slider] : all_sliders_) {
    if (const auto* value = findValue(name)) {
      slider->setValue(*value, NotificationType::dontSendNotification);
      slider->valueChanged();
    }
  }

  for (auto& [name, button] : all_buttons_) {
    if (const auto* value = findValue(name))
      button->setToggleState(*value, NotificationType::dontSendNotification);
  }

  repaint();
}

void SynthSection::setValue(const std::string& name, double value,
                            NotificationType notification) {
  if (all_sliders_.count(name)) {
    all_sliders_[name]->setValue(value, notification);
    all_sliders_[name]->notifyGuis();
  }
  if (all_buttons_.count(name))
    all_buttons_[name]->setToggleState(value, notification);
}
