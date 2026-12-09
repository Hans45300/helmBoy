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

#ifndef ROTARY_SLIDER_LOOK_AND_FEEL_H
#define ROTARY_SLIDER_LOOK_AND_FEEL_H

#include "linear_slider_look_and_feel.h"

class RotarySliderLookAndFeel : public LinearSliderLookAndFeel {
  public:
    virtual void drawRotarySlider(Graphics& g, int x, int y, int width, int height,
                                  float slider_t, float start_angle, float end_angle,
                                  Slider& slider) override;

  protected:
    RotarySliderLookAndFeel() = default;
};

#endif // ROTARY_SLIDER_LOOK_AND_FEEL_H
