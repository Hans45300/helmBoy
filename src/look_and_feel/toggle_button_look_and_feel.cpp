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
 * helmBoy is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with helmBoy.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "toggle_button_look_and_feel.h"
#include "colors.h"
#include "synth_button.h"
#include "utils.h"

#define POWER_ARC_ANGLE 2.5

void ToggleButtonLookAndFeel::drawToggleButton(Graphics& g, ToggleButton& button,
                                               bool hover, bool is_down) {
  static const DropShadow shadow(Colour(0x88000000), 1.0f, Point<int>(0, 0));
  static float stroke_percent = 0.1f;
  float ratio =
      std::min(button.getWidth(),
              button.getHeight()) / 20.0f;
  float padding = ratio * 3.0f;
  float hover_padding = ratio;

  float full_radius = std::min(button.getWidth(), button.getHeight()) / 2.0;
  float stroke_width = 2.0f * full_radius * stroke_percent;
  PathStrokeType stroke_type(stroke_width, PathStrokeType::beveled, PathStrokeType::rounded);
  float outer_radius = full_radius - stroke_width - padding;
  Path outer;
  outer.addCentredArc(full_radius, full_radius, outer_radius, outer_radius,
                      mopo::PI, -POWER_ARC_ANGLE, POWER_ARC_ANGLE, true);

  Path shadow_path;
  stroke_type.createStrokedPath(shadow_path, outer);
  shadow.drawForPath(g, shadow_path);
  Rectangle<int> bar_shadow_rect(full_radius - 1.0f, padding, 2.0f, full_radius - padding);
  shadow.drawForRectangle(g, bar_shadow_rect);

  SynthButton* synth_button = dynamic_cast<SynthButton*>(&button);
  if (button.getToggleState()) {
    if (synth_button && synth_button->isModulated())
      g.setColour(Colors::modulation.withAlpha(0.85f));
    else
      g.setColour(Colours::white);
  }
  else {
    if (synth_button && synth_button->isModulated())
      g.setColour(Colors::modulation.withAlpha(0.425f));
    else
      g.setColour(Colours::grey);
  }

  g.strokePath(outer, stroke_type);
  g.fillRoundedRectangle(full_radius - 1.0f, padding, 2.0f, full_radius - padding, 1.0f);

  if (is_down) {
    g.setColour(Colour(0x11000000));
    g.fillEllipse(hover_padding, hover_padding,
                  button.getWidth() - 2 * hover_padding, button.getHeight() - 2 * hover_padding);
  }
  else if (hover) {
    g.setColour(Colour(0x11ffffff));
    g.fillEllipse(hover_padding, hover_padding,
                  button.getWidth() - 2 * hover_padding, button.getHeight() - 2 * hover_padding);
  }

  if (synth_button && synth_button->isModulationEditActive()) {
    Rectangle<float> bounds = button.getLocalBounds().toFloat().reduced(1.5f);
    g.setColour(Colors::modulation.withAlpha(0.85f));
    g.drawRoundedRectangle(bounds, 4.0f, 2.0f);
  }
}
