---
id: midi-reverb-and-chorus-sends
title: MIDI: the reverb and chorus sends (CC#91, CC#93) are ignored
status: open
priority: unranked
scope: WaveFactory/FileFormatMIDI
opened: 2026-12-30
tags: [audio, midi]
---

# MIDI: the reverb and chorus sends (CC#91, CC#93) are ignored

## Why

49 songs of a 397-file corpus set a reverb or chorus send. Both renderers ignore them: TinySoundFont has no effect unit, the
sound is dry. A General MIDI synthesizer (FluidSynth, a Sound Canvas) has both, with a reverb send of 40 by default.

## What remains

An effect bus after the renderer: TinySoundFont mixes its channels, so a send per channel needs one rendering per
channel, or the send applied per voice. Options and cost to put to the owner before any code.

## ⚠️ Traps

`Synthesizer::applyReverb()` is mono, and simple (four combs, two all-pass filters): the bus needs a stereo one.
