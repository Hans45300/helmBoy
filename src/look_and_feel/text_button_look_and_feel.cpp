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

#include "text_button_look_and_feel.h"
#include "fonts.h"

void TextButtonLookAndFeel::drawButtonBackground(Graphics& g, Button& button,
                                                 const Colour &backgroundColour,
                                                 bool hover,
                                                 bool is_down) {
  if (button.isEnabled())
    g.fillAll(Colour(0xff323232));
  else
    g.fillAll(Colour(0xff484848));

  g.setColour(Colour(0xff505050));
  g.drawRect(button.getLocalBounds());

  if (is_down)
    g.fillAll(Colour(0x11000000));
  else if (hover)
    g.fillAll(Colour(0x11ffffff));
}

void TextButtonLookAndFeel::drawButtonText(Graphics& g, TextButton& button,
                                           bool hover, bool is_down) {
  g.setFont(Fonts::instance()->proportional_regular().withPointHeight(14.0f));
  if (button.isEnabled())
    g.setColour(Colour(0xffaaaaaa));
  else
    g.setColour(Colour(0xff666666));

  g.drawFittedText(button.getName(), button.getLocalBounds(), Justification::centred, 1);
}
