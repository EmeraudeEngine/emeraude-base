/*
 * src/Testing/test_WaveFactorySendEffects.cpp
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
#include <limits>
#include <span>
#include <string>
#include <vector>

/* Local inclusions. */
#include "Math/Base.hpp"
#include "WaveFactory/SendEffects.hpp"

using namespace EmEn::Base::WaveFactory;

namespace
{
	constexpr uint32_t Rate{48000};

	/* A click sent to the effects. */
	struct Click
	{
		float reverb{0.0F};
		float chorus{0.0F};
		size_t frames{Rate};
		uint32_t sampleRate{Rate};
	};

	/* What it becomes, by stretches of 256 samples. */
	std::vector< float >
	hear (const Click & click)
	{
		const auto frames = click.frames;
		SendEffects effects{click.sampleRate};
		std::vector< float > reverbSend(frames, 0.0F);
		std::vector< float > chorusSend(frames, 0.0F);
		std::vector< float > output(frames * 2, 0.0F);

		reverbSend.front() = click.reverb;
		chorusSend.front() = click.chorus;

		for ( size_t start = 0; start < frames; start += 256 )
		{
			const auto count = std::min< size_t >(256, frames - start);

			effects.process(std::span{reverbSend}.subspan(start, count), std::span{chorusSend}.subspan(start, count), std::span{output}.subspan(start * 2, count * 2));
		}

		return output;
	}

	double
	energyOf (std::span< const float > samples) noexcept
	{
		double energy = 0.0;

		for ( const float sample : samples )
		{
			energy += static_cast< double >(sample) * static_cast< double >(sample);
		}

		return energy;
	}
}

TEST(WaveFactorySendEffects, theReverbDiesAwayInAboutTwoSeconds)
{
	for ( const uint32_t rate : std::vector< uint32_t >{22050, 48000, 96000} )
	{
		SCOPED_TRACE(rate);

		const auto output = hear({.reverb = 1.0F, .frames = static_cast< size_t >(rate) * 4, .sampleRate = rate});
		const auto tenth = static_cast< size_t >(rate) / 5;
		const auto levelAt = [&output, tenth, rate] (double seconds) {
			return 10.0 * EmEn::Base::Math::logarithm10(energyOf(std::span{output}.subspan(static_cast< size_t >(seconds * rate) * 2, tenth)));
		};

		/* The slope of the decay between 0.3 and 1.3 s, carried to 60 dB. */
		const double time = 60.0 / (levelAt(0.3) - levelAt(1.3));

		EXPECT_GT(time, 1.5);
		EXPECT_LT(time, 3.0);
	}
}

TEST(WaveFactorySendEffects, theReverbIsWide)
{
	const auto output = hear({.reverb = 1.0F});
	double same = 0.0;

	for ( size_t index = 0; index < output.size(); index += 2 )
	{
		same += static_cast< double >(output[index]) * static_cast< double >(output[index + 1]);
	}

	/* The two sides are as loud, and are not the same sound. */
	EXPECT_LT(std::abs(same) / energyOf(output), 0.15);
}

TEST(WaveFactorySendEffects, theChorusIsTwoDelaysInOpposition)
{
	const auto output = hear({.chorus = 1.0F, .frames = 4800});
	size_t left = 0;
	size_t right = 0;

	for ( size_t index = 0; index < 4800; ++index )
	{
		left = std::abs(output[index * 2]) > std::abs(output[left * 2]) ? index : left;
		right = std::abs(output[(index * 2) + 1]) > std::abs(output[(right * 2) + 1]) ? index : right;
	}

	/* At its start, the longest delay on the left (5.4 ms) and the shortest on the right (1.7 ms). */
	EXPECT_NEAR(static_cast< double >(left), 0.0054 * Rate, 3.0);
	EXPECT_NEAR(static_cast< double >(right), 0.0017 * Rate, 3.0);
}

TEST(WaveFactorySendEffects, nothingSentIsSilence)
{
	EXPECT_EQ(energyOf(hear({.frames = 4800})), 0.0);
}

TEST(WaveFactorySendEffects, aSampleThatIsNotFiniteDoesNotStayInTheReverb)
{
	for ( const float wrong : std::vector< float >{std::numeric_limits< float >::quiet_NaN(), std::numeric_limits< float >::infinity()} )
	{
		const auto output = hear({.reverb = wrong, .chorus = wrong});

		EXPECT_TRUE(std::ranges::all_of(output, [] (float sample) { return std::isfinite(sample); }));
	}
}

TEST(WaveFactorySendEffects, aTinySampleRateIsBounded)
{
	const auto output = hear({.reverb = 1.0F, .chorus = 1.0F, .frames = 8000, .sampleRate = 100});

	EXPECT_TRUE(std::ranges::all_of(output, [] (float sample) { return std::isfinite(sample) && std::abs(sample) < 4.0F; }));
}
