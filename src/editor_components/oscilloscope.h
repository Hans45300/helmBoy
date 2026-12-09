#pragma once

#include "JuceHeader.h"
#include "synth_base.h"
#include <juce_dsp/juce_dsp.h>
#include <melatonin_blur/melatonin_blur.h>
#include "mopo.h"

class SynthBase;

class Oscilloscope : public Component, public Timer {
  public:
    enum class DisplayMode {
      Stereo = 0,
      MidSide,
      Vectorscope,
      Spectrum,
      NumModes
    };

    Oscilloscope();
    ~Oscilloscope() override;

    void timerCallback() override;
    void paint(Graphics& g) override;
    void paintBackground(Graphics& g);
    void resized() override;
    void moved() override;
    void mouseDown(const MouseEvent& e) override;

    void resetWavePath();
    void setOutputMemorySource(SynthBase* synth) { synth_ = synth; }
    void showRealtimeFeedback(bool show_feedback = true);

  private:
    void cycleDisplayMode(int delta);
    String getModeName() const;

    void buildStereoPaths();
    void buildMidSidePaths();
    void buildVectorscopePath();
    void buildSpectrumPath();

    SynthBase* synth_ = nullptr;
    std::array<float, 2 * mopo::MEMORY_RESOLUTION> output_snapshot_left_ {};
    std::array<float, 2 * mopo::MEMORY_RESOLUTION> output_snapshot_right_ {};

    DisplayMode display_mode_ = DisplayMode::Stereo;
    float mode_label_alpha_ = 0.0f;

    Path primary_path_;
    Path secondary_path_;

    // FFT pour le mode Spectre (ordre 9 = 512 samples)
    static constexpr int kFftOrder = 9;
    static constexpr int kFftSize = 1 << kFftOrder;
    juce::dsp::FFT fft_ { kFftOrder };
    juce::dsp::WindowingFunction<float> window_ { kFftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, 2 * kFftSize> fft_data_ {};
    static constexpr int kNumSpectrumBands = 32;
    std::array<float, kNumSpectrumBands> smoothed_bins_left_ {};
    std::array<float, kNumSpectrumBands> smoothed_bins_right_ {};

    Image background_;
    float background_scale_ = 0.0f;

    melatonin::DropShadow wave_glow_ { juce::Colours::white, 3, { 0, 0 }, 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Oscilloscope)
};
