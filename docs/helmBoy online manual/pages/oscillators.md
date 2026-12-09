# Oscillators

## Overview

![Oscillators section example](../pictures/Oscillators.png)

helmBoy features two primary oscillators that generate the fundamental sound.

For additional details, see [HelmBoy Oscillators Theory](helmBoy%20Oscillators%20Theory.md).

## Quick Reference

### Oscillator 1 & 2

Each oscillator provides:

- **Waveform**: 11 different waveform types
- **Transpose** (♪): -48 to +48 semitones
- **Tune** (♭/♯): Fine tuning in cents
- **Unison**: Up to 15 voices with detune or harmonized intervals. The **♫**
  (harmonize) button is to the left of the voice count on OSC1 and to its right on OSC2.
- **Phase**: -180� to +180� waveform offset; 0� preserves the default start
- **Phase Stretch**: Waveform shape modification
- **Volume**: Independent level control

### Waveform Shaping

The five knobs on the row below each waveform display control **Phase Offset**,
**Phase Stretch**, **Bend**, **Fold Amount**, and **Fold Threshold**, from left
to right. Each knob's icon is drawn below it in the label colour; hover over a
knob to see its name. All five knobs are modulation destinations.
Bend curves every rising and falling part of the waveform cycle, however small,
while keeping its peaks, troughs and flat steps in place: positive values bow
each part towards its end level, negative values towards its start level. Fold Amount drives the
asymmetric folder, which mirrors the signal back each time it crosses the
level set by Fold Threshold. Fold Amount at zero bypasses folding regardless
of the threshold.

The display responds to all five shaping knobs. With animation enabled, the
coloured overlay follows their live modulation values. It shows an
instantaneous single-cycle shape with its mean removed when folding is active,
not the complete audio mix: unison, FM, hard sync and the frequency-dependent
response of the audio DC blocker are not reconstructed.

### Hard Sync

Hard Sync is off by default. Its button, labelled with an arrow pointing at a vertical bar, is highlighted when enabled. When enabled, Oscillator 1 is the master: each time its phase completes a cycle, the phase of Oscillator 2 is reset. This creates a changing harmonic spectrum when the oscillators have different pitches. The reset applies to Oscillator 2's unison voices as well. `Hard Sync` is also available as a modulation destination.

### Modulation Options

- **Cross Modulation** (labelled with two crossing arrows): Mutual phase modulation between oscillators
- **FM Amount** (labelled **Φ**): Oscillator 1 modulates the frequency of Oscillator 2
- **Ring Modulation** (labelled **⊗**): Amplitude modulation for metallic tones

## See Also

- [Feedback](feedback.md)
- [Sub Oscillator](sub.md)
- [Mixer](mixer.md)
