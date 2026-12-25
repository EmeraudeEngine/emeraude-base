/*
 * src/Testing/test_AlgorithmsGradientNoise.cpp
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
 */

/* Project configuration. */
#include <gtest/gtest.h>

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string>

/* Local inclusions. */
#include "Algorithms/GradientNoise.hpp"

using namespace EmEn::Base::Algorithms;

namespace
{
	/**
	 * @brief Calls a function on the points of a grid, off the lattice, on both sides of the origin.
	 * @param function The function, taking the three coordinates.
	 */
	template< typename function_t >
	void
	forEachPoint (const function_t & function)
	{
		constexpr int Count{14};

		for ( int z = 0; z < Count; ++z )
		{
			for ( int y = 0; y < Count; ++y )
			{
				for ( int x = 0; x < Count; ++x )
				{
					function(-3.0F + (0.4375F * static_cast< float >(x)), -2.75F + (0.46875F * static_cast< float >(y)), -3.125F + (0.40625F * static_cast< float >(z)));
				}
			}
		}
	}
}

/* The coordinates are dyadic: a shift by a whole period is exact, so is the equality. */
TEST(AlgorithmsGradientNoise, repeatsEveryPeriod)
{
	for ( const uint32_t period : {1U, 3U, 4U, 7U} )
	{
		const GradientNoise< float > noise{{.seed = 42U, .period = period}};
		const auto shift = static_cast< float >(period);

		forEachPoint([&] (float x, float y, float z) {
			const auto value = noise.generateOctaves(x, y, z, 3U);

			ASSERT_EQ(value, noise.generateOctaves(x + shift, y, z, 3U));
			ASSERT_EQ(value, noise.generateOctaves(x, y - shift, z, 3U));
			ASSERT_EQ(value, noise.generateOctaves(x, y, z + shift, 3U));
		});
	}
}

TEST(AlgorithmsGradientNoise, isZeroOnTheLattice)
{
	const GradientNoise< float > noise{{.seed = 7U, .period = 4U}};

	for ( int node = -5; node <= 5; ++node )
	{
		const auto coordinate = static_cast< float >(node);

		EXPECT_EQ(noise.generate(coordinate, coordinate + 1.0F, 2.0F - coordinate), 0.0F);
	}
}

TEST(AlgorithmsGradientNoise, swingsOnBothSidesOfZero)
{
	const GradientNoise< float > noise{{.seed = 0xF1A3EU, .period = 8U}};

	auto lowest = 0.0F;
	auto highest = 0.0F;
	auto sum = 0.0F;
	auto count = 0.0F;

	forEachPoint([&] (float x, float y, float z) {
		const auto value = noise.generate(x, y, z);

		lowest = std::min(lowest, value);
		highest = std::max(highest, value);
		sum += value;
		count += 1.0F;
	});

	EXPECT_GE(lowest, -1.0F);
	EXPECT_LE(highest, 1.0F);
	EXPECT_LT(lowest, -0.4F);
	EXPECT_GT(highest, 0.4F);
	EXPECT_LT(std::abs(sum / count), 0.05F);
}

/* A step of a thousandth of a cell moves the value by five thousandths at most, across a cell's face included. */
TEST(AlgorithmsGradientNoise, isContinuous)
{
	const GradientNoise< float > noise{{.seed = 3U, .period = 4U}};

	constexpr auto Step{0.0009765625F};

	forEachPoint([&] (float x, float y, float z) {
		const auto value = noise.generate(x, y, z);

		ASSERT_LT(std::abs(noise.generate(x + Step, y, z) - value), 5.0F * Step);
		ASSERT_LT(std::abs(noise.generate(x, y + Step, z) - value), 5.0F * Step);
		ASSERT_LT(std::abs(noise.generate(x, y, z + Step) - value), 5.0F * Step);
	});

	EXPECT_LT(std::abs(noise.generate(2.0F - Step, 0.5F, 0.5F) - noise.generate(2.0F + Step, 0.5F, 0.5F)), 10.0F * Step);
}

TEST(AlgorithmsGradientNoise, followsItsSeed)
{
	const GradientNoise< float > noise{{.seed = 11U, .period = 4U}};
	const GradientNoise< float > same{{.seed = 11U, .period = 4U}};
	const GradientNoise< float > other{{.seed = 12U, .period = 4U}};

	uint32_t differences = 0;

	forEachPoint([&] (float x, float y, float z) {
		ASSERT_EQ(noise.generate(x, y, z), same.generate(x, y, z));

		differences += noise.generate(x, y, z) != other.generate(x, y, z) ? 1U : 0U;
	});

	EXPECT_GT(differences, 2000U);
}

TEST(AlgorithmsGradientNoise, aNullPeriodIsOneCell)
{
	const GradientNoise< float > noise{{.seed = 1U, .period = 0U}};

	EXPECT_EQ(noise.period(), 1U);
	EXPECT_EQ(noise.generate(0.25F, 0.5F, 0.75F), noise.generate(1.25F, 0.5F, 0.75F));
}
