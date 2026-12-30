---
id: synthesizer-effects-differ-from-their-names
title: Synthesizer: five effects do not do what they say
status: open
priority: high
scope: WaveFactory/Synthesizer
opened: 2026-12-30
tags: [audio, sfx]
needs: [person]
---

# Synthesizer: five effects do not do what they say

## Why

Measured on 2026-12-30 (`src/WaveFactory/Synthesizer.hpp`), the reverb by reading only:

- `blueNoise()`: a slope of +0.16 dB per octave, white noise; blue noise is +3.
- `applyPhaser()`: its notches fall at 16-20 kHz instead of the 200-4 000 Hz asked (the sign of the all-pass coefficient).
- `applyVibrato()`: with its default values the pitch swings by -1710 / +844 cents.
- `applyPitchShift()`: at +12 semitones the second half of the sound is silent.
- `applyReverb()`: the all-pass stages store their input instead of the intermediate value: not all-pass filters.

## What remains

1. One failing test per effect (a slope, a notch frequency, a swing in cents, the energy of the second half, a flat response).
2. The fix. It CHANGES the sound of the scripts that use the effect: before / after files for the owner to hear, one effect
   at a time. Owner decision needed for the vibrato: does `depth` mean cents, semitones or a time?

## ⚠️ Traps

- At least one downstream sound script uses the vibrato (rate 8, depth 0.03) and was tuned by ear on the present behaviour.

## References

`docs/subsystems/wavefactory/06-input-robustness.md` (the domains of the parameters).
