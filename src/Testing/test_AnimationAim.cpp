/*
 * src/Testing/test_AnimationAim.cpp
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
#include <cmath>
#include <initializer_list>
#include <limits>
#include <numbers>
#include <optional>
#include <string>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "Animation/AimTurner.hpp"
#include "Animation/LevelHeading.hpp"
#include "Animation/RangedAngle.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::Animation;

/* Something that aims: a turret, its barrel, a camera. */

namespace
{
	using Place = Math::Vector< 3, float >;
	using Rotation = Math::Quaternion< float >;
	using Turner = AimTurner< float >;
	using Settings = AimSettings< float >;
	using Angle = RangedAngle< float >;

	constexpr auto Cycle{1.0F / 60.0F};
	constexpr auto NotANumber{std::numeric_limits< float >::quiet_NaN()};

	Rotation
	about (const Place & axis, float degrees)
	{
		Rotation made;

		return made.fromAngleAxis(Math::Radian(degrees), axis.normalized());
	}

	AngleRange< float >
	between (float least, float most)
	{
		return {.least = Math::Radian(least), .most = Math::Radian(most)};
	}

	/** @brief A direction and the one it must be. */
	struct Heading final
	{
		Place way;
		Place expected;
	};

	void
	expectAlong (const Heading & heading)
	{
		const auto unit = heading.expected.normalized();

		EXPECT_NEAR(heading.way[Math::X], unit[Math::X], 1e-5F);
		EXPECT_NEAR(heading.way[Math::Y], unit[Math::Y], 1e-5F);
		EXPECT_NEAR(heading.way[Math::Z], unit[Math::Z], 1e-5F);
	}

	Turner
	aimer (const Settings & settings)
	{
		Turner made;
		made.setSettings(settings);

		return made;
	}

	/** @brief Follows a direction for some cycles and returns the longest step it made. */
	float
	longestStep (Angle & angle, float degrees, const Angle::Way & way, int cycles)
	{
		auto longest = 0.0F;

		for ( auto cycle = 0; cycle < cycles; ++cycle )
		{
			const auto former = angle.value();

			longest = std::max(longest, std::abs(angle.follow(Math::Radian(degrees), way) - former));
		}

		return longest;
	}
}

TEST(AnimationAim, PointsAtATargetAllRoundWithoutRolling)
{
	const auto rest = about({1.0F, 2.0F, -0.5F}, 65.0F);

	for ( const auto & way : {Place{3.0F, 1.0F, -4.0F}, Place{-2.0F, -1.5F, 0.5F}, Place{0.1F, 0.0F, 6.0F}, Place{-5.0F, 4.0F, 1.0F}} )
	{
		auto turner = aimer({});

		const auto turned = turner.aim(rest, rest * way, Cycle);

		expectAlong({.way = rest.conjugated() * (turned * Place{0.0F, 0.0F, -1.0F}), .expected = way});

		/* Its side stays level, seen from its rest, and its top upward. */
		EXPECT_NEAR((rest.conjugated() * (turned * Place{1.0F, 0.0F, 0.0F}))[Math::Y], 0.0F, 1e-5F);
		EXPECT_GT((rest.conjugated() * (turned * Place{0.0F, 1.0F, 0.0F}))[Math::Y], 0.0F);
		EXPECT_NEAR(turner.miss(), 0.0F, 1e-3F);
		EXPECT_FALSE(turner.isBeyondReach());
	}
}

TEST(AnimationAim, PointsAnyOwnAxis)
{
	/* A model whose barrel is along +X and whose top is -Z. The top is given a little askew. */
	auto turner = aimer({.ahead = {2.0F, 0.0F, 0.0F}, .upward = {0.3F, 0.0F, -1.0F}});

	const auto turned = turner.aim({}, Place{0.0F, 3.0F, -3.0F}, Cycle);

	expectAlong({.way = turned * Place{1.0F, 0.0F, 0.0F}, .expected = {0.0F, 1.0F, -1.0F}});
	EXPECT_LT((turned * Place{0.0F, 0.0F, -1.0F})[Math::Z], 0.0F);
}

TEST(AnimationAim, TurnsToItsLeftAndUpwardOverZero)
{
	auto turner = aimer({});

	static_cast< void >(turner.aim({}, Place{-1.0F, 1.0F, -1.0F}, Cycle));

	EXPECT_NEAR(turner.turn(), Math::Radian(45.0F), 1e-5F);
	EXPECT_NEAR(turner.lift(), Math::arcTangent(1.0F / std::numbers::sqrt2_v< float >), 1e-5F);
}

TEST(AnimationAim, AMountThatOnlyTurnsStaysLevel)
{
	auto mount = aimer({.lift = between(0.0F, 0.0F)});
	auto barrel = aimer({.turn = between(0.0F, 0.0F), .lift = between(-10.0F, 60.0F)});

	const Place way{4.0F, 3.0F, 0.0F};

	const auto ofMount = mount.aim({}, way, Cycle);
	const auto ofBarrel = barrel.aim({}, ofMount.conjugated() * way, Cycle);

	expectAlong({.way = ofMount * Place{0.0F, 0.0F, -1.0F}, .expected = {1.0F, 0.0F, 0.0F}});
	expectAlong({.way = (ofMount * ofBarrel) * Place{0.0F, 0.0F, -1.0F}, .expected = way});

	/* The mount misses by the lift, which is not its job. */
	EXPECT_NEAR(mount.miss(), Math::arcTangent(0.75F), 1e-5F);
	EXPECT_NEAR(barrel.miss(), 0.0F, 1e-3F);
}

TEST(AnimationAim, StopsAtTheEdgeOfWhatItCanReach)
{
	auto turner = aimer({.turn = between(-40.0F, 40.0F), .lift = between(-5.0F, 30.0F)});

	static_cast< void >(turner.aim({}, Place{5.0F, 9.0F, -1.0F}, Cycle));

	EXPECT_FLOAT_EQ(turner.turn(), Math::Radian(-40.0F));
	EXPECT_FLOAT_EQ(turner.lift(), Math::Radian(30.0F));
	EXPECT_TRUE(turner.isBeyondReach());
	EXPECT_GT(turner.miss(), Math::Radian(20.0F));

	static_cast< void >(turner.aim({}, Place{0.0F, 0.0F, -1.0F}, Cycle));

	EXPECT_FALSE(turner.isBeyondReach());
}

TEST(AnimationAim, ATargetStraightAboveKeepsTheLastTurn)
{
	auto turner = aimer({});

	static_cast< void >(turner.aim({}, Place{-1.0F, 1.0F, 0.0F}, Cycle));

	const auto turned = turner.aim({}, Place{0.0F, 7.0F, 0.0F}, Cycle);

	EXPECT_NEAR(turner.turn(), Math::Radian(90.0F), 1e-5F);
	expectAlong({.way = turned * Place{0.0F, 0.0F, -1.0F}, .expected = {0.0F, 1.0F, 0.0F}});
}

TEST(AnimationAim, WithoutATargetItStaysAsItIs)
{
	auto turner = aimer({});

	const auto turned = turner.aim({}, Place{-1.0F, 1.0F, 0.0F}, Cycle);

	for ( const auto & nothing : {std::optional< Place >{}, std::optional< Place >{Place{0.0F, 0.0F, 0.0F}}} )
	{
		const auto kept = turner.aim({}, nothing, Cycle);

		EXPECT_NEAR(std::abs(Rotation::dotProduct(kept, turned)), 1.0F, 1e-6F);
	}
}

TEST(AnimationAim, TurnsAtItsSpeedAndNoFaster)
{
	auto turner = aimer({.turnPace = {.lag = 0.0F, .fastest = Math::Radian(60.0F)}});

	for ( auto cycle = 1; cycle <= 60; ++cycle )
	{
		static_cast< void >(turner.aim({}, Place{-1.0F, 0.0F, 0.0F}, Cycle));
	}

	EXPECT_NEAR(turner.turn(), Math::Radian(60.0F), 1e-4F);

	for ( auto cycle = 1; cycle <= 31; ++cycle )
	{
		static_cast< void >(turner.aim({}, Place{-1.0F, 0.0F, 0.0F}, Cycle));
	}

	/* There, to the bit, without passing it. */
	EXPECT_FLOAT_EQ(turner.turn(), Math::Radian(90.0F));
}

TEST(AnimationAim, KeepsTheHorizonLevel)
{
	const Place up{0.0F, 1.0F, 0.0F};

	auto turner = aimer({});

	for ( const auto roll : {0.0F, 40.0F, 130.0F, 180.0F} )
	{
		const auto rest = turner.levelled(about(up, 30.0F) * about({0.0F, 0.0F, 1.0F}, roll), up);
		const auto turned = turner.aim(rest, Place{2.0F, 1.0F, 5.0F}, Cycle);

		expectAlong({.way = turned * Place{0.0F, 0.0F, -1.0F}, .expected = {2.0F, 1.0F, 5.0F}});
		EXPECT_NEAR((turned * Place{1.0F, 0.0F, 0.0F})[Math::Y], 0.0F, 1e-5F);
		EXPECT_GT((turned * up)[Math::Y], 0.0F);
	}
}

TEST(AnimationAim, RefusesWhatCannotAim)
{
	EXPECT_TRUE(isValid(Settings{}));
	EXPECT_FALSE(isValid(Settings{.ahead = {0.0F, 0.0F, 0.0F}}));
	EXPECT_FALSE(isValid(Settings{.ahead = {0.0F, -3.0F, 0.0F}}));
	EXPECT_FALSE(isValid(Settings{.ahead = {NotANumber, 0.0F, 1.0F}}));
	EXPECT_FALSE(isValid(Settings{.upward = {0.0F, std::numeric_limits< float >::infinity(), 0.0F}}));
}

TEST(AnimationAim, RefusesRangesAndPacesThatMeanNothing)
{
	EXPECT_FALSE(isValid(Settings{.turn = between(20.0F, 10.0F)}));
	EXPECT_FALSE(isValid(Settings{.lift = between(-10.0F, 95.0F)}));
	EXPECT_FALSE(isValid(Settings{.lift = {.least = NotANumber, .most = 1.0F}}));
	EXPECT_FALSE(isValid(Settings{.turnPace = {.lag = -0.1F}}));
	EXPECT_FALSE(isValid(Settings{.liftPace = {.fastest = NotANumber}}));
}

TEST(AnimationAim, AFreeAngleTakesTheShortestWay)
{
	Angle angle;
	angle.reset(Math::Radian(170.0F));

	const auto longest = longestStep(angle, -170.0F, {.range = {}, .pace = {.lag = 0.0F, .fastest = Math::Radian(60.0F)}, .seconds = Cycle}, 21);

	EXPECT_NEAR(angle.value(), Math::Radian(-170.0F), 1e-5F);
	/* The one step where the count of the turns changes. */
	EXPECT_GT(longest, Math::Radian(300.0F));
}

TEST(AnimationAim, ARangeIsNeverCrossedFromTheOutside)
{
	const Angle::Way way{.range = between(-170.0F, 170.0F), .pace = {.lag = 0.0F, .fastest = Math::Radian(600.0F)}, .seconds = Cycle};

	Angle angle;
	angle.reset(Math::Radian(165.0F));

	/* 30 degrees away by the back, which is forbidden: 330 by the front, 10 at most in a cycle. */
	EXPECT_LE(longestStep(angle, -165.0F, way, 32), Math::Radian(10.01F));
	EXPECT_GT(angle.value(), Math::Radian(-165.0F));

	static_cast< void >(longestStep(angle, -165.0F, way, 2));

	EXPECT_FLOAT_EQ(angle.value(), Math::Radian(-165.0F));
}

TEST(AnimationAim, ARangeOfMoreThanATurnUnwinds)
{
	const Angle::Way way{.range = between(-270.0F, 270.0F), .pace = {}, .seconds = Cycle};

	Angle angle;
	angle.reset(Math::Radian(200.0F));

	EXPECT_NEAR(angle.follow(Math::Radian(260.0F), way), Math::Radian(260.0F), 1e-5F);
	EXPECT_NEAR(angle.follow(Math::Radian(280.0F), way), Math::Radian(-80.0F), 1e-5F);
}

TEST(AnimationAim, ATargetRightBehindDoesNotMakeItHesitate)
{
	const Angle::Way way{.range = between(-90.0F, 90.0F), .pace = {}, .seconds = Cycle};

	Angle angle;
	EXPECT_FLOAT_EQ(angle.follow(Math::Radian(178.0F), way), Math::Radian(90.0F));

	for ( const auto degrees : {-178.0F, 179.0F, -176.0F, 178.0F} )
	{
		EXPECT_FLOAT_EQ(angle.follow(Math::Radian(degrees), way), Math::Radian(90.0F));
	}

	/* Clearly on the other side, then back within what it does not mind. */
	EXPECT_FLOAT_EQ(angle.follow(Math::Radian(-170.0F), way), Math::Radian(-90.0F));
	EXPECT_FLOAT_EQ(angle.follow(Math::Radian(178.0F), way), Math::Radian(-90.0F));
	EXPECT_TRUE(angle.isBeyond());
}

TEST(AnimationAim, ANarrowerRangeBringsTheAngleBack)
{
	Angle angle;
	angle.reset(Math::Radian(80.0F));

	/* Not a jump beyond the new end, however slow it goes. */
	EXPECT_LE(angle.follow(Math::Radian(80.0F), {.range = between(-20.0F, 20.0F), .pace = {.lag = 1.0F, .fastest = 0.0F}, .seconds = Cycle}), Math::Radian(20.0F));
}

TEST(AnimationAim, ALevelHeadingLeavesPitchAndRollOut)
{
	const Place up{0.0F, 1.0F, 0.0F};

	LevelHeading< float > heading;

	const auto level = heading.follow(about(up, 25.0F) * about({1.0F, 0.0F, 0.0F}, 50.0F) * about({0.0F, 0.0F, 1.0F}, 70.0F), up);

	expectAlong({.way = level * Place{0.0F, 0.0F, -1.0F}, .expected = about(up, 25.0F) * Place{0.0F, 0.0F, -1.0F}});
	expectAlong({.way = level * up, .expected = up});
}

TEST(AnimationAim, ALevelHeadingIsKeptOnTheNose)
{
	const Place up{0.0F, 1.0F, 0.0F};
	const auto facing = about(up, 25.0F);

	LevelHeading< float > heading;

	/* The first thing it sees is a car on its nose, then on its tail: its top tells the way. */
	for ( const auto pitch : {-90.0F, 90.0F} )
	{
		heading.reset();

		expectAlong({.way = heading.follow(facing * about({1.0F, 0.0F, 0.0F}, pitch), up) * Place{0.0F, 0.0F, -1.0F}, .expected = facing * Place{0.0F, 0.0F, -1.0F}});
	}

	/* It rolls over its nose: the way it was going is kept until it faces somewhere again. */
	static_cast< void >(heading.follow(facing, up));

	expectAlong({.way = heading.follow(facing * about({1.0F, 0.0F, 0.0F}, -95.0F), up) * Place{0.0F, 0.0F, -1.0F}, .expected = facing * Place{0.0F, 0.0F, -1.0F}});
}
