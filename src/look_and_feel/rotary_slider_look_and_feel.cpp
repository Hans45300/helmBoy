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

#include "rotary_slider_look_and_feel.h"
#include "colors.h"
#include "fonts.h"
#include "synth_slider.h"
#include "utils.h"

void RotarySliderLookAndFeel::drawRotarySlider(Graphics& g, int x, int y, int width, int height,
                                               float slider_t, float start_angle, float end_angle,
                                               Slider& slider) {
  static const float stroke_percent = 0.1f;

  float full_radius = std::min(width / 2.0f, height / 2.0f);
  float stroke_width = 2.0f * full_radius * stroke_percent;
  float knob_radius = 0.63f * full_radius;
  float small_outer_radius = knob_radius + stroke_width / 6.0f;
  PathStrokeType outer_stroke =
      PathStrokeType(stroke_width, PathStrokeType::beveled, PathStrokeType::butt);

  float current_angle = start_angle + slider_t * (end_angle - start_angle);
  float end_x = full_radius + 0.8f * knob_radius * sin(current_angle);
  float end_y = full_radius - 0.8f * knob_radius * cos(current_angle);

  if (slider.getInterval() == 1) {
    static const float TEXT_W_PERCENT = 0.35f;
    Rectangle<float> text_bounds(1.0f + width * (1.0f - TEXT_W_PERCENT) / 2.0f,
                                 0.5f * height, width * TEXT_W_PERCENT, 0.5f * height);

    g.setColour(Colour(0xff464646));
    g.fillRoundedRectangle(text_bounds, 2.0f);

    g.setColour(Colour(0xff999999));
    g.setFont(Fonts::instance()->proportional_regular().withPointHeight(0.2f * height));
    g.drawFittedText(String(slider.getValue()), text_bounds.getSmallestIntegerContainer(),
                     Justification::horizontallyCentred | Justification::bottom, 1);
  }

  Path active_section;
  bool bipolar = false;
  bool active = true;
  SynthSlider* s_slider = dynamic_cast<SynthSlider*>(&slider);
  if (s_slider) {
    bipolar = s_slider->isBipolar();
    active = s_slider->isActive();
  }

  Path rail;
  rail.addCentredArc(full_radius, full_radius, small_outer_radius, small_outer_radius,
                     0.0f, start_angle, end_angle, true);

  if (active)
    g.setColour(Colour(0xff4a4a4a));
  else
    g.setColour(Colour(0xff333333));

  g.strokePath(rail, outer_stroke);

  if (active) {
    const int num_segments = 100;

    // Définition unifiée de l'origine, de la course actuelle et de la course maximale
    float origin_angle = bipolar ? 0.0f : start_angle;
    float target_angle = bipolar ? (current_angle - 2.0f * mopo::PI) : current_angle;
    float arc_span     = target_angle - origin_angle;
    float max_span     = bipolar ? ((end_angle - start_angle) * 0.5f) : (end_angle - start_angle);

    for (int i = 0; i < num_segments; ++i) {
      float t1 = static_cast<float>(i) / num_segments;
      float t2 = static_cast<float>(i + 1) / num_segments;

      float angle1 = origin_angle + t1 * arc_span;
      float angle2 = origin_angle + t2 * arc_span;

      float gradient_pos = std::abs(angle1 - origin_angle) / max_span;

      Path segment;
      segment.addCentredArc(full_radius, full_radius, small_outer_radius, small_outer_radius,
                            0.0f, angle1, angle2, true);

      g.setColour(Colors::sliderBase.interpolatedWith(Colors::sliderMax, gradient_pos));
      g.strokePath(segment, outer_stroke);
    }
  }
  else {
    if (bipolar) {
      active_section.addCentredArc(full_radius, full_radius, small_outer_radius, small_outer_radius,
                                   0.0f, 0.0f, current_angle - 2.0f * mopo::PI, true);
    }
    else {
      active_section.addCentredArc(full_radius, full_radius, small_outer_radius, small_outer_radius,
                                   0.0f, start_angle, current_angle, true);
    }

    g.setColour(Colour(0xff555555));
    g.strokePath(active_section, outer_stroke);
  }

  if (active)
    g.setColour(Colour(0xff000000));
  else
    g.setColour(Colour(0xff444444));

  g.fillEllipse(full_radius - knob_radius,
                full_radius - knob_radius,
                2.0f * knob_radius,
                2.0f * knob_radius);

  if (active)
    g.setColour(Colour(0xff666666));
  else
    g.setColour(Colour(0xff555555));

  g.drawEllipse(full_radius - knob_radius + stroke_width / 4.0f + 0.5f,
                full_radius - knob_radius + stroke_width / 4.0f + 0.5f,
                2.0f * knob_radius - stroke_width / 2.0f - 1.0f,
                2.0f * knob_radius - stroke_width / 2.0f - 1.0f, 1.5f);

  g.setColour(Colour(0xff999999));
  g.drawLine(full_radius, full_radius, end_x, end_y, 1.0f);
}
