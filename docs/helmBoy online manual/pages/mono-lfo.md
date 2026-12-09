# Mono LFO

## Overview

![Mono LFO section example](../pictures/Mono%20LFO.png)

HelmBoy has six Mono LFOs. Each provides a modulation signal shared across the playing voices.

## Parameters

### Frequency/Rate

- Choose a free-running rate or a tempo-synchronized division from 64/1
  through 1/128.
- Tempo modes include straight, dotted, and triplet divisions.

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
All five controls are modulation destinations.

- **Bend** (-100% to +100%, default 0%) curves each rising or falling portion
  without moving its endpoints or changing its plateaus. It also curves
  the transitions in Sample and Hold, Sample and Glide, and Smooth Random.
- **Fold Amount** (0% to 100%, default 0%) drives and repeatedly reflects the
  waveform between the folding thresholds.
- **Fold Threshold** (5% to 100%, default 100%) sets the folding limit as
  Fold Amount increases.

Unlike audio oscillators, LFO folding does not remove DC: stationary and slow
modulation values are retained. Bend and Fold are applied before Amplitude;
they do not change the phase modulation source or retrigger timing.
The viewer previews base and effective modulation targets using the existing
animation setting. Old presets without these parameters use neutral shaping.

### Retrigger

- **Free**: LFO runs continuously
- **Retrigger**: Restarts with a new note
- **Sync to Playhead**: Follows the host playhead

## Mono vs Poly

**Mono LFOs**:

- Single LFO shared by all voices
- All notes modulated identically
- Good for synchronized effects

**Poly LFOs**:

- Independent LFO per voice
- Each note has its own modulation
- Good for evolving, complex textures

## Applications

- Vibrato (pitch modulation)
- Tremolo (volume modulation)
- Filter sweeps
- Panning effects
- Rhythmic modulation

## See Also

- [Poly LFO](poly-lfo.md)
- [Modulation](modulation.md)
- [Step Sequencer](step-sequencer.md)
