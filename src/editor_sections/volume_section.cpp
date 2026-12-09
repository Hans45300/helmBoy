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

#include "volume_section.h"
#include "colors.h"
#include "full_interface.h"
#include "fonts.h"
#include "synth_base.h"
#include "synth_gui_interface.h"
#include "synth_slider.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float kMaximumGain = 2.0f;
constexpr int kGradientSegments = 100;

struct VolumeLayout {
  int title_width;
  int meter_height;
  int meter_gap;
  int label_width;
  int controls_y;
  int controls_height;
  int knob_size;
  int controls_gap;
  int icon_box_width;
  int left_col_width;
  int right_col_x;
  int width_knob_y;
  int pan_knob_y;
};

VolumeLayout computeVolumeLayout(int width, int height, int title_width, float size_ratio, int small_knob_size) {
  VolumeLayout l {};
  l.title_width = title_width;
  const int inner_height = height - title_width;
  const int top_row_height = inner_height / 2;
  const int bottom_row_height = inner_height - top_row_height;

  l.meter_gap = juce::roundToInt(size_ratio * 2.0f);
  l.meter_height = (top_row_height - l.meter_gap) / 2;
  l.controls_y = title_width + top_row_height;
  l.controls_height = bottom_row_height;
  l.label_width = juce::roundToInt(size_ratio * 9.0f);
  l.controls_gap = juce::roundToInt(size_ratio * 4.0f);
  l.icon_box_width = juce::roundToInt(size_ratio * 24.0f);

  // Taille identique pour les deux knobs, adaptée à la hauteur de chaque rangée
  l.knob_size = std::min({ small_knob_size, top_row_height, bottom_row_height });

  // Colonne de droite : 1 seul knob + gap + icône (exactement la largeur qu'occupait PAN seul auparavant)
  const int right_col_width = l.knob_size + l.controls_gap + l.icon_box_width;

  // Colonne de gauche : tout le reste de la largeur pour Peak Meters + Volume
  l.left_col_width = width - right_col_width - l.controls_gap;
  l.right_col_x = l.left_col_width + l.controls_gap;

  // Centrage vertical de chaque knob dans sa rangée respective (haut = Stereo Width, bas = Pan)
  l.width_knob_y = title_width + (top_row_height - l.knob_size) / 2;
  l.pan_knob_y = l.controls_y + (bottom_row_height - l.knob_size) / 2;

  return l;
}

class CpuPeakMeter : public Component, private Timer {
  public:
    explicit CpuPeakMeter(bool left) : left_(left) { startTimerHz(30); }

    ~CpuPeakMeter() override { stopTimer(); }

    void paint(Graphics& g) override {
      const float width = static_cast<float>(getWidth());
      const float height = static_cast<float>(getHeight());
      if (width <= 0.0f || height <= 0.0f)
        return;

      const float threshold_x = width / std::sqrt(kMaximumGain);
      g.setColour(Colour(Colors::Color_ff222222));
      g.fillRect(threshold_x, 0.0f, width - threshold_x, height);
      g.setColour(Colour(Colors::Color_ff888888));
      g.fillRect(threshold_x - 1.0f, 0.0f, 2.0f, height);

      const float fill_width = width * std::sqrt(
          std::clamp(peak_ / kMaximumGain, 0.0f, 1.0f));

      if (fill_width > 0.0f) {
        g.setGradientFill(juce::ColourGradient::horizontal(Colors::sliderBase, 0.0f,
                                                        Colors::sliderMax, width));
        g.fillRect(0.0f, 0.0f, fill_width, height);
      }
    }

  private:
    void timerCallback() override {
      if (!isShowing())
        return;
      auto* interface = findParentComponentOfClass<FullInterface>();
      if (interface == nullptr || !interface->isAnimating())
        return;
      if (synth_ == nullptr) {
        if (auto* gui = findParentComponentOfClass<SynthGuiInterface>())
          synth_ = gui->getSynth();
      }
      if (synth_ == nullptr)
        return;
      const float next_peak = synth_->getVisualPeak(left_);
      if (std::isfinite(next_peak) && std::abs(next_peak - peak_) >= 0.001f) {
        peak_ = next_peak;
        repaint();
      }
    }

    SynthBase* synth_ = nullptr;
    float peak_ = 0.0f;
    bool left_;
};
} // namespace

/**
 * @file volume_section.cpp
 * @brief Implementation of VolumeSection UI (volume slider + peak meters).
 */

VolumeSection::VolumeSection(String name) : SynthSection(name) {
  addSlider((volume_ = std::make_unique<SynthSlider>("volume")).get());
  volume_->setTooltip(TRANS("Volume"));
  addSlider((pan_ = std::make_unique<SynthSlider>("pan")).get());
  addSlider((stereo_width_ = std::make_unique<SynthSlider>("stereo_width")).get());
  addAndMakeVisible((peak_meter_left_ = std::make_unique<CpuPeakMeter>(true)).get());
  addAndMakeVisible((peak_meter_right_ = std::make_unique<CpuPeakMeter>(false)).get());
  volume_->setSliderStyle(Slider::LinearBar);
  volume_->setPopupPlacement(BubbleComponent::below, 0);
  pan_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  pan_->setTooltip(TRANS("Pan"));
  stereo_width_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  stereo_width_->setTooltip(TRANS("Stereo Width"));

}

VolumeSection::~VolumeSection() {
  volume_ = nullptr;
  pan_ = nullptr;
  stereo_width_ = nullptr;
}

void VolumeSection::paintBackground(Graphics& g) {
  SynthSection::paintBackground(g);

  const auto l = computeVolumeLayout(getWidth(), getHeight(), getTitleWidth(),
                                     size_ratio_, static_cast<int>(getSmallKnobSize()));

  g.setColour(Colors::control_label_text);
  g.setFont(Fonts::instance()->proportional_regular().withPointHeight(size_ratio_ * 8.0f));
  g.drawText("L", 0, l.title_width, l.label_width, l.meter_height, Justification::centred, false);
  g.drawText("R", 0, l.title_width + l.meter_height + l.meter_gap,
             l.label_width, l.meter_height, Justification::centred, false);

  const float icon_height = size_ratio_ * 9.0f;
  const float icon_width = size_ratio_ * 15.0f;
  const float icon_x = l.right_col_x + l.knob_size + l.controls_gap +
                       (l.icon_box_width - icon_width) * 0.5f;

  // Icône STEREO WIDTH en haut à droite (centrée verticalement sur le knob du haut)
  Path width_path = Drawable::parseSVGPath("M 11,6 L 11,16 L 2,16 Z M 13,6 L 13,16 L 22,16 Z");
  const float width_icon_y = l.width_knob_y + (l.knob_size - icon_height) * 0.5f;
  width_path.applyTransform(width_path.getTransformToScaleToFit(
      icon_x, width_icon_y, icon_width, icon_height, true));
  g.fillPath(width_path);

  // Icône PAN en bas à droite (centrée verticalement sur le knob du bas)
  Path pan_path = Drawable::parseSVGPath("M 2,6 L 2,16 L 11,16 Z M 22,6 L 22,16 L 13,16 Z");
  const float pan_icon_y = l.pan_knob_y + (l.knob_size - icon_height) * 0.5f;
  pan_path.applyTransform(pan_path.getTransformToScaleToFit(
      icon_x, pan_icon_y, icon_width, icon_height, true));
  g.fillPath(pan_path);
}

void VolumeSection::resized() {
  const auto l = computeVolumeLayout(getWidth(), getHeight(), getTitleWidth(),
                                     size_ratio_, static_cast<int>(getSmallKnobSize()));

  // Peak meters et Volume alignés sur toute la colonne de gauche
  peak_meter_left_->setBounds(l.label_width, l.title_width,
                              l.left_col_width - l.label_width, l.meter_height);
  peak_meter_right_->setBounds(l.label_width, l.title_width + l.meter_height + l.meter_gap,
                               l.left_col_width - l.label_width, l.meter_height);
  volume_->setBounds(0, l.controls_y, l.left_col_width, l.controls_height);

  // Les deux knobs empilés verticalement dans la colonne de droite
  stereo_width_->setBounds(l.right_col_x, l.width_knob_y, l.knob_size, l.knob_size);
  pan_->setBounds(l.right_col_x, l.pan_knob_y, l.knob_size, l.knob_size);

  SynthSection::resized();
}
