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

#include "linear_slider_look_and_feel.h"
#include "colors.h"
#include "fonts.h"
#include "synth_slider.h"

void LinearSliderLookAndFeel::drawLinearSlider(Graphics& g, int x, int y, int width, int height,
                                               float slider_pos, float min, float max,
                                               const Slider::SliderStyle style, Slider& slider) {
  const bool is_vertical = (style == Slider::SliderStyle::LinearBarVertical);
  if (!is_vertical && style != Slider::SliderStyle::LinearBar)
    return;

  static const DropShadow thumb_shadow(Colors::shadow_thumb, 3, Point<int>(-1, 0));

  bool bipolar = false;
  bool flip_coloring = false;
  bool active = true;
  if (auto* s_slider = dynamic_cast<SynthSlider*>(&slider)) {
    bipolar = s_slider->isBipolar();
    flip_coloring = s_slider->isFlippedColor();
    active = s_slider->isActive();
  }

  Colour slider_color  = active ? Colors::slider_active         : Colors::slider_inactive;
  Colour lighten_color = active ? Colors::slider_lighten_active : Colors::slider_lighten_inactive;
  Colour thumb_color   = active ? Colors::slider_thumb_active   : Colors::slider_thumb_inactive;

  float w = (float)slider.getWidth();
  float h = (float)slider.getHeight();
  float pos = slider_pos - 1.0f;

  // Fond global du composant - Supprimé
  // 1. Dessin du fond dégradé (transparent -> sombre)
    Colour target_colour(Colors::Color_ff222222);
    Colour transparent_colour = target_colour.withAlpha(0.0f);

    juce::ColourGradient bg_gradient = is_vertical
        ? juce::ColourGradient::vertical(target_colour, 0.0f, transparent_colour, h)
        : juce::ColourGradient::horizontal(transparent_colour, 0.0f, target_colour, w);

    g.setGradientFill(bg_gradient);
    g.fillRect(0.0f, 0.0f, w, h);

  // Dimensions abstraites selon l'orientation
  float length    = is_vertical ? h : w;
  float thickness = is_vertical ? w : h;

  // Épaisseur du rectangle fin centré (à ajuster selon vos besoins, ex: 4.0f ou thickness * 0.4f)
  float track_thickness = jmin(2.0f, thickness);
  float track_offset    = (thickness - track_thickness) * 0.5f;

  if (active) {
    float start_p = 0.0f;
    float end_p   = pos;
    float grad_start = 0.0f;
    float grad_end   = length;

    if (bipolar) {
      float center = length * 0.5f;
      start_p    = center;
      grad_start = center;
      grad_end   = (pos > center) ? length : 0.0f;
    }
    else if (flip_coloring) {
      start_p    = length;
      grad_start = length;
      grad_end   = 0.0f;
    }
    else if (is_vertical) {
      // En vertical standard, le minimum est en bas (length) et le maximum en haut (0.0f)
      start_p    = length;
      grad_start = length;
      grad_end   = 0.0f;
    }

    // Construction du rectangle et du dégradé selon l'axe
    Rectangle<float> fill_rect;
    juce::ColourGradient gradient = Colors::audioGradient; // Ou Colors::vibrantAudioGradient

    if (is_vertical)
    {
      fill_rect = Rectangle<float>::leftTopRightBottom(track_offset, jmin(start_p, end_p),
                                                       track_offset + track_thickness, jmax(start_p, end_p));
      gradient.point1 = {0.0f, grad_end};   // Haut (sliderMax)
      gradient.point2 = {0.0f, grad_start}; // Bas (sliderBase)
    }
    else
    {
      fill_rect = Rectangle<float>::leftTopRightBottom(jmin(start_p, end_p), track_offset,
                                                       jmax(start_p, end_p), track_offset + track_thickness);
      gradient.point1 = {grad_end, 0.0f};   // Droite (sliderMax)
      gradient.point2 = {grad_start, 0.0f}; // Gauche (sliderBase)
    }

    g.setGradientFill(gradient);
    g.fillRect(fill_rect);
  }
  else {
    // Mode inactif
    /*g.setColour(slider_color);
    if (is_vertical) {
      float start_y = bipolar ? (h * 0.5f) : (flip_coloring ? h + 1.0f : 0.0f);
      fillSplitVerticalRect(g, start_y, pos, w, lighten_color);
    }
    else {
      float start_x = bipolar ? (w * 0.5f) : (flip_coloring ? pos : 0.0f);
      float len_x   = flip_coloring ? (w - pos) : pos;
      fillSplitHorizontalRect(g, start_x, len_x, h, lighten_color);
    }
    */
  }

  // Dessin du curseur (Thumb) et de son ombre
  /*
  Rectangle<float> thumb_rect = is_vertical ? Rectangle<float>(w*0.4f, pos, w*0.2f, 2.0f)
                                            : Rectangle<float>(pos, h*0.4f, 2.0f, h*0.2f);
  Rectangle<int> shadow_rect  = is_vertical ? Rectangle<int>(0, (int)(pos + 0.5f), (int)w, 2)
                                            : Rectangle<int>((int)(pos + 0.5f), 0, 2, (int)h);

  thumb_shadow.drawForRectangle(g, shadow_rect);
  g.setColour(thumb_color);
  g.fillRect(thumb_rect);
  */
}

void LinearSliderLookAndFeel::drawLinearSliderThumb(Graphics& g, int x, int y, int width, int height,
                                                    float slider_pos, float min, float max,
                                                    const Slider::SliderStyle style, Slider& slider) {
  LookAndFeel_V3::drawLinearSliderThumb(g, x, y, width, height,
                                        slider_pos, min, max, style, slider);
}

int LinearSliderLookAndFeel::getSliderPopupPlacement(Slider& slider) {
  SynthSlider* s_slider = dynamic_cast<SynthSlider*>(&slider);
  if (s_slider)
    return s_slider->getPopupPlacement();

  return LookAndFeel_V3::getSliderPopupPlacement(slider);
}

Font LinearSliderLookAndFeel::getSliderPopupFont(Slider& slider) {
  return Fonts::instance()->proportional_regular().withPointHeight(14.0f);
}
