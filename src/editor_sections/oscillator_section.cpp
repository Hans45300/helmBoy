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

#include "oscillator_section.h"

#include "colors.h"
#include "fonts.h"
#include "synth_button.h"
#include "synth_slider.h"
#include "tempo_selector.h"
#include "text_look_and_feel.h"

#define WAVE_RESOLUTION 256
#define CROSS_MOD_WIDTH_PERCENT 0.2
#define KNOB_SECTION_HEIGHT 75
#define TEXT_WIDTH 56
#define TEXT_HEIGHT 16
#define WAVE_SELECTOR_HEIGHT 20

namespace {
  enum class ModulationSymbol { RingModulation, FrequencyModulation, CrossModulation };

  // Roboto has no glyphs for U+2297 or U+292D, so these labels are drawn as paths
  // in the box that drawTextForComponent uses for text labels. Phi is drawn the
  // same way so that it shares the ring modulation circle size and centre.
  void drawModulationSymbol(Graphics& g, ModulationSymbol symbol,
                            const Component& component, float size_ratio) {
    const float height = size_ratio * 10.0f;
    const float thickness = jmax(1.0f, size_ratio);
    const Point<float> centre(component.getBounds().toFloat().getCentreX(),
                              component.getBottom() + height / 2.0f);
    const float radius = 0.35f * height;

    if (symbol == ModulationSymbol::RingModulation) {
      g.drawEllipse(Rectangle<float>(2.0f * radius, 2.0f * radius).withCentre(centre),
                    thickness);
      const float arm = radius * MathConstants<float>::sqrt2 / 2.0f;
      g.drawLine(centre.x - arm, centre.y - arm, centre.x + arm, centre.y + arm, thickness);
      g.drawLine(centre.x - arm, centre.y + arm, centre.x + arm, centre.y - arm, thickness);
      return;
    }

    if (symbol == ModulationSymbol::FrequencyModulation) {
      g.drawEllipse(Rectangle<float>(2.0f * radius, 2.0f * radius).withCentre(centre),
                    thickness);
      g.drawLine(centre.x, centre.y - 0.5f * height, centre.x, centre.y + 0.5f * height,
                 thickness);
      return;
    }

    const float half_width = 0.68f * height;
    const float half_height = 0.34f * height;
    const float head_width = 0.38f * height;
    const float head_length = 0.34f * height;
    Path arrows;
    arrows.addArrow({centre.x - half_width, centre.y - half_height,
                     centre.x + half_width, centre.y + half_height},
                    thickness, head_width, head_length);
    arrows.addArrow({centre.x - half_width, centre.y + half_height,
                     centre.x + half_width, centre.y - half_height},
                    thickness, head_width, head_length);
    g.fillPath(arrows);
  }

  /** Draws a text-style toggle with a vector symbol instead of its button text.
   *  The embedded Roboto and Droid Sans Mono fonts lack these symbol glyphs. */
  class SymbolButtonLookAndFeel : public TextLookAndFeel {
    public:
      enum class Symbol { HardSync, Harmonize };

      explicit SymbolButtonLookAndFeel(Symbol symbol) : symbol_(symbol) { }

      void drawToggleButton(Graphics& g, ToggleButton& button,
                            bool hover, bool is_down) override {
        TextLookAndFeel::drawToggleButton(g, button, hover, is_down);
        // Black on the yellow active background, white on the inactive one.
        const bool dark = symbol_ == Symbol::Harmonize && button.getToggleState();
        g.setColour(dark ? Colours::black : Colours::white);
        const auto bounds = button.getLocalBounds().toFloat();
        if (symbol_ == Symbol::HardSync)
          drawHardSync(g, bounds);
        else
          drawBeamedNotes(g, bounds);
      }

      static SymbolButtonLookAndFeel* hardSync() {
        static SymbolButtonLookAndFeel instance(Symbol::HardSync);
        return &instance;
      }

      static SymbolButtonLookAndFeel* harmonize() {
        static SymbolButtonLookAndFeel instance(Symbol::Harmonize);
        return &instance;
      }

    private:
      // An arrow pointing at a vertical bar.
      static void drawHardSync(Graphics& g, Rectangle<float> bounds) {
        const float height = 0.6f * bounds.getHeight();
        const float thickness = jmax(1.0f, 0.1f * height);
        const float left = bounds.getCentreX() - 0.75f * height;
        const float bar_x = bounds.getCentreX() + 0.75f * height;
        const float top = bounds.getCentreY() - height / 2.0f;
        const float centre_y = bounds.getCentreY();

        Path arrow;
        arrow.addArrow({left, centre_y, bar_x - 1.5f * thickness, centre_y},
                       thickness, 0.6f * height, 0.5f * height);
        g.fillPath(arrow);
        g.drawLine(bar_x, top, bar_x, top + height, thickness);
      }

      // Two beamed eighth notes, as in U+266B.
      static void drawBeamedNotes(Graphics& g, Rectangle<float> bounds) {
        const float height = 0.55f * bounds.getHeight();
        const float width = 0.8f * height;
        const float stem = jmax(1.0f, 0.08f * height);
        const float head_width = 0.36f * height;
        const float head_height = 0.26f * height;
        const float left = bounds.getCentreX() - width / 2.0f;
        const float top = bounds.getCentreY() - height / 2.0f;
        const float head_y = top + height - head_height / 2.0f;

        for (const float head_x : {left + head_width / 2.0f, left + width - head_width / 2.0f}) {
          Path head;
          head.addEllipse(Rectangle<float>(head_width, head_height).withCentre({head_x, head_y}));
          head.applyTransform(AffineTransform::rotation(-0.35f, head_x, head_y));
          g.fillPath(head);
          const float stem_x = head_x + head_width / 2.0f - stem;
          g.fillRect(Rectangle<float>(stem_x, top, stem, head_y - top));
        }

        const float beam_left = left + head_width - stem;
        const float beam_right = left + width;
        g.fillRect(Rectangle<float>(beam_left, top, beam_right - beam_left, 0.2f * height));
      }

      Symbol symbol_;
  };
} // namespace

OscillatorSection::OscillatorSection(String name) : SynthSection(name) {
  static const int UNISON_DRAG_SENSITIVITY = 100;
  static const int TRANSPOSE_MOUSE_SENSITIVITY = 800;

  addSlider((wave_selector_1_ = std::make_unique<WaveSelector>(
      "osc_1_waveform", WaveSelectorKind::Oscillator)).get());
  wave_selector_1_->setSliderStyle(Slider::LinearBar);
  wave_selector_1_->setStringLookup(mopo::strings::oscillator_waveforms);
  wave_selector_1_->setPopupPlacement(BubbleComponent::above);

  addSlider((wave_selector_2_ = std::make_unique<WaveSelector>(
      "osc_2_waveform", WaveSelectorKind::Oscillator)).get());
  wave_selector_2_->setSliderStyle(Slider::LinearBar);
  wave_selector_2_->setStringLookup(mopo::strings::oscillator_waveforms);
  wave_selector_2_->setPopupPlacement(BubbleComponent::above);

  addAndMakeVisible((wave_viewer_1_ = std::make_unique<WaveViewer>(WAVE_RESOLUTION)).get());
  wave_viewer_1_->setWaveSlider(wave_selector_1_.get());
  addAndMakeVisible((wave_viewer_2_ = std::make_unique<WaveViewer>(WAVE_RESOLUTION)).get());
  wave_viewer_2_->setWaveSlider(wave_selector_2_.get());

  addSlider((cross_modulation_ = std::make_unique<SynthSlider>("cross_modulation")).get());
  cross_modulation_->setTooltip(TRANS("Cross modulation"));
  cross_modulation_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);

  addSlider((fm_amount_ = std::make_unique<SynthSlider>("FM_amount")).get());
  fm_amount_->setTooltip(TRANS("Frequency modulation amount"));
  fm_amount_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);

  addSlider((ring_mod_ = std::make_unique<SynthSlider>("ring_modulation")).get());
  ring_mod_->setTooltip(TRANS("Ring modulation"));
  ring_mod_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);

  for (const auto& slider : shape_controls_1_.sliders())
    addSlider(slider.get());
  for (const auto& slider : shape_controls_2_.sliders())
    addSlider(slider.get());

  wave_viewer_1_->setPhaseStretchSlider(shape_controls_1_.phaseStretch());
  wave_viewer_1_->setPhaseOffsetSlider(shape_controls_1_.phaseOffset());
  wave_viewer_2_->setPhaseStretchSlider(shape_controls_2_.phaseStretch());
  wave_viewer_2_->setPhaseOffsetSlider(shape_controls_2_.phaseOffset());
  wave_viewer_1_->setShapingSliders(shape_controls_1_.sliders()[2].get(),
                                   shape_controls_1_.sliders()[3].get(),
                                   shape_controls_1_.sliders()[4].get());
  wave_viewer_2_->setShapingSliders(shape_controls_2_.sliders()[2].get(),
                                   shape_controls_2_.sliders()[3].get(),
                                   shape_controls_2_.sliders()[4].get());

  addSlider((transpose_1_ = std::make_unique<SynthSlider>("osc_1_transpose")).get());
  transpose_1_->setTooltip(TRANS("Osc 1 Transpose"));
  transpose_1_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  transpose_1_->setBipolar();
  transpose_1_->setMouseDragSensitivity(TRANSPOSE_MOUSE_SENSITIVITY);

  addSlider((transpose_2_ = std::make_unique<SynthSlider>("osc_2_transpose")).get());
  transpose_2_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  transpose_2_->setTooltip(TRANS("Osc 2 Transpose"));
  transpose_2_->setBipolar();
  transpose_2_->setMouseDragSensitivity(TRANSPOSE_MOUSE_SENSITIVITY);

  addSlider((tune_1_ = std::make_unique<SynthSlider>("osc_1_tune")).get());
  tune_1_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  tune_1_->setTooltip(TRANS("Osc 1 Tune"));
  tune_1_->setBipolar();

  addSlider((tune_2_ = std::make_unique<SynthSlider>("osc_2_tune")).get());
  tune_2_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  tune_2_->setTooltip(TRANS("Osc 2 Tune"));
  tune_2_->setBipolar();

  addSlider((unison_detune_1_ = std::make_unique<SynthSlider>("osc_1_unison_detune")).get());
  unison_detune_1_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  unison_detune_1_->setLookAndFeel(TextLookAndFeel::instance());
  unison_detune_1_->setTooltip(TRANS("Osc 1 Unison Detune"));

  addSlider((unison_detune_2_ = std::make_unique<SynthSlider>("osc_2_unison_detune")).get());
  unison_detune_2_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  unison_detune_2_->setLookAndFeel(TextLookAndFeel::instance());
  unison_detune_2_->setTooltip(TRANS("Osc 2 Unison Detune"));

  addSlider((unison_voices_1_ = std::make_unique<SynthSlider>("osc_1_unison_voices")).get());
  unison_voices_1_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  unison_voices_1_->setLookAndFeel(TextLookAndFeel::instance());
  unison_voices_1_->setMouseDragSensitivity(UNISON_DRAG_SENSITIVITY);
  unison_voices_1_->setTooltip(TRANS("Osc 1 Unison Voices"));

  addSlider((unison_voices_2_ = std::make_unique<SynthSlider>("osc_2_unison_voices")).get());
  unison_voices_2_->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  unison_voices_2_->setLookAndFeel(TextLookAndFeel::instance());
  unison_voices_2_->setMouseDragSensitivity(UNISON_DRAG_SENSITIVITY);
  unison_voices_2_->setTooltip(TRANS("Osc 2 Unison Voices"));

  addButton((unison_harmonize_1_ = std::make_unique<SynthButton>("unison_1_harmonize")).get());
  unison_harmonize_1_->setLookAndFeel(SymbolButtonLookAndFeel::harmonize());
  unison_harmonize_1_->setButtonText({});
  unison_harmonize_1_->setTitle(TRANS("Osc 1 Unison Harmonize"));
  unison_harmonize_1_->setTooltip(TRANS("Osc 1 Unison Harmonize"));

  addButton((unison_harmonize_2_ = std::make_unique<SynthButton>("unison_2_harmonize")).get());
  unison_harmonize_2_->setLookAndFeel(SymbolButtonLookAndFeel::harmonize());
  unison_harmonize_2_->setButtonText({});
  unison_harmonize_2_->setTitle(TRANS("Osc 2 Unison Harmonize"));
  unison_harmonize_2_->setTooltip(TRANS("Osc 2 Unison Harmonize"));

  addButton((hard_sync_ = std::make_unique<SynthButton>("osc_hard_sync")).get());
  hard_sync_->setLookAndFeel(SymbolButtonLookAndFeel::hardSync());
  hard_sync_->setButtonText({});
  hard_sync_->setTitle(TRANS("Hard Sync"));
  hard_sync_->setTooltip(TRANS("Hard Sync"));
}

/**
 * @file oscillator_section.cpp
 * @brief Implementation of the oscillator UI section.
 */

OscillatorSection::~OscillatorSection() {
  wave_viewer_1_ = nullptr;
  wave_viewer_2_ = nullptr;
  wave_selector_1_ = nullptr;
  wave_selector_2_ = nullptr;
  transpose_1_ = nullptr;
  transpose_2_ = nullptr;
  tune_1_ = nullptr;
  tune_2_ = nullptr;
  unison_voices_1_ = nullptr;
  unison_voices_2_ = nullptr;
  unison_detune_1_ = nullptr;
  unison_detune_2_ = nullptr;
  unison_harmonize_1_ = nullptr;
  unison_harmonize_2_ = nullptr;
  hard_sync_ = nullptr;
  cross_modulation_ = nullptr;
  fm_amount_ = nullptr;
  ring_mod_ = nullptr;
}

void OscillatorSection::paint(Graphics& g) {
  shape_controls_1_.paintIcons(g);
  shape_controls_2_.paintIcons(g);
}

void OscillatorSection::paintBackground(Graphics& g) {
  static const DropShadow component_shadow(Colour(Colors::Color_99000000), 4, Point<int>(0, 0));
  float extra_knob_padding = size_ratio_ * 4.0f;

  SynthSection::paintBackground(g);

  g.setColour(Colors::background);
  g.fillEllipse(transpose_1_->getBounds().toFloat().expanded(extra_knob_padding));
  g.fillEllipse(tune_1_->getBounds().toFloat().expanded(extra_knob_padding));
  g.fillEllipse(transpose_2_->getBounds().toFloat().expanded(extra_knob_padding));
  g.fillEllipse(tune_2_->getBounds().toFloat().expanded(extra_knob_padding));

  g.setColour(Colour(Colors::Color_ff303030));
  g.fillRect(0.0f, 1.0f * tune_1_->getBottom() + size_ratio_ * 2.0f,
             1.0f * getWidth(), size_ratio_ * 5.0f);

  g.setColour(Colour(Colors::audio_highlight));
  g.strokePath(top_left_cross_path_, PathStrokeType(1.0f));
  g.strokePath(top_right_cross_path_, PathStrokeType(1.0f));
  g.strokePath(bottom_left_cross_path_, PathStrokeType(1.0f));
  g.strokePath(bottom_right_cross_path_, PathStrokeType(1.0f));

  g.setColour(Colors::control_label_text);
  g.setFont(Fonts::instance()->proportional_regular().withPointHeight(size_ratio_ * 10.0f));

  drawModulationSymbol(g, ModulationSymbol::CrossModulation, *cross_modulation_, size_ratio_);
  drawModulationSymbol(g, ModulationSymbol::FrequencyModulation, *fm_amount_, size_ratio_);
  drawModulationSymbol(g, ModulationSymbol::RingModulation, *ring_mod_, size_ratio_);

  g.setFont(Fonts::instance()->proportional_regular().withPointHeight(size_ratio_ * 8.0f));
  const String transpose_label = String::charToString(0x266a);
  const String tune_label = String::charToString(0x266d) + "/" + String::charToString(0x266f);
  drawTextForComponent(g, transpose_label, transpose_1_.get());
  drawTextForComponent(g, transpose_label, transpose_2_.get());
  drawTextForComponent(g, tune_label, tune_1_.get());
  drawTextForComponent(g, tune_label, tune_2_.get());

  component_shadow.drawForRectangle(g, wave_viewer_1_->getBounds());
  component_shadow.drawForRectangle(g, wave_viewer_2_->getBounds());

  g.setColour(Colour(Colors::Color_ff424242));
  paintKnobShadows(g);
}

void OscillatorSection::resized() {
  int title_width = getTitleWidth();
  int knob_width = getStandardKnobSize();
  int modulation_knob_width = knob_width / 2;
  int tune_width = modulation_knob_width;
  int trans_width = getSmallKnobSize();
  int text_width = size_ratio_ * TEXT_WIDTH;
  int text_height = size_ratio_ * TEXT_HEIGHT;
  int wave_selector_height = size_ratio_ * WAVE_SELECTOR_HEIGHT;
  int knob_section_height = size_ratio_ * KNOB_SECTION_HEIGHT;

  float cross_mod_width = CROSS_MOD_WIDTH_PERCENT * getWidth();
  const int osc_width = (getWidth() - cross_mod_width) / 2.0f;
  const int osc_y = title_width + wave_selector_height;
  const int label_height = static_cast<int>(size_ratio_ * 10.0f);
  const int label_gap = static_cast<int>(size_ratio_ * 4.0f);
  const int knob_bottom = getHeight() - label_height - label_gap;
  const int transpose_top = knob_bottom - trans_width;
  const int available_height = jmax(0, transpose_top - osc_y);
  const int shape_height = jmin(available_height, OscillatorShapeControls::preferredHeight(size_ratio_));
  const int viewer_height = available_height - shape_height;
  const int right_x = getWidth() - osc_width;

  wave_selector_1_->setBounds(0, title_width, osc_width, wave_selector_height);
  wave_selector_2_->setBounds(right_x, title_width, osc_width, wave_selector_height);
  wave_viewer_1_->setBounds(0, osc_y, osc_width, viewer_height);
  wave_viewer_2_->setBounds(right_x, osc_y, osc_width, viewer_height);
  shape_controls_1_.setBounds({0, wave_viewer_1_->getBottom(), osc_width, shape_height});
  shape_controls_2_.setBounds({right_x, wave_viewer_2_->getBottom(), osc_width, shape_height});

  const int previous_viewer_height = jmax(0, getHeight() - osc_y - knob_section_height);
  const int previous_knob_bottom = getHeight() - size_ratio_ * 22.0f;
  const int lower_row_shift = knob_bottom - previous_knob_bottom;
  cross_modulation_->setBounds((getWidth() - knob_width) / 2.0f,
                               osc_y + (previous_viewer_height - knob_width) / 2.0f,
                               knob_width, knob_width);
  hard_sync_->setBounds((getWidth() - cross_mod_width) / 2.0f,
                        cross_modulation_->getBottom() + size_ratio_ * 16.0f + lower_row_shift,
                        cross_mod_width, size_ratio_ * TEXT_HEIGHT);

  float space = (getWidth() - (2.0f * text_width + 2.0f * trans_width + 2.0f * tune_width)) / 5.0f;

  tune_1_->setBounds(space * 1.75f, knob_bottom - tune_width, tune_width, tune_width);

  transpose_1_->setBounds(tune_width + space * 1.75f, knob_bottom - trans_width,
                          trans_width, trans_width);

  unison_detune_1_->setBounds(trans_width + tune_width + 2.45f * space,
                              knob_bottom - text_height,
                              text_width, text_height);

  const int voices_width = text_width - text_height;
  const int unison_row_y = knob_bottom - 2 * text_height;
  unison_harmonize_1_->setBounds(unison_detune_1_->getX(), unison_row_y,
                                 text_height, text_height);
  unison_voices_1_->setBounds(unison_harmonize_1_->getRight(), unison_row_y,
                              voices_width, text_height);

  const int unison_2_x = static_cast<int>(trans_width + text_width + tune_width + 2.55f * space);
  unison_detune_2_->setBounds(unison_2_x, knob_bottom - text_height, text_width, text_height);
  unison_voices_2_->setBounds(unison_2_x, unison_row_y, voices_width, text_height);
  unison_harmonize_2_->setBounds(unison_voices_2_->getRight(), unison_row_y,
                                 text_height, text_height);

  transpose_2_->setBounds(trans_width + 2 * text_width + tune_width + 3.25f * space,
                          knob_bottom - trans_width, trans_width, trans_width);

  tune_2_->setBounds(2 * trans_width + 2 * text_width + tune_width + 3.25f * space,
                     knob_bottom - tune_width, tune_width, tune_width);

  float modulation_knob_y = wave_selector_1_->getY();
  ring_mod_->setBounds(osc_width, modulation_knob_y,
                       modulation_knob_width, modulation_knob_width);
  fm_amount_->setBounds(getWidth() - osc_width - modulation_knob_width, modulation_knob_y,
                        modulation_knob_width, modulation_knob_width);

  const float cross_x_padding = size_ratio_ * 8.0f;
  const float cross_y_padding = jmin(cross_x_padding, viewer_height / 2.0f);
  const float cross_bottom = osc_y + viewer_height - cross_y_padding;
  const float cross_top = jmin(cross_bottom, jmax(osc_y + cross_y_padding,
      ring_mod_->getBottom() + size_ratio_ * 16.0f));
  const float cross_dx = 0.2f * (cross_mod_width - 2.0f * cross_x_padding);
  const float cross_dy = 0.2f * (cross_bottom - cross_top);

  top_left_cross_path_.clear();
  top_left_cross_path_.startNewSubPath(osc_width, cross_top);
  top_left_cross_path_.lineTo(osc_width + cross_x_padding, cross_top);
  top_left_cross_path_.lineTo(osc_width + cross_x_padding + cross_dx, cross_top + cross_dy);

  top_right_cross_path_.clear();
  top_right_cross_path_.startNewSubPath(right_x, cross_top);
  top_right_cross_path_.lineTo(right_x - cross_x_padding, cross_top);
  top_right_cross_path_.lineTo(right_x - cross_x_padding - cross_dx, cross_top + cross_dy);

  bottom_left_cross_path_.clear();
  bottom_left_cross_path_.startNewSubPath(osc_width, cross_bottom);
  bottom_left_cross_path_.lineTo(osc_width + cross_x_padding, cross_bottom);
  bottom_left_cross_path_.lineTo(osc_width + cross_x_padding + cross_dx, cross_bottom - cross_dy);

  bottom_right_cross_path_.clear();
  bottom_right_cross_path_.startNewSubPath(right_x, cross_bottom);
  bottom_right_cross_path_.lineTo(right_x - cross_x_padding, cross_bottom);
  bottom_right_cross_path_.lineTo(right_x - cross_x_padding - cross_dx, cross_bottom - cross_dy);

  SynthSection::resized();

  unison_detune_1_->setPopupDisplayEnabled(false, false, nullptr);
  unison_detune_2_->setPopupDisplayEnabled(false, false, nullptr);
  unison_voices_1_->setPopupDisplayEnabled(false, false, nullptr);
  unison_voices_2_->setPopupDisplayEnabled(false, false, nullptr);
}

void OscillatorSection::reset() {
  wave_viewer_1_->resetWavePath();
  wave_viewer_1_->repaint();
  wave_viewer_2_->resetWavePath();
  wave_viewer_2_->repaint();
  SynthSection::reset();
}
