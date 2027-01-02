/*
 * src/Testing/test_WaveFactoryFileFormats.cpp
 * This file is part of Emeraude-Base
 *
 * Copyright (C) 2010-2026 - Sébastien Léon Claude Christian Bémelmans "LondNoir" <londnoir@gmail.com>
 *
 * Emeraude-Base is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 *
 * Emeraude-Base is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with Emeraude-Base; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 *
 * Complete project and additional information can be found at :
 * https://github.com/EmeraudeEngine/emeraude-base
 *
 * --- THIS IS AUTOMATICALLY GENERATED, DO NOT CHANGE ---
 */

/* Third-party inclusions. */
#include <gtest/gtest.h>
#include "tsf.h"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Constants.hpp"
#include "DiagnosticsCapture.hpp"
#include "IO/MemoryStream.hpp"
#include "Logging/Severity.hpp"
#include "WaveFactory/FileFormatJSON.hpp"
#include "Thread.hpp"
#include "WaveFactory/FileFormatMIDI.hpp"
#include "WaveFactory/MIDILiveControls.hpp"
#include "WaveFactory/MIDIRenderer.hpp"
#include "WaveFactory/FileFormatSNDFile.hpp"
#include "WaveFactory/Processor.hpp"
#include "WaveFactory/Types.hpp"
#include "WaveFactory/Wave.hpp"
#include "WaveFactory/StreamIO.hpp"
#include "WaveFactory/Synthesizer.hpp"

/* These suites pair with the "Ave robustus!" A.2 WaveFactory pass. They exercise the three
 * untrusted-input parsers (libsndfile WAV/FLAC/OGG, the hand-rolled MIDI parser and the JSON
 * SFX interpreter). The headline property — verified meaningfully under ASan/UBSan via ctest —
 * is: malformed/hostile input must be rejected gracefully (return false), never crash, never
 * trigger an unbounded speculative allocation under -fno-exceptions.
 *
 * NOTE: MemoryStream binds a *const* vector to its read constructor and a *non-const* vector to
 * its write constructor. Every read buffer below is therefore const on purpose. */

namespace EmEn::Base::WaveFactory
{
	namespace
	{
		using IO::MemoryStream;

		void
		appendBytes (std::vector< std::byte > & buffer, std::string_view bytes) noexcept
		{
			for ( const auto c : bytes )
			{
				buffer.push_back(static_cast< std::byte >(static_cast< unsigned char >(c)));
			}
		}

		std::vector< std::byte >
		bytesOf (std::string_view bytes) noexcept
		{
			std::vector< std::byte > buffer;
			appendBytes(buffer, bytes);

			return buffer;
		}

		void
		appendU16BE (std::vector< std::byte > & buffer, uint16_t value) noexcept
		{
			buffer.push_back(static_cast< std::byte >((value >> 8) & 0xFF));
			buffer.push_back(static_cast< std::byte >(value & 0xFF));
		}

		void
		appendU32BE (std::vector< std::byte > & buffer, uint32_t value) noexcept
		{
			buffer.push_back(static_cast< std::byte >((value >> 24) & 0xFF));
			buffer.push_back(static_cast< std::byte >((value >> 16) & 0xFF));
			buffer.push_back(static_cast< std::byte >((value >> 8) & 0xFF));
			buffer.push_back(static_cast< std::byte >(value & 0xFF));
		}

		void
		appendU16LE (std::vector< std::byte > & buffer, uint16_t value) noexcept
		{
			buffer.push_back(static_cast< std::byte >(value & 0xFF));
			buffer.push_back(static_cast< std::byte >((value >> 8) & 0xFF));
		}

		void
		appendU32LE (std::vector< std::byte > & buffer, uint32_t value) noexcept
		{
			buffer.push_back(static_cast< std::byte >(value & 0xFF));
			buffer.push_back(static_cast< std::byte >((value >> 8) & 0xFF));
			buffer.push_back(static_cast< std::byte >((value >> 16) & 0xFF));
			buffer.push_back(static_cast< std::byte >((value >> 24) & 0xFF));
		}

		/* Builds a Standard MIDI File: a valid MThd header followed by the supplied raw track
		 * payload wrapped in a single MTrk chunk (its length field set to the payload size). */
		std::vector< std::byte >
		makeMidi (uint16_t format, uint16_t trackCount, uint16_t division, std::string_view trackPayload) noexcept
		{
			std::vector< std::byte > buffer;

			appendBytes(buffer, "MThd");
			appendU32BE(buffer, 6);
			appendU16BE(buffer, format);
			appendU16BE(buffer, trackCount);
			appendU16BE(buffer, division);

			appendBytes(buffer, "MTrk");
			appendU32BE(buffer, static_cast< uint32_t >(trackPayload.size()));
			appendBytes(buffer, trackPayload);

			return buffer;
		}

		/* A minimal but well-formed track: NoteOn(ch0,60,100) -> NoteOff after 96 ticks -> EndOfTrack. */
		std::string
		minimalTrackPayload () noexcept
		{
			return std::string{
				"\x00\x90\x3C\x64"   /* delta 0,  NoteOn  ch0 note60 vel100 */
				"\x60\x80\x3C\x00"   /* delta 96, NoteOff ch0 note60 vel0   */
				"\x00\xFF\x2F\x00",  /* delta 0,  Meta EndOfTrack            */
				12};
		}

		/* Builds a canonical 16-bit PCM WAV. `declaredDataBytes` is the value written into the
		 * 'data' chunk size field; pass a value larger than `payloadBytes` to forge a file that
		 * claims far more frames than it actually carries. */
		std::vector< std::byte >
		makeWav (uint16_t channels, uint32_t sampleRate, uint32_t payloadBytes, uint32_t declaredDataBytes) noexcept
		{
			const uint16_t bitsPerSample = 16;
			const uint16_t blockAlign = static_cast< uint16_t >(channels * (bitsPerSample / 8));
			const uint32_t byteRate = sampleRate * blockAlign;

			std::vector< std::byte > buffer;

			appendBytes(buffer, "RIFF");
			appendU32LE(buffer, 36 + declaredDataBytes);
			appendBytes(buffer, "WAVE");

			appendBytes(buffer, "fmt ");
			appendU32LE(buffer, 16);
			appendU16LE(buffer, 1);             /* PCM */
			appendU16LE(buffer, channels);
			appendU32LE(buffer, sampleRate);
			appendU32LE(buffer, byteRate);
			appendU16LE(buffer, blockAlign);
			appendU16LE(buffer, bitsPerSample);

			appendBytes(buffer, "data");
			appendU32LE(buffer, declaredDataBytes);

			buffer.insert(buffer.end(), payloadBytes, std::byte{0});

			return buffer;
		}
	}

	/* ============================ MIDI ============================ */

	TEST(WaveFactoryMIDI, validMinimalFileDecodes)
	{
		const auto buffer = makeMidi(0, 1, 480, minimalTrackPayload());

		MemoryStream stream{buffer};
		FileFormatMIDI< int16_t > format;
		Wave< int16_t > wave;

		ASSERT_TRUE(format.readStream(stream, wave, {}));
		EXPECT_GT(wave.elementCount(), 0U);
		EXPECT_EQ(wave.channels(), Channels::Stereo);
	}

	TEST(WaveFactoryMIDI, zeroTimeDivisionIsRejected)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		/* division == 0 is the divisor in the tick->sample tempo conversion. Unchecked it yields
		 * +inf and the cast to a uint32_t sample count is UB. The header parse must reject it. */
		const auto buffer = makeMidi(0, 1, 0, minimalTrackPayload());

		MemoryStream stream{buffer};
		FileFormatMIDI< int16_t > format;
		Wave< int16_t > wave;

		EXPECT_FALSE(format.readStream(stream, wave, {}));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "WaveFactory::FileFormatMIDI"), 2U);
		EXPECT_EQ(captured.countWithoutDebug(), 2U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	TEST(WaveFactoryMIDI, hugeTrackCountWithNoTracksIsRejectedNotAllocated)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		/* The header claims 65535 tracks but only a single (empty) MTrk chunk follows. The
		 * speculative reserve hint must be clamped (no ~100 MB transient alloc) and the parse
		 * must fail fast on the missing tracks. */
		const auto buffer = makeMidi(1, 0xFFFF, 480, std::string_view{});

		MemoryStream stream{buffer};
		FileFormatMIDI< int16_t > format;
		Wave< int16_t > wave;

		EXPECT_FALSE(format.readStream(stream, wave, {}));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "WaveFactory::FileFormatMIDI"), 1U);
		EXPECT_EQ(captured.countWithoutDebug(), 1U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	TEST(WaveFactoryMIDI, badHeaderMagicIsRejected)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		auto mutable_buffer = makeMidi(0, 1, 480, minimalTrackPayload());
		mutable_buffer[0] = static_cast< std::byte >('X');
		MemoryStream stream{std::as_const(mutable_buffer)};
		FileFormatMIDI< int16_t > format;
		Wave< int16_t > wave;

		EXPECT_FALSE(format.readStream(stream, wave, {}));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "WaveFactory::FileFormatMIDI"), 1U);
		EXPECT_EQ(captured.countWithoutDebug(), 1U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	TEST(WaveFactoryMIDI, truncatedTrackPayloadDoesNotCrash)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		/* A NoteOn with no velocity, no NoteOff and no EndOfTrack: the EOF guards in
		 * readVariableLength()/parseTrack() must terminate the loop without spinning or
		 * reading out of bounds. A truncated event is not stored (2026-12-30), so the file holds no note. */
		const auto buffer = makeMidi(0, 1, 480, std::string_view{"\x00\x90\x3C", 3});

		MemoryStream stream{buffer};
		FileFormatMIDI< int16_t > format;
		Wave< int16_t > wave;

		EXPECT_FALSE(format.readStream(stream, wave, {}));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "WaveFactory::FileFormatMIDI"), 1U);
		EXPECT_EQ(captured.countWithoutDebug(), 1U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	TEST(WaveFactoryMIDI, emptyStreamIsRejected)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		const std::vector< std::byte > buffer;

		MemoryStream stream{buffer};
		FileFormatMIDI< int16_t > format;
		Wave< int16_t > wave;

		EXPECT_FALSE(format.readStream(stream, wave, {}));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "WaveFactory::FileFormatMIDI"), 1U);
		EXPECT_EQ(captured.countWithoutDebug(), 1U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	/* The coverage pass (2026-10-17): the tempo map, the duration ceiling (owner decision: 30 minutes for both
	 * renderers — a 36-byte file can declare any duration), the header refusals, the RMID wrapper, every channel event
	 * and both renderers. */
	namespace
	{
		/* The bytes of a track, as given. */
		std::string
		midiBytes (std::initializer_list< int > values) noexcept
		{
			std::string bytes;

			for ( const auto value : values )
			{
				bytes.push_back(static_cast< char >(value & 0xFF));
			}

			return bytes;
		}

		/* A MIDI variable-length quantity. */
		std::string
		midiDelta (uint32_t ticks) noexcept
		{
			std::string bytes(1, static_cast< char >(ticks & 0x7FU));

			for ( uint32_t rest = ticks >> 7U; rest != 0; rest >>= 7U )
			{
				bytes.insert(bytes.begin(), static_cast< char >((rest & 0x7FU) | 0x80U));
			}

			return bytes;
		}

		/* One note (channel 0, note 60) held for the given ticks, then the end of the track. */
		std::string
		heldNoteTrack (uint32_t ticks) noexcept
		{
			return midiBytes({0x00, 0x90, 0x3C, 0x64}) + midiDelta(ticks) + midiBytes({0x80, 0x3C, 0x00,  0x00, 0xFF, 0x2F, 0x00});
		}

		/* Decodes a MIDI file at 4 kHz (small buffers), with an optional SoundFont. */
		bool
		decodeMidi (const std::vector< std::byte > & file, Wave< int16_t > & wave, tsf * soundfont = nullptr, const std::stop_token & stopToken = {}) noexcept
		{
			MemoryStream stream{file};
			FileFormatMIDI< int16_t > format;
			ReadOptions options{};
			options.synthesisFrequency = Frequency::PCM4000Hz;
			options.soundfont = soundfont;
			options.stopToken = stopToken;

			return format.readStream(stream, wave, options);
		}

		/* A note as the polyphony bound sees it. */
		struct TestNote
		{
			uint32_t startSample{0};
			uint32_t endSample{0};
		};

		/* The sample every staggered note is held to, and the length of a back-to-back note. */
		constexpr uint32_t HeldUntilSample{10000};
		constexpr uint32_t BackToBackLength{10};

		/* `count` notes, one per sample, all held to HeldUntilSample. */
		std::vector< TestNote >
		staggeredHeldNotes (uint32_t count) noexcept
		{
			std::vector< TestNote > notes(count);

			for ( uint32_t index = 0; index < count; ++index )
			{
				notes[index] = TestNote{.startSample = index, .endSample = HeldUntilSample};
			}

			return notes;
		}

		/* `count` notes of BackToBackLength samples, each starting where the previous one ends. */
		std::vector< TestNote >
		backToBackNotes (uint32_t count) noexcept
		{
			std::vector< TestNote > notes(count);

			for ( uint32_t index = 0; index < count; ++index )
			{
				notes[index] = TestNote{.startSample = index * BackToBackLength, .endSample = (index + 1) * BackToBackLength};
			}

			return notes;
		}

		/* The most notes sounding at once over [0, lastSample). */
		template< typename note_t >
		size_t
		loudestPolyphony (const std::vector< note_t > & notes, uint32_t lastSample) noexcept
		{
			size_t loudest = 0;

			for ( uint32_t sample = 0; sample < lastSample; ++sample )
			{
				loudest = std::max(loudest, static_cast< size_t >(std::ranges::count_if(notes, [sample] (const note_t & note) { return note.startSample <= sample && sample < note.endSample; })));
			}

			return loudest;
		}

		/* Whether any sample is not zero. */
		bool
		isAudible (const Wave< int16_t > & wave) noexcept
		{
			return std::ranges::any_of(wave.data(), [] (int16_t sample) { return sample != 0; });
		}

		/* A track using every channel event the parser knows: a program per channel (every instrument family), the
		 * controllers it maps and two it passes through or ignores, both aftertouches, a pitch bend, running status, a
		 * note-on of velocity 0 as a note-off, SysEx (F0 and F7), a text meta event, a drum note, and two successive
		 * notes on channel 0 with portamento on. */
		std::string
		everyEventTrack () noexcept
		{
			std::string track = midiBytes({0x00, 0xFF, 0x01, 0x04, 'E', 'M', 'E', 'N',  0x00, 0xF0, 0x02, 0x7E, 0xF7,  0x00, 0xF7, 0x01, 0x00});

			for ( int channel = 0; channel < 16; ++channel )
			{
				if ( channel == 9 )
				{
					continue;
				}

				track += midiBytes({0x00, 0xC0 | channel, channel * 8,  0x00, 0xB0 | channel, 0x07, 0x64,  0x00, 0x90 | channel, 0x30 + channel, 0x64});
			}

			track += midiBytes({
				0x00, 0xB0, 0x01, 0x40,  0x00, 0x05, 0x40,  0x00, 0x0B, 0x64,  0x00, 0x40, 0x7F,  0x00, 0x41, 0x7F,  /* running status */
				0x00, 0x47, 0x40,  0x00, 0x4A, 0x40,  0x00, 0x5C, 0x40,  0x00, 0x0A, 0x30,  0x00, 0x00, 0x00,  0x00, 0x79, 0x00,  0x00, 0x32, 0x10,
				0x00, 0xA0, 0x30, 0x40,  0x00, 0xD0, 0x50,  0x00, 0xE0, 0x00, 0x50,
				0x00, 0x99, 0x24, 0x64
			});

			for ( int channel = 0; channel < 16; ++channel )
			{
				if ( channel == 9 )
				{
					continue;
				}

				/* Half the notes end with a note-off, half with a note-on of velocity 0. */
				track += midiDelta(channel == 0 ? 960U : 0U) + midiBytes({(channel % 2 == 0 ? 0x80 : 0x90) | channel, 0x30 + channel, 0x00});
			}

			track += midiBytes({0x00, 0x89, 0x24, 0x00,  0x00, 0x90, 0x37, 0x64,  0x83, 0x60, 0x80, 0x37, 0x00,  0x00, 0xFF, 0x2F, 0x00});

			return track;
		}
	}

	TEST(WaveFactoryMIDI, lengthFollowsTheTempoMap)
	{
		/* 57 600 ticks at 480 per quarter and the default 500 000 us per quarter = 60 s, plus the additive renderer's
		 * tail (division / 2 = 240 ticks = 0.25 s): 60.25 s at 4 kHz. */
		{
			Wave< int16_t > wave;

			ASSERT_TRUE(decodeMidi(makeMidi(0, 1, 480, heldNoteTrack(57600)), wave));
			EXPECT_EQ(wave.sampleCount(), 241000U);
		}

		/* The tempo halved at tick 28 800 (30 s): the remaining 28 800 + 240 ticks last 15.125 s. */
		{
			const auto track = midiBytes({0x00, 0x90, 0x3C, 0x64}) + midiDelta(28800) + midiBytes({0xFF, 0x51, 0x03, 0x03, 0xD0, 0x90}) +
				midiDelta(28800) + midiBytes({0x80, 0x3C, 0x00,  0x00, 0xFF, 0x2F, 0x00});
			Wave< int16_t > wave;

			ASSERT_TRUE(decodeMidi(makeMidi(0, 1, 480, track), wave));
			EXPECT_EQ(wave.sampleCount(), 180500U);
		}
	}

	TEST(WaveFactoryMIDI, declaredDurationBeyondTheLimitIsTruncated)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		/* One 4-byte delta (2^28 - 1 ticks, ~77 hours): the rendering stops at 30 minutes. It used to convert ~1.3e10
		 * samples to uint32_t (undefined behaviour), and below that limit the additive renderer allocated without bound
		 * (2 hours: 6 GB, then std::bad_alloc -> abort). */
		const auto file = makeMidi(0, 1, 480, heldNoteTrack(0x0FFFFFFFU));
		constexpr auto ThirtyMinutes = static_cast< size_t >(30 * 60 * 4000);

		{
			Wave< int16_t > wave;

			ASSERT_TRUE(decodeMidi(file, wave));
			EXPECT_EQ(wave.sampleCount(), ThirtyMinutes);
		}

		{
			const std::unique_ptr< tsf, decltype(&tsf_close) > soundfont{tsf_load_filename(TestSoundFont.string().c_str()), &tsf_close};
			ASSERT_NE(soundfont, nullptr) << TestSoundFont;

			Wave< int16_t > wave;

			ASSERT_TRUE(decodeMidi(file, wave, soundfont.get()));
			EXPECT_EQ(wave.sampleCount(), ThirtyMinutes);
		}

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Warning, "WaveFactory::FileFormatMIDI"), 2U);
		EXPECT_EQ(captured.countWithoutDebug(), 2U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	/* The rendering is stoppable and the additive renderer's polyphony bounded (owner decision 2026-10-27,
	 * wavefactory doc 06): 256 voices, the oldest stolen, as TinySoundFont. */
	TEST(WaveFactoryMIDI, aRequestedStopRefusesBothRenderers)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		const auto file = makeMidi(0, 1, 480, heldNoteTrack(4800));
		std::stop_source stop;

		stop.request_stop();

		Wave< int16_t > additive;

		EXPECT_FALSE(decodeMidi(file, additive, nullptr, stop.get_token()));

		const std::unique_ptr< tsf, decltype(&tsf_close) > soundfont{tsf_load_filename(TestSoundFont.string().c_str()), &tsf_close};
		ASSERT_NE(soundfont, nullptr) << TestSoundFont;

		Wave< int16_t > sampled;

		EXPECT_FALSE(decodeMidi(file, sampled, soundfont.get(), stop.get_token()));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09): one "stopped"
		 * information per renderer and NO error — a requested stop is not a failure (2026-11-27: each cancelled
		 * rendering used to log "failed to render audio", 31 error lines when an application shut down while a
		 * playlist of MIDI tracks was loading). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Info, "WaveFactory::FileFormatMIDI"), 2U);
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "WaveFactory::FileFormatMIDI"), 0U);
		EXPECT_EQ(captured.countWithoutDebug(), 2U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	TEST(WaveFactoryMIDI, theAdditiveRendererStealsTheOldestVoiceBeyondItsPolyphony)
	{
		static_assert(MIDIRenderer::MaxAdditiveVoices == 256);

		/* 300 notes, one per sample, all held to sample 10 000: from the 257th on, each start steals the oldest voice. */
		auto notes = staggeredHeldNotes(300);

		EXPECT_EQ(MIDIRenderer::stealOldestVoices(notes), 44U);
		EXPECT_EQ(notes[0].endSample, 256U);
		EXPECT_EQ(notes[43].endSample, 299U);
		EXPECT_EQ(notes[44].endSample, 10000U);

		/* Never more than 256 voices sound at once. */
		EXPECT_EQ(loudestPolyphony(notes, 300), 256U);

		/* Notes that do not overlap are never stolen. */
		auto sequence = backToBackNotes(1000);

		EXPECT_EQ(MIDIRenderer::stealOldestVoices(sequence), 0U);
	}

	/* The measured stop latency of the additive renderer: four notes held 30 minutes at 48 kHz (~14 s of CPU unstopped), a
	 * stop requested from another thread 100 ms in. Disabled: a measurement, run by hand. */
	TEST(WaveFactoryMIDI, DISABLED_AdditiveRenderStopLatency)
	{
		std::string track;

		for ( int note = 0; note < 4; ++note )
		{
			track += midiBytes({0x00, 0x90, 0x3C + note, 0x64});
		}

		track += midiDelta(0x0FFFFFFFU) + midiBytes({0x80, 0x3C, 0x00,  0x00, 0x80, 0x3D, 0x00,  0x00, 0x80, 0x3E, 0x00,  0x00, 0x80, 0x3F, 0x00,  0x00, 0xFF, 0x2F, 0x00});

		const auto file = makeMidi(0, 1, 480, track);
		std::stop_source stop;
		std::chrono::steady_clock::time_point requestedAt;

		std::jthread stopper{[&stop, &requestedAt] {
			std::this_thread::sleep_for(std::chrono::milliseconds{100});
			requestedAt = std::chrono::steady_clock::now();
			static_cast< void >(stop.request_stop());
		}};

		MemoryStream stream{file};
		FileFormatMIDI< int16_t > format;
		ReadOptions options{};
		options.stopToken = stop.get_token();
		Wave< int16_t > wave;

		const auto result = format.readStream(stream, wave, options);
		const auto returnedAt = std::chrono::steady_clock::now();

		stopper.join();

		EXPECT_FALSE(result);

		const auto latency = std::chrono::duration_cast< std::chrono::microseconds >(returnedAt - requestedAt).count();

		RecordProperty("additiveMidiRenderStopUs", std::to_string(latency));
		EXPECT_LT(latency, 50'000);
	}

	TEST(WaveFactoryMIDI, headerRefusals)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		Wave< int16_t > wave;

		/* SMPTE time division (bit 15). */
		EXPECT_FALSE(decodeMidi(makeMidi(0, 1, 0xE728, minimalTrackPayload()), wave));

		/* A header length below 6. */
		{
			auto file = makeMidi(0, 1, 480, minimalTrackPayload());
			file[7] = std::byte{5};

			EXPECT_FALSE(decodeMidi(std::as_const(file), wave));
		}

		/* A header cut in the middle of its fields. */
		{
			auto file = makeMidi(0, 1, 480, minimalTrackPayload());
			file.resize(10);

			EXPECT_FALSE(decodeMidi(std::as_const(file), wave));
		}

		/* No "MTrk" chunk at all: the only one is of another type. */
		{
			auto file = makeMidi(0, 1, 480, minimalTrackPayload());
			file[14] = std::byte{'X'};

			EXPECT_FALSE(decodeMidi(std::as_const(file), wave));
		}

		/* A track without a single note. */
		EXPECT_FALSE(decodeMidi(makeMidi(0, 1, 480, std::string_view{"\x00\xFF\x2F\x00", 4}), wave));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "WaveFactory::FileFormatMIDI"), 8U);
		EXPECT_EQ(captured.countWithoutDebug(), 8U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	TEST(WaveFactoryMIDI, rmidWrapperDecodesLikeThePlainFile)
	{
		const auto smf = makeMidi(0, 1, 480, minimalTrackPayload());

		std::vector< std::byte > rmid;
		appendBytes(rmid, "RIFF");
		appendU32LE(rmid, static_cast< uint32_t >(12 + smf.size()));
		appendBytes(rmid, "RMIDdata");
		appendU32LE(rmid, static_cast< uint32_t >(smf.size()));
		rmid.insert(rmid.end(), smf.cbegin(), smf.cend());

		Wave< int16_t > plain;
		Wave< int16_t > wrapped;

		ASSERT_TRUE(decodeMidi(smf, plain));
		ASSERT_TRUE(decodeMidi(std::as_const(rmid), wrapped));
		EXPECT_EQ(wrapped.sampleCount(), plain.sampleCount());
	}

	TEST(WaveFactoryMIDI, writeIsRefused)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		Wave< int16_t > wave;
		ASSERT_TRUE(decodeMidi(makeMidi(0, 1, 480, minimalTrackPayload()), wave));

		std::vector< std::byte > output;
		MemoryStream stream{output};
		const FileFormatMIDI< int16_t > format;

		EXPECT_FALSE(format.writeStream(stream, wave, {}));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "WaveFactory::FileFormatMIDI"), 1U);
		EXPECT_EQ(captured.countWithoutDebug(), 1U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	TEST(WaveFactoryMIDI, everyChannelEventRendersWithBothRenderers)
	{
		const auto file = makeMidi(0, 1, 480, everyEventTrack());

		/* Additive synthesis: 960 + 480 ticks, plus 240 of tail = 1.75 s at least, then the release of the last notes. */
		{
			Wave< int16_t > wave;

			ASSERT_TRUE(decodeMidi(file, wave));
			EXPECT_GE(wave.sampleCount(), 7000U);
			EXPECT_TRUE(isAudible(wave));
		}

		/* The SoundFont: the same events through TinySoundFont (480 ticks after the last note = 2 s, then the ring-out). */
		{
			const std::unique_ptr< tsf, decltype(&tsf_close) > soundfont{tsf_load_filename(TestSoundFont.string().c_str()), &tsf_close};
			ASSERT_NE(soundfont, nullptr) << TestSoundFont;

			Wave< int16_t > wave;

			ASSERT_TRUE(decodeMidi(file, wave, soundfont.get()));
			EXPECT_GE(wave.sampleCount(), 8000U);
			EXPECT_TRUE(isAudible(wave));
		}
	}

	TEST(WaveFactoryMIDI, resonantFilterStaysBoundedOverTheWholeControllerRange)
	{
		/* The additive renderer's filter: every CC#71 (resonance) x CC#74 (cutoff) pair, 2 s of a 220 Hz saw of
		 * amplitude 0.25 at 48 kHz. It diverged to infinity from CC#71 = 40 (the amount reached 3.8; its source defines
		 * it between 0 and 1); bounded now (4.15 at worst in the simulation). */
		using Synth = Synthesizer< int16_t >;

		constexpr float SampleRate = 48000.0F;
		float worstPeak = 0.0F;

		for ( int16_t cutoff = 0; cutoff < 128; cutoff += 8 )
		{
			for ( int16_t resonance = 0; resonance < 128; resonance += 8 )
			{
				const auto coefficient = Synth::filterCutoffToCoefficient(cutoff, SampleRate);
				const auto amount = Synth::filterResonanceToFeedback(resonance);
				Synth::FilterState state{};
				float phase = 0.0F;

				for ( int index = 0; index < 96000; ++index )
				{
					const float output = Synth::applyResonantFilterSample(0.25F * ((2.0F * phase) - 1.0F), coefficient, amount, state);
					phase = std::fmod(phase + (220.0F / SampleRate), 1.0F);

					ASSERT_TRUE(std::isfinite(output)) << "CC#74 " << cutoff << ", CC#71 " << resonance;

					worstPeak = std::max(worstPeak, std::abs(output));
				}
			}
		}

		EXPECT_LT(worstPeak, 8.0F);
	}

	TEST(WaveFactoryMIDI, panHardLeftLeavesTheRightChannelSilent)
	{
		/* CC#10 = 0 and CC#91 = 0 (no reverb) on channel 0, then a note (additive renderer: right gain = sin(0)). */
		const auto track = midiBytes({0x00, 0xB0, 0x0A, 0x00,  0x00, 0xB0, 0x5B, 0x00}) + heldNoteTrack(480);
		Wave< int16_t > wave;

		ASSERT_TRUE(decodeMidi(makeMidi(0, 1, 480, track), wave));

		const auto & samples = wave.data();
		bool leftAudible = false;
		bool rightAudible = false;

		for ( size_t index = 0; index + 1 < samples.size(); index += 2 )
		{
			leftAudible = leftAudible || samples[index] != 0;
			rightAudible = rightAudible || samples[index + 1] != 0;
		}

		EXPECT_TRUE(leftAudible);
		EXPECT_FALSE(rightAudible);
	}

	/* The song as it is written (2026-12-30): each channel followed over time, no note lost, the exact time of each event,
	 * a damaged file played for what it holds. Every one of these tests failed before, on one renderer or on both. */
	namespace
	{
		/* One second in ticks, at 480 per quarter and 120 beats per minute. */
		constexpr uint32_t OneSecond{960};

		/* A track written event by event. Its channels send nothing to the reverb: a silence, or the empty side of a pan, is
		 * one. */
		class TrackWriter final
		{
			public:

				TrackWriter () noexcept
				{
					for ( int channel = 0; channel < 16; ++channel )
					{
						this->add(0, {0xB0 | channel, 91, 0});
					}
				}

				/* Adds an event `delta` ticks after the previous one. */
				TrackWriter &
				add (uint32_t delta, std::initializer_list< int > event) noexcept
				{
					m_bytes += midiDelta(delta) + midiBytes(event);

					return *this;
				}

				/* The bytes, the End of Track added. */
				[[nodiscard]]
				std::string
				bytes () const noexcept
				{
					return m_bytes + midiBytes({0x00, 0xFF, 0x2F, 0x00});
				}

				/* The file holding this track alone. */
				[[nodiscard]]
				std::vector< std::byte >
				file () const noexcept
				{
					return makeMidi(0, 1, 480, this->bytes());
				}

			private:

				std::string m_bytes;
		};

		/* A stretch of a rendering, in seconds. */
		struct Interval
		{
			double from{0.0};
			double to{0.0};
		};

		/* The length of a rendering at 4 kHz, in seconds. */
		double
		secondsOf (const Wave< int16_t > & wave) noexcept
		{
			return static_cast< double >(wave.sampleCount()) / 4000.0;
		}

		/* An organ note of one second (channel 0), the pedal down from its start and up `pedalDelta` ticks after its end. */
		std::vector< std::byte >
		organUnderThePedal (uint32_t pedalDelta) noexcept
		{
			return TrackWriter{}.add(0, {0xC0, 19}).add(0, {0xB0, 64, 127}).add(0, {0x90, 60, 100}).add(OneSecond, {0x80, 60, 0}).add(pedalDelta, {0xB0, 64, 0}).file();
		}

		/* The level (RMS) of a rendering at 4 kHz over an interval, on one side (0 left, 1 right). */
		double
		levelBetween (const Wave< int16_t > & wave, Interval interval, size_t side = 0) noexcept
		{
			const auto & samples = wave.data();
			const auto last = std::min(static_cast< size_t >(interval.to * 4000.0), samples.size() / 2);
			double sum = 0.0;
			size_t count = 0;

			for ( auto frame = static_cast< size_t >(interval.from * 4000.0); frame < last; ++frame )
			{
				const auto sample = static_cast< double >(samples[(frame * 2) + side]);

				sum += sample * sample;
				++count;
			}

			return count > 0 ? std::sqrt(sum / static_cast< double >(count)) : 0.0;
		}

		/* How alike two renderings are over an interval, their levels set aside: 1 for the same shape. */
		double
		likeness (const Wave< int16_t > & a, const Wave< int16_t > & b, Interval interval) noexcept
		{
			const auto last = std::min({static_cast< size_t >(interval.to * 4000.0) * 2, a.data().size(), b.data().size()});
			double product = 0.0;
			double energyA = 0.0;
			double energyB = 0.0;

			for ( auto index = static_cast< size_t >(interval.from * 4000.0) * 2; index < last; ++index )
			{
				const auto sampleA = static_cast< double >(a.data()[index]);
				const auto sampleB = static_cast< double >(b.data()[index]);

				product += sampleA * sampleB;
				energyA += sampleA * sampleA;
				energyB += sampleB * sampleB;
			}

			return energyA > 0.0 && energyB > 0.0 ? product / std::sqrt(energyA * energyB) : 0.0;
		}

		/* Ten seconds: a melody of half seconds over a bass, a drum, a bend, and a pedal. */
		std::vector< std::byte >
		phrase () noexcept
		{
			TrackWriter track;

			track.add(0, {0xC0, 4}).add(0, {0xC1, 38}).add(0, {0xB0, 91, 40}).add(0, {0xB1, 7, 90});

			for ( int beat = 0; beat < 20; ++beat )
			{
				const int note = 60 + ((beat * 5) % 12);

				track.add(0, {0x90, note, 100}).add(0, {0x91, note - 24, 90}).add(0, {0x99, 36, 110}).add(0, {0xE0, 0, 64 + (beat % 3)});
				track.add(OneSecond / 2, {0x80, note, 0}).add(0, {0x81, note - 24, 0});
			}

			return track.file();
		}

		/* Fills the output by pieces of so many frames, and gives the frames written. */
		size_t
		renderByPieces (MIDIRenderer & renderer, std::span< float > output, size_t pieceFrames) noexcept
		{
			size_t written = 0;

			while ( written * 2 < output.size() )
			{
				const auto left = output.subspan(written * 2);
				const auto count = renderer.render(left.first(std::min(pieceFrames * 2, left.size())));

				if ( count == 0 )
				{
					break;
				}

				written += count;
			}

			return written;
		}

		/* How far the half second of the song that follows a seek is from the same one of the whole song: the energy of the
		 * difference, over its energy. Nothing when the seek or the rendering failed. */
		std::optional< double >
		distanceAfterSeek (MIDIRenderer & renderer, const std::vector< float > & song, uint32_t frame) noexcept
		{
			std::vector< float > heard(4000);

			if ( !renderer.seek(frame) || renderer.position() != frame || renderer.render(heard) * 2 != heard.size() )
			{
				return std::nullopt;
			}

			const auto expected = std::span{song}.subspan(static_cast< size_t >(frame) * 2, heard.size());
			double difference = 0.0;
			double energy = 0.0;

			for ( size_t index = 0; index < heard.size(); ++index )
			{
				const auto reference = static_cast< double >(expected[index]);
				const auto gap = static_cast< double >(heard[index]) - reference;

				difference += gap * gap;
				energy += reference * reference;
			}

			return difference / energy;
		}

		/* Renders the song to its end, and gives its loudest sample. */
		int
		loudestSample (MIDIRenderer & renderer, std::vector< int16_t > & samples, float gain) noexcept
		{
			int loudest = 0;

			while ( !renderer.isFinished() )
			{
				const auto frames = renderer.render(samples, gain);

				for ( const auto sample : std::span{samples}.first(frames * 2) )
				{
					loudest = std::max(loudest, std::abs(static_cast< int >(sample)));
				}
			}

			return loudest;
		}

		/* Both renderers: the additive one (no SoundFont), then TinySoundFont. */
		class WaveFactoryMIDISong : public ::testing::TestWithParam< bool >
		{
			protected:

				void
				SetUp () override
				{
					if ( GetParam() )
					{
						m_soundfont.reset(tsf_load_filename(TestSoundFont.string().c_str()));

						ASSERT_NE(m_soundfont, nullptr) << TestSoundFont;
					}
				}

				[[nodiscard]]
				Wave< int16_t >
				render (const std::vector< std::byte > & file) const noexcept
				{
					Wave< int16_t > wave;

					EXPECT_TRUE(decodeMidi(file, wave, m_soundfont.get()));

					return wave;
				}

				/* The options of a renderer, at 4 kHz. */
				[[nodiscard]]
				ReadOptions
				options () const noexcept
				{
					ReadOptions options;
					options.synthesisFrequency = Frequency::PCM4000Hz;
					options.soundfont = m_soundfont.get();

					return options;
				}

			private:

				std::unique_ptr< tsf, decltype(&tsf_close) > m_soundfont{nullptr, &tsf_close};
		};
	}

	INSTANTIATE_TEST_SUITE_P(Renderers, WaveFactoryMIDISong, ::testing::Bool(), [] (const ::testing::TestParamInfo< bool > & renderer) {
		return std::string{renderer.param ? "SoundFont" : "Additive"};
	});

	TEST_P(WaveFactoryMIDISong, aNoteStruckAgainBeforeItsReleaseIsNotLost)
	{
		const auto wave = this->render(TrackWriter{}
			.add(0, {0x90, 60, 100}).add(OneSecond, {0x90, 60, 100})
			.add(OneSecond, {0x80, 60, 0}).add(0, {0x80, 60, 0}).file());

		EXPECT_GT(levelBetween(wave, {0.1, 0.9}), 0.5 * levelBetween(wave, {1.1, 1.9}));
	}

	TEST_P(WaveFactoryMIDISong, eachNotePlaysWithThePanOfItsTime)
	{
		/* Hard left, then hard right for the second note. */
		const auto wave = this->render(TrackWriter{}
			.add(0, {0xB0, 10, 0}).add(0, {0x90, 60, 100}).add(OneSecond / 2, {0x80, 60, 0})
			.add(OneSecond * 2, {0xB0, 10, 127}).add(0, {0x90, 60, 100}).add(OneSecond / 2, {0x80, 60, 0}).file());

		EXPECT_GT(levelBetween(wave, {0.05, 0.45}, 0), 10.0 * levelBetween(wave, {0.05, 0.45}, 1));
		EXPECT_GT(levelBetween(wave, {2.55, 2.95}, 1), 10.0 * levelBetween(wave, {2.55, 2.95}, 0));
	}

	TEST_P(WaveFactoryMIDISong, aSongRenderedByPiecesIsTheSameSong)
	{
		const auto file = phrase();
		std::vector< float > whole(240000);
		std::vector< float > pieces(240000);

		MIDIRenderer atOnce{this->options()};
		ASSERT_TRUE(atOnce.open(file));
		const auto frames = atOnce.render(whole);

		MIDIRenderer byPieces{this->options()};
		ASSERT_TRUE(byPieces.open(file));

		/* Pieces that fall on no boundary of the renderer. */
		EXPECT_EQ(renderByPieces(byPieces, std::span{pieces}.first(frames * 2), 37), frames);
		EXPECT_EQ(byPieces.position(), frames);
		EXPECT_TRUE(atOnce.isFinished());
		EXPECT_EQ(whole, pieces);
		EXPECT_EQ(atOnce.peak(), byPieces.peak());
	}

	TEST_P(WaveFactoryMIDISong, aSeekFindsTheSongAgain)
	{
		/* Ten seconds of notes: the seek goes through the notes before it without playing them. */
		const auto file = phrase();
		std::vector< float > whole(80000);

		MIDIRenderer renderer{this->options()};
		ASSERT_TRUE(renderer.open(file));
		static_cast< void >(renderer.render(whole));

		for ( const uint32_t frame : {0U, 1000U, 30001U, 34567U} )
		{
			/* Not the same samples: the reverb and the slow waves have another past. */
			EXPECT_LT(distanceAfterSeek(renderer, whole, frame).value_or(1.0), 0.01) << "at the frame " << frame;
		}

		/* Beyond the end: its end. */
		EXPECT_TRUE(renderer.seek(std::numeric_limits< uint32_t >::max()));
		EXPECT_GE(renderer.position(), renderer.songFrames());
	}

	TEST_P(WaveFactoryMIDISong, theEstimatedPeakGivesTheLevelOfTheWholeSong)
	{
		const auto file = phrase();
		auto options = this->options();
		options.synthesisFrequency = Frequency::PCM48000Hz;

		MIDIRenderer renderer{options};
		ASSERT_TRUE(renderer.open(file));

		std::vector< int16_t > samples(48000);
		const auto estimated = MIDIRenderer::estimate(file, options).value_or(MIDIRenderer::Estimation{});

		ASSERT_GT(estimated.peak, 0.0F);

		const auto loudest = loudestSample(renderer, samples, estimated.gain());

		/* 95 % of the scale, within 2 dB. */
		EXPECT_GT(loudest, 24700);
		EXPECT_LE(loudest, 32767);
		EXPECT_NEAR(static_cast< double >(renderer.peak() / estimated.peak), 1.0, 0.26);

		EXPECT_NEAR(estimated.seconds, static_cast< double >(renderer.heardFrames()) / 48000.0, 0.5);

		/* Four times too loud: bent, never wrapped around. */
		ASSERT_TRUE(renderer.seek(0));
		ASSERT_EQ(renderer.render(samples, 4.0F / estimated.peak), 24000U);
		EXPECT_TRUE(std::ranges::all_of(samples, [] (int16_t sample) { return sample > -32768; }));
	}

	TEST(WaveFactoryMIDISongLevel, theSoundVersionFollowsTheSound)
	{
		/* The peaks of a note of each instrument, added by family; then those of the drums, of a note with its
		 * reverb and its chorus, and of the other kits. They are the sound of this version: a program that keeps the
		 * level of its songs on disk would serve the former ones after a change. */
		static_assert(MIDIRenderer::SoundVersion == 3, "The version changed: write the expected peaks below again.");

		constexpr std::array< double, 22 > Expected{
			0.45375, 0.49963, 0.55235, 0.58784, 0.41798, 0.47200, 0.57281, 0.49266, 0.52172,
			0.57936, 0.58763, 0.41070, 0.43550, 0.51037, 0.41027, 0.72040, 3.05689, 0.06033,
			3.68594, 3.92513, 3.56267, 3.85287
		};

		ReadOptions options;
		std::array< double, 22 > found{};

		const auto peakOf = [&options] (const TrackWriter & track) {
			return static_cast< double >(MIDIRenderer::estimate(track.file(), options).value_or(MIDIRenderer::Estimation{}).peak);
		};

		for ( int program = 0; program < 128; ++program )
		{
			std::span{found}[static_cast< size_t >(program) / 8] += peakOf(TrackWriter{}.add(0, {0xC0, program}).add(0, {0x90, 60, 100}).add(OneSecond / 4, {0x80, 60, 0}));
		}

		for ( int drum = 35; drum <= 81; ++drum )
		{
			found[16] += peakOf(TrackWriter{}.add(0, {0x99, drum, 100}).add(OneSecond / 4, {0x89, drum, 0}));
		}

		found[17] = peakOf(TrackWriter{}.add(0, {0xB0, 91, 127}).add(0, {0xB0, 93, 127}).add(0, {0x90, 60, 100}).add(OneSecond, {0x80, 60, 0}));

		/* The orchestra, the room, the power kit and the TR-808. */
		constexpr std::array< int, 4 > Kits{48, 8, 16, 25};

		for ( size_t kit = 0; kit < Kits.size(); ++kit )
		{
			for ( int drum = 27; drum <= 88; ++drum )
			{
				std::span{found}[18 + kit] += peakOf(TrackWriter{}.add(0, {0xC9, std::span{Kits}[kit]}).add(0, {0x99, drum, 100}).add(OneSecond / 4, {0x89, drum, 0}));
			}
		}

		for ( size_t index = 0; index < found.size(); ++index )
		{
			EXPECT_NEAR(std::span{found}[index], std::span{Expected}[index], 0.005 * std::span{Expected}[index]) << "The sound of the family " << index << " (16: the drums, 17: the reverb and the chorus, 18 to 21: the other kits of drums) changed: raise MIDIRenderer::SoundVersion, then write the new peaks here.";
		}
	}

	/* A song driven while it is rendered (2026-12-31): its speed, its channels, its instruments. */
	namespace
	{
		/* Renders so many seconds at 4 kHz (fewer at the end of the song), stereo interleaved. */
		std::vector< float >
		renderSeconds (MIDIRenderer & renderer, double seconds) noexcept
		{
			std::vector< float > samples(static_cast< size_t >(seconds * 4000.0) * 2);

			samples.resize(renderer.render(samples) * 2);

			return samples;
		}

		/* The level (RMS) of such samples over an interval, both sides. */
		double
		levelOf (std::span< const float > samples, Interval interval) noexcept
		{
			const auto first = std::min(static_cast< size_t >(interval.from * 4000.0) * 2, samples.size());
			const auto last = std::min(static_cast< size_t >(interval.to * 4000.0) * 2, samples.size());
			double sum = 0.0;

			for ( const auto sample : samples.subspan(first, last - first) )
			{
				sum += static_cast< double >(sample) * static_cast< double >(sample);
			}

			return last > first ? std::sqrt(sum / static_cast< double >(last - first)) : 0.0;
		}

		/* How many times the left side goes above zero over an interval, for each second: the pitch of a lone note. */
		double
		risesPerSecond (std::span< const float > samples, Interval interval) noexcept
		{
			size_t rises = 0;

			for ( auto frame = static_cast< size_t >(interval.from * 4000.0) + 1; frame < static_cast< size_t >(interval.to * 4000.0); ++frame )
			{
				rises += samples[(frame - 1) * 2] <= 0.0F && samples[frame * 2] > 0.0F ? 1U : 0U;
			}

			return static_cast< double >(rises) / (interval.to - interval.from);
		}

		MIDIChange
		speedTo (float speed, float seconds = 0.0F) noexcept
		{
			return {.target = MIDIChange::Target::Speed, .value = speed, .seconds = seconds};
		}

		MIDIChange
		familyTo (InstrumentFamily family, float level, MIDIMoment moment = MIDIMoment::Now) noexcept
		{
			return {.target = MIDIChange::Target::Family, .index = static_cast< uint8_t >(family), .value = level, .moment = moment};
		}

		/* An organ, eight seconds of one note. */
		std::vector< std::byte >
		longOrgan () noexcept
		{
			return TrackWriter{}.add(0, {0xC0, 19}).add(0, {0x90, 60, 100}).add(OneSecond * 8, {0x80, 60, 0}).file();
		}

		/* A woodblock on each beat (half a second), twelve of them, in 3/4 or as the file says nothing: 4/4. */
		std::vector< std::byte >
		beats (bool isThreeFour) noexcept
		{
			TrackWriter track;

			if ( isThreeFour )
			{
				track.add(0, {0xFF, 0x58, 0x04, 3, 2, 24, 8});
			}

			track.add(0, {0xC0, 115});

			for ( int beat = 0; beat < 12; ++beat )
			{
				track.add(0, {0x90, 60, 110}).add(OneSecond / 2, {0x80, 60, 0});
			}

			return track.file();
		}

		/* A piano and a drum, with a bass or without. */
		std::vector< std::byte >
		trio (bool hasBass) noexcept
		{
			TrackWriter track;

			track.add(0, {0xC0, 4}).add(0, {0xC1, 38}).add(0, {0xB0, 91, 40}).add(0, {0xB1, 91, 40});

			for ( int beat = 0; beat < 6; ++beat )
			{
				track.add(0, {0x90, 60 + beat, 100}).add(0, {0x91, 36, hasBass ? 100 : 0}).add(0, {0x99, 36, 110});
				track.add(OneSecond / 2, {0x80, 60 + beat, 0}).add(0, {0x81, 36, 0});
			}

			return track.file();
		}

		/* 480 short pads a hundredth of a second apart, a drum with each. */
		std::vector< std::byte >
		crowd () noexcept
		{
			TrackWriter track;

			track.add(0, {0xC0, 89}).add(0, {0xC1, 95});

			for ( int index = 0; index < 480; ++index )
			{
				const int channel = index % 2;
				const int note = 24 + (index % 80);

				track.add(0, {0x90 | channel, note, 100}).add(0, {0x99, 42 + ((index % 3) * 2), 100}).add(10, {0x80 | channel, note, 0});
			}

			return track.file();
		}

		/* The first seconds of a song, with a change asked at its start. Empty when one of them is refused. */
		std::vector< float >
		renderChanged (const ReadOptions & options, const std::vector< std::byte > & file, const MIDIChange & change, double seconds) noexcept
		{
			MIDIRenderer renderer{options};

			return renderer.open(file) && renderer.change(change) ? renderSeconds(renderer, seconds) : std::vector< float >{};
		}

		/* The beats of such a song that are heard, one character each. */
		std::string
		heardBeats (std::span< const float > samples) noexcept
		{
			std::string heard;

			for ( int beat = 0; beat < 12; ++beat )
			{
				const auto start = static_cast< double >(beat) * 0.5;

				heard += levelOf(samples, {.from = start, .to = start + 0.02}) > 0.001 ? 'x' : '.';
			}

			return heard;
		}
	}

	TEST_P(WaveFactoryMIDISong, aSongAskedForNothingIsTheSameSong)
	{
		const auto file = phrase();

		MIDIRenderer written{this->options()};
		ASSERT_TRUE(written.open(file));

		MIDIRenderer asked{this->options()};
		asked.setLive({});
		ASSERT_TRUE(asked.open(file));
		ASSERT_TRUE(asked.change(speedTo(1.0F, 2.0F)));
		ASSERT_TRUE(asked.change(familyTo(InstrumentFamily::Bass, 1.0F, MIDIMoment::NextBar)));

		EXPECT_EQ(renderSeconds(written, 12.0), renderSeconds(asked, 12.0));
	}

	TEST_P(WaveFactoryMIDISong, aSongTwiceAsFastKeepsItsPitch)
	{
		const auto file = longOrgan();

		MIDIRenderer written{this->options()};
		ASSERT_TRUE(written.open(file));
		const auto slow = renderSeconds(written, 9.0);

		MIDIRenderer fast{this->options()};
		ASSERT_TRUE(fast.open(file));
		ASSERT_TRUE(fast.change(speedTo(2.0F)));
		const auto samples = renderSeconds(fast, 3.0);

		EXPECT_EQ(fast.position(), 24000U);
		EXPECT_NEAR(risesPerSecond(samples, {.from = 0.5, .to = 2.5}), risesPerSecond(slow, {.from = 0.5, .to = 2.5}), 5.0);

		/* The note ends after four seconds, not eight. */
		const auto end = renderSeconds(fast, 3.0);

		EXPECT_GT(levelOf(end, {.from = 0.7, .to = 0.9}), 10.0 * levelOf(end, {.from = 1.8, .to = 2.0}));
	}

	TEST_P(WaveFactoryMIDISong, aNoteHeldWhenTheSpeedChangesEndsWithItsSong)
	{
		MIDIRenderer renderer{this->options()};
		ASSERT_TRUE(renderer.open(longOrgan()));

		/* Two seconds as written, then four times as fast: the six seconds left last a second and a half. */
		const auto before = levelOf(renderSeconds(renderer, 2.0), {.from = 1.0, .to = 2.0});
		ASSERT_TRUE(renderer.change(speedTo(4.0F)));
		const auto after = renderSeconds(renderer, 3.0);

		EXPECT_GT(levelOf(after, {.from = 1.2, .to = 1.4}), 0.5 * before);
		EXPECT_LT(levelOf(after, {.from = 2.4, .to = 2.6}), 0.1 * before);
	}

	TEST_P(WaveFactoryMIDISong, theSpeedGlidesToItsNewValue)
	{
		MIDIRenderer renderer{this->options()};
		ASSERT_TRUE(renderer.open(longOrgan()));
		ASSERT_TRUE(renderer.change(speedTo(3.0F, 2.0F)));

		/* From 1 to 3 over two seconds: four seconds of song, within a stretch. */
		static_cast< void >(renderSeconds(renderer, 2.0));

		EXPECT_NEAR(static_cast< double >(renderer.position()), 16000.0, 300.0);
	}

	TEST_P(WaveFactoryMIDISong, anInstrumentCutLeavesTheOthersAsTheyAre)
	{
		/* The bass cut, the song with it is the song without it. */
		const auto options = this->options();
		const auto expected = renderChanged(options, trio(false), speedTo(1.0F), 3.0);

		ASSERT_FALSE(expected.empty());
		EXPECT_NE(renderChanged(options, trio(true), speedTo(1.0F), 3.0), expected);
		EXPECT_EQ(renderChanged(options, trio(true), familyTo(InstrumentFamily::Bass, 0.0F), 3.0), expected);
		EXPECT_EQ(renderChanged(options, trio(true), {.target = MIDIChange::Target::Channel, .index = 1, .value = 0.0F}, 3.0), expected);
	}

	TEST_P(WaveFactoryMIDISong, aChangeWaitsForItsBeatOrItsBar)
	{
		/* Asked at 0.7 s: the next beat is at 1.0 s, the next bar at 1.5 s in 3/4 and at 2.0 s in 4/4. */
		const auto heardAfter = [this] (bool isThreeFour, MIDIMoment moment) {
			MIDIRenderer renderer{this->options()};

			EXPECT_TRUE(renderer.open(beats(isThreeFour)));

			auto samples = renderSeconds(renderer, 0.7);

			EXPECT_TRUE(renderer.change(familyTo(InstrumentFamily::Percussive, 0.0F, moment)));

			const auto rest = renderSeconds(renderer, 5.2);

			samples.insert(samples.end(), rest.begin(), rest.end());

			return heardBeats(samples);
		};

		EXPECT_EQ(heardAfter(false, MIDIMoment::NextBeat), "xx..........");
		EXPECT_EQ(heardAfter(true, MIDIMoment::NextBar), "xxx.........");
		EXPECT_EQ(heardAfter(false, MIDIMoment::NextBar), "xxxx........");
	}

	TEST_P(WaveFactoryMIDISong, anInstrumentThatComesBackOnABarHasItsAttack)
	{
		MIDIRenderer renderer{this->options()};
		ASSERT_TRUE(renderer.open(beats(false)));

		MIDILiveSettings silent;
		ASSERT_TRUE(silent.apply(familyTo(InstrumentFamily::Percussive, 0.0F)));
		renderer.setLive(silent);

		auto change = familyTo(InstrumentFamily::Percussive, 1.0F, MIDIMoment::NextBar);
		change.seconds = 0.05F;
		auto samples = renderSeconds(renderer, 0.7);
		ASSERT_TRUE(renderer.change(change));
		const auto rest = renderSeconds(renderer, 5.2);
		samples.insert(samples.end(), rest.begin(), rest.end());

		EXPECT_EQ(heardBeats(samples), "....xxxxxxxx");
		EXPECT_NEAR(levelOf(samples, {.from = 2.0, .to = 2.02}) / levelOf(samples, {.from = 3.0, .to = 3.02}), 1.0, 0.1);
	}

	TEST_P(WaveFactoryMIDISong, whatWasAskedSurvivesASeek)
	{
		MIDIRenderer renderer{this->options()};
		ASSERT_TRUE(renderer.open(beats(false)));
		ASSERT_TRUE(renderer.change(familyTo(InstrumentFamily::Percussive, 0.0F)));
		ASSERT_TRUE(renderer.change(speedTo(2.0F)));
		static_cast< void >(renderSeconds(renderer, 1.0));

		/* The end of the song, then its start again, as a loop does. */
		ASSERT_TRUE(renderer.seek(0));
		EXPECT_EQ(heardBeats(renderSeconds(renderer, 2.0)), "............");
		EXPECT_EQ(renderer.position(), 16000U);

		/* A change that waits finds its bar again from the new place: 4.0 s of song. */
		ASSERT_TRUE(renderer.change(speedTo(1.0F)));
		ASSERT_TRUE(renderer.change(familyTo(InstrumentFamily::Percussive, 1.0F, MIDIMoment::NextBar)));
		ASSERT_TRUE(renderer.seek(8400));
		EXPECT_EQ(renderer.position(), 8400U);
		const auto samples = renderSeconds(renderer, 3.0);

		EXPECT_LT(levelOf(samples, {.from = 0.0, .to = 1.8}), 0.0001);
		EXPECT_GT(levelOf(samples, {.from = 1.9, .to = 1.92}), 0.001);
	}

	TEST_P(WaveFactoryMIDISong, aChangeOutOfItsRangeIsRefused)
	{
		constexpr auto NotANumber = std::numeric_limits< float >::quiet_NaN();
		constexpr auto Infinity = std::numeric_limits< float >::infinity();
		using Target = MIDIChange::Target;
		const std::array refused{
			speedTo(0.0F), speedTo(0.24F), speedTo(4.1F), speedTo(-1.0F), speedTo(NotANumber), speedTo(Infinity),
			speedTo(1.0F, NotANumber), speedTo(1.0F, -1.0F), speedTo(1.0F, 61.0F),
			familyTo(InstrumentFamily::Bass, 1.1F), familyTo(InstrumentFamily::Bass, -0.1F),
			MIDIChange{.target = Target::Family, .index = 17, .value = 1.0F},
			MIDIChange{.target = Target::Channel, .index = 16, .value = 1.0F}
		};
		MIDIRenderer renderer{this->options()};

		EXPECT_TRUE(std::ranges::none_of(refused, [&renderer] (const MIDIChange & change) { return renderer.change(change); }));

		EXPECT_EQ(toInstrumentFamily("Drums"), InstrumentFamily::Drums);
		EXPECT_EQ(toInstrumentFamily("Piano"), InstrumentFamily::Piano);
		EXPECT_FALSE(toInstrumentFamily("drum kit").has_value());
	}

	TEST_P(WaveFactoryMIDISong, aCrowdedSongEndsAtEverySpeed)
	{
		/* Four times as fast, the releases fill the polyphony. */
		const auto file = crowd();

		for ( const float speed : {0.25F, 0.7F, 4.0F} )
		{
			MIDIRenderer renderer{this->options()};
			ASSERT_TRUE(renderer.open(file) && renderer.change(speedTo(speed, 0.5F)));

			const auto samples = renderSeconds(renderer, 60.0);

			EXPECT_TRUE(renderer.isFinished()) << speed;
			EXPECT_TRUE(std::ranges::all_of(samples, [] (float sample) { return std::isfinite(sample); }));
			EXPECT_GE(renderer.position(), renderer.songFrames());
		}
	}

	TEST_P(WaveFactoryMIDISong, severalSongsRenderAtTheSameTime)
	{
		/* One SoundFont, four threads: the same song each time (ThreadSanitizer reads this test too). */
		const auto file = phrase();
		const auto options = this->options();
		std::vector< std::vector< float > > songs(4);

		{
			std::vector< EmEn::Base::Thread > threads(songs.size());

			for ( size_t index = 0; index < threads.size(); ++index )
			{
				ASSERT_TRUE(threads[index].start([&file, &options, &song = songs[index]] () {
					for ( int times = 0; times < 3; ++times )
					{
						MIDIRenderer renderer{options};

						song.assign(80000, 0.0F);

						if ( !renderer.open(file) || renderer.render(song) == 0 )
						{
							song.clear();
						}
					}
				}));
			}
		}

		ASSERT_FALSE(songs.front().empty());

		for ( const auto & song : songs )
		{
			EXPECT_EQ(song, songs.front());
		}
	}

	TEST_P(WaveFactoryMIDISong, aRendererWithoutASongIsSilent)
	{
		std::vector< float > samples(512, 1.0F);
		MIDIRenderer renderer{this->options()};

		EXPECT_EQ(renderer.render(samples), 0U);
		EXPECT_FALSE(renderer.seek(0));
		EXPECT_FALSE(renderer.isFinished());
	}

	TEST_P(WaveFactoryMIDISong, theReverbIsTheOneTheSongAsksFor)
	{
		/* A woodblock, short and dry: what is heard half a second later is the reverb. */
		const auto reverbOf = [this] (std::initializer_list< int > send) {
			const auto wave = this->render(TrackWriter{}.add(0, {0xC0, 115}).add(0, send).add(0, {0x90, 60, 100}).add(OneSecond / 8, {0x80, 60, 0}).file());

			return levelBetween(wave, {.from = 0.5, .to = 0.8}) / levelBetween(wave, {.from = 0.0, .to = 0.1});
		};
		const auto none = reverbOf({0xB0, 91, 0});
		const auto light = reverbOf({0xB0, 91, 40});
		const auto full = reverbOf({0xB0, 91, 127});

		/* The note of the SoundFont has a release of its own: 0.007 of the attack is left without any reverb. */
		EXPECT_LT(none, 0.01);
		EXPECT_GT(light, 0.01);
		EXPECT_GT(light, none * 3.0);
		EXPECT_GT(full, light * 2.0);
	}

	TEST_P(WaveFactoryMIDISong, aSongThatSaysNothingHasALightReverb)
	{
		/* The power-on value of General MIDI 2, 40, that CC#121 leaves as it is: the same song, whether it says it or not. */
		const auto note = midiBytes({0x00, 0x90, 0x3C, 0x64,  0x83, 0x60, 0x80, 0x3C, 0x00,  0x00, 0xFF, 0x2F, 0x00});
		const auto silent = this->render(makeMidi(0, 1, 480, note));
		const auto said = this->render(makeMidi(0, 1, 480, midiBytes({0x00, 0xB0, 0x5B, 0x28,  0x00, 0xB0, 0x79, 0x00}) + note));

		EXPECT_EQ(silent.data(), said.data());
		EXPECT_GT(levelBetween(silent, {.from = 1.0, .to = 1.2}), 0.0);
	}

	TEST_P(WaveFactoryMIDISong, theChorusWidensANote)
	{
		const auto differenceOf = [this] (int send) {
			const auto wave = this->render(TrackWriter{}.add(0, {0xC0, 19}).add(0, {0xB0, 93, send}).add(0, {0x90, 60, 100}).add(OneSecond, {0x80, 60, 0}).file());
			double difference = 0.0;

			for ( size_t index = 0; index < 8000; index += 2 )
			{
				difference += std::abs(static_cast< double >(wave.data()[index]) - static_cast< double >(wave.data()[index + 1]));
			}

			return difference / 4000.0 / levelBetween(wave, {.from = 0.0, .to = 1.0});
		};

		EXPECT_GT(differenceOf(127), differenceOf(0) + 0.1);
	}

	TEST_P(WaveFactoryMIDISong, theVolumeOutlivesTheExpressionThePressureAndTheReset)
	{
		/* The same note on four channels at volume 32: plain, after an expression, a channel pressure, a CC#121. */
		TrackWriter track;

		for ( int channel = 0; channel < 4; ++channel )
		{
			track.add(0, {0xB0 | channel, 7, 32});
		}

		track.add(0, {0xB1, 11, 127}).add(0, {0xD2, 0}).add(0, {0xB3, 121, 0});

		for ( int channel = 0; channel < 4; ++channel )
		{
			track.add(channel == 0 ? 0 : OneSecond, {0x90 | channel, 60, 100}).add(OneSecond, {0x80 | channel, 60, 0});
		}

		const auto wave = this->render(track.file());
		const auto plain = levelBetween(wave, {.from = 0.1, .to = 0.9});

		EXPECT_GT(plain, 0.0);
		EXPECT_NEAR(levelBetween(wave, {2.1, 2.9}) / plain, 1.0, 0.05);
		EXPECT_NEAR(levelBetween(wave, {4.1, 4.9}) / plain, 1.0, 0.05);
		EXPECT_NEAR(levelBetween(wave, {6.1, 6.9}) / plain, 1.0, 0.05);
	}

	TEST_P(WaveFactoryMIDISong, theBendRangeOfTheSongIsUsed)
	{
		/* The range set to 12 semitones (RPN 0), a full bend up: the C4 sounds as the C5. */
		const auto bent = this->render(TrackWriter{}
			.add(0, {0xB0, 101, 0}).add(0, {0xB0, 100, 0}).add(0, {0xB0, 6, 12}).add(0, {0xE0, 127, 127})
			.add(0, {0x90, 60, 100}).add(OneSecond, {0x80, 60, 0}).file());
		const auto crossings = [] (const Wave< int16_t > & wave) {
			size_t count = 0;

			for ( size_t frame = 401; frame < 3600; ++frame )
			{
				count += wave.data()[(frame - 1) * 2] < 0 && wave.data()[frame * 2] >= 0 ? 1U : 0U;
			}

			return static_cast< double >(count);
		};
		const auto written = this->render(TrackWriter{}.add(0, {0x90, 60, 100}).add(OneSecond, {0x80, 60, 0}).file());

		/* NOTE: The harmonics of a sampled instrument move a few crossings: 1.9 there; without the range, 1.12. */
		EXPECT_NEAR(crossings(bent) / crossings(written), 2.0, 0.2);
	}

	TEST_P(WaveFactoryMIDISong, theWheelAndThePressureSwingThePitch)
	{
		const auto note = [this] (std::initializer_list< int > control) {
			return this->render(TrackWriter{}.add(0, control).add(0, {0x90, 60, 100}).add(OneSecond * 2, {0x80, 60, 0}).file());
		};
		const auto still = note({0xB0, 1, 0});
		const auto wheel = note({0xB0, 1, 127});
		const auto pressure = note({0xD0, 127});

		EXPECT_LT(std::abs(likeness(still, wheel, {0.5, 1.5})), 0.5);
		EXPECT_GT(likeness(wheel, pressure, {0.5, 1.5}), 0.99);
	}

	TEST_P(WaveFactoryMIDISong, thePedalHoldsANoteUntilItGoesUp)
	{
		/* Released after a quarter of a second, the pedal up at 2 s. A last note, far away, makes the song last. */
		const auto wave = this->render(TrackWriter{}
			.add(0, {0xB0, 64, 127}).add(0, {0x90, 60, 100}).add(OneSecond / 4, {0x80, 60, 0})
			.add(OneSecond * 7 / 4, {0xB0, 64, 0}).add(OneSecond * 3, {0x91, 60, 100}).add(OneSecond, {0x81, 60, 0}).file());

		EXPECT_GT(levelBetween(wave, {1.0, 1.4}), 0.1 * levelBetween(wave, {0.05, 0.25}));
		EXPECT_LT(levelBetween(wave, {4.0, 4.9}), 0.01 * levelBetween(wave, {0.05, 0.25}));
	}

	TEST_P(WaveFactoryMIDISong, theEndOfASongIsNotCut)
	{
		/* A crash cymbal rings far beyond the quarter note after it. */
		const auto wave = this->render(TrackWriter{}.add(0, {0x99, 49, 127}).add(OneSecond / 8, {0x89, 49, 0}).file());
		const auto seconds = secondsOf(wave);

		EXPECT_LT(levelBetween(wave, {seconds - 0.05, seconds}), 0.001 * levelBetween(wave, {0.0, 0.1}));
		EXPECT_LE(seconds, 11.0);
	}

	TEST_P(WaveFactoryMIDISong, aPedalLeftDownDoesNotHoldTheEndOfASong)
	{
		/* An organ, its pedal never released: it would sound for ever. */
		const auto wave = this->render(TrackWriter{}.add(0, {0xC0, 19}).add(0, {0xB0, 64, 127}).add(0, {0x90, 60, 100}).add(OneSecond, {0x80, 60, 0}).file());
		const auto seconds = secondsOf(wave);

		EXPECT_LT(seconds, 8.0);
		EXPECT_LT(levelBetween(wave, {seconds - 0.05, seconds}), 0.001 * levelBetween(wave, {0.2, 0.9}));
	}

	TEST(WaveFactoryMIDI, aDrumRingsWhateverItsNoteAndIsCutByItsVoice)
	{
		/* A crash held for 1/80 s rings on, and the song waits for it. */
		Wave< int16_t > crash;

		ASSERT_TRUE(decodeMidi(TrackWriter{}.add(0, {0x99, 49, 127}).add(OneSecond / 80, {0x89, 49, 0}).file(), crash));
		EXPECT_GT(secondsOf(crash), 1.5);
		EXPECT_GT(levelBetween(crash, {0.3, 0.4}), 0.1 * levelBetween(crash, {0.0, 0.1}));

		/* An open hi-hat, alone, then closed after 0.1 s. */
		Wave< int16_t > open;
		Wave< int16_t > closed;

		ASSERT_TRUE(decodeMidi(TrackWriter{}.add(0, {0x99, 46, 127}).add(OneSecond, {0x89, 46, 0}).file(), open));
		ASSERT_TRUE(decodeMidi(TrackWriter{}.add(0, {0x99, 46, 127}).add(OneSecond / 10, {0x99, 42, 1}).add(OneSecond, {0x89, 46, 0}).file(), closed));
		EXPECT_LT(levelBetween(closed, {0.12, 0.2}), 0.1 * levelBetween(open, {0.12, 0.2}));
	}

	TEST(WaveFactoryMIDI, aProgramChangeOfThePercussionChangesItsKit)
	{
		/* The note 42 rings as a timpani in the orchestra (49 takes its kit too), and is a closed hi-hat before and after. */
		Wave< int16_t > wave;

		ASSERT_TRUE(decodeMidi(TrackWriter{}
			.add(0, {0x99, 42, 127}).add(OneSecond, {0x89, 42, 0})
			.add(0, {0xC0, 48})
			.add(0, {0x99, 42, 127}).add(OneSecond, {0x89, 42, 0})
			.add(0, {0xC9, 49}).add(0, {0x99, 42, 127}).add(OneSecond, {0x89, 42, 0})
			.add(0, {0xC9, 0}).add(0, {0x99, 42, 127}).add(OneSecond, {0x89, 42, 0}).file(), wave));

		const double timpani = levelBetween(wave, {.from = 2.3, .to = 2.5});

		EXPECT_GT(timpani, 0.0);
		EXPECT_LT(levelBetween(wave, {.from = 0.3, .to = 0.5}), 0.05 * timpani);
		EXPECT_LT(levelBetween(wave, {.from = 1.3, .to = 1.5}), 0.05 * timpani) << "The program of another channel changed the drums.";
		EXPECT_GT(timpani, 2.0 * levelBetween(wave, {.from = 3.8, .to = 3.95}));
	}

	TEST(WaveFactoryMIDI, thePedalWrittenAfterTheLastNoteHoldsItsRingOut)
	{
		const std::unique_ptr< tsf, decltype(&tsf_close) > soundfont{tsf_load_filename(TestSoundFont.string().c_str()), &tsf_close};
		ASSERT_NE(soundfont, nullptr) << TestSoundFont;

		/* The pedal goes up at 3 s, two seconds after the end of the key. */
		Wave< int16_t > wave;

		ASSERT_TRUE(decodeMidi(organUnderThePedal(OneSecond * 2), wave, soundfont.get()));
		EXPECT_GT(levelBetween(wave, {2.5, 2.9}), 0.5 * levelBetween(wave, {0.5, 0.9}));
		EXPECT_LT(secondsOf(wave), 10.0);
	}

	TEST(WaveFactoryMIDI, theRingOutFadesAtItsLimit)
	{
		const std::unique_ptr< tsf, decltype(&tsf_close) > soundfont{tsf_load_filename(TestSoundFont.string().c_str()), &tsf_close};
		ASSERT_NE(soundfont, nullptr) << TestSoundFont;

		/* The pedal goes up at 60 s: the song (1.5 s) and 10 s of ring-out, the last second fading out. */
		Wave< int16_t > wave;

		ASSERT_TRUE(decodeMidi(organUnderThePedal(OneSecond * 59), wave, soundfont.get()));
		EXPECT_EQ(wave.sampleCount(), 46000U);
		EXPECT_GT(levelBetween(wave, {10.0, 10.4}), 0.5 * levelBetween(wave, {0.5, 0.9}));
		EXPECT_LT(levelBetween(wave, {11.45, 11.5}), 0.1 * levelBetween(wave, {0.5, 0.9}));
	}

	TEST_P(WaveFactoryMIDISong, everyEventFallsAtItsExactTime)
	{
		/* 4800 events one tick apart, 4.17 samples each at 4 kHz: the note after them starts at 5 s, not at 4.8 s. */
		TrackWriter track;

		track.add(0, {0x90, 60, 100}).add(1, {0x80, 60, 0});

		for ( int index = 1; index < 4800; ++index )
		{
			track.add(1, {0xB0, 10, 64});
		}

		const auto wave = this->render(track.add(0, {0x91, 72, 100}).add(OneSecond, {0x81, 72, 0}).file());

		EXPECT_EQ(levelBetween(wave, {4.7, 4.99}), 0.0);
		EXPECT_GT(levelBetween(wave, {5.0, 5.1}), 0.0);
	}

	TEST_P(WaveFactoryMIDISong, aControlAfterATempoChangeFallsAtItsTime)
	{
		/* Half a second at 120 beats per minute, then twice as slow: 960 ticks last 2 s. The volume goes to 0 at 2.5 s. */
		const auto wave = this->render(TrackWriter{}
			.add(0, {0xC0, 19}).add(0, {0x90, 60, 100}).add(OneSecond / 2, {0xFF, 0x51, 0x03, 0x0F, 0x42, 0x40})
			.add(OneSecond, {0xB0, 7, 0}).add(OneSecond, {0x80, 60, 0}).file());

		EXPECT_GT(levelBetween(wave, {2.0, 2.4}), 0.05 * levelBetween(wave, {0.1, 0.4}));
		EXPECT_LT(levelBetween(wave, {2.6, 3.4}), 0.001 * levelBetween(wave, {0.1, 0.4}));
	}

	TEST_P(WaveFactoryMIDISong, aNoteWithoutLengthDoesNotHang)
	{
		const auto wave = this->render(TrackWriter{}
			.add(0, {0x90, 60, 100}).add(0, {0x80, 60, 0}).add(OneSecond * 3, {0x91, 60, 100}).add(OneSecond, {0x81, 60, 0}).file());

		EXPECT_LT(levelBetween(wave, {1.5, 2.9}), 0.001 * levelBetween(wave, {3.1, 3.9}));
	}

	TEST_P(WaveFactoryMIDISong, runningStatusOutlivesAMetaEvent)
	{
		/* The second note has no status byte, after a text event. */
		const auto wave = this->render(TrackWriter{}
			.add(0, {0x90, 60, 100}).add(OneSecond, {60, 0}).add(0, {0xFF, 0x01, 0x01, 'A'})
			.add(OneSecond, {60, 100}).add(OneSecond, {60, 0}).file());

		EXPECT_GT(levelBetween(wave, {2.1, 2.9}), 0.5 * levelBetween(wave, {0.1, 0.9}));
	}

	namespace
	{
		/* A file of two tracks, a note at 0 s then a note at 2 s, damaged as its members say. */
		struct DamagedFile
		{
			std::string_view beforeTracks;
			std::string_view afterFirstTrack;
			uint32_t headerLength{6};
			uint16_t declaredTracks{2};

			[[nodiscard]]
			std::vector< std::byte >
			bytes () const noexcept
			{
				const auto first = TrackWriter{}.add(0, {0x90, 60, 100}).add(OneSecond, {0x80, 60, 0}).bytes();
				const auto second = TrackWriter{}.add(OneSecond * 2, {0x91, 64, 100}).add(OneSecond, {0x81, 64, 0}).bytes();
				std::vector< std::byte > file;

				appendBytes(file, "MThd");
				appendU32BE(file, headerLength);
				appendU16BE(file, 1);
				appendU16BE(file, declaredTracks);
				appendU16BE(file, 480);
				appendBytes(file, beforeTracks);

				for ( const auto & track : {first + std::string{afterFirstTrack}, second} )
				{
					appendBytes(file, "MTrk");
					appendU32BE(file, static_cast< uint32_t >(track.size()));
					appendBytes(file, track);
				}

				return file;
			}
		};

		/* Both notes of a DamagedFile are heard. */
		bool
		hasBothNotes (const Wave< int16_t > & wave) noexcept
		{
			return levelBetween(wave, {.from = 0.1, .to = 0.9}) > 0.0 && levelBetween(wave, {.from = 2.1, .to = 2.9}) > 0.0;
		}
	}

	TEST_P(WaveFactoryMIDISong, whatTheFormatAllowsIsSkippedInSilence)
	{
		/* Bytes after the End of Track, a chunk of another type, a longer header. */
		EXPECT_TRUE(hasBothNotes(this->render(DamagedFile{.beforeTracks = {}, .afterFirstTrack = {"\0\0\0", 3}}.bytes())));
		EXPECT_TRUE(hasBothNotes(this->render(DamagedFile{.beforeTracks = {"XFIH\0\0\0\2ab", 10}, .afterFirstTrack = {}}.bytes())));
		EXPECT_TRUE(hasBothNotes(this->render(DamagedFile{.beforeTracks = {"\0\0", 2}, .afterFirstTrack = {}, .headerLength = 8}.bytes())));
	}

	TEST_P(WaveFactoryMIDISong, aFileMissingTracksPlaysTheOnesItHolds)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		EXPECT_TRUE(hasBothNotes(this->render(DamagedFile{.beforeTracks = {}, .afterFirstTrack = {}, .declaredTracks = 5}.bytes())));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Warning, "WaveFactory::FileFormatMIDI"), 1U);
		EXPECT_EQ(captured.countWithoutDebug(), 1U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	TEST_P(WaveFactoryMIDISong, aSongDoesNotHearThePreviousOne)
	{
		/* The first song ends in full sound: its voices still ring in the SoundFont. */
		const auto song = TrackWriter{}.add(OneSecond, {0x90, 60, 100}).add(OneSecond, {0x80, 60, 0}).file();
		const auto loud = TrackWriter{}.add(0, {0xB0, 64, 127}).add(0, {0x90, 48, 127}).add(OneSecond / 8, {0x80, 48, 0}).file();
		const auto alone = this->render(song);

		static_cast< void >(this->render(loud));

		EXPECT_EQ(this->render(song).data(), alone.data());
	}

	TEST(WaveFactoryMIDI, theAdditiveRendererPlaysEachNoteWithTheProgramOfItsTime)
	{
		/* A flute alone, then a flute followed by a trumpet: the first second is the same. */
		const auto render = [] (int secondProgram) {
			Wave< int16_t > wave;

			EXPECT_TRUE(decodeMidi(TrackWriter{}
				.add(0, {0xC0, 73}).add(0, {0x90, 60, 100}).add(OneSecond, {0x80, 60, 0})
				.add(0, {0xC0, secondProgram}).add(0, {0x90, 60, 100}).add(OneSecond, {0x80, 60, 0}).file(), wave));

			return wave;
		};
		const auto flute = render(73);
		const auto trumpet = render(56);

		EXPECT_GT(likeness(flute, trumpet, {0.0, 1.0}), 0.9999);
		EXPECT_LT(likeness(flute, trumpet, {1.0, 2.0}), 0.99);
	}

	/* ============================ libsndfile (WAV) ============================ */

	TEST(WaveFactorySNDFile, roundTripWavPreservesSamples)
	{
		Wave< int16_t > source;
		ASSERT_TRUE(source.initialize(8U, Channels::Mono, Frequency::PCM8000Hz));

		for ( size_t i = 0; i < source.elementCount(); ++i )
		{
			source.data()[i] = static_cast< int16_t >((static_cast< int >(i) - 4) * 4000);
		}

		std::vector< std::byte > encoded;
		{
			MemoryStream out{encoded};
			FileFormatSNDFile< int16_t > format;
			WriteOptions options;
			options.format = AudioFormat::WAV;
			ASSERT_TRUE(format.writeStream(out, source, options));
		}

		ASSERT_FALSE(encoded.empty());

		MemoryStream in{std::as_const(encoded)};
		FileFormatSNDFile< int16_t > format;
		Wave< int16_t > decoded;
		ASSERT_TRUE(format.readStream(in, decoded, {}));

		EXPECT_EQ(decoded.channels(), Channels::Mono);
		EXPECT_EQ(decoded.frequency(), Frequency::PCM8000Hz);
		ASSERT_EQ(decoded.elementCount(), source.elementCount());

		for ( size_t i = 0; i < source.elementCount(); ++i )
		{
			EXPECT_NEAR(decoded.data()[i], source.data()[i], 2);
		}
	}

	TEST(WaveFactorySNDFile, aNonStandardSampleRateLoadsAndResamples)
	{
		/* 22255 Hz, a classic Mac rate: libsndfile reads it and OpenAL plays any rate, so the loader must not refuse it
		 * (2026-10-28: 13 of 879 sounds of a downstream data store were refused by the former closed enumeration). */
		const auto buffer = makeWav(1, 22255, 16, 16);

		MemoryStream stream{buffer};
		FileFormatSNDFile< int16_t > format;
		Wave< int16_t > wave;
		ASSERT_TRUE(format.readStream(stream, wave, {}));

		EXPECT_EQ(wave.frequency().hz(), 22255U);
		EXPECT_EQ(wave.sampleCount(), 8U);

		/* What the engine does next: one resample to the playback rate. */
		Processor processor{wave};
		ASSERT_TRUE(processor.resample(Frequency::PCM48000Hz));
		EXPECT_EQ(processor.wave().frequency(), Frequency::PCM48000Hz);
		EXPECT_GT(processor.wave().sampleCount(), wave.sampleCount());
	}

	TEST(WaveFactorySNDFile, aSampleRateOutsideTheRangeIsRefused)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		for ( const uint32_t rate : {Frequency::MinimumHz - 1U, Frequency::MaximumHz + 1U} )
		{
			const auto buffer = makeWav(1, rate, 16, 16);

			MemoryStream stream{buffer};
			FileFormatSNDFile< int16_t > format;
			Wave< int16_t > wave;
			EXPECT_FALSE(format.readStream(stream, wave, {})) << rate << " Hz";
		}

		for ( const uint32_t rate : {Frequency::MinimumHz, Frequency::MaximumHz} )
		{
			const auto buffer = makeWav(1, rate, 16, 16);

			MemoryStream stream{buffer};
			FileFormatSNDFile< int16_t > format;
			Wave< int16_t > wave;
			ASSERT_TRUE(format.readStream(stream, wave, {})) << rate << " Hz";
			EXPECT_EQ(wave.frequency().hz(), rate);
		}

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "WaveFactory::FileFormatSNDFile"), 2U);
		EXPECT_EQ(captured.countWithoutDebug(), 2U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	TEST(WaveFactoryFrequency, fromHzKeepsTheRangeAndTheNamedRates)
	{
		EXPECT_FALSE(Frequency{}.isValid());
		EXPECT_EQ(Frequency{}, Frequency::Invalid);
		EXPECT_FALSE(Frequency::fromHz(0).isValid());
		EXPECT_FALSE(Frequency::fromHz(-22050).isValid());
		EXPECT_FALSE(Frequency::fromHz(static_cast< int64_t >(Frequency::MaximumHz) + 1).isValid());
		EXPECT_EQ(Frequency::fromHz(22255).hz(), 22255U);
		EXPECT_EQ(Frequency::fromHz(44100), Frequency::PCM44100Hz);
		EXPECT_NE(Frequency::fromHz(22255), Frequency::PCM22050Hz);
	}

	TEST(WaveFactoryProcessor, aResampleOutsideTheConverterRatioIsRefused)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		/* Both rates are in range, but 1 kHz to 384 kHz is a ratio of 384, beyond libsamplerate's 256. */
		Wave< int16_t > wave;
		ASSERT_TRUE(wave.initialize(8U, Channels::Mono, Frequency::fromHz(Frequency::MinimumHz)));

		Processor processor{wave};
		EXPECT_FALSE(processor.resample(Frequency::fromHz(Frequency::MaximumHz)));
		EXPECT_EQ(processor.wave().frequency().hz(), Frequency::MinimumHz);
		EXPECT_FALSE(processor.resample(Frequency::Invalid));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "WaveFactory::Processor"), 2U);
		EXPECT_EQ(captured.countWithoutDebug(), 2U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	TEST(WaveFactorySNDFile, forgedHugeFrameCountNeverOverAllocates)
	{
		/* The 'data' chunk claims ~4 GiB while the file carries 8 bytes. Whether libsndfile
		 * clamps to the real length or trusts the header, the reader must never allocate the
		 * forged size: it either rejects the file or yields a wave bounded well under the cap. */
		const auto buffer = makeWav(2, 48000, 8, 0xFFFFFF00U);

		MemoryStream stream{buffer};
		FileFormatSNDFile< int16_t > format;
		Wave< int16_t > wave;

		if ( format.readStream(stream, wave, {}) )
		{
			EXPECT_LT(wave.elementCount(), static_cast< size_t >(1024) * 1024);
		}
	}

	TEST(WaveFactorySNDFile, garbageBytesAreRejected)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		const auto buffer = bytesOf("not an audio file at all, just random text payload");

		MemoryStream stream{buffer};
		FileFormatSNDFile< int16_t > format;
		Wave< int16_t > wave;

		EXPECT_FALSE(format.readStream(stream, wave, {}));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "WaveFactory::FileFormatSNDFile"), 1U);
		EXPECT_EQ(captured.countWithoutDebug(), 1U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	TEST(WaveFactorySNDFile, emptyStreamIsRejected)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		const std::vector< std::byte > buffer;

		MemoryStream stream{buffer};
		FileFormatSNDFile< int16_t > format;
		Wave< int16_t > wave;

		EXPECT_FALSE(format.readStream(stream, wave, {}));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "WaveFactory::FileFormatSNDFile"), 1U);
		EXPECT_EQ(captured.countWithoutDebug(), 1U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	/* ============================ JSON SFX ============================ */

	TEST(WaveFactoryJSON, validMonoScriptDecodes)
	{
		const auto buffer = bytesOf(
			R"({"duration":10,"channels":1,"tracks":[)"
			R"({"instructions":[{"type":"sineWave","frequency":440.0,"amplitude":0.5}]}]})");

		MemoryStream stream{buffer};
		FileFormatJSON< int16_t > format;
		Wave< int16_t > wave;

		ASSERT_TRUE(format.readStream(stream, wave, {}));
		EXPECT_GT(wave.elementCount(), 0U);
		EXPECT_EQ(wave.channels(), Channels::Mono);
	}

	TEST(WaveFactoryJSON, oversizedDurationIsRejectedNotAllocated)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		/* sampleCount = sampleRate * durationMs / 1000 sizes one Synthesizer buffer per track;
		 * an unbounded duration would request a multi-hundred-GiB allocation -> terminate. */
		const auto buffer = bytesOf(
			R"({"duration":4000000000,"channels":1,"tracks":[)"
			R"({"instructions":[{"type":"sineWave","frequency":440.0,"amplitude":0.5}]}]})");

		MemoryStream stream{buffer};
		FileFormatJSON< int16_t > format;
		Wave< int16_t > wave;

		EXPECT_FALSE(format.readStream(stream, wave, {}));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "SFXScript"), 1U);
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "WaveFactory::FileFormatJSON"), 1U);
		EXPECT_EQ(captured.countWithoutDebug(), 2U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	TEST(WaveFactoryJSON, channelTrackMismatchIsRejected)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		const auto buffer = bytesOf(
			R"({"duration":10,"channels":2,"tracks":[)"
			R"({"instructions":[{"type":"sineWave","frequency":440.0,"amplitude":0.5}]}]})");

		MemoryStream stream{buffer};
		FileFormatJSON< int16_t > format;
		Wave< int16_t > wave;

		EXPECT_FALSE(format.readStream(stream, wave, {}));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "SFXScript"), 1U);
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "WaveFactory::FileFormatJSON"), 1U);
		EXPECT_EQ(captured.countWithoutDebug(), 2U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	TEST(WaveFactoryJSON, malformedJsonIsRejected)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		const auto buffer = bytesOf("{ this is not valid json ");

		MemoryStream stream{buffer};
		FileFormatJSON< int16_t > format;
		Wave< int16_t > wave;

		EXPECT_FALSE(format.readStream(stream, wave, {}));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Warning, "FastJSON"), 1U);
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "SFXScript"), 1U);
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "WaveFactory::FileFormatJSON"), 1U);
		EXPECT_EQ(captured.countWithoutDebug(), 3U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	TEST(WaveFactoryStreamIO, formatParity)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		/* Ave robustus! (Axis B): StreamIO read now reaches all three handlers, not just libsndfile. */
		Wave< int16_t > source;
		ASSERT_TRUE(source.initialize(8U, Channels::Mono, Frequency::PCM8000Hz));

		/* Audio (libsndfile) round-trip — the only writable format. */
		std::vector< std::byte > encoded;
		ASSERT_TRUE(StreamIO::write(source, encoded));
		EXPECT_FALSE(encoded.empty());
		Wave< int16_t > audioDecoded;
		ASSERT_TRUE(StreamIO::read(encoded, SoundFileFormat::Audio, audioDecoded));
		EXPECT_EQ(audioDecoded.frequency(), Frequency::PCM8000Hz);

		/* MIDI reachable via StreamIO: a valid minimal MIDI decodes. */
		const auto midiBuffer = makeMidi(0, 1, 480, minimalTrackPayload());
		Wave< int16_t > midiDecoded;
		EXPECT_TRUE(StreamIO::read(midiBuffer, SoundFileFormat::MIDI, midiDecoded));

		/* JSON reachable via StreamIO: malformed input is rejected gracefully (dispatch proven). */
		const std::vector< std::byte > jsonBad(8, std::byte{'{'});
		Wave< int16_t > jsonDecoded;
		EXPECT_FALSE(StreamIO::read(jsonBad, SoundFileFormat::JSON, jsonDecoded));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Warning, "FastJSON"), 1U);
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "SFXScript"), 1U);
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "WaveFactory::FileFormatJSON"), 1U);
		EXPECT_EQ(captured.countWithoutDebug(), 3U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}

	/* The decode is stoppable (Ave Robustus II, docs/subsystems/wavefactory/07, 2026-10-27): a file longer than one
	 * decode block, read whole, then read with a stop already requested. */
	namespace
	{
		std::vector< std::byte >
		encodedRamp (size_t sampleCount)
		{
			Wave< int16_t > source;

			if ( !source.initialize(sampleCount, Channels::Mono, Frequency::PCM8000Hz) )
			{
				return {};
			}

			for ( size_t i = 0; i < source.elementCount(); ++i )
			{
				source.data()[i] = static_cast< int16_t >((static_cast< int >(i % 2000) - 1000) * 30);
			}

			std::vector< std::byte > encoded;
			MemoryStream out{encoded};
			const FileFormatSNDFile< int16_t > format;
			WriteOptions options;
			options.format = AudioFormat::WAV;

			if ( !format.writeStream(out, source, options) )
			{
				return {};
			}

			return encoded;
		}
	}

	TEST(WaveFactorySNDFile, aDecodeLongerThanOneBlockKeepsEverySample)
	{
		constexpr size_t SampleCount{50'000};
		const auto encoded = encodedRamp(SampleCount);

		ASSERT_FALSE(encoded.empty());

		MemoryStream in{encoded};
		FileFormatSNDFile< int16_t > format;
		Wave< int16_t > decoded;

		ASSERT_TRUE(format.readStream(in, decoded, {}));
		ASSERT_EQ(decoded.elementCount(), SampleCount);

		size_t mismatches = 0;

		for ( size_t i = 0; i < SampleCount; ++i )
		{
			const auto expected = (static_cast< int >(i % 2000) - 1000) * 30;

			mismatches += std::abs(static_cast< int >(decoded.data()[i]) - expected) > 2 ? 1U : 0U;
		}

		EXPECT_EQ(mismatches, 0U);
	}

	TEST(WaveFactorySNDFile, aRequestedStopRefusesTheDecode)
	{
		EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

		const auto encoded = encodedRamp(50'000);

		ASSERT_FALSE(encoded.empty());

		std::stop_source stop;
		stop.request_stop();

		MemoryStream in{encoded};
		FileFormatSNDFile< int16_t > format;
		Wave< int16_t > decoded;
		ReadOptions options;
		options.stopToken = stop.get_token();

		EXPECT_FALSE(format.readStream(in, decoded, options));

		/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
		const auto captured = diagnosticsCapture.snapshot();
		EXPECT_EQ(captured.count(EmEn::Base::Severity::Info, "WaveFactory::FileFormatSNDFile"), 1U);
		EXPECT_EQ(captured.countWithoutDebug(), 1U);
		EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	}
}
