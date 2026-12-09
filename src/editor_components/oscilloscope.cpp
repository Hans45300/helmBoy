#include "oscilloscope.h"

#include "colors.h"
#include "helmBoy_common.h"
#include "synth_base.h"

#define FRAMES_PER_SECOND 30
#define WAVEFORM_RESOLUTION 256

Oscilloscope::Oscilloscope() {
  setMouseCursor(MouseCursor::PointingHandCursor);
}

Oscilloscope::~Oscilloscope() { }

void Oscilloscope::mouseDown(const MouseEvent& e) {
  if (e.mods.isRightButtonDown() || e.mods.isPopupMenu())
    cycleDisplayMode(-1);
  else
    cycleDisplayMode(1);
}

void Oscilloscope::cycleDisplayMode(int delta) {
  constexpr int count = static_cast<int>(DisplayMode::NumModes);
  int next = (static_cast<int>(display_mode_) + delta) % count;
  if (next < 0)
    next += count;

  display_mode_ = static_cast<DisplayMode>(next);
  mode_label_alpha_ = 1.0f;
  resetWavePath();
  repaint();
}

String Oscilloscope::getModeName() const {
  switch (display_mode_) {
    case DisplayMode::Stereo:      return "STEREO";
    case DisplayMode::MidSide:     return "MID / SIDE";
    case DisplayMode::Vectorscope: return "VECTORSCOPE";
    case DisplayMode::Spectrum:    return "SPECTRUM";
    default:                       return "";
  }
}

void Oscilloscope::paint(Graphics& g) {
  g.drawImageWithin(background_, 0, 0, getWidth(), getHeight(), RectanglePlacement());

  auto localBounds = getLocalBounds().toFloat();
  float w = localBounds.getWidth();
  float h = localBounds.getHeight();

  auto makeStereoVariant = [](const ColourGradient& base, float hueShift, float brightnessMul = 1.0f) {
    ColourGradient variant = base;
    for (int i = 0; i < variant.getNumColours(); ++i) {
      Colour c = variant.getColour(i)
                     .withRotatedHue(hueShift)
                     .withMultipliedBrightness(brightnessMul);
      variant.setColour(i, c);
    }
    return variant;
  };

  auto drawGlowingStroke = [&](const Path& path, const ColourGradient& strokeGrad,
                               Colour glowCol, float thickness = 1.0f) {
    if (path.isEmpty())
      return;

    Path stroked;
    PathStrokeType(thickness, PathStrokeType::beveled, PathStrokeType::rounded)
        .createStrokedPath(stroked, path);

    wave_glow_.setColor(glowCol.withAlpha(0.25f));
    wave_glow_.render(g, stroked);

    Colors::setGradient(g, strokeGrad, localBounds, true);
    g.fillPath(stroked);
  };

  auto drawFilledChannel = [&](const Path& path, const ColourGradient& fillGrad,
                               const ColourGradient& strokeGrad, Colour glowCol, float fillAlpha) {
    auto waveBounds = path.getBounds();
    if (waveBounds.isEmpty())
      return;

    Path area_path = path;
    area_path.lineTo(waveBounds.getRight(), h);
    area_path.lineTo(waveBounds.getX(), h);
    area_path.closeSubPath();

    auto fill_gradient = fillGrad;
    fill_gradient.point1 = localBounds.getTopLeft();
    fill_gradient.point2 = localBounds.getBottomLeft();
    fill_gradient.multiplyOpacity(fillAlpha);

    g.setGradientFill(fill_gradient);
    g.fillPath(area_path);

    drawGlowingStroke(path, strokeGrad, glowCol, 1.0f);
  };

  auto rightFillGrad   = makeStereoVariant(Colors::audioGradient, -0.07f, 1.05f);
  auto rightStrokeGrad = makeStereoVariant(Colors::vibrantAudioGradient, -0.07f, 1.05f);

  switch (display_mode_) {
    case DisplayMode::Stereo:
    case DisplayMode::MidSide: {
      drawFilledChannel(primary_path_, Colors::audioGradient, Colors::vibrantAudioGradient,
                        Colors::vibrantAudioGradient.getColour(0), 0.22f);
      drawFilledChannel(secondary_path_, rightFillGrad, rightStrokeGrad,
                        rightStrokeGrad.getColour(0), 0.16f);
      break;
    }

    case DisplayMode::Vectorscope: {
      // Repères diagonaux L / R discrets
      g.setColour(Colour(0x18ffffff));
      float radius = std::min(w, h) * 0.45f;
      Point<float> center(w * 0.5f, h * 0.5f);
      g.drawLine(center.x - radius, center.y - radius, center.x + radius, center.y + radius, 1.0f);
      g.drawLine(center.x - radius, center.y + radius, center.x + radius, center.y - radius, 1.0f);

      drawGlowingStroke(primary_path_, Colors::vibrantAudioGradient,
                        Colors::vibrantAudioGradient.getColour(0), 1.1f);
      break;
    }

    case DisplayMode::Spectrum: {
      auto drawSpectrumBars = [&](const Path& path, const ColourGradient& fillGrad,
                                  const ColourGradient& strokeGrad, Colour glowCol) {
        if (path.isEmpty())
          return;

        auto fill_gradient = fillGrad;
        fill_gradient.point1 = localBounds.getTopLeft();
        fill_gradient.point2 = localBounds.getBottomLeft();
        fill_gradient.multiplyOpacity(0.55f);
        g.setGradientFill(fill_gradient);
        g.fillPath(path);

        wave_glow_.setColor(glowCol.withAlpha(0.22f));
        wave_glow_.render(g, path);

        Colors::setGradient(g, strokeGrad, localBounds, true);
        g.strokePath(path, PathStrokeType(0.8f));
      };

      // Barres Gauche (orange/brun) et Droite (rouge chaud) alternées
      drawSpectrumBars(primary_path_, Colors::audioGradient, Colors::vibrantAudioGradient,
                       Colors::vibrantAudioGradient.getColour(0));
      drawSpectrumBars(secondary_path_, rightFillGrad, rightStrokeGrad,
                       rightStrokeGrad.getColour(0));
      break;
    }

    default:
      break;
  }

  // Badge temporaire du nom du mode en haut à droite
  if (mode_label_alpha_ > 0.01f) {
    g.setColour(Colours::white.withAlpha(mode_label_alpha_ * 0.75f));
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText(getModeName(), getLocalBounds().reduced(5, 3), Justification::topRight, false);
  }
}

void Oscilloscope::paintBackground(Graphics& g) {
  g.fillAll(Colour(Colors::Color_ff424242));
}

void Oscilloscope::resized() {
  auto* display = Desktop::getInstance().getDisplays().getDisplayForRect(getScreenBounds());
  const float scale = display != nullptr ? static_cast<float>(display->scale) : 1.0f;
  const int pixel_width = roundToInt(scale * getWidth());
  const int pixel_height = roundToInt(scale * getHeight());
  if (background_.getWidth() != pixel_width || background_.getHeight() != pixel_height ||
      background_scale_ != scale) {
    background_ = Image(Image::RGB, pixel_width, pixel_height, true);
    background_scale_ = scale;
  }
  Graphics g(background_);
  g.addTransform(AffineTransform::scale(scale, scale));
  paintBackground(g);
}

void Oscilloscope::moved() {
  resized();
}

void Oscilloscope::resetWavePath() {
  if (synth_ == nullptr)
    return;

  if (!synth_->copyOutputMemory(output_snapshot_left_, output_snapshot_right_))
    return;

  primary_path_.clear();
  secondary_path_.clear();
  if (getWidth() <= 0 || getHeight() <= 0)
    return;

  switch (display_mode_) {
    case DisplayMode::Stereo:      buildStereoPaths(); break;
    case DisplayMode::MidSide:     buildMidSidePaths(); break;
    case DisplayMode::Vectorscope: buildVectorscopePath(); break;
    case DisplayMode::Spectrum:    buildSpectrumPath(); break;
    default:                       break;
  }
}

void Oscilloscope::buildStereoPaths() {
  auto buildChannel = [&](const auto& channel_data, Path& target_path) {
    for (int i = 0; i < WAVEFORM_RESOLUTION; ++i) {
      const float t = static_cast<float>(i) / (WAVEFORM_RESOLUTION - 1);
      const float memory_spot = static_cast<float>(i * (mopo::MEMORY_RESOLUTION - 1)) /
                                WAVEFORM_RESOLUTION;
      const int memory_index = static_cast<int>(memory_spot);
      const float fraction = memory_spot - memory_index;
      const float from = channel_data[memory_index];
      const float to = channel_data[memory_index + 1];
      float value = from + (to - from) * fraction;
      if (!std::isfinite(value))
        value = 0.0f;
      const float x = t * getWidth();
      const float y = getHeight() * (1.0f - value) * 0.5f;
      if (i == 0)
        target_path.startNewSubPath(x, y);
      else
        target_path.lineTo(x, y);
    }
  };

  buildChannel(output_snapshot_left_, primary_path_);
  buildChannel(output_snapshot_right_, secondary_path_);
}

void Oscilloscope::buildMidSidePaths() {
  for (int i = 0; i < WAVEFORM_RESOLUTION; ++i) {
    const float t = static_cast<float>(i) / (WAVEFORM_RESOLUTION - 1);
    const float memory_spot = static_cast<float>(i * (mopo::MEMORY_RESOLUTION - 1)) /
                              WAVEFORM_RESOLUTION;
    const int idx = static_cast<int>(memory_spot);
    const float frac = memory_spot - idx;

    float l = output_snapshot_left_[idx] + (output_snapshot_left_[idx + 1] - output_snapshot_left_[idx]) * frac;
    float r = output_snapshot_right_[idx] + (output_snapshot_right_[idx + 1] - output_snapshot_right_[idx]) * frac;
    if (!std::isfinite(l)) l = 0.0f;
    if (!std::isfinite(r)) r = 0.0f;

    float mid = (l + r) * 0.5f;
    float side = (l - r) * 0.5f;

    const float x = t * getWidth();
    const float y_mid = getHeight() * (1.0f - mid) * 0.5f;
    const float y_side = getHeight() * (1.0f - side) * 0.5f;

    if (i == 0) {
      primary_path_.startNewSubPath(x, y_mid);
      secondary_path_.startNewSubPath(x, y_side);
    }
    else {
      primary_path_.lineTo(x, y_mid);
      secondary_path_.lineTo(x, y_side);
    }
  }
}

void Oscilloscope::buildVectorscopePath() {
  const float w = static_cast<float>(getWidth());
  const float h = static_cast<float>(getHeight());
  const float cx = w * 0.5f;
  const float cy = h * 0.5f;
  const float scale = std::min(w, h) * 0.45f;

  constexpr int kPoints = 256;
  for (int i = 0; i < kPoints; ++i) {
    const int idx = (i * (mopo::MEMORY_RESOLUTION - 1)) / kPoints;
    float l = output_snapshot_left_[idx];
    float r = output_snapshot_right_[idx];
    if (!std::isfinite(l)) l = 0.0f;
    if (!std::isfinite(r)) r = 0.0f;

    // Rotation 45° : X = Side (L - R), Y = Mid (L + R)
    const float side = (l - r) * 0.7071f;
    const float mid  = (l + r) * 0.7071f;

    const float x = cx + side * scale;
    const float y = cy - mid * scale;

    if (i == 0)
      primary_path_.startNewSubPath(x, y);
    else
      primary_path_.lineTo(x, y);
  }
}

void Oscilloscope::buildSpectrumPath() {
  const int samples_to_copy = jmin(kFftSize, static_cast<int>(mopo::MEMORY_RESOLUTION));
  const float w = static_cast<float>(getWidth());
  const float h = static_cast<float>(getHeight());

  const int total_bars = kNumSpectrumBands * 2;
  const float pair_width = w / static_cast<float>(kNumSpectrumBands);
  const float bar_width = jmax(1.0f, (pair_width - 1.5f) * 0.5f);

  auto computeChannelSpectrum = [&](const auto& snapshot,
                                    std::array<float, kNumSpectrumBands>& smoothed_bins,
                                    Path& target_path,
                                    int channel_offset) {
    std::fill(fft_data_.begin(), fft_data_.end(), 0.0f);
    for (int i = 0; i < samples_to_copy; ++i)
      fft_data_[i] = std::isfinite(snapshot[i]) ? snapshot[i] : 0.0f;

    window_.multiplyWithWindowingTable(fft_data_.data(), kFftSize);
    fft_.performFrequencyOnlyForwardTransform(fft_data_.data());

    for (int b = 0; b < kNumSpectrumBands; ++b) {
      float norm_start = static_cast<float>(b) / kNumSpectrumBands;
      float norm_end   = static_cast<float>(b + 1) / kNumSpectrumBands;
      int bin_start = 1 + static_cast<int>(std::pow(norm_start, 2.0f) * (kFftSize / 2 - 2));
      int bin_end   = jmax(bin_start + 1, 1 + static_cast<int>(std::pow(norm_end, 2.0f) * (kFftSize / 2 - 1)));

      float max_mag = 0.0f;
      for (int k = bin_start; k < bin_end; ++k)
        max_mag = jmax(max_mag, fft_data_[k]);

      float db = Decibels::gainToDecibels(max_mag / (kFftSize * 0.25f), -60.0f);
      float target_level = jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f);

      if (target_level > smoothed_bins[b])
        smoothed_bins[b] = target_level;
      else
        smoothed_bins[b] = smoothed_bins[b] * 0.78f + target_level * 0.22f;

      float bar_height = smoothed_bins[b] * (h - 4.0f);
      if (bar_height > 1.0f) {
        // Positionnement côte à côte dans la paire : Gauche (0) puis Droite (1)
        float pair_x = b * pair_width;
        float x = pair_x + (channel_offset == 0 ? 0.5f : (0.5f + bar_width));
        target_path.addRoundedRectangle(x, h - bar_height, bar_width, bar_height, 0.8f);
      }
    }
  };

  computeChannelSpectrum(output_snapshot_left_, smoothed_bins_left_, primary_path_, 0);
  computeChannelSpectrum(output_snapshot_right_, smoothed_bins_right_, secondary_path_, 1);
}

void Oscilloscope::timerCallback() {
if (mode_label_alpha_ > 0.0f)
mode_label_alpha_ = std::max(0.0f, mode_label_alpha_ - 0.03f);
resetWavePath();
repaint();
}
void Oscilloscope::showRealtimeFeedback(bool show_feedback) {
if (show_feedback)
startTimerHz(FRAMES_PER_SECOND);
else {
stopTimer();
primary_path_.clear();
secondary_path_.clear();
repaint();
}
}