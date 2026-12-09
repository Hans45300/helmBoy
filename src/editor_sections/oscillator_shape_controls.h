#pragma once

#include "colors.h"
#include "synth_slider.h"

#include <BinaryData.h>
#include <array>
#include <memory>

/** @brief Shared compact shape controls for OSC1, OSC2, SUB and LFOs. */
class OscillatorShapeControls {
  public:
    explicit OscillatorShapeControls(const juce::String& prefix) {
      const auto makeSlider = [&](const char* suffix, const juce::String& tooltip, bool bipolar) {
        auto slider = std::make_unique<SynthSlider>(prefix + suffix);
        slider->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider->setTooltip(tooltip);
        if (bipolar)
          slider->setBipolar();
        return slider;
      };

      sliders_[0] = makeSlider("_phase_offset", TRANS("Phase Offset"), true);
      sliders_[1] = makeSlider("_phase_stretch", TRANS("Phase Stretch"), true);
      sliders_[2] = makeSlider("_bend", TRANS("Bend"), true);
      sliders_[3] = makeSlider("_fold_amount", TRANS("Fold Amount"), false);
      sliders_[4] = makeSlider("_fold_threshold", TRANS("Fold Threshold"), false);

      icons_[0] = loadIcon(BinaryData::phase_svg, BinaryData::phase_svgSize);
      icons_[1] = loadIcon(BinaryData::stretch_svg, BinaryData::stretch_svgSize);
      icons_[2] = loadIcon(BinaryData::bend_svg, BinaryData::bend_svgSize);
      icons_[3] = loadIcon(BinaryData::fold_amount_svg, BinaryData::fold_amount_svgSize);
      icons_[4] = loadIcon(BinaryData::fold_threshold_svg, BinaryData::fold_threshold_svgSize);
    }

    const auto& sliders() const { return sliders_; }
    SynthSlider* phaseOffset() const { return sliders_[0].get(); }
    SynthSlider* phaseStretch() const { return sliders_[1].get(); }

    static int preferredHeight(float scale) { return juce::roundToInt(40.0f * scale); }

    /** Loads a shaping icon using the sections' text-label colour. */
    static std::unique_ptr<juce::Drawable> loadIcon(const char* data, int size) {
      auto icon = juce::Drawable::createFromImageData(data, static_cast<std::size_t>(size));
      jassert(icon != nullptr);
      if (icon != nullptr)
        icon->replaceColour(juce::Colours::white, Colors::control_label_text);
      return icon;
    }

    /** Positions a knob with its icon below it; returns the icon's bounds. */
    static juce::Rectangle<int> layoutControl(SynthSlider& slider, int center_x, int top,
                                               int knob_size, int icon_size, int gap) {
      slider.setBounds(center_x - knob_size / 2, top, knob_size, knob_size);
      return { center_x - icon_size / 2, top + knob_size + gap, icon_size, icon_size };
    }

    /** Draws an icon label with the same inactive opacity for oscillators and LFOs. */
    static void paintIcon(juce::Graphics& g, juce::Drawable* icon,
                          juce::Rectangle<int> bounds, bool active) {
      if (icon != nullptr && !bounds.isEmpty())
        icon->drawWithin(g, bounds.toFloat(), juce::RectanglePlacement::centred,
                         active ? 1.0f : 0.4f);
    }

    /** Lays the five knobs out on one row, each with its icon label centred below it. */
    void setBounds(juce::Rectangle<int> bounds) {
      const int count = static_cast<int>(sliders_.size());
      const int cell_width = bounds.getWidth() / count;
      // Icons take the height of a text label (10 of the 40 preferred units).
      const int icon_size = bounds.getHeight() / 4;
      const int gap = bounds.getHeight() / 20;
      const int knob_size = juce::jmax(0, juce::jmin(bounds.getHeight() - icon_size - gap,
                                                     cell_width * 4 / 5));
      const int top = bounds.getY() + (bounds.getHeight() - knob_size - gap - icon_size) / 2;
      const int start_x = bounds.getX() + (bounds.getWidth() - cell_width * count) / 2;
      for (int i = 0; i < count; ++i) {
        const int center_x = start_x + i * cell_width + cell_width / 2;
        icon_bounds_[i] = layoutControl(*sliders_[i], center_x, top, knob_size, icon_size, gap);
      }
    }

    /** Draws the icon labels in the same colour as the sections' text labels. */
    void paintIcons(juce::Graphics& g) {
      for (std::size_t i = 0; i < icons_.size(); ++i)
        paintIcon(g, icons_[i].get(), icon_bounds_[i], sliders_[i]->isActive());
    }

  private:
    std::array<std::unique_ptr<SynthSlider>, 5> sliders_;
    std::array<std::unique_ptr<juce::Drawable>, 5> icons_;
    std::array<juce::Rectangle<int>, 5> icon_bounds_;
};
