/*
 * src/Testing/test_AnimationAngleCopy.cpp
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
#include <cmath>
#include <initializer_list>
#include <limits>
#include <numbers>
#include <optional>
#include <string>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "Animation/AngleCopier.hpp"
#include "Animation/RangedAngle.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/TwistAngle.hpp"
#include "Math/Vector.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::Animation;

/* Something that copies an angle: a gear and the next one, a steering wheel and its wheels. */

namespace
{
	using Place = Math::Vector< 3, float >;
	using Rotation = Math::Quaternion< float >;
	using Copier = AngleCopier< float >;
	using Settings = AngleCopySettings< float >;

	constexpr auto Cycle{1.0F / 60.0F};

	Rotation
	about (const Place & axis, float degrees)
	{
		Rotation made;

		return made.fromAngleAxis(Math::Radian(degrees), axis);
	}

	Copier
	copier (const Settings & settings)
	{
		Copier made;
		made.setSettings(settings);

		return made;
	}

	/** @brief How far apart two directions are, in degrees, whatever their turns. */
	double
	degreesApart (double first, double second)
	{
		return std::abs(std::remainder(first - second, 360.0));
	}
}

TEST(AnimationAngleCopy, ReadsATurnAboutAnAxisWhateverElseItDoes)
{
	for ( const auto degrees : {-179.0F, -90.0F, 0.0F, 15.0F, 120.0F, 179.0F} )
	{
		const auto turned = about({1.0F, 0.0F, 0.0F}, 35.0F) * about({0.0F, 0.0F, 1.0F}, degrees);

		EXPECT_NEAR(Math::Degree(Math::twistAbout(turned, Math::Z)), degrees, 1e-3F);
		/* The other sign of the same orientation. */
		EXPECT_NEAR(Math::Degree(Math::twistAbout(-turned, Math::Z)), degrees, 1e-3F);
	}
}

TEST(AnimationAngleCopy, AGearTurnsTheOtherWay)
{
	auto gear = copier({.sourceAxis = Math::Y, .ratio = -0.5F, .offset = Math::Radian(10.0F)});

	for ( auto degrees = 0; degrees <= 7200; degrees += 20 )
	{
		const auto copied = gear.copy(about({0.0F, 1.0F, 0.0F}, static_cast< float >(degrees)), Cycle);

		ASSERT_LT(degreesApart(static_cast< double >(Math::Degree(copied)), 10.0 - (0.5 * degrees)), 2e-3) << degrees;
	}
}

TEST(AnimationAngleCopy, TenThousandTurnsLoseNothing)
{
	auto gear = copier({.ratio = 0.37F});

	constexpr auto StepsPerTurn{8};
	constexpr auto Turns{10000};

	auto copied = 0.0F;

	for ( auto step = 0; step <= Turns * StepsPerTurn; ++step )
	{
		copied = gear.copy(about({0.0F, 0.0F, 1.0F}, static_cast< float >(step % StepsPerTurn) * 360.0F / static_cast< float >(StepsPerTurn)), Cycle);
	}

	EXPECT_NEAR(gear.total() / (2.0 * std::numbers::pi), Turns, 1e-6);
	EXPECT_LT(degreesApart(static_cast< double >(Math::Degree(copied)), static_cast< double >(0.37F) * 360.0 * Turns), 1e-3);
}

TEST(AnimationAngleCopy, StopsAtItsEnds)
{
	/* A steering wheel of three turns, wheels that turn 40 degrees at most. */
	auto wheel = copier({.ratio = 0.1F, .range = AngleRange< float >{.least = Math::Radian(-40.0F), .most = Math::Radian(40.0F)}});

	auto copied = 0.0F;

	for ( auto degrees = 0; degrees <= 540; degrees += 30 )
	{
		copied = wheel.copy(about({0.0F, 0.0F, 1.0F}, static_cast< float >(degrees)), Cycle);
	}

	EXPECT_FLOAT_EQ(copied, Math::Radian(40.0F));

	/* The turns were counted beyond the end: it leaves it when the steering wheel is back there. */
	for ( auto degrees = 540; degrees >= 300; degrees -= 30 )
	{
		copied = wheel.copy(about({0.0F, 0.0F, 1.0F}, static_cast< float >(degrees)), Cycle);
	}

	EXPECT_NEAR(Math::Degree(copied), 30.0F, 1e-3F);
}

TEST(AnimationAngleCopy, FollowsAtItsPace)
{
	auto needle = copier({.pace = {.lag = 0.0F, .fastest = Math::Radian(30.0F)}});

	EXPECT_EQ(needle.copy({}, Cycle), 0.0F);

	auto copied = 0.0F;

	for ( auto cycle = 0; cycle < 60; ++cycle )
	{
		copied = needle.copy(about({0.0F, 0.0F, 1.0F}, 90.0F), Cycle);
	}

	EXPECT_NEAR(Math::Degree(copied), 30.0F, 1e-2F);
}

TEST(AnimationAngleCopy, RefusesSettingsThatMeanNothing)
{
	constexpr auto NotANumber{std::numeric_limits< float >::quiet_NaN()};

	EXPECT_TRUE(isValid(Settings{}));
	EXPECT_FALSE(isValid(Settings{.sourceAxis = 3}));
	EXPECT_FALSE(isValid(Settings{.ratio = NotANumber}));
	EXPECT_FALSE(isValid(Settings{.offset = std::numeric_limits< float >::infinity()}));
	EXPECT_FALSE(isValid(Settings{.range = AngleRange< float >{.least = 1.0F, .most = 0.0F}}));
	EXPECT_FALSE(isValid(Settings{.pace = {.lag = NotANumber}}));
}
