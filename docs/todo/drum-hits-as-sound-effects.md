---
id: drum-hits-as-sound-effects
title: The generated drums as sound effects, through an SFXScript instruction
status: parked
priority: unranked
scope: src/WaveFactory/SFXScript.hpp, src/WaveFactory/DrumSynthesizer.hpp
opened: 2027-01-02
tags: [audio, sfx, synthesis]
---

# The generated drums as sound effects, through an SFXScript instruction

## Why

`DrumSynthesizer` generates five kits of drums without a sound file (rhythm machines, room, gated reverb, TR-808, orchestra with tuned
timpani), and only a MIDI song can play them. A game could use them for its effects: a gong or a timpani at an event, an impact, a tick of
the interface, an applause.

## Parked (owner, 2027-01-02)

A suggestion the owner likes, "but not right now". Nothing waits for it.

## What remains

A proposal, to confirm with the owner before any code:
- an instruction of `SFXScript`, for example `{ "type": "drum", "kit": "orchestra", "note": 41, "amplitude": 0.8 }`, mixed at the start of its
  region as the other generators are. The engine already loads such a script as a sound (`Audio::SoundResource::load(const Json::Value &)`):
  nothing to add there;
- to decide: a name for a drum ("timpani", "snare") beside its note; a pitch factor, for variations of one hit;
- the kit and the note are data: an unknown one is refused with a message, as the other parameters are
  (`docs/subsystems/wavefactory/06-input-robustness.md`);
- tests beside those of the other instructions, then one sound of the testbed made with it, to listen to.

## Traps

- A hit has its own length, up to `DrumSynthesizer::MaxSeconds` (4 s): a shorter region cuts it, and a cut needs a fade.
- The level of a hit is the one of its place in a kit (0.04 to 0.85 at its peak), not a level for an effect: `normalize`, or bring it to 1 first.
- A change of the sound of a drum changes the effects made with it, and `MIDIRenderer::SoundVersion` says nothing of them.

## References

`docs/subsystems/wavefactory/04-technical-details.md` § The drums, § The kits of drums.
