# Poly LFO

## Overview

![Poly LFO section example](../pictures/Poly%20LFO.png)

HelmBoy has two Poly LFOs. Each voice has an independent LFO phase, allowing notes to move differently from one another.

## Parameters

### Frequency/Rate

- Choose a free-running rate or a tempo-synchronized division from 64/1
  through 1/128, including dotted and triplet values.

The frequency controls and modulation-source handle are at the bottom of the
section, below the waveform-shaping knobs.

### Waveform

- Sine, triangle, and square
- Up and down sawtooth
- 3-, 4-, and 8-step shapes
- 3-, 5-, and 9-level pyramid shapes
- Sample and hold, sample and glide, and Smooth Random

### Amplitude

Modulation depth from the LFO.

### Phase

The left knob below the waveform viewer, labelled with a circular-arrow icon,
offsets the waveform cycle from -180 to +180 degrees. At 0, the LFO retains
its default phase. The waveform viewer previews the offset.

### Phase Stretch

The second knob below the waveform viewer, labelled with a horizontal
double-arrow icon, changes the LFO waveform's phase shape independently of phase offset.
The waveform viewer previews the shaped waveform.

### Bend and Wavefolding

Phase, Stretch, Bend, Fold Amount and Fold Threshold share one row below
the waveform viewer, with the same icons and label colour as the oscillators.
All five controls accept mono and per-voice modulation.

- **Bend** (-100% to +100%, default 0%) curves each rising or falling portion
  without moving its endpoints or changing its plateaus. It also curves
  the transitions in Sample and Hold, Sample and Glide, and Smooth Random.
- **Fold Amount** (0% to 100%, default 0%) drives and repeatedly reflects the
  waveform between the folding thresholds.
- **Fold Threshold** (5% to 100%, default 100%) sets the folding limit as
  Fold Amount increases.

LFO folding has no audio DC blocker, so stationary and slow modulation
values are retained. Shaping is applied independently for each voice before
Amplitude, without changing phase sources or note retrigger timing.
The viewer previews base and effective modulation targets using the existing
animation setting. Old presets without these parameters use neutral shaping.

## Mono vs Poly

**Poly LFOs**:

- Independent LFO per voice
- Each note has unique modulation phase
- Creates chorus-like effects
- More organic, evolving sounds

**Mono LFOs**:

- Single LFO shared by all voices
- All notes modulated identically
- More predictable, synchronized

## Applications

- Chorus effects (slight pitch modulation)
- Evolving pad sounds
- Organic texture on sustained notes
- Per-note vibrato with different phases
- Complex filter movements

## See Also

- [Mono LFO](mono-lfo.md)
- [Modulation](modulation.md)
