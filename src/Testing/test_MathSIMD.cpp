/*
 * src/Testing/test_MathSIMD.cpp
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

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* STL inclusions. */
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <random>
#include <span>
#include <string>

/* Local inclusions. */
#include "Math/SIMD.hpp"
#include "PortableRandom.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::Math;

namespace
{
	using Lanes = std::array< float, SIMD::LaneCount >;
	using LanesView = std::span< float, SIMD::LaneCount >;
	using ConstantLanesView = std::span< const float, SIMD::LaneCount >;

	constexpr auto NotANumber = std::numeric_limits< float >::quiet_NaN();
	constexpr auto Infinity = std::numeric_limits< float >::infinity();
	constexpr auto Smallest = std::numeric_limits< float >::denorm_min();

	/** @brief The answer the language gives, lane by lane. */
	std::uint32_t
	expectedBits (ConstantLanesView left, ConstantLanesView right)
	{
		std::uint32_t bits = 0;

		for ( std::size_t lane = 0; lane < SIMD::LaneCount; ++lane )
		{
			if ( left[lane] > right[lane] )
			{
				bits |= 1U << lane;
			}
		}

		return bits;
	}
}

/** @brief The same tests for the plain version and for the one of this architecture. */
template< typename float8_t >
class MathSIMD : public testing::Test
{

};

using Versions = testing::Types< SIMD::ScalarFloat8, SIMD::Float8 >;

TYPED_TEST_SUITE(MathSIMD, Versions);

TYPED_TEST(MathSIMD, theLaneKIsTheBitK)
{
	const auto zeros = TypeParam::broadcast(0.0F);

	for ( std::size_t lane = 0; lane < SIMD::LaneCount; ++lane )
	{
		Lanes values{};
		LanesView{values}[lane] = 1.0F;

		EXPECT_EQ(TypeParam::load(values).isGreaterThan(zeros).bits(), 1U << lane) << "lane " << lane;
	}
}

TYPED_TEST(MathSIMD, everySetOfAnswersIsReadBack)
{
	const auto zeros = TypeParam::broadcast(0.0F);

	for ( std::uint32_t bits = 0; bits < 256; ++bits )
	{
		Lanes values{};

		for ( std::size_t lane = 0; lane < SIMD::LaneCount; ++lane )
		{
			LanesView{values}[lane] = ((bits >> lane) & 1U) != 0 ? 1.0F : -1.0F;
		}

		EXPECT_EQ(TypeParam::load(values).isGreaterThan(zeros).bits(), bits);
	}
}

TYPED_TEST(MathSIMD, broadcastFillsTheEightLanes)
{
	EXPECT_EQ(TypeParam::broadcast(2.0F).isGreaterThan(TypeParam::broadcast(1.0F)).bits(), 0xFFU);
	EXPECT_EQ(TypeParam::broadcast(1.0F).isGreaterThan(TypeParam::broadcast(2.0F)).bits(), 0U);
}

TYPED_TEST(MathSIMD, theComparisonIsStrictAndRefusesWhatIsNotANumber)
{
	const Lanes left{1.0F, 0.0F, NotANumber, 1.0F, NotANumber, Infinity, Infinity, Smallest};
	const Lanes right{1.0F, -0.0F, 1.0F, NotANumber, NotANumber, 1.0F, Infinity, 0.0F};

	/* Equal, equal zeros, three with a NaN: no. Infinity above 1: yes. Equal infinities: no. The smallest float above 0: yes. */
	EXPECT_EQ(TypeParam::load(left).isGreaterThan(TypeParam::load(right)).bits(), 0b10100000U);
}

TYPED_TEST(MathSIMD, orKeepsWhatOneOfTheTwoAnswered)
{
	const auto zeros = TypeParam::broadcast(0.0F);
	const Lanes first{1.0F, 1.0F, 0.0F, 0.0F, 1.0F, 1.0F, 0.0F, 0.0F};
	const Lanes second{1.0F, 0.0F, 1.0F, 0.0F, 1.0F, 0.0F, 1.0F, 0.0F};

	EXPECT_EQ((TypeParam::load(first).isGreaterThan(zeros) | TypeParam::load(second).isGreaterThan(zeros)).bits(), 0b01110111U);
}

TYPED_TEST(MathSIMD, aLoadNeedsNoAlignment)
{
	std::array< float, SIMD::LaneCount + 3 > values{};

	std::iota(values.begin(), values.end(), 0.0F);

	const auto threshold = TypeParam::broadcast(4.0F);

	/* The value of an element is its index: only the elements 5 and above are greater than 4. */
	EXPECT_EQ(TypeParam::load(std::span{values}.template subspan< 1, SIMD::LaneCount >()).isGreaterThan(threshold).bits(), 0b11110000U);
	EXPECT_EQ(TypeParam::load(std::span{values}.template subspan< 2, SIMD::LaneCount >()).isGreaterThan(threshold).bits(), 0b11111000U);
	EXPECT_EQ(TypeParam::load(std::span{values}.template subspan< 3, SIMD::LaneCount >()).isGreaterThan(threshold).bits(), 0b11111100U);
}

TYPED_TEST(MathSIMD, theAnswersAreTheOnesOfTheLanguage)
{
	std::mt19937 generator{20261227U};

	for ( std::size_t trial = 0; trial < 20000; ++trial )
	{
		Lanes left{};
		Lanes right{};

		/* Few distinct values: equal lanes are common. */
		for ( std::size_t lane = 0; lane < SIMD::LaneCount; ++lane )
		{
			LanesView{left}[lane] = static_cast< float >(PortableRandom::uniformInteger(generator, 0, 15)) * 0.1F;
			LanesView{right}[lane] = static_cast< float >(PortableRandom::uniformInteger(generator, 0, 15)) * 0.1F;
		}

		ASSERT_EQ(TypeParam::load(left).isGreaterThan(TypeParam::load(right)).bits(), expectedBits(left, right)) << "trial " << trial;
	}
}
