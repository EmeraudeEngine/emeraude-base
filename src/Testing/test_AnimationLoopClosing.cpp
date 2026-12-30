/*
 * src/Testing/test_AnimationLoopClosing.cpp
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
#include <string>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "Animation/AnimationChannel.hpp"
#include "Animation/AnimationClip.hpp"
#include "Animation/LoopClosing.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"

using namespace EmEn::Base::Animation;

/* A clip that ends away from its start jumps at every turn of a loop: closeLoop() spreads what separates them over the
 * clip. The rest clip that revealed it ended 6 degrees away from its start. */

namespace
{
	using Direction = EmEn::Base::Math::Vector< 3, float >;
	using Rotation = EmEn::Base::Math::Quaternion< float >;

	/** @brief A rotation about the vertical axis. */
	[[nodiscard]]
	Rotation
	turned (float degrees)
	{
		Rotation rotation;
		rotation.fromAngleAxis(EmEn::Base::Math::Radian(degrees), {0.0F, 1.0F, 0.0F});

		return rotation;
	}

	/** @brief The angle between two rotations, in degrees. */
	[[nodiscard]]
	float
	degreesBetween (const Rotation & one, const Rotation & other)
	{
		const auto gap = one * other.conjugated();

		return EmEn::Base::Math::Degree(2.0F * EmEn::Base::Math::arcTangent2(gap.complex().length(), std::abs(gap.real())));
	}

	/** @brief A joint that turns about the vertical axis: a time in seconds, an angle in degrees. */
	[[nodiscard]]
	AnimationChannel< float >
	turningJoint (const std::vector< std::pair< float, float > > & keys)
	{
		AnimationChannel< float > channel;
		channel.targetIndex = 3;
		channel.target = ChannelTarget::Rotation;

		for ( const auto & [time, degrees] : keys )
		{
			channel.quaternionKeyFrames.push_back({.time = time, .value = turned(degrees), .inTangent = {}, .outTangent = {}});
		}

		return channel;
	}

	/** @brief A joint that moves along X. */
	[[nodiscard]]
	AnimationChannel< float >
	movingJoint (const std::vector< std::pair< float, float > > & keys)
	{
		AnimationChannel< float > channel;
		channel.targetIndex = 5;
		channel.target = ChannelTarget::Translation;

		for ( const auto & [time, place] : keys )
		{
			channel.vectorKeyFrames.push_back({.time = time, .value = {place, 1.0F, 0.0F}, .inTangent = {}, .outTangent = {}});
		}

		return channel;
	}

	/** @brief The only channel of a clip once its loop is closed. */
	[[nodiscard]]
	AnimationChannel< float >
	closed (AnimationChannel< float > channel)
	{
		return closeLoop(AnimationClip< float >{"rest", {std::move(channel)}}).channel(0);
	}
}

TEST(AnimationLoopClosing, TheGapIsTheWidestTurnOfTheClip)
{
	const AnimationClip< float > clip{"rest", {turningJoint({{0.0F, 10.0F}, {2.0F, 4.0F}}), movingJoint({{0.0F, 0.0F}, {2.0F, 9.0F}})}};
	const auto gap = loopGapOf(clip);

	EXPECT_NEAR(EmEn::Base::Math::Degree(gap.angle), 6.0F, 1e-3F);
	EXPECT_EQ(gap.targetIndex, 3);

	EXPECT_NEAR(loopGapOf(closeLoop(clip)).angle, 0.0F, 1e-6F);
}

TEST(AnimationLoopClosing, AClipThatIsEmptyOrHoldsAPoseHasNoGap)
{
	EXPECT_EQ(loopGapOf(AnimationClip< float >{}).targetIndex, -1);
	EXPECT_TRUE(closeLoop(AnimationClip< float >{}).empty());

	const AnimationClip< float > pose{"pose", {turningJoint({{0.0F, 30.0F}}), movingJoint({{0.0F, 2.0F}})}};

	EXPECT_EQ(loopGapOf(pose).targetIndex, -1);
	EXPECT_EQ(closeLoop(pose).channel(1).sampleVector(0.0F)[EmEn::Base::Math::X], 2.0F);
	EXPECT_EQ(degreesBetween(closeLoop(pose).channel(0).sampleQuaternion(0.0F), turned(30.0F)), 0.0F);
}

TEST(AnimationLoopClosing, AJointEndsWhereItStartsAndEachInstantTakesItsShare)
{
	const auto keys = std::vector< std::pair< float, float > >{{0.0F, 10.0F}, {0.5F, 30.0F}, {1.0F, 22.0F}, {2.0F, 4.0F}};
	const auto channel = closed(turningJoint(keys));

	/* The gap is of 6 degrees: 0, a quarter, a half, the whole of it. */
	EXPECT_LT(degreesBetween(channel.sampleQuaternion(0.0F), turned(10.0F)), 1e-3F);
	EXPECT_LT(degreesBetween(channel.sampleQuaternion(0.5F), turned(31.5F)), 1e-3F);
	EXPECT_LT(degreesBetween(channel.sampleQuaternion(1.0F), turned(25.0F)), 1e-3F);
	EXPECT_LT(degreesBetween(channel.sampleQuaternion(2.0F), turned(10.0F)), 1e-3F);

	/* The same between two keys as between the ends: 1.2 s is at 60 % of the clip. */
	EXPECT_LT(degreesBetween(channel.sampleQuaternion(1.2F), turned(18.4F + 3.6F)), 1e-2F);
}

TEST(AnimationLoopClosing, AJointThatMovesEndsWhereItStarts)
{
	const auto channel = closed(movingJoint({{0.0F, 1.0F}, {1.0F, 4.0F}, {4.0F, 3.0F}}));

	EXPECT_FLOAT_EQ(channel.sampleVector(0.0F)[EmEn::Base::Math::X], 1.0F);
	EXPECT_FLOAT_EQ(channel.sampleVector(1.0F)[EmEn::Base::Math::X], 3.5F);
	EXPECT_FLOAT_EQ(channel.sampleVector(4.0F)[EmEn::Base::Math::X], 1.0F);
	EXPECT_FLOAT_EQ(channel.sampleVector(1.0F)[EmEn::Base::Math::Y], 1.0F);
}

TEST(AnimationLoopClosing, ATrackThatStartsLaterIsClosedOverItsOwnTime)
{
	const auto channel = closed(movingJoint({{1.0F, 0.0F}, {2.0F, 5.0F}, {3.0F, 2.0F}}));

	EXPECT_FLOAT_EQ(channel.sampleVector(1.0F)[EmEn::Base::Math::X], 0.0F);
	EXPECT_FLOAT_EQ(channel.sampleVector(2.0F)[EmEn::Base::Math::X], 4.0F);
	EXPECT_FLOAT_EQ(channel.sampleVector(3.0F)[EmEn::Base::Math::X], 0.0F);
}

/* The two keys may be given by opposite quaternions, the same rotation: the way back is the short one. */
TEST(AnimationLoopClosing, TheGapGoesByTheShortestWay)
{
	auto open = turningJoint({{0.0F, 5.0F}, {1.0F, 0.0F}, {2.0F, -5.0F}});
	open.quaternionKeyFrames.back().value = -open.quaternionKeyFrames.back().value;

	EXPECT_NEAR(EmEn::Base::Math::Degree(loopGapOf(AnimationClip< float >{"rest", {open}}).angle), 10.0F, 1e-3F);

	const auto channel = closed(std::move(open));

	EXPECT_LT(degreesBetween(channel.sampleQuaternion(1.0F), turned(5.0F)), 1e-3F);
	EXPECT_LT(degreesBetween(channel.sampleQuaternion(2.0F), turned(5.0F)), 1e-3F);
}

TEST(AnimationLoopClosing, ATrackThatJumpsOnPurposeIsLeftAlone)
{
	auto turning = turningJoint({{0.0F, 0.0F}, {1.0F, 90.0F}});
	turning.interpolation = ChannelInterpolation::Step;

	auto moving = movingJoint({{0.0F, 0.0F}, {1.0F, 7.0F}});
	moving.interpolation = ChannelInterpolation::Step;

	const AnimationClip< float > clip{"switch", {turning, moving}};

	EXPECT_EQ(loopGapOf(clip).targetIndex, -1);

	const auto same = closeLoop(clip);

	EXPECT_LT(degreesBetween(same.channel(0).sampleQuaternion(1.0F), turned(90.0F)), 1e-3F);
	EXPECT_FLOAT_EQ(same.channel(1).sampleVector(1.0F)[EmEn::Base::Math::X], 7.0F);
}

/* A cubic track has tangents: they turn and lean with the keys, or the curve would leave them between two keys. */
TEST(AnimationLoopClosing, ACubicTrackKeepsItsCurve)
{
	constexpr auto Lap{2.0F};
	constexpr auto Rate{0.8F};

	/* A joint that turns steadily, by its exact tangents, and one that goes along a parabola. */
	AnimationChannel< float > turning;
	turning.target = ChannelTarget::Rotation;
	turning.interpolation = ChannelInterpolation::CubicSpline;

	AnimationChannel< float > moving;
	moving.interpolation = ChannelInterpolation::CubicSpline;

	for ( const auto time : {0.0F, 0.5F, 1.0F, 1.5F, Lap} )
	{
		Rotation value;
		value.fromAngleAxis(Rate * time, {1.0F, 0.0F, 0.0F});

		const auto tangent = Rotation{Rate * 0.5F, 0.0F, 0.0F, 0.0F} * value;

		turning.quaternionKeyFrames.push_back({.time = time, .value = value, .inTangent = tangent, .outTangent = tangent});
		moving.vectorKeyFrames.push_back({.time = time, .value = {time * time, 0.0F, 0.0F}, .inTangent = {2.0F * time, 0.0F, 0.0F}, .outTangent = {2.0F * time, 0.0F, 0.0F}});
	}

	const auto turningClosed = closed(turning);
	const auto movingClosed = closed(moving);

	for ( const auto time : {0.1F, 0.25F, 0.7F, 1.25F, 1.9F} )
	{
		/* Turned back by as much as it turns: it stands still. */
		EXPECT_LT(degreesBetween(turningClosed.sampleQuaternion(time), Rotation{}), 0.01F) << time;
		EXPECT_NEAR(movingClosed.sampleVector(time)[EmEn::Base::Math::X], (time * time) - (Lap * time), 1e-5F) << time;
	}
}

TEST(AnimationLoopClosing, AKeyThatIsNoNumberIsNotSpread)
{
	auto moving = movingJoint({{0.0F, 0.0F}, {1.0F, 5.0F}, {2.0F, 1.0F}});
	moving.vectorKeyFrames.back().value[EmEn::Base::Math::X] = std::numeric_limits< float >::quiet_NaN();

	auto turning = turningJoint({{0.0F, 0.0F}, {1.0F, 20.0F}, {2.0F, 1.0F}});
	turning.quaternionKeyFrames.back().value = {std::numeric_limits< float >::quiet_NaN(), 0.0F, 0.0F, 1.0F};

	const AnimationClip< float > clip{"broken", {turning, moving}};

	EXPECT_EQ(loopGapOf(clip).targetIndex, -1);

	const auto same = closeLoop(clip);

	/* The key before it, read as it is: a sample at its time already goes toward the broken one. */
	EXPECT_LT(degreesBetween(same.channel(0).quaternionKeyFrames[1].value, turned(20.0F)), 1e-3F);
	EXPECT_EQ(same.channel(1).vectorKeyFrames[1].value[EmEn::Base::Math::X], 5.0F);
}

TEST(AnimationLoopClosing, TheClipKeepsItsNameItsKeysAndItsLength)
{
	const AnimationClip< float > clip{"rest", {turningJoint({{0.0F, 0.0F}, {0.4F, 5.0F}, {3.667F, 6.0F}})}};
	const auto same = closeLoop(clip);

	EXPECT_EQ(same.name(), clip.name());
	EXPECT_EQ(same.duration(), clip.duration());
	EXPECT_EQ(same.channel(0).targetIndex, 3);
	ASSERT_EQ(same.channel(0).keyFrameCount(), 3U);
	EXPECT_EQ(same.channel(0).quaternionKeyFrames[1].time, 0.4F);
}
