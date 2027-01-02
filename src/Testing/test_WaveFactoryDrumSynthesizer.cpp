/*
 * src/Testing/test_WaveFactoryDrumSynthesizer.cpp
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

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <numbers>
#include <span>
#include <string>
#include <vector>

/* Local inclusions. */
#include "Math/Base.hpp"
#include "WaveFactory/DrumSynthesizer.hpp"

/* The drums of the additive MIDI renderer (owner decision 2026-12-31: the rhythm machines of the 80s). */
namespace
{
	using namespace EmEn::Base::WaveFactory;

	constexpr uint32_t Rate{48000};

	/* The applause, 88, is a drum of the orchestra alone. */
	constexpr uint8_t LastStandardNote{87};

	/* The mean of the rising zero crossings per second between two times: near the frequency for a tone, high for a hiss. */
	double
	crossingsPerSecond (const std::vector< float > & hit, double from, double to) noexcept
	{
		const auto last = std::min(static_cast< size_t >(to * Rate), hit.size());
		size_t count = 0;

		for ( auto index = static_cast< size_t >(from * Rate) + 1; index < last; ++index )
		{
			count += hit[index - 1] < 0.0F && hit[index] >= 0.0F ? 1U : 0U;
		}

		return static_cast< double >(count) / (to - from);
	}

	/* The energy of a hit near a frequency, after its strike, over a second (0.1 to 1.1 s). */
	double
	energyAt (const std::vector< float > & hit, float frequency) noexcept
	{
		const size_t first = Rate / 10;
		const size_t last = std::min< size_t >(first + Rate, hit.size());
		double cosine = 0.0;
		double sine = 0.0;

		for ( size_t index = first; index < last; ++index )
		{
			const float angle = 2.0F * std::numbers::pi_v< float > * frequency * static_cast< float >(index) / static_cast< float >(Rate);

			cosine += static_cast< double >(hit[index] * EmEn::Base::Math::cosine(angle));
			sine += static_cast< double >(hit[index] * EmEn::Base::Math::sine(angle));
		}

		return (cosine * cosine) + (sine * sine);
	}

	/* The highest absolute value of a hit over the 50 ms after a time. */
	float
	peakAfter (const std::vector< float > & hit, double from) noexcept
	{
		const auto last = std::min(static_cast< size_t >((from + 0.05) * Rate), hit.size());
		float peak = 0.0F;

		for ( auto index = static_cast< size_t >(from * Rate); index < last; ++index )
		{
			peak = std::max(peak, std::abs(hit[index]));
		}

		return peak;
	}

	/* The time after which a hit stays under a tenth of its peak, in seconds. */
	double
	ringOf (const std::vector< float > & hit) noexcept
	{
		float peak = 0.0F;

		for ( const float sample : hit )
		{
			peak = std::max(peak, std::abs(sample));
		}

		for ( size_t index = hit.size(); index-- > 0; )
		{
			if ( std::abs(hit[index]) > peak * 0.1F )
			{
				return static_cast< double >(index) / Rate;
			}
		}

		return 0.0;
	}

	/* Every sample finite and between -1 and 1. */
	bool
	isBounded (const std::vector< float > & hit) noexcept
	{
		return std::ranges::all_of(hit, [] (float sample) { return std::isfinite(sample) && std::abs(sample) <= 1.0F; });
	}
}

TEST(WaveFactoryDrumSynthesizer, everyDrumOfTheKitSounds)
{
	for ( auto note = DrumSynthesizer::FirstNote; note <= LastStandardNote; ++note )
	{
		SCOPED_TRACE(int{note});

		const auto hit = DrumSynthesizer::render(note, Rate);

		ASSERT_FALSE(hit.empty());
		EXPECT_TRUE(isBounded(hit));
		EXPECT_LT(std::abs(hit.back()), 0.01F);
	}
}

TEST(WaveFactoryDrumSynthesizer, noHitLastsBeyondTheLimit)
{
	for ( auto note = DrumSynthesizer::FirstNote; note <= LastStandardNote; ++note )
	{
		EXPECT_LE(DrumSynthesizer::render(note, Rate).size(), static_cast< size_t >(DrumSynthesizer::MaxSeconds * static_cast< float >(Rate))) << int{note};
	}
}

TEST(WaveFactoryDrumSynthesizer, aNoteWithoutADrumIsSilent)
{
	for ( const auto note : std::initializer_list< uint8_t >{0, 26, 88, 127, 255} )
	{
		EXPECT_TRUE(DrumSynthesizer::render(note, Rate).empty()) << int{note};
	}
}

TEST(WaveFactoryDrumSynthesizer, aHitIsTheSameEachTime)
{
	EXPECT_EQ(DrumSynthesizer::render(38, Rate), DrumSynthesizer::render(38, Rate));
}

TEST(WaveFactoryDrumSynthesizer, theDrumsAreToldApart)
{
	const auto kick = DrumSynthesizer::render(36, Rate);
	const auto snare = DrumSynthesizer::render(38, Rate);
	const auto closedHat = DrumSynthesizer::render(42, Rate);
	const auto openHat = DrumSynthesizer::render(46, Rate);
	const auto crash = DrumSynthesizer::render(49, Rate);

	/* The kick falls to its low note, the hats hiss, the snare is in between. */
	EXPECT_NEAR(crossingsPerSecond(kick, 0.1, 0.3), 52.0, 6.0);
	EXPECT_GT(crossingsPerSecond(kick, 0.005, 0.03), 80.0);
	EXPECT_GT(crossingsPerSecond(snare, 0.0, 0.05), 500.0);
	EXPECT_GT(crossingsPerSecond(closedHat, 0.0, 0.03), 1.3 * crossingsPerSecond(snare, 0.0, 0.05));

	EXPECT_LT(ringOf(closedHat), 0.1);
	EXPECT_GT(ringOf(openHat), 2.5 * ringOf(closedHat));
	EXPECT_GT(ringOf(crash), 2.0 * ringOf(openHat));

	/* The toms go up with their notes. */
	EXPECT_LT(crossingsPerSecond(DrumSynthesizer::render(41, Rate), 0.1, 0.3), crossingsPerSecond(DrumSynthesizer::render(50, Rate), 0.1, 0.3));
}

TEST(WaveFactoryDrumSynthesizer, aProgramGivesItsKit)
{
	using Kit = DrumSynthesizer::Kit;

	/* A program without a kit takes the one of its group of eight; a group without one takes the standard kit. */
	constexpr std::array< Kit, 16 > Groups{
		Kit::Standard, Kit::Room, Kit::Power, Kit::Analog, Kit::Standard, Kit::Standard, Kit::Orchestra, Kit::Standard,
		Kit::Standard, Kit::Standard, Kit::Standard, Kit::Standard, Kit::Standard, Kit::Standard, Kit::Standard, Kit::Standard
	};

	for ( uint8_t program = 0; program < 128; ++program )
	{
		EXPECT_EQ(DrumSynthesizer::kitOf(program), std::span{Groups}[program / 8U]) << int{program};
	}
}

TEST(WaveFactoryDrumSynthesizer, everyDrumOfTheOrchestraSounds)
{
	for ( auto note = DrumSynthesizer::FirstNote; note <= DrumSynthesizer::LastNote; ++note )
	{
		SCOPED_TRACE(int{note});

		const auto hit = DrumSynthesizer::render(note, Rate, DrumSynthesizer::Kit::Orchestra);

		ASSERT_FALSE(hit.empty());
		EXPECT_TRUE(isBounded(hit));
		EXPECT_LT(std::abs(hit.back()), 0.01F);
		EXPECT_LE(hit.size(), static_cast< size_t >(DrumSynthesizer::MaxSeconds * static_cast< float >(Rate)));
	}
}

TEST(WaveFactoryDrumSynthesizer, aNoteTheOrchestraLacksIsSilent)
{
	for ( const auto note : std::initializer_list< uint8_t >{0, 26, 89, 255} )
	{
		EXPECT_TRUE(DrumSynthesizer::render(note, Rate, DrumSynthesizer::Kit::Orchestra).empty()) << int{note};
	}
}

TEST(WaveFactoryDrumSynthesizer, everyDrumOfTheOtherMachinesSounds)
{
	using Kit = DrumSynthesizer::Kit;

	for ( const auto kit : {Kit::Room, Kit::Power, Kit::Analog} )
	{
		for ( auto note = DrumSynthesizer::FirstNote; note <= LastStandardNote; ++note )
		{
			const auto hit = DrumSynthesizer::render(note, Rate, kit);

			EXPECT_TRUE(!hit.empty() && isBounded(hit) && std::abs(hit.back()) < 0.01F) << "Kit " << static_cast< int >(kit) << ", note " << int{note};
		}
	}
}

TEST(WaveFactoryDrumSynthesizer, theOtherMachinesChangeTheSkins)
{
	using Kit = DrumSynthesizer::Kit;

	/* The snare and the toms change, the tambourine does not. The applause is not theirs. */
	for ( const auto kit : {Kit::Room, Kit::Power, Kit::Analog} )
	{
		EXPECT_NE(DrumSynthesizer::render(38, Rate, kit), DrumSynthesizer::render(38, Rate));
		EXPECT_NE(DrumSynthesizer::render(45, Rate, kit), DrumSynthesizer::render(45, Rate));
		EXPECT_EQ(DrumSynthesizer::render(54, Rate, kit), DrumSynthesizer::render(54, Rate));
		EXPECT_TRUE(DrumSynthesizer::render(88, Rate, kit).empty());
	}
}

TEST(WaveFactoryDrumSynthesizer, theSnareOfThePowerKitIsCutShort)
{
	/* The gate: loud until 0.2 s, next to nothing 50 ms later. */
	const auto snare = DrumSynthesizer::render(38, Rate, DrumSynthesizer::Kit::Power);

	EXPECT_GT(peakAfter(snare, 0.15), 0.3F * peakAfter(snare, 0.0));
	EXPECT_LT(peakAfter(snare, 0.25), 0.25F * peakAfter(snare, 0.15));
}

TEST(WaveFactoryDrumSynthesizer, theTimpaniPlayTheirNotes)
{
	/* Their pitch is the one of the note, from F2 to F3: the energy at it, against a quarter tone on each side. */
	const float quarterTone = EmEn::Base::Math::exponential2(0.5F / 12.0F);

	for ( uint8_t note = 41; note <= 53; ++note )
	{
		const auto hit = DrumSynthesizer::render(note, Rate, DrumSynthesizer::Kit::Orchestra);
		const float pitch = 440.0F * EmEn::Base::Math::exponential2((static_cast< float >(note) - 69.0F) / 12.0F);

		EXPECT_GT(energyAt(hit, pitch), 4.0 * energyAt(hit, pitch * quarterTone)) << int{note};
		EXPECT_GT(energyAt(hit, pitch), 4.0 * energyAt(hit, pitch / quarterTone)) << int{note};
	}
}

TEST(WaveFactoryDrumSynthesizer, theOrchestraKeepsWhatItDoesNotChange)
{
	using Kit = DrumSynthesizer::Kit;

	EXPECT_EQ(DrumSynthesizer::render(54, Rate, Kit::Orchestra), DrumSynthesizer::render(54, Rate));
	EXPECT_NE(DrumSynthesizer::render(42, Rate, Kit::Orchestra), DrumSynthesizer::render(42, Rate));

	/* The hi-hats are three other notes, and a timpani does not cut another one. */
	EXPECT_EQ(DrumSynthesizer::voiceOf(27, Kit::Orchestra), DrumSynthesizer::voiceOf(29, Kit::Orchestra));
	EXPECT_EQ(DrumSynthesizer::voiceOf(27, Kit::Orchestra), DrumSynthesizer::voiceOf(28, Kit::Orchestra));
	EXPECT_NE(DrumSynthesizer::voiceOf(42, Kit::Orchestra), DrumSynthesizer::voiceOf(44, Kit::Orchestra));
	EXPECT_NE(DrumSynthesizer::voiceOf(42, Kit::Orchestra), DrumSynthesizer::voiceOf(46, Kit::Orchestra));
	EXPECT_EQ(DrumSynthesizer::voiceOf(80, Kit::Orchestra), DrumSynthesizer::voiceOf(81, Kit::Orchestra));
}

TEST(WaveFactoryDrumSynthesizer, theHiHatsShareTheirVoice)
{
	EXPECT_EQ(DrumSynthesizer::voiceOf(42), DrumSynthesizer::voiceOf(46));
	EXPECT_EQ(DrumSynthesizer::voiceOf(42), DrumSynthesizer::voiceOf(44));
	EXPECT_NE(DrumSynthesizer::voiceOf(36), DrumSynthesizer::voiceOf(38));
}

TEST(WaveFactoryDrumSynthesizer, anySampleRateIsAccepted)
{
	EXPECT_TRUE(DrumSynthesizer::render(36, 0).empty());

	/* A rate too low for a drum gives silence or a bounded sound. */
	for ( const uint32_t rate : {1U, 100U, 4000U, 192000U} )
	{
		for ( auto note = DrumSynthesizer::FirstNote; note <= DrumSynthesizer::LastNote; ++note )
		{
			EXPECT_TRUE(isBounded(DrumSynthesizer::render(note, rate))) << int{note} << " at " << rate;
		}
	}
}
