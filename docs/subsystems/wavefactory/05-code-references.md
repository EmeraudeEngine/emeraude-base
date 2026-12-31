## Code References

| File | Description |
|------|-------------|
| `Wave.hpp` | Audio data container |
| `Synthesizer.hpp` | All generation/effects (header-only template) |
| `SFXScript.hpp` | JSON parser for procedural sound effects |
| `Processor.hpp/.cpp` | Transformation operations |
| `Types.hpp` | Channels, AudioFormat enums, the `Frequency` strong type (any rate in [1 kHz, 384 kHz], named standard rates) + ReadOptions/WriteOptions structs |
| `FileIO.hpp` | File-backed format dispatcher (IO::FileStream) |
| `StreamIO.hpp` | Memory buffer I/O (IO::MemoryStream, libsndfile only) |
| `FileFormatInterface.hpp` | Abstract base: `readStream(ByteStream &)` / `writeStream(ByteStream &)` |
| `FileFormatSNDFile.hpp` | libsndfile via `sf_open_virtual` (ByteStream callbacks) |
| `FileFormatJSON.hpp` | JSON procedural audio (ByteStream → string → SFXScript) |
| `MIDIRenderer.hpp` | MIDI song: its parser and both its renderers (additive, SF2), by pieces, with a seek |
| `MIDILiveControls.hpp` | What can be asked to a song while it is rendered: speed, channels, instrument families, moment |
| `FileFormatMIDI.hpp` | A MIDI file rendered whole into a wave (ByteStream → `MIDIRenderer`) |
