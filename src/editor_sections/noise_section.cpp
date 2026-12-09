#include "noise_section.h"

#include "colors.h"
#include "fonts.h"

/**
 * @file noise_section.cpp
 * @brief Implementation of the NoiseSection UI.
 */

NoiseSection::NoiseSection(String name) : SynthSection(name) {
  addSlider((noise_color_ = std::make_unique<SynthSlider>("noise_color")).get());
  noise_color_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  noise_color_->setTooltip(TRANS("Noise color: Brown to Violet"));

  addSlider((noise_rate_ = std::make_unique<SynthSlider>("noise_rate")).get());
  noise_rate_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  noise_rate_->setTooltip(TRANS("Noise sample rate (Sample & Hold)"));

  addSlider((noise_density_ = std::make_unique<SynthSlider>("noise_density")).get());
  noise_density_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  noise_density_->setTooltip(TRANS("Noise impulse density (Crackle to Continuous)"));

  addSlider((noise_resonance_ = std::make_unique<SynthSlider>("noise_resonance")).get());
  noise_resonance_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  noise_resonance_->setTooltip(TRANS("Noise resonance (Low to High)"));

  addSlider((noise_drive_ = std::make_unique<SynthSlider>("noise_drive")).get());
  noise_drive_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  noise_drive_->setTooltip(TRANS("Noise drive (Soft to Hard)"));
}

NoiseSection::~NoiseSection() {
  noise_color_ = nullptr;
  noise_rate_ = nullptr;
  noise_density_ = nullptr;
  noise_resonance_ = nullptr;
  noise_drive_ = nullptr;
}

void NoiseSection::paintBackground(Graphics& g) {
  SynthSection::paintBackground(g);

  g.setColour(Colors::control_label_text);
  g.setFont(Fonts::instance()->proportional_regular().withPointHeight(size_ratio_ * 9.0f));
  drawTextForComponent(g, TRANS("COLOR"), noise_color_.get());
  drawTextForComponent(g, TRANS("RES"), noise_resonance_.get());
  drawTextForComponent(g, TRANS("DRIVE"), noise_drive_.get());
  drawTextForComponent(g, TRANS("RATE"), noise_rate_.get());
  drawTextForComponent(g, TRANS("DENS"), noise_density_.get());
}

void NoiseSection::resized() {
  int title_width = getTitleWidth();
  int knob_width = getSmallKnobSize();
  int label_height = static_cast<int>(size_ratio_ * 10.0f);

  int content_top = title_width + static_cast<int>(size_ratio_ * 2.0f);
  int content_height = getHeight() - content_top;
  int row_height = content_height / 2;

  // Rangée 1 (en haut, 3 potentiomètres) : COLOR, RES, DRIVE
  int top_y = content_top + (row_height - knob_width - label_height) / 2;
  int top_space = (getWidth() - 3 * knob_width) / 4;
  noise_color_->setBounds(top_space, top_y, knob_width, knob_width);
  noise_resonance_->setBounds(2 * top_space + knob_width, top_y, knob_width, knob_width);
  noise_drive_->setBounds(3 * top_space + 2 * knob_width, top_y, knob_width, knob_width);

  // Rangée 2 (en bas, 2 potentiomètres en quinconce) : RATE, DENS
  int bottom_y = content_top + row_height + (row_height - knob_width - label_height) / 2;
  int bottom_space = (getWidth() - 2 * knob_width) / 3;
  noise_rate_->setBounds(bottom_space, bottom_y, knob_width, knob_width);
  noise_density_->setBounds(2 * bottom_space + knob_width, bottom_y, knob_width, knob_width);

  SynthSection::resized();
}