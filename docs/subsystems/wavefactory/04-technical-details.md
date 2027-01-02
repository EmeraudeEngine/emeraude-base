## Technical Details

### Noise Types (Spectral Characteristics)
- **White**: Flat spectrum, equal energy per frequency
- **Pink**: -3 dB/octave (Voss-McCartney algorithm), natural sounds
- **Brown**: -6 dB/octave (random walk), deep rumbles
- **Blue**: +3 dB/octave (pink noise differentiated), dithering

### Mono-Only Synthesizer Design

The `Synthesizer` class works exclusively with mono audio:

**Rationale:**
- Simpler, more performant code (no channel loops)
- Direct sample indexing (`data[sampleIndex]` vs `data[sampleIndex * channels + channel]`)
- Multi-channel handled at higher level by `SFXScript`

**Multi-channel workflow:**
1. JSON defines `"channels": 2` and multiple `"tracks"`
2. `SFXScript` creates one mono `Synthesizer` per track
3. Each track generates into its own mono buffer
4. Tracks are interleaved into final multi-channel output
5. `finalInstructions` applied to mixed result

### The DLS converter (`DLSSoundBank.hpp/.cpp`, 2026-10-27)

`DLS::convertToSoundFont(span of the whole RIFF 'DLS ' chunk)` → `std::optional< std::vector< std::byte > >`, a
SoundFont 2 file (RIFF 'sfbk': INFO `ifil` 2.1 / `isng` / `INAM`, `sdta` `smpl`, `pdta` with every terminal record).
References: MMA "Downloadable Sounds Level 1" (1997) and "Level 2.2" (2006), Microsoft's `dls1.h` / `dls2.h`
structures, E-mu / Creative "SoundFont 2.04 Technical Specification"; no third-party code.

| DLS | SoundFont |
|---|---|
| `lins` / `ins ` / `insh` bank (CC 0, bits 8-14) and program; the drum flag (bit 31) | one preset (bank 128 for drums) → one instrument |
| `rgn ` / `rgn2`: `rgnh` key range, velocity range (an empty / reversed one = 0-127: DLS 1 ignores it), key group | one zone: `keyRange`, `velRange`, `exclusiveClass` |
| `wsmp` (the region's, else the wave's): unity note, fine tune, gain (65536 per cB, negative attenuates), first loop | ONE sample header per region (its own pitch and loop window on the shared wave data), `initialAttenuation`, `sampleModes` 1 |
| `wlnk` table index → `ptbl` cue → the `wvpl` wave (offset from the pool data after 'wvpl') | `sampleID` |
| `art1` / `art2` (instrument's, overridden per value by the region's), absolute connections only: EG1 delay / attack / hold / decay / release (timecents × 65536, the int32 minimum = 0 s), sustain (0.1 % × 65536 → cB below the peak), pan (0.1 %), gain | `delayVolEnv`, `attackVolEnv`, `holdVolEnv`, `decayVolEnv`, `releaseVolEnv` (clamped −12000 … 8000), `sustainVolEnv` (0 … 1440), `pan`, `initialAttenuation` |
| PCM waves, 16-bit, or 8-bit (unsigned, re-centred), MONO | `smpl`, each wave once, followed by its 46 zero samples |

Not mapped (the region still plays, with the SoundFont defaults there): the LFO, the pitch envelope (EG2), the filter,
every modulated connection (a source or a control). Skipped: a region whose wave is missing, stereo or not PCM. Refused
(std::nullopt + a warning): a malformed bank (every offset, size and count is checked before use — a chunk size past its
parent's end, a cue past the pool), or one without a single playable region. Bounds: 4 096 instruments, 1 024 regions
each, 65 536 waves, 65 535 sample headers (a SoundFont WORD), 4 096 connections per articulation chunk.
Tests (`test_WaveFactoryDLS.cpp`, banks built byte by byte — no free reference bank exists): the converted bank loads and
plays its wave at the unity note's pitch (441 Hz, 882 Hz an octave up); a drum instrument is bank 128; an EG1 attack
of 1 s quietens the first 50 ms; malformed banks are refused (every size field set past the end, in turn: no read past
the end, under ASan); an RMID plays its embedded bank FIRST (a silent bank gives silence even with a global SF2, a
broken bank falls back to sound).

### MIDI Details (`MIDIRenderer`, `FileFormatMIDI`)

**Supported MIDI features:**
- Format 0 and 1 (single/multi-track)
- Note On/Off events with velocity
- Tempo changes (meta event 0x51)
- End of Track (meta event 0x2F) - proper parsing termination
- Variable-length delta times
- Running status compression, kept across a meta event or a SysEx (2 songs of a 439-file corpus need it)
- **Pitch Bend (0xE0)** within the range the song sets (RPN 0, 2 semitones by default)
- **RPN 0 / 1 / 2** (CC#101, CC#100, then CC#6, CC#38): bend range, fine and coarse tuning; an NRPN (CC#98, CC#99) deselects
- **CC#1 (Modulation) and Channel Pressure (0xD0)**: vibrato, their depths added (the default modulators of a SoundFont)
- **CC#7 (Volume) × CC#11 (Expression)**: the gain of the channel, linear in both renderers (General MIDI recommends a square curve)
- **CC#10 (Pan)**, **CC#64 (Sustain)**, **Program Change (0xC0)**
- **CC#120 (All Sound Off)**, **CC#123 (All Notes Off)**, **CC#121 (Reset All Controllers)** as RP-015: the volume, the pan,
  the program and the bank stay
- Additive renderer only: **CC#5, CC#65 (Portamento)**, **CC#71, CC#74 (Filter)**, **CC#92 (Tremolo)**
- SoundFont renderer only: **CC#0, CC#32 (Bank Select)**
- **Polyphonic Key Pressure (0xA0)**: read, not used

**The state of a channel is followed over time, never read at the end of the file (owner decision, 2026-12-30: "the real
channel state", no patch controller by controller).** `ChannelState::apply()` is the one place a control event has a meaning;
both renderers walk it. Before, the parser stored the LAST program, pan and portamento of each channel and every note played
with them: 186 songs of 397 change program after their first note. The other defects closed that day, each with its test
(`WaveFactoryMIDISong.*`, run on both renderers, and two `WaveFactoryMIDI` tests; 21 fail on the former code):

| Defect | Now |
|---|---|
| A note struck again before its release overwrote the one sounding: 2 572 notes of 617 373 never played (104 songs) | the earlier note ends where the new one starts |
| SoundFont: an expression, a channel pressure or CC#121 erased the volume of the channel (TinySoundFont keeps the volume set by its API and the one of its own CC#7 / CC#11 apart) | one gain, computed by `ChannelState::gain()`, through `tsf_channel_set_volume()` only |
| SoundFont: each gap between two events truncated to whole samples, the song ran ahead (142 ms at worst, 22 songs above 50 ms) | `TempoMap::samplesAt()`: the absolute position of each event |
| SoundFont: the wheel moved the pitch by about 1 cent instead of 50 | the vibrato goes through `tsf_channel_set_tuning()`, around the tuning of the song |
| SoundFont: the end of a song sounded at the start of the next one (`tsf_reset()` fades, it does not silence) | each rendering has its own `tsf_copy()` |
| Additive: the bend range was always 2 semitones, the sustain pedal was ignored | RPN 0; `applyPedalAndChannelOffs()` |
| Additive: a control after a tempo change fell at the time of the first tempo | the sample of each event, from the tempo map |
| SoundFont: a note of no length was never released | one tick at least (`closeNote()`) |
| A bank select after its program change on one tick | the file order of the controls (`07-critical-attention-points.md`) |

**Output:**
- **Stereo output** with per-channel pan positioning
- Constant-power panning for natural sound

**The instruments (additive renderer, 2026-12-31):** `InstrumentSynthesizer` generates the 128 instruments of General MIDI in the
manner of the synthesizers of the 80s (owner decision, "les deux": frequency modulation, DX7, and subtractive synthesis, Juno and
Minimoog; the drums below are of the same family). Until then an instrument was one sum of sines for its group of eight, the same
from the start of the note to its end. The channel 10 is the drum synthesizer.
- An instrument is a line of its table of recipes, each part being optional: two pairs of operators (a sine whose phase is moved
  by another one), two detuned oscillators (saw and pulse), a sub-oscillator and a noise in a resonant low-pass filter, the
  envelopes, a vibrato, a tremolo and a bend.
- The timbre evolves: the index of the modulation and the filter have their own envelopes. A soft note is darker, a high one dies
  away faster (`decayScaleOf()`).
- **The release comes after the key is up.** It used to be taken from the length of the note, which was cut short. A note lasts
  `InstrumentSynthesizer::sampleCount()`, the song waits for the last one, and the polyphony bound counts that time too: without
  it, a file of very short notes would cost the release of every one of them.
- The envelopes, the filter, the pitch and the channel's vibrato and tremolo are computed every 16 samples (`BlockSize`) from the
  time of the note, never added up; the samples between go in a straight line.
- Nothing folds from the modulation: its index is limited so that the sidebands (Carson's rule) stay below the Nyquist frequency.
  The edges of the oscillators are rounded (polyBLEP), which leaves a little on the highest notes.
- The levels are fitted, the rest was written by hand (the owner approved it by ear, 2026-12-31): each instrument against a C4 of the piano, on C3, C4 and C5
  (A-weighted, the loudest 200 ms), at the mean of two General MIDI banks, which are 3.7 dB apart themselves (median). Then all of
  them together, so that the drums keep their place against the piano.
- Cost (Linux Release, loaded machine): 0.84 s for a song of 96 s against 0.43 s, 2.2 against 1.4 for a piano piece of 154 s,
  unchanged on two others. A second of a note costs less than before (about 1.1 ms against 1.9); the notes last longer.
- `Synthesizer::sineOfCycles()` reads the sine table with a fixed-point position: `fastSin()` has two `std::floor()`, function
  calls on a baseline x86-64.
- Tests `WaveFactoryInstrumentSynthesizer.*`.

**The reverb and the chorus (both renderers, 2026-12-31):** `SendEffects` holds one reverb and one chorus for the whole song; each
channel sends them the part of its sound that CC#91 and CC#93 say, before its pan.
- **A song that says nothing has a light reverb** (owner decision): CC#91 = 40 and CC#93 = 0, the power-on values of General MIDI
  2. CC#121 leaves them as they are (RP-015).
- The reverb is the plate of J. Dattorro ("Effect Design, Part 1", JAES 45(9), 1997), about 2 s, without what is below 120 Hz.
  The chorus is two delays that swing in opposition, 1.7 to 5.4 ms at 0.51 Hz, in the manner of a Juno.
- Level: 13 to 17 dB under the direct sound at 40, measured on three songs and both renderers (`ReverbLevel`). ⚠️ The first value, 1,
  put it 3 to 6 dB under: measure the wet part (the song with and without the default send), a click says nothing of it.
- **The additive renderer goes through the song in stretches** of 256 samples at most (`mixStretch()`), every note sounding
  together, instead of note after note over the whole song: the effects need the channels at the same moment. A stretch
  ends at the next control event, on a grid of 16 samples.
- **An instance of TinySoundFont for each channel**, the samples shared: the library mixes its channels, and its implementation is
  compiled by the consumer, so it cannot be extended here. ⚠️ An instance goes through all its voices at each stretch, the silent ones
  too: 256 for each channel doubled the time of a song. They grow with the notes, by 16 (`makeRoomForNote()`), as long as the song
  sounds fewer than 256.
- The end of a song waits for its reverb, until -80 dB under its peak, 10 s at most, in both renderers.
- Cost (Linux Release, loaded machine), former code against this one: additive 0.88 s and 1.2 s for a song of 96 s, 2.4 and 3.1 for
  a piano piece of 154 s; SoundFont 0.5 and 0.8, 1.4 and 1.8.
- Tests `WaveFactorySendEffects.*`, `theReverbIsTheOneTheSongAsksFor`, `aSongThatSaysNothingHasALightReverb`,
  `theChorusWidensANote`. The other tests of the songs send nothing to the reverb (`TrackWriter`): their silences are silent.

**Synthesizer effects corrected on 2026-12-30** (owner decision: the former sound is not to be kept). Each one has a test of
`WaveFactorySynthesizer.*` that fails on the former code:

| Effect | Before | Now |
|---|---|---|
| `blueNoise()` | +0.16 dB per octave: white noise | +3 dB per octave: Kellett's pink filter, differentiated |
| `applyVibrato()` | the depth was a time in seconds: -1710 / +844 cents by default | the depth is the fraction of the frequency it swings by, each way: 0.02 is 34 cents |
| `applyPhaser()` | notches at 16-20 kHz (the sign of the all-pass coefficient) | in its sweep, 200-4 000 Hz |
| `applyPitchShift()` | the sound read faster or slower: silent from the middle on at +12, its second half lost at -12 | WSOLA stretch (`stretch()`), then a band-limited read: same duration, nothing folded |
| `applyReverb()` | the two all-pass stages stored their input: a third of the energy lost, no diffusion | Schroeder's all-pass, energy kept |

`applyPitchShift()` costs about 20 ms per second of sound at +12 (Linux Release, 48 kHz, loaded machine), against 0.2 before.

**SoundFont (SF2) Support:**
- Optional SF2 sample-based rendering via TinySoundFont: `ReadOptions::soundfont` (a `tsf *`, not owned)
- Falls back to additive synthesis if no SF2 provided
- Several threads may render with one `tsf` at the same time (2026-12-31): each renderer works on its own copies.
  ⚠️ `tsf_copy()` and `tsf_close()` count the owners of the samples without a lock: `MIDIRenderer::soundfontAccess()` covers
  its own. Whoever else copies or closes that `tsf` meanwhile is outside of it
- See: `Audio/SoundfontResource` for SF2 loading

**Dynamic Control Events (TSF mode):**
- Notes and control events in one timeline (`buildTimeline()`), each at its absolute sample
- **Vibrato**: LFO at 5.5 Hz, ±50 cents at most
- **Adaptive chunked rendering**: 256-sample chunks normally, 64-sample when vibrato active
- 256 TSF voices for the song, given to the channels as their notes come (§ The reverb and the chorus)
- See: `MIDIRenderer.hpp:mixSampledStretch()`

**Tempo Map:**
- Multiple tempo changes during playback properly handled
- Tempo events (`TempoEvent`) stored and sorted by tick
- `TempoMap`, built once, gives the sample of any tick by a binary search; both renderers use it for the notes AND the controls
- See: `MIDIRenderer.hpp`, `TempoMap`

**Rendering Pipeline (SF2 mode):**
- Float accumulator buffer for lossless rendering before normalization
- Post-rendering normalization with 5% headroom (target peak = 0.95), or a gain known ahead (`estimate()`) for a song that plays
- Adaptive chunk sizes: 256 samples normally, 64 samples when vibrato active
- Each channel rendered into a buffer on the stack, mixed with its sends (`mixChannel()`, `MixBus`)
- Maximum duration: `MaxDurationSeconds` (30 minutes), shared with the additive renderer — beyond it the rendering is
  truncated with a warning (`renderedSampleCount()`); every tick / sample conversion saturates (`saturatedUInt32()`)
- See: `MIDIRenderer.hpp:mixSampledStretch()`

**Robustness:**
- **EOF protection**: `readVariableLength()` guards against truncated files to prevent infinite loops
- **NaN guards**: All output samples checked with `std::isfinite()` before writing
- **Invalid frequency handling**: `Wave::seconds()`/`milliseconds()` and `Processor::getDuration()` return 0.0F when the frequency is Invalid; `Processor::resample()` refuses an Invalid source or target
- See: `MIDIRenderer.hpp:readVariableLength()`, `Wave.hpp:seconds()`

**Limitations:**
- No SMPTE time division
- One type of reverb and of chorus: the messages that choose another one (GS, XG, GM2 system exclusive) are ignored
- Polyphonic Key Pressure read but not applied
- A damaged file plays the tracks it holds, with a warning (`06-input-robustness.md`)

**The drums (additive renderer, 2026-12-31):** `DrumSynthesizer` generates the 61 percussion notes of General MIDI 2 (27 to 87)
in the manner of the analog rhythm machines, TR-808 and TR-909 (owner decision: that style, not a realistic kit). A drum is a
line of its table of recipes: two tones with a sweep, a filtered noise, the six square oscillators of a cymbal, a number of
strikes, a saturation. Until then every drum was the same burst of noise, as long as its note.
- A hit has its own length, whatever the length of its note, and the song waits for the last ones. It is cut (3 ms) by the
  next hit on its voice (`voiceOf()`): the closed, pedal and open hi-hats share one. That cut bounds the cost.
- Each drum of a song is generated once (`MIDIRenderer::buildDrumKit()`), then mixed: the volume, the expression and the pan
  of the channel follow the song; the bend, the tremolo and CC#120 do not touch it.
- The levels were fitted on two General MIDI banks, each drum against a C4 of the piano (A-weighted, the loudest 200 ms), then
  the bass drums raised on purpose. ⚠️ A test tone alone hides a wrong balance: compare the drums and the music of real songs.
- A note outside 27-87 is silent in the standard kit, as in a SoundFont without it (the MT-32 songs use 88).
- The same samples at each rendering (the noise was not reproducible before).
- Tests `WaveFactoryDrumSynthesizer.*`, `WaveFactoryMIDI.aDrumRingsWhateverItsNoteAndIsCutByItsVoice`.

**The kits of drums (additive renderer, 2027-01-01, owner decision, approved by ear):** a program change of the percussion channel
chooses `DrumSynthesizer::Kit`: `Standard` (the machines above, unchanged), `Room`, `Power`, `Analog` (TR-808) or `Orchestra`. Until
then it was ignored.
- `kitOf()`: the programs go by groups of eight, from 0, as in Roland GS (49 takes the kit of 48): 8 Room, 16 Power, 24 Analog, 48
  Orchestra, every other group the standard kit. ⚠️ 24 is the electronic kit in General MIDI 2: its
  neighbour 25, the TR-808, answers. ⚠️ With a SoundFont the choice is TinySoundFont's: a kit it lacks is its standard one, 49 included (one song of the testbed, 2 notes).
- The kit is the one in force at each note (`MIDIRenderer::findKits()`): a song may change it. A hit cuts the ones of its kit alone.
- The notes of the orchestra are those of Roland GS: 41 to 53 are **timpani, tuned from F2 to F3**, where the standard kit has toms,
  hi-hats and cymbals; the hi-hats and the ride move to 27-30; concert bass drums 35 and 36, snares 38 and 40, castanets 39,
  cymbals 57 and 59, applause 88. The other notes are the standard ones.
- The timpani: four modes near 1, 3/2, 2 and 5/2, with the fall at the strike and the saturation of the electronic drums of the 80s.
- Levels fitted on three banks (`FluidR3`, `MuseScore144`, `8realgs20`), each drum against a C4 of the piano, as for the standard kit:
  timpani -4 to -2 dBA, bass drums -5 and -3, snares -2, cymbals 0.
- Measured on the 439 songs of the testbed: 293 have drums; they ask for the orchestra (23), Power (5), Room (3), TR-808 (1), never for
  Jazz, Brush nor Electronic. 31 songs that ask for no kit are identical to the bit to the code before; of the 35 that ask for one
  30 change (20 of Warcraft 1 and 2, 8 of Duke Nukem 3D, one of Lemmings, one of Wolfenstein 3D).
- ⚠️ The timpani ring for 3 s: generating them adds 65 ms to the opening of a song of the orchestra (100 ms instead of 35, i9-14900K,
  Release); a Raspberry Pi 5 plays such a song 0.4 to 0.5 s after the command, its level kept on disk, against 0.1 s for another.
- **Room and Power** are the standard kit with a room around its skins (bass drums, snares, toms): `Ambience`, a filtered noise that
  holds then falls. Room: 0.02 s, then a fall of 0.07 to 0.09 s. Power: 0.13 to 0.24 s cut in 0.02 s, the gated reverb of the 80s,
  with more saturation. Their cymbals and percussions are the standard ones.
- **Analog**: the long bass drum on 35 and 36, a thinner snare, dry toms, one cymbal; the rest was the TR-808's already.
- Their levels against a C4 of the piano: snare -1.5 (Room), +2.5 (Power), -3.7 dBA (Analog), -3.3 for the standard one; the three banks
  give +0 to +3 for Power.
- macOS, Windows and a Raspberry Pi 5 give the same levels within 0.5 % (run `2027-01-02-multi-generated-drum-kits-validation`).
- NOT generated: Electronic, Jazz, Brush (no song of the testbed asks for them). The parameters of one drum (NRPN, 18 songs) are not read.
- Tests `aProgramGivesItsKit`, `everyDrumOfTheOrchestraSounds`, `aNoteTheOrchestraLacksIsSilent`, `theTimpaniPlayTheirNotes`,
  `theOrchestraKeepsWhatItDoesNotChange`, `everyDrumOfTheOtherMachinesSounds`, `theOtherMachinesChangeTheSkins`,
  `theSnareOfThePowerKitIsCutShort`, `WaveFactoryMIDI.aProgramChangeOfThePercussionChangesItsKit`.

**A song rendered by pieces (`MIDIRenderer`, 2026-12-31, owner decision: a song is rendered while it plays):**
- `render()` gives the next frames, whatever their number: the pieces make the same samples as one call, to the bit
  (`aSongRenderedByPiecesIsTheSameSong`).
- `seek()` starts five seconds before its target and walks through the notes before that without playing them. The song is found again, not its
  samples: the reverb and the slow waves have another past (under 1 % of the energy, `aSeekFindsTheSongAgain`).
- **The level**: the peak of the whole song is not known when its first note plays, and one song in ten exceeds by more than
  8 dB the peak of its first five seconds. `estimate()` renders the song once at 11 025 Hz, for a fifth of the time: over 40
  songs and both renderers, the peak within 1.9 dB, the length within 0.35 s. `render(int16)` bends what goes over
  `TargetPeak` instead of clipping it.
- **The end**: nothing heard for a tenth of a second once the last note and the last control are played, a pedal still down
  going up then; 10 s at most after the song, the last of them fading out. The song stops at its last sample heard. Both
  renderers share that rule (a song with a SoundFont is up to 0.34 s shorter than the day before). Before 2026-12-31 a
  SoundFont song stopped a quarter note after its last note: 331 songs of 439 were cut above -60 dBFS.
- Measured (Linux Release, 48 kHz, 28 songs, loaded machine): a song opens in under 1 ms with a SoundFont, 4 ms without (36 at
  most: the drum kit); a second of song takes 5 ms with a SoundFont, 8 ms without; a seek to three quarters of a song 40 ms
  and 61 ms (103 and 274 at most); `estimate()` 0.16 s and 0.25 s (0.8 and 1.3 s at most).
- **The sound has a version** (2027-01-01), `MIDIRenderer::SoundVersion`: a program may keep on disk what `estimate()` found, and
  throws it away when the number changes. Raise it with any change that alters the level or the length of a song. The test
  `theSoundVersionFollowsTheSound` holds the peaks of the 128 instruments by family, of the five kits of drums and of the reverb: it fails
  when one family moves by 0.5 % (a piano 19 % louder: proven). A change of the lengths alone is not seen.
  Version 2 (2027-01-01): the orchestral kit. Version 3 (2027-01-02): Room, Power and the TR-808.
- The additive renderer gives the same bytes as before the split on the 28 songs.
- Tests `theEndOfASongIsNotCut`, `aPedalLeftDownDoesNotHoldTheEndOfASong`, `thePedalWrittenAfterTheLastNoteHoldsItsRingOut`,
  `theRingOutFadesAtItsLimit`, `theEstimatedPeakGivesTheLevelOfTheWholeSong`, `severalSongsRenderAtTheSameTime`.

**A song driven while it is rendered (`MIDIRenderer::change()`, `MIDILiveControls.hpp`, 2026-12-31, owner decision: a mode
apart, "familles et canaux", "au choix du jeu" for the moment):**
- What changes: the speed (0.25 to 4, the pitch untouched), the level of a channel, the level of an instrument family (the
  sixteen groups of General MIDI, then `Drums`, the percussion channel). Each in a straight line over a time, from now, the
  next beat or the next bar. A value out of its range is refused, never clamped.
- **Two clocks.** `m_position` is where the song is, as it is written; `m_elapsed` the samples rendered. The notes to come, the
  controls and the end are placed in the song; a note that sounds lives in samples rendered (its attack, its release, its
  vibrato last as long at every speed). `m_pace` joins them, in 65536ths, with the rest kept (`m_fraction`): whole numbers, no
  drift. A change of speed places again the end of what sounds (`placeEnd()`, `InstrumentSynthesizer::hold()`).
- Nothing asked, both clocks are one: 39 songs × 2 renderers, whole and after a seek, identical to the byte to the code before.
- After the song (`songFrames()`) the pace is 1: what rings lasts as long at every speed.
- `seek()` renders its five seconds for nothing at the written speed, the transitions frozen; a change that waits for a beat
  looks for it again from the new place.
- The beats come from the time signatures of the file (meta event 0x58, read since that day), 4/4 without one. A beat is the
  lower number of the signature: the eighth note in 6/8.
- A level that rises on a beat starts 50 ms before it: from the beat on, the fade ate the attack of the note on it.
- A family is the one of the program of the NOTE with the additive renderer, of the channel's current program with a SoundFont
  (one instance per channel): a program change under a held note moves its level there.
- Faster, the releases pile up beyond `stealOldestVoices()`, which bounds the written song: `makeRoomForVoice()` keeps 256.
- Tests `aSongAskedForNothingIsTheSameSong` to `aCrowdedSongEndsAtEverySpeed` (10, both renderers).

**Note rendering:**
- Instrument selected by the program of the channel when the note starts
- Polyphony: additive mixing with saturation protection
- Stereo panning: constant-power pan law based on CC#10 per channel
- Auto-normalization to prevent clipping
- Note 69 (A4) = 440 Hz reference
