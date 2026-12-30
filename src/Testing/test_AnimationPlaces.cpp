/*
 * src/Testing/test_AnimationPlaces.cpp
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

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <limits>
#include <optional>
#include <span>
#include <string>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "Animation/Follower.hpp"
#include "Animation/JointPose.hpp"
#include "Animation/PlaceFollower.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::Animation;

/* Something that follows one or several places: a weapon between two hands, a camera behind a car. */

namespace
{
	using Place = Math::Vector< 3, float >;
	using Rotation = Math::Quaternion< float >;
	using Pose = JointPose< float >;
	using Weighted = WeightedPlace< float >;
	using Follower = PlaceFollower< float >;

	constexpr auto Cycle{1.0F / 60.0F};

	/** @brief Where a follower is. Nowhere, the place of a new one, before its first cycle. */
	Pose
	placeOf (const Follower & follower)
	{
		return follower.present().value_or(Pose{});
	}

	Rotation
	aroundUp (float degrees)
	{
		Rotation made;

		return made.fromAngleAxis(Math::Radian(degrees), {0.0F, 1.0F, 0.0F});
	}

	float
	degreesAroundUp (const Rotation & rotation)
	{
		return Math::Degree(2.0F * Math::arcTangent2(rotation[Math::Y], rotation.real()));
	}

	void
	expectSameNumbers (const Pose & pose, const Pose & expected)
	{
		for ( size_t axis = 0; axis < 3; ++axis )
		{
			EXPECT_EQ(pose.translation[axis], expected.translation[axis]);
			EXPECT_EQ(pose.rotation[axis], expected.rotation[axis]);
		}

		EXPECT_EQ(pose.rotation.real(), expected.rotation.real());
	}
}

TEST(AnimationPlaces, APlaceBetweenTwoHands)
{
	const std::array hands{
		Weighted{.place = {.translation = {0.0F, 1.0F, 0.0F}, .rotation = aroundUp(10.0F)}, .weight = 3.0F},
		Weighted{.place = {.translation = {4.0F, 1.0F, 0.0F}, .rotation = aroundUp(90.0F)}, .weight = 1.0F}
	};

	const auto mixed = placeBetween(std::span< const Weighted >{hands});

	ASSERT_TRUE(mixed.has_value());

	const auto place = mixed.value_or(Pose{});

	EXPECT_FLOAT_EQ(place.translation[Math::X], 1.0F);
	EXPECT_NEAR(degreesAroundUp(place.rotation), 30.0F, 1e-3F);
	EXPECT_NEAR(place.rotation.length(), 1.0F, 1e-6F);
}

TEST(AnimationPlaces, APlaceAloneIsTakenToTheBit)
{
	const Pose place{.translation = {0.1F, 0.2F, 0.3F}, .rotation = aroundUp(33.0F)};

	/* Whatever its weight, and beside a place that does not count. */
	const std::array places{Weighted{.place = {.translation = {9.0F, 9.0F, 9.0F}, .rotation = {}}, .weight = 0.0F}, Weighted{.place = place, .weight = 0.013F}};

	const auto mixed = placeBetween(std::span< const Weighted >{places});

	ASSERT_TRUE(mixed.has_value());
	expectSameNumbers(mixed.value_or(Pose{}), place);
}

TEST(AnimationPlaces, NoPlaceCounts)
{
	const std::array places{Weighted{.place = {}, .weight = 0.0F}, Weighted{.place = {}, .weight = std::numeric_limits< float >::quiet_NaN()}};

	EXPECT_FALSE(placeBetween(std::span< const Weighted >{places}).has_value());
	EXPECT_FALSE(placeBetween(std::span< const Weighted >{}).has_value());
}

TEST(AnimationPlaces, AWeightThatGoesAwayLeavesWithoutAJump)
{
	std::array places{
		Weighted{.place = {.translation = {0.0F, 0.0F, 0.0F}, .rotation = {}}},
		Weighted{.place = {.translation = {1.0F, 0.0F, 0.0F}, .rotation = aroundUp(170.0F)}},
		Weighted{.place = {.translation = {0.0F, 0.0F, 1.0F}, .rotation = aroundUp(-60.0F)}}
	};

	auto former = placeBetween(std::span< const Weighted >{places}).value_or(Pose{});

	for ( auto step = 99; step >= 0; --step )
	{
		places[1].weight = static_cast< float >(step) / 100.0F;

		const auto mixed = placeBetween(std::span< const Weighted >{places}).value_or(Pose{});

		EXPECT_LT((mixed.translation - former.translation).length(), 0.01F);
		EXPECT_GT(std::abs(Rotation::dotProduct(mixed.rotation, former.rotation)), 0.9995F);

		former = mixed;
	}
}

TEST(AnimationPlaces, WithoutAPaceItIsThereAtOnce)
{
	Follower follower;
	follower.reset({.translation = {7.0F, 0.0F, 0.0F}, .rotation = {}});

	const Pose goal{.translation = {0.1F, 0.7F, -3.3F}, .rotation = aroundUp(77.0F)};

	expectSameNumbers(follower.follow(goal, {}, Cycle), goal);
}

TEST(AnimationPlaces, TheFirstGoalIsTakenAtOnce)
{
	const Follower::Paces slow{.position = {.lag = 5.0F, .fastest = 0.1F}, .rotation = {.lag = 5.0F, .fastest = 0.1F}};
	const Pose goal{.translation = {10.0F, 0.0F, 0.0F}, .rotation = aroundUp(90.0F)};

	Follower follower;

	expectSameNumbers(follower.follow(goal, slow, Cycle), goal);

	static_cast< void >(follower.follow({}, slow, Cycle));
	follower.forget();

	/* It jumps with a cut, instead of flying across the scene. */
	expectSameNumbers(follower.follow(goal, slow, Cycle), goal);
}

TEST(AnimationPlaces, ALagIsTheSameAtAnyFrameRate)
{
	constexpr auto Lag{0.15F};

	const Follower::Paces paces{.position = {.lag = Lag}, .rotation = {.lag = Lag}};
	const Pose goal{.translation = {10.0F, 0.0F, 0.0F}, .rotation = aroundUp(90.0F)};

	for ( const auto cycles : {6, 30, 60} )
	{
		Follower follower;
		follower.reset({});

		for ( auto cycle = 0; cycle < cycles; ++cycle )
		{
			static_cast< void >(follower.follow(goal, paces, Lag / static_cast< float >(cycles)));
		}

		/* After the time constant 63 % of the way is behind. The mix of two rotations is linear when they are near (mixJointPose()): 0.04 degree. */
		EXPECT_NEAR(placeOf(follower).translation[Math::X], 6.3212F, 1e-3F);
		EXPECT_NEAR(degreesAroundUp(placeOf(follower).rotation), 56.891F, 0.06F);
	}
}

TEST(AnimationPlaces, GoesAtItsSpeedAndNoFaster)
{
	const Follower::Paces paces{.position = {.fastest = 2.0F}, .rotation = {.fastest = Math::Radian(45.0F)}};
	const Pose goal{.translation = {3.0F, 0.0F, 4.0F}, .rotation = aroundUp(80.0F)};

	Follower follower;
	follower.reset({});

	for ( auto cycle = 0; cycle < 60; ++cycle )
	{
		static_cast< void >(follower.follow(goal, paces, Cycle));
	}

	EXPECT_NEAR(placeOf(follower).translation.length(), 2.0F, 1e-4F);
	EXPECT_NEAR(degreesAroundUp(placeOf(follower).rotation), 45.0F, 0.06F);

	for ( auto cycle = 0; cycle < 100; ++cycle )
	{
		static_cast< void >(follower.follow(goal, paces, Cycle));
	}

	expectSameNumbers(placeOf(follower), goal);
}

TEST(AnimationPlaces, APaceIsFiniteAndNotNegative)
{
	EXPECT_TRUE(isValid(FollowPace< float >{}));
	EXPECT_FALSE(isValid(FollowPace< float >{.lag = -1.0F}));
	EXPECT_FALSE(isValid(FollowPace< float >{.fastest = std::numeric_limits< float >::infinity()}));
	EXPECT_FALSE(isValid(FollowPace< float >{.lag = std::numeric_limits< float >::quiet_NaN()}));
}

TEST(AnimationPlaces, AWeightLeavesAndArrivesSlowly)
{
	EasedWeight< float > weight{0.0F};
	weight.goTo({.weight = 1.0F, .seconds = 0.5F});

	auto former = 0.0F;
	auto longest = 0.0F;

	for ( auto cycle = 0; cycle < 30; ++cycle )
	{
		/* Asked at every cycle, as an application does. */
		weight.goTo({.weight = 1.0F, .seconds = 0.5F});
		weight.advance(Cycle);

		longest = std::max(longest, weight.value() - former);
		former = weight.value();
	}

	EXPECT_NEAR(former, 1.0F, 1e-5F);
	EXPECT_NEAR(longest, 0.05F, 1e-3F);
}

TEST(AnimationPlaces, AWeightChangesItsMindFromWhereItIs)
{
	EasedWeight< float > weight;
	EXPECT_EQ(weight.value(), 1.0F);

	weight.goTo({.weight = 0.0F, .seconds = 1.0F});
	weight.advance(0.5F);
	EXPECT_FLOAT_EQ(weight.value(), 0.5F);

	weight.goTo({.weight = 0.8F, .seconds = 1.0F});
	EXPECT_FLOAT_EQ(weight.value(), 0.5F);
	EXPECT_EQ(weight.goal(), 0.8F);

	weight.advance(3.0F);
	EXPECT_EQ(weight.value(), 0.8F);

	weight.goTo({.weight = 0.2F});
	EXPECT_EQ(weight.value(), 0.2F);
}
