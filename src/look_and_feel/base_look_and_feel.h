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

#ifndef BASE_LOOK_AND_FEEL_H
#define BASE_LOOK_AND_FEEL_H

#include <JuceHeader.h>

class BaseLookAndFeel : public juce::LookAndFeel_V3 {
  public:
    void fillHorizontalRect(Graphics& g, float x1, float x2, float height);
    void fillVerticalRect(Graphics& g, float y1, float y2, float width);
    void fillSplitHorizontalRect(Graphics& g, float x1, float x2, float height, Colour fill_color);
    void fillSplitVerticalRect(Graphics& g, float y1, float y2, float width, Colour fill_color);

    Font getPopupMenuFont() override;

  protected:
    BaseLookAndFeel();
};

#endif // BASE_LOOK_AND_FEEL_H
