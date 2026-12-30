## Critical Attention Points

- **Synthesizer is mono-only**: Do not add channel loops to Synthesizer methods
- **Multi-channel via SFXScript**: Use JSON tracks for stereo/multi-channel
- **Region system**: Use `setRegion()`/`resetRegion()` for sub-buffer operations
- **Type conversion**: Use `dataConversion<>()` for int16_t <-> float conversion
- **Performance**: Synthesizer methods are optimized for single-channel processing
- **MIDI End of Track**: Always handle meta event 0x2F to properly terminate parsing. The next chunk starts where the LENGTH of this one says, not after that event. See: `FileFormatMIDI.hpp`, `parseNextTrack()`, `parseTrack()`
- **MIDI Tempo Map**: Use `TempoMap::samplesAt()` for every position, notes and controls; never add up truncated gaps. See: `FileFormatMIDI.hpp`, `TempoMap`
- **MIDI channel state**: a control event has its meaning in `ChannelState::apply()` only, and a renderer reads the state at ITS time, never the state at the end of the file (2026-12-30). See: `04-technical-details.md`
- **MIDI EOF Safety**: `readVariableLength()` must check for EOF to prevent infinite loops on truncated files. See: `FileFormatMIDI.hpp:readVariableLength()`
- **A stopped read is not a failure: it logs an information, never an error (2026-11-27).** The caller gets
  `false`; the format says "stopped" at the Info level (`FileFormatSNDFile`, `Processor::resample()`, both MIDI
  renderers). `FileFormatMIDI::processIStream()` added "failed to render audio !" at the Error level on top of the
  renderer's "stopped": one error line per MIDI track still rendering when an application shut down — 31 lines for a
  playlist of 74 tracks stopped two seconds after its load began (the engine's testbed, Linux), none when the
  playlist is left to load. It now keeps that error for a rendering that failed with no stop requested. Test
  `WaveFactoryMIDI.aRequestedStopRefusesBothRenderers` (it expected the two error lines until then: it pinned the
  fault): 2 informations, 0 error. After: the same shutdown, 0 such line.
  macOS (base 3b8c452, Apple M6, Apple clang 21, 2026-11-27): the suite in Release 2902 passed / 0 failed / 7
  skipped, the same under ASan + UBSan with 0 report; the testbed shut down right after `play()` on a MIDI playlist:
  2 "stopped" informations, 0 error; the engine's track mixer stress under ThreadSanitizer: 10 "stopped", 0 error
  (12 then 7 error lines before). Windows (MSVC 19.44 `/W4 /WX`, the same day): 2902 passed / 0 failed / 4 skipped;
  the same shutdown: 2 "stopped", 0 error. ⚠️ Stop the application AT ONCE after `play()`: two seconds later both
  tracks are rendered on these machines and the stop interrupts nothing.
- **Long decodes and resamples are STOPPABLE (2026-10-27)**: `ReadOptions::stopToken` reaches every format's
  `readStream()` — libsndfile decodes in blocks of `DecodeBlockFrames` (16 384) with the stop checked between two (a
  stopped read returns false) — and `Processor::resample(frequency, stopToken)` feeds libsamplerate in chunks of
  `ResampleChunkFrames` (16 384) through its streaming API (`src_new` / `src_process`, the tail drained with
  `end_of_input`): the SAME samples as the former one-shot `src_simple()` (test `theStreamedResampleGivesTheOneShotSamples`,
  largest difference 0.0); stopped, the wave is left as it was. Measured (Linux, 328 s stereo 44.1 → 48 kHz, stop
  100 ms in): 0.35-2.2 ms (`DISABLED_ResampleStopLatency`). Why: a 328 s MP3 held a shutdown 4.3 s (Windows peer,
  2026-10-18). The engine's music / sound loads pass their job's token (engine item `music-load-honours-stop-token`).
- **Wave Invalid Frequency**: Always check frequency validity (`Frequency::isValid()`) before computing durations. `seconds()`/`milliseconds()` return 0.0F for invalid frequency.
- **`Frequency` is a strong type, not a closed enumeration (owner decision, 2026-11-06)**: any integer rate in
  [`Frequency::MinimumHz`, `Frequency::MaximumHz`] = [1 000, 384 000] Hz, built only through `Frequency::fromHz()`
  (Invalid outside the range) or a named constant (`Frequency::PCM48000Hz`…); the rate is read with `hz()`, never a
  cast. A rate from a file, a setting or a device goes through `fromHz()` (the former `toFrequency()` is gone). Two
  in-range rates can still be refused by `Processor::resample()`: libsamplerate takes a ratio in [1/256, 256] only
  (1 kHz → 384 kHz is 384).
- **MIDI events on one tick have a defined order (owner decision, 2026-12-20)**: `FileFormatMIDI` sorted its tempo
  events, its control events and its rendering timeline on the tick ALONE with `std::sort`, which leaves equal ticks in
  the order of the standard library: two tempo changes on one tick ended on a different tempo per OS, a retrigger (the
  note-off and the note-on of one pitch on one tick) could start the new voice before releasing the old one. Now:
  - the tempo and control lists keep the FILE order on one tick, through a parse sequence number (track, then position
    in it), as FluidSynth and the Standard MIDI File readers process simultaneous events;
  - the timeline (notes and controls merged) is ordered on one tick by an explicit priority: controls (a controller applies
    to the note it shapes), then note-offs, then note-ons (a retrigger releases first); the notes then go by channel, note
    number and position. Set aside: the file order everywhere, the timeline included.
    **Amended 2026-12-30**: the controls keep the FILE order between themselves. They went by channel then control TYPE,
    which put a bank select after the program change it precedes in the file, so the program was taken from the former
    bank. The tempo changes left the timeline: every position comes from the tempo map;
  - the notes still active at the end of a track are closed by channel then note (`std::map`), never in a hash table's
    order, so the stable sort of the notes by start is the same on every OS, as its `@pre` says.
  The library-wide sweep: `docs/subsystems/source-tree/36-orders-the-standard-leaves-open.md`. ⚠️ The rendering is still
  not reproducible bit for bit: the noise generator is seeded from `std::random_device`, on purpose.
