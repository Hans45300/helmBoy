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

#include "midi_keyboard.h"
#include "colors.h"

MidiKeyboard::MidiKeyboard(MidiKeyboardState& state, Orientation orientation) :
    MidiKeyboardComponent(state, orientation) {
  int num_children = getNumChildComponents();

  for (int i = 0; i < num_children; ++i) {
    Component* child = getChildComponent(i);
    child->setWantsKeyboardFocus(false);
  }
}

void MidiKeyboard::drawWhiteNote(int midiNoteNumber, Graphics& g,
                                 Rectangle<float> area,
                                 bool isDown, bool isOver,
                                 Colour lineColour, Colour textColour) {
  if (isDown) {
    ColourGradient grad = Colors::vibrantAudioGradient;
    grad.point1 = area.getTopLeft();
    grad.point2 = area.getBottomLeft();
    g.setGradientFill(grad);
    g.fillRect(area);

    if (isOver) {
      g.setColour(findColour(mouseOverKeyOverlayColourId));
      g.fillRect(area);
    }
  } else {
    MidiKeyboardComponent::drawWhiteNote(midiNoteNumber, g, area, false, isOver, lineColour, textColour);
  }
}

void MidiKeyboard::drawBlackNote(int midiNoteNumber, Graphics& g,
                                 Rectangle<float> area,
                                 bool isDown, bool isOver,
                                 Colour noteFillColour) {
  if (isDown) {
    ColourGradient grad = Colors::vibrantAudioGradient;
    grad.point1 = area.getTopLeft();
    grad.point2 = area.getBottomLeft();
    g.setGradientFill(grad);
    g.fillRect(area);
  } else {
    g.setColour(noteFillColour);
    g.fillRect(area);
  }

  if (isOver) {
    g.setColour(findColour(mouseOverKeyOverlayColourId));
    g.fillRect(area);
  }
}


























































































