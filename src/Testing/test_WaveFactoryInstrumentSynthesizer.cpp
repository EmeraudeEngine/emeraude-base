/*
 * src/Testing/test_WaveFactoryInstrumentSynthesizer.cpp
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


#include <gtest/gtest.h>

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <string>
#include <vector>

/* Local inclusions. */
#include "WaveFactory/InstrumentSynthesizer.hpp"

using namespace EmEn::Base::WaveFactory;

namespace
{
	constexpr uint32_t Rate{48000};

	/* A C4 held half a second. */
	constexpr InstrumentSynthesizer::Note Middle{.frequency = 261.6256F, .velocity = 0.8F, .heldSamples = Rate / 2, .sampleRate = Rate};

	/* A note, whole. */
	std::vector< float >
	play (const InstrumentSynthesizer::Note & note)
	{
		std::vector< float > samples(InstrumentSynthesizer::sampleCount(note));
		InstrumentSynthesizer instrument{note};

		for ( size_t start = 0; start < samples.size(); start += InstrumentSynthesizer::BlockSize )
		{
			instrument.render(note.frequency, std::span{samples}.subspan(start, std::min(InstrumentSynthesizer::BlockSize, samples.size() - start)));
		}

		return samples;
	}

	InstrumentSynthesizer::Note
	withProgram (InstrumentSynthesizer::Note note, uint8_t program) noexcept
	{
		note.program = program;

		return note;
	}

	/* Every sample finite and below a level a mix can hold. */
	bool
	isBounded (const std::vector< float > & samples) noexcept
	{
		return std::ranges::all_of(samples, [] (float sample) { return std::isfinite(sample) && std::abs(sample) < 8.0F; });
	}

	float
	peakOf (std::span< const float > samples) noexcept
	{
		float peak = 0.0F;

		for ( const float sample : samples )
		{
			peak = std::max(peak, std::abs(sample));
		}

		return peak;
	}

	/* The mean frequency of a tenth of a second of a note, in Hz, by its slope against its level: the brightness. */
	double
	brightnessAt (const std::vector< float > & samples, size_t start)
	{
		const auto part = std::span{samples}.subspan(start, 4800);
		double level = 0.0;
		double slope = 0.0;

		for ( size_t index = 1; index < part.size(); ++index )
		{
			const auto step = static_cast< double >(part[index]) - static_cast< double >(part[index - 1]);

			level += static_cast< double >(part[index]) * static_cast< double >(part[index]);
			slope += step * step;
		}

		return std::sqrt(slope / level) * Rate / (2.0 * std::numbers::pi);
	}
}

TEST(WaveFactoryInstrumentSynthesizer, everyInstrumentSoundsAndDiesAway)
{
	for ( uint8_t program = 0; program < 128; ++program )
	{
		SCOPED_TRACE(int{program});

		const auto samples = play(withProgram(Middle, program));

		EXPECT_TRUE(isBounded(samples));
		EXPECT_GT(peakOf(samples), 0.01F);
		EXPECT_LT(std::abs(samples.back()), peakOf(samples) * 0.01F);
	}
}

TEST(WaveFactoryInstrumentSynthesizer, everyInstrumentIsBoundedOverTheWholeKeyboard)
{
	/* From the lowest note to the highest, the bends of a song beyond them, on the lowest sample rate too. */
	for ( const float frequency : std::vector< float >{4.0F, 8.18F, 65.4F, 1046.5F, 4186.0F, 12543.9F, 50000.0F} )
	{
		for ( uint8_t program = 0; program < 128; ++program )
		{
			SCOPED_TRACE(::testing::Message{} << int{program} << " at " << frequency);

			EXPECT_TRUE(isBounded(play({.program = program, .frequency = frequency, .velocity = 1.0F, .heldSamples = 2000, .sampleRate = 8000})));
			EXPECT_TRUE(isBounded(play({.program = program, .frequency = frequency, .velocity = 1.0F, .heldSamples = 2000, .sampleRate = Rate})));
		}
	}
}

TEST(WaveFactoryInstrumentSynthesizer, theTimbreEvolvesDuringTheNote)
{
	/* An acoustic piano and a clavinet are bright when struck, then darker; a synth pad opens (Pad 8, sweep). */
	const InstrumentSynthesizer::Note bass{.frequency = 110.0F, .velocity = 1.0F, .heldSamples = Rate * 2, .sampleRate = Rate};

	for ( const uint8_t program : std::vector< uint8_t >{0, 7, 38} )
	{
		SCOPED_TRACE(int{program});

		const auto samples = play(withProgram(bass, program));

		EXPECT_GT(brightnessAt(samples, 480), 1.2 * brightnessAt(samples, Rate));
	}

	const auto sweep = play(withProgram(bass, 95));

	EXPECT_GT(brightnessAt(sweep, Rate), brightnessAt(sweep, 2400));
}

TEST(WaveFactoryInstrumentSynthesizer, aSoftNoteIsDarker)
{
	auto soft = withProgram(Middle, 4);
	auto loud = soft;
	soft.velocity = 0.2F;
	loud.velocity = 1.0F;

	EXPECT_LT(brightnessAt(play(soft), 0), brightnessAt(play(loud), 0));
}

TEST(WaveFactoryInstrumentSynthesizer, theReleaseComesAfterTheKeyIsUp)
{
	/* A church organ held a quarter of a second is as loud at its end as before, and goes on after it. */
	auto note = withProgram(Middle, 19);
	note.heldSamples = Rate / 4;

	const auto samples = play(note);

	ASSERT_GT(samples.size(), note.heldSamples + 4800U);

	const auto held = std::span{samples}.first(note.heldSamples);

	EXPECT_NEAR(peakOf(held.last(2000)) / peakOf(held.subspan(6000, 2000)), 1.0F, 0.2F);
	EXPECT_GT(peakOf(std::span{samples}.subspan(note.heldSamples, 2000)), peakOf(held) * 0.5F);

	/* An instrument that dies away by itself does not last as long as its key: a woodblock held a minute. */
	auto block = withProgram(Middle, 115);
	block.heldSamples = Rate * 60;

	EXPECT_LT(InstrumentSynthesizer::sampleCount(block), Rate);
}

TEST(WaveFactoryInstrumentSynthesizer, aNoteIsTheSameAtEachCall)
{
	/* A noise, two oscillators, a frequency modulation. */
	for ( const uint8_t program : std::vector< uint8_t >{4, 50, 122} )
	{
		EXPECT_EQ(play(withProgram(Middle, program)), play(withProgram(Middle, program))) << int{program};
	}
}

TEST(WaveFactoryInstrumentSynthesizer, theDetuneIsHeard)
{
	/* A string ensemble is two oscillators 15 cents apart: its level beats, the one of a clarinet does not. */
	const auto unevenness = [] (uint8_t program) {
		auto note = withProgram(Middle, program);
		note.heldSamples = Rate * 3;

		const auto samples = play(note);
		float lowest = 1000.0F;
		float highest = 0.0F;

		for ( size_t start = Rate; start + 480 < note.heldSamples; start += 480 )
		{
			const auto peak = peakOf(std::span{samples}.subspan(start, 480));

			lowest = std::min(lowest, peak);
			highest = std::max(highest, peak);
		}

		return highest / lowest;
	};

	EXPECT_GT(unevenness(48), 1.4F);
	EXPECT_LT(unevenness(71), 1.2F);
}
