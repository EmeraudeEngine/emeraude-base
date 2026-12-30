---
id: additive-midi-timbres
title: Additive MIDI: the timbres of the organ and of the bright instruments
status: open
priority: high
scope: WaveFactory/Synthesizer
opened: 2026-12-30
tags: [audio, midi]
needs: [person]
---

# Additive MIDI: the timbres of the organ and of the bright instruments

## Why

`Synthesizer::generateWaveformSample()` receives a phase wrapped to [0, 1) at each cycle. Measured on 2026-12-30:

- a partial that is not an integer multiple of the note (the sub-octave of the organ, the detuned and inharmonic partials)
  restarts with each cycle: it is not heard as written. The organ has a constant offset of +0.111 and no sub-octave;
- no waveform is limited in band: aliases up to -9 dB on an A7 (Reed).

The additive renderer is what a listener hears whenever no SoundFont is configured.

## What remains

Give each partial its own phase (or an unwrapped one, in double), drop the partials above Nyquist, remove the offset. Tests:
the spectrum of a note per family (partials present, aliases under a threshold, no offset). It changes the sound: before /
after files for the owner to hear. Measure the render time (x53 to x184 real time on 2026-12-30, loaded machine).

## References

`docs/subsystems/wavefactory/04-technical-details.md`; engine item `midi-default-soundfont` (a default bank makes this
renderer the fallback only).
