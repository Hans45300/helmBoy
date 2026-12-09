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

#include "base_look_and_feel.h"
#include "colors.h"
#include "fonts.h"
#include "synth_slider.h"

BaseLookAndFeel::BaseLookAndFeel() {
  setColour(PopupMenu::backgroundColourId, Colors::popup_background);
  setColour(PopupMenu::textColourId, Colors::popup_text);
  setColour(PopupMenu::headerTextColourId, Colors::popup_header_text);
  setColour(PopupMenu::highlightedBackgroundColourId, Colors::popup_highlighted_background);
  setColour(PopupMenu::highlightedTextColourId, Colors::popup_highlighted_text);
  setColour(BubbleComponent::backgroundColourId, Colors::bubble_background);
  setColour(TooltipWindow::textColourId, Colors::tooltip_text);
}

void BaseLookAndFeel::fillHorizontalRect(Graphics& g, float x1, float x2, float height) {
  float x = std::min(x1, x2);
  float width = fabsf(x1 - x2);
  g.fillRect(x, 0.0f, width, height);
}

void BaseLookAndFeel::fillVerticalRect(Graphics& g, float y1, float y2, float width) {
  float y = std::min(y1, y2);
  float height = fabsf(y1 - y2);
  g.fillRect(0.0f, y, width, height);
}

void BaseLookAndFeel::fillSplitHorizontalRect(Graphics& g, float x1, float x2, float height,
                                              Colour fill_color) {
  float h = (height - SynthSlider::linear_rail_width) / 2.0f;
  float x = std::min(x1, x2);
  float width = fabsf(x1 - x2);

  g.saveState();
  g.setColour(fill_color);
  g.fillRect(x, 0.0f, width, height);
  g.restoreState();

  g.fillRect(x, 0.0f, width, h);
  g.fillRect(x, h + SynthSlider::linear_rail_width, width, h);
}

void BaseLookAndFeel::fillSplitVerticalRect(Graphics& g, float y1, float y2, float width,
                                            Colour fill_color) {
  float w = (width - SynthSlider::linear_rail_width) / 2.0f;
  float y = std::min(y1, y2);
  float height = fabsf(y1 - y2);

  g.saveState();
  g.setColour(fill_color);
  g.fillRect(0.0f, y, width, height);
  g.restoreState();

  g.fillRect(0.0f, y, w, height);
  float x2 = w + SynthSlider::linear_rail_width;
  g.fillRect(x2, y, width - x2, height);
}

Font BaseLookAndFeel::getPopupMenuFont() {
  return Fonts::instance()->proportional_regular().withPointHeight(14.0f);
}
