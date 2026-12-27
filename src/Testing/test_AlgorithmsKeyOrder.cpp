/*
 * src/Testing/test_AlgorithmsKeyOrder.cpp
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
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <limits>
#include <random>
#include <ranges>
#include <span>
#include <string>
#include <vector>

/* Local inclusions. */
#include "Algorithms/KeyOrder.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::Algorithms;

namespace
{
	/** @brief The indices the standard stable sort gives: the reference. */
	std::vector< uint32_t >
	expectedOrder (const std::vector< uint64_t > & keys)
	{
		std::vector< uint32_t > indices(keys.size());

		std::ranges::generate(indices, [next = 0U] () mutable {
			return next++;
		});

		std::ranges::stable_sort(indices, {}, [&keys] (uint32_t index) {
			return keys[index];
		});

		return indices;
	}

	/** @brief The indices KeyOrder gives. Each key must come back with its own index. */
	std::vector< uint32_t >
	orderOf (KeyOrder & order, const std::vector< uint64_t > & keys)
	{
		order.clear();

		for ( const auto key : keys )
		{
			order.add(key);
		}

		std::vector< uint32_t > indices;
		indices.reserve(keys.size());

		for ( const auto & entry : order.sort() )
		{
			if ( entry.index >= keys.size() )
			{
				ADD_FAILURE() << "the index " << entry.index << " was never given";

				return {};
			}

			EXPECT_EQ(entry.key, keys[entry.index]);

			indices.push_back(entry.index);
		}

		return indices;
	}

	/** @brief The numbers of a test: the same ones at each run and on each OS. */
	std::mt19937_64
	randomEngine ()
	{
		return std::mt19937_64{20261227};
	}

	/** @brief What random keys to make. */
	struct RandomKeys final
	{
		size_t count{0};
		uint64_t mask{0}; /**< The bits that differ: few values give many equal keys. The others are the same in every key. */
	};

	std::vector< uint64_t >
	randomKeys (std::mt19937_64 & engine, const RandomKeys & request)
	{
		constexpr uint64_t ConstantBits{0x123456789ABCDEF0};

		std::vector< uint64_t > keys(request.count);

		std::ranges::generate(keys, [&engine, mask = request.mask] () {
			return (engine() & mask) | (ConstantBits & ~mask);
		});

		return keys;
	}
}

TEST(AlgorithmsKeyOrder, NothingToOrder)
{
	KeyOrder order;

	EXPECT_TRUE(order.empty());
	EXPECT_EQ(order.size(), 0U);
	EXPECT_TRUE(order.sort().empty());

	order.add(7);

	EXPECT_FALSE(order.empty());
	ASSERT_EQ(order.sort().size(), 1U);
	EXPECT_EQ(order.sort().front().key, 7U);
	EXPECT_EQ(order.sort().front().index, 0U);
}

TEST(AlgorithmsKeyOrder, TheOrderOfTheStableSortOnBothSidesOfTheLimit)
{
	auto engine = randomEngine();
	KeyOrder order;

	for ( const auto count : {size_t{2}, size_t{3}, size_t{100}, KeyOrder::ComparisonLimit - 1, KeyOrder::ComparisonLimit, KeyOrder::ComparisonLimit + 1, size_t{5000}, size_t{70000}} )
	{
		/* Every bit; the shape of a render key; one byte in the middle; the two ends; nearly all equal. */
		for ( const auto mask : {~uint64_t{0}, uint64_t{0x0000FF80FFFFFFFF}, uint64_t{0x000000FF00000000}, uint64_t{0xFF000000000000FF}, uint64_t{0x8000000000000001}} )
		{
			const auto keys = randomKeys(engine, {.count = count, .mask = mask});

			EXPECT_EQ(orderOf(order, keys), expectedOrder(keys)) << count << " keys, mask " << mask;
		}
	}
}

TEST(AlgorithmsKeyOrder, EqualKeysKeepTheOrderTheyWereAddedIn)
{
	KeyOrder order;

	for ( const auto count : {KeyOrder::ComparisonLimit, KeyOrder::ComparisonLimit * 4} )
	{
		const std::vector< uint64_t > keys(count, 42);
		const auto indices = orderOf(order, keys);

		ASSERT_EQ(indices.size(), count);
		EXPECT_TRUE(std::ranges::is_sorted(indices));
	}
}

TEST(AlgorithmsKeyOrder, TheExtremeKeys)
{
	constexpr auto Largest = std::numeric_limits< uint64_t >::max();

	KeyOrder order;
	std::vector< uint64_t > keys;

	for ( size_t round = 0; round < KeyOrder::ComparisonLimit; ++round )
	{
		keys.insert(keys.end(), {Largest, 0, uint64_t{1} << 63, Largest - 1, 1});
	}

	EXPECT_EQ(orderOf(order, keys), expectedOrder(keys));
}

TEST(AlgorithmsKeyOrder, KeysAddedAfterASortAreOrderedWithTheOthers)
{
	auto engine = randomEngine();
	KeyOrder order;

	/* From one method to the other: the first sort compares, the second one goes byte by byte. */
	const auto keys = randomKeys(engine, {.count = KeyOrder::ComparisonLimit * 2, .mask = 0xFFF});

	for ( size_t index = 0; index < KeyOrder::ComparisonLimit; ++index )
	{
		order.add(keys[index]);
	}

	EXPECT_EQ(order.sort().size(), KeyOrder::ComparisonLimit);

	for ( size_t index = KeyOrder::ComparisonLimit; index < keys.size(); ++index )
	{
		order.add(keys[index]);
	}

	std::vector< uint32_t > indices;

	for ( const auto & entry : order.sort() )
	{
		indices.push_back(entry.index);
	}

	EXPECT_EQ(indices, expectedOrder(keys));
}

TEST(AlgorithmsKeyOrder, AListOfAnotherSizeAfterTheFirstOne)
{
	auto engine = randomEngine();
	KeyOrder order;

	for ( const auto count : {size_t{20000}, size_t{1500}, size_t{10}, size_t{0}, size_t{30000}} )
	{
		const auto keys = randomKeys(engine, {.count = count, .mask = 0xFFFFFF});

		EXPECT_EQ(orderOf(order, keys), expectedOrder(keys)) << count << " keys";
	}
}

TEST(AlgorithmsKeyOrder, TheKeyOfANumberOrdersLikeItsValue)
{
	constexpr auto Infinity = std::numeric_limits< float >::infinity();
	constexpr auto Largest = std::numeric_limits< float >::max();
	constexpr auto Smallest = std::numeric_limits< float >::denorm_min();

	/* In increasing order. */
	constexpr std::array Values{-Infinity, -Largest, -2.5F, -1.0F, -Smallest, 0.0F, Smallest, 1.0F, 1.0F + std::numeric_limits< float >::epsilon(), 2.5F, Largest, Infinity};

	/* Strictly increasing keys: every pair of numbers is then ordered as its keys are. */
	std::array< uint64_t, Values.size() > keys{};

	std::ranges::transform(Values, keys.begin(), KeyOrder::keyOf);

	EXPECT_EQ(std::ranges::adjacent_find(keys, std::ranges::greater_equal{}), keys.end());

	/* Two zeros, one key. */
	EXPECT_EQ(KeyOrder::keyOf(-0.0F), KeyOrder::keyOf(0.0F));

	/* What is not a number is outside of the numbers, on the side of its sign. */
	const auto notANumber = std::numeric_limits< float >::quiet_NaN();

	EXPECT_GT(KeyOrder::keyOf(std::copysign(notANumber, 1.0F)), KeyOrder::keyOf(Infinity));
	EXPECT_LT(KeyOrder::keyOf(std::copysign(notANumber, -1.0F)), KeyOrder::keyOf(-Infinity));

	/* 32 bits only: a caller may use the others. */
	EXPECT_LE(KeyOrder::keyOf(Infinity), uint64_t{std::numeric_limits< uint32_t >::max()});
}
