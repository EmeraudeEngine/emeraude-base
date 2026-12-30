/*
 * src/Testing/test_MathRigidMotion.cpp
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
#include <initializer_list>
#include <limits>
#include <numbers>
#include <string>

/* Local inclusions. */
#include "Math/CartesianFrame.hpp"
#include "Math/Quaternion.hpp"
#include "Math/RigidMotion.hpp"
#include "Math/Vector.hpp"

using namespace EmEn::Base::Math;

namespace
{
	using Vec3 = Vector< 3, float >;
	using Frame = CartesianFrame< float >;
	using Travel = RigidTravel< float >;

	constexpr auto Cycle{1.0F / 60.0F};
	constexpr auto HalfTurn{std::numbers::pi_v< float >};

	[[nodiscard]]
	Quaternion< float >
	turnAbout (const Vec3 & axis, float radians)
	{
		Quaternion< float > quaternion;
		quaternion.setFromScaledAxis(axis.normalized() * radians);

		return quaternion;
	}

	void
	expectNear (const Vec3 & vector, const Vec3 & expected, float tolerance)
	{
		EXPECT_NEAR(vector[X], expected[X], tolerance);
		EXPECT_NEAR(vector[Y], expected[Y], tolerance);
		EXPECT_NEAR(vector[Z], expected[Z], tolerance);
	}

	void
	expectSamePlace (const Frame & frame, const Frame & expected, float tolerance)
	{
		expectNear(frame.position(), expected.position(), tolerance);
		expectNear(frame.upwardVector(), expected.upwardVector(), tolerance);
		expectNear(frame.backwardVector(), expected.backwardVector(), tolerance);
		expectNear(frame.scalingFactor(), expected.scalingFactor(), tolerance);
	}
}

TEST(MathRigidMotion, WhatOnlyMovesDoesNotTurn)
{
	const Frame from{Vec3{1.0F, 2.0F, 3.0F}};
	const Frame to{Vec3{1.1F, 2.0F, 2.8F}};

	const auto motion = motionBetween(Travel{.from = from, .to = to}, Vec3{0.0F, 0.5F, 0.0F}, Cycle);

	expectNear(motion.linear, {6.0F, 0.0F, -12.0F}, 1.0e-3F);
	expectNear(motion.angular, {0.0F, 0.0F, 0.0F}, 1.0e-3F);
}

TEST(MathRigidMotion, ASwungSwordHasTheVelocityOfItsCentreOfMass)
{
	/* A sword held at the origin, its centre of mass 0.4 m along +Y, swung about +Z at 10 rad/s: 4 m/s toward -X. */
	const Vec3 centreOfMass{0.0F, 0.4F, 0.0F};
	const auto from = Frame::fromQuaternion({}, turnAbout({0.0F, 0.0F, 1.0F}, -5.0F * Cycle));
	const auto to = Frame::fromQuaternion({}, turnAbout({0.0F, 0.0F, 1.0F}, 5.0F * Cycle));

	const auto motion = motionBetween(Travel{.from = from, .to = to}, centreOfMass, Cycle);

	expectNear(motion.linear, {-4.0F, 0.0F, 0.0F}, 1.0e-2F);
	expectNear(motion.angular, {0.0F, 0.0F, 10.0F}, 1.0e-2F);

	/* Its own origin, the hand, does not move. */
	expectNear(motionBetween(Travel{.from = from, .to = to}, {}, Cycle).linear, {0.0F, 0.0F, 0.0F}, 1.0e-3F);
}

TEST(MathRigidMotion, TheAngularVelocityIsAlongTheWorldAxes)
{
	/* Lying on its side, it turns about the vertical of the world: +Y, whatever its own axes. */
	const auto lying = turnAbout({1.0F, 0.0F, 0.0F}, HalfTurn * 0.5F);
	const auto from = Frame::fromQuaternion({}, lying);
	const auto to = Frame::fromQuaternion({}, turnAbout({0.0F, 1.0F, 0.0F}, 3.0F * Cycle) * lying);

	expectNear(motionBetween(Travel{.from = from, .to = to}, {}, Cycle).angular, {0.0F, 3.0F, 0.0F}, 1.0e-2F);
}

TEST(MathRigidMotion, ItTurnsTheShortestWay)
{
	/* Across the half turn, where the quaternion of a matrix changes sign: a small turn stays a small turn. */
	const auto from = Frame::fromQuaternion({}, turnAbout({0.0F, 1.0F, 0.0F}, HalfTurn - 0.05F));
	const auto to = Frame::fromQuaternion({}, turnAbout({0.0F, 1.0F, 0.0F}, HalfTurn + 0.05F));

	expectNear(motionBetween(Travel{.from = from, .to = to}, {}, 1.0F).angular, {0.0F, 0.1F, 0.0F}, 1.0e-3F);
	expectNear(motionBetween(Travel{.from = to, .to = from}, {}, 1.0F).angular, {0.0F, -0.1F, 0.0F}, 1.0e-3F);
}

TEST(MathRigidMotion, GoingOnReachesThePlaceTheMotionWasMeasuredTo)
{
	const Vec3 centreOfMass{0.1F, 0.4F, -0.2F};
	const auto from = Frame::fromQuaternion({3.0F, 1.0F, -2.0F}, turnAbout({1.0F, 2.0F, 0.5F}, 0.4F), {2.0F, 2.0F, 2.0F});
	const auto to = Frame::fromQuaternion({3.2F, 1.1F, -2.3F}, turnAbout({0.2F, 1.0F, -1.0F}, 0.9F), {2.0F, 2.0F, 2.0F});

	const auto motion = motionBetween(Travel{.from = from, .to = to}, centreOfMass, Cycle);

	expectSamePlace(afterMotion(from, motion, centreOfMass, Cycle), to, 1.0e-4F);

	/* Nothing happens in no time. */
	expectSamePlace(afterMotion(from, motion, centreOfMass, 0.0F), from, 1.0e-5F);
}

TEST(MathRigidMotion, WithoutATimeThereIsNoMotion)
{
	const Frame from{Vec3{1.0F, 2.0F, 3.0F}};
	const Frame to{Vec3{2.0F, 2.0F, 3.0F}};

	for ( const auto seconds : {0.0F, -1.0F, std::numeric_limits< float >::infinity(), std::numeric_limits< float >::quiet_NaN()} )
	{
		const auto motion = motionBetween(Travel{.from = from, .to = to}, {}, seconds);

		EXPECT_EQ(motion.linear.length(), 0.0F);
		EXPECT_EQ(motion.angular.length(), 0.0F);
	}
}
