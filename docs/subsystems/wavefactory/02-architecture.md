## Architecture (Separation of Concerns)

### Core Classes

**Wave<T>** - Audio data container (template)
- Stores samples in `std::vector<precision_t>`
- Supports any arithmetic type (int16_t default, float for processing)
- File I/O via libsndfile (int16_t specialization)
- See: `Wave.hpp`

**Synthesizer<T>** - Sound generation (creates new sounds)
- Takes a `Wave<T>&` reference, generates directly into it
- **Mono-only**: Works exclusively with mono audio for performance
- **Region system**: `setRegion(offset, length)` / `resetRegion()` for targeting specific portions
- Noise: `whiteNoise()`, `pinkNoise()`, `brownNoise()`, `blueNoise()`
- Waveforms: `sineWave()`, `squareWave()`, `triangleWave()`, `sawtoothWave()`
- Special: `pitchSweep()`, `noiseBurst()`
- Envelopes: `applyADSR()`, `applyFadeIn/Out()`
- Modulation: `applyVibrato()`, `applyTremolo()`, `applyRingModulation()`
- Filters: `applyLowPass()`, `applyHighPass()`
- Guitar effects: `applyDistortion()`, `applyOverdrive()`, `applyFuzz()`
- Modulation FX: `applyChorus()`, `applyFlanger()`, `applyPhaser()`
- Delay FX: `applyDelay()`, `applyReverb()`
- Dynamic FX: `applyWahWah()`, `applyAutoWah()`, `applyCompressor()`, `applyNoiseGate()`
- Lo-fi FX: `applyBitCrush()`, `applyPitchShift()`, `applySampleRateReduce()`
- Utilities: `mix()`, `reverse()`, `normalize()`
- See: `Synthesizer.hpp`

**DrumSynthesizer** - The percussion of the additive MIDI renderer (`04-technical-details.md` § The drums)
- `render(note, sampleRate)`: one hit, mono float
- See: `DrumSynthesizer.hpp`

**InstrumentSynthesizer** - The 128 instruments of the additive MIDI renderer (`04-technical-details.md` § The instruments)
- One object per note: `render()` generates it by blocks of 16 samples, `sampleCount()` says how long it sounds
- See: `InstrumentSynthesizer.hpp`

**SendEffects** - The reverb and the chorus the channels of a MIDI song share (`04-technical-details.md` § The reverb and the chorus)
- `process()` adds them to a stereo mix, stretch after stretch; it costs nothing while nothing is sent
- See: `SendEffects.hpp`

**SFXScript<T>** - JSON-based procedural sound effects
- Parses JSON definitions for multi-track audio generation
- Creates one mono `Synthesizer` per track, then interleaves for stereo output
- **Processing order per track**: `preInstructions` → `regions` → `instructions`
- `preInstructions`: Applied first on full track (generators like noise, waveforms)
- `regions`: Applied to specific portions (modifiers, localized effects)
- `instructions`: Applied last on full track (post-processing)
- `finalInstructions`: Applied to all tracks uniformly before interleaving
- Multi-channel via track interleaving, not per-sample channel loops
- See: `SFXScript.hpp:processTrack()`

**Processor** - Sound transformation (modifies existing sounds)
- Works internally in float precision via `dataConversion()`
- Structural: `trim()`, `crop()`, `pad()`, `concat()`, `split()`
- Channels: `mixDown()`, `toStereo()`, `extractChannel()`, `swapChannels()`
- Resampling: `resample()` (via libsamplerate, SRC_SINC_BEST_QUALITY)
- Analysis: `getPeakLevel()`, `getRMSLevel()`, `getDuration()`, `detectSilence()`
- Quality: `normalize()`, `convertBitDepth()`
- See: `Processor.hpp`, `Processor.cpp`

**dataConversion<In,Out>()** - Type conversion helper
- Converts Wave between precision types (int16_t <-> float)
- Handles normalization automatically
- See: `Wave.hpp:dataConversion()`

### File I/O Classes (Unified ByteStream Architecture)

All format handlers operate on `IO::ByteStream &` (polymorphic: file or memory).

**FileIO** - File-backed dispatcher by extension
- Creates `IO::FileStream`, delegates to format handler `readStream`/`writeStream`
- `read(path, wave, ReadOptions)` — single overload with options struct
- `write(wave, path, overwrite, WriteOptions)` — infers AudioFormat from extension
- See: `FileIO.hpp`

**StreamIO** - Memory buffer I/O
- `read(vector<byte>, wave, ReadOptions)` — via `IO::MemoryStream` → libsndfile only
- `write(wave, vector<byte>, WriteOptions)` — via `IO::MemoryStream` → libsndfile only
- See: `StreamIO.hpp`

**FileFormatInterface** - Abstract base for audio formats
- `readStream(IO::ByteStream &, Wave &, ReadOptions)` / `writeStream(IO::ByteStream &, Wave &, WriteOptions)`
- See: `FileFormatInterface.hpp`

**FileFormatSNDFile** - libsndfile wrapper via `sf_open_virtual`
- Virtual I/O callbacks (get_filelen/seek/read/write/tell) delegate to `IO::ByteStream`
- Supports WAV, FLAC, OGG (read/write)
- WriteOptions::AudioFormat selects output format
- **Lossy decode path** (int16_t specialization): reads via `sf_readf_float` then converts manually
  with explicit clamp to ±1.0 before scaling to int16. This is mandatory for Vorbis/MP3/FLAC-24:
  - Lossy codecs produce float samples that can overshoot ±1.0 on transients (drum hits, sibilants).
    Direct `sf_readf_short` would wrap the int16 instead of clipping → audible clicks at peaks.
    `SFC_SET_CLIPPING` is unreliable across codec paths — manual clamp is the only safe path.
  - `sf_info.frames` is documented as an *estimate* for VBR formats. The reader trims the wave
    to the actual frame count returned, never treats a short read as failure.
  - Silent failure now logs `sf_strerror(file)` so any future decoder issue is diagnosable.
- See: `FileFormatSNDFile.hpp`

**FileFormatJSON** - Procedural audio via SFXScript
- Reads ByteStream to string, passes to `SFXScript::generateFromString()`
- Write not supported (returns false)
- See: `FileFormatJSON.hpp`

**MIDIRenderer** - A MIDI song rendered by pieces, in order, while it plays or in one go (2026-12-31)
- `open()` reads the song, `render()` gives its next frames, `seek()` goes to any frame, `estimate()` finds its level and its
  length ahead of time. Not a thing of one thread: a renderer belongs to one caller at a time, and several renderers may use
  one SoundFont at the same time. See `04-technical-details.md` § A song rendered by pieces.
- `change()` drives the song while it is rendered: speed, channels, instrument families (same file, § A song driven while it
  is rendered).

**FileFormatMIDI** - MIDI file reader with synthesized audio output: a `MIDIRenderer` rendered whole, then normalized
- Reads ByteStream to memory, reads it in place through a `std::istream` on an `IO::MemoryStreamBuffer` (a
  `std::istringstream` copied the whole buffer, 2026-11-26), processes via `processIStream()`
- ReadOptions provides `synthesisFrequency` and optional `soundfont` (tsf*)
- Write not supported (returns false)
- **RMID unwrap** (`MIDIRenderer::open()`): detects the Microsoft RIFF/RMID/data 20-byte container that wraps a standard
  SMF (Tyrian and other mid-1990s game soundtracks). Header signature is `RIFF...RMID...data`;
  when matched, `seekg(20)` skips to the inner SMF without reallocating the buffer.
  Files without the prefix are parsed as-is.
- **RMID embedded DLS bank (2026-10-27, owner decision: a converter)**: when the RMID carries a nested RIFF 'DLS '
  chunk, `DLS::convertToSoundFont()` (`DLSSoundBank.hpp/.cpp`) turns it into an in-memory SoundFont 2 that
  `tsf_load_memory()` loads, owned by the renderer and PREFERRED over `ReadOptions::soundfont` (the application-level SF2 of
  `Core/Audio/MusicSoundfont`). A malformed or unplayable bank is reported (a warning) and the file renders as before
  (the global SF2, else the additive synthesizer). The renderer owns the bank: it lives as long as the song. Every caller (the engine's `MusicResource` included) gets it with no change: the engine-side
  per-resource override the former item planned is not needed. See `04-technical-details.md` § The DLS converter.
- See: `FileFormatMIDI.hpp`, `MIDIRenderer.hpp`

**ReadOptions / WriteOptions** — Defined in `Types.hpp`
- `ReadOptions`: `synthesisFrequency` (for MIDI), `soundfont` (tsf* for SF2)
- `WriteOptions`: `AudioFormat` enum (WAV, FLAC, OGG)
