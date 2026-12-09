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

#ifndef MODULATION_METER_H
#define MODULATION_METER_H

#include <JuceHeader.h>
#include <array>
#include "processor.h"
#include "synth_slider.h"
#include <melatonin_blur/melatonin_blur.h>

class SynthBase;

#/**
 * @file modulation_meter.h
 * @brief Affiche l'intensite de modulation (mono / poly) pour un parametre.
 */

class ModulationMeter : public Component {
  public:
    /**
     * @brief Constructeur.
     * @param mono_total Source mono de modulation (total).
     * @param poly_total Source poly de modulation (total).
     * @param slider Slider li� pour affichage contextuel.
     */
    ModulationMeter(SynthBase* synth,
            const mopo::Output* mono_total,
                    const mopo::Output* poly_total,
                    SynthSlider* slider);
    virtual ~ModulationMeter();

    /** @brief Dessine le meter. */
    void paint(Graphics& g) override;
    /** @brief R�agencement du composant. */
    void resized() override;

    /** @brief Met � jour la valeur interne du meter. */
    void updateValue();
    bool copyModulatedValue(float& value) const;
    /** @brief Met � jour le dessin � l'�cran (invalidate/redraw). */
    void updateDrawing();

    bool isModulated() { return modulated_; }
    void setModulated(bool modulated) { modulated_ = modulated; }

  private:
    Colour getMeterColour() const;

    void drawSlider(Graphics& g);
    void drawTextSlider(Graphics& g);

    void drawKnob(Graphics& g);
    void fillHorizontalRect(Graphics& g, float x1, float x2, float height);
    void fillVerticalRect(Graphics& g, float y1, float y2, float width);

    SynthBase* synth_;
    const mopo::Output* mono_total_;
    const mopo::Output* poly_total_;
    SynthSlider* destination_;
    std::array<int, 2> telemetry_indices_ { -1, -1 };
    int telemetry_count_ = 0;

    double current_value_;
    float knob_percent_;
    float mod_percent_;

    PathStrokeType knob_stroke_;
    float full_radius_;
    float outer_radius_;
    bool modulated_ = false;

    private:
    void drawGlowingPath(Graphics& g, const Path& path, Colour colour);
    melatonin::DropShadow mod_glow_ { juce::Colours::white, 2, { 0, 0 }, 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModulationMeter)
};

#endif // MODULATION_METER_H
