/*
 * src/Testing/test_AnimationLimb.cpp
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
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "Animation/Joint.hpp"
#include "Animation/JointPose.hpp"
#include "Animation/LimbReach.hpp"
#include "Animation/Skeleton.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::Animation;

/* A leg that folds so that its foot reaches a place (reachWithLimb()). The skeleton is a hip that is turned, moved and scaled, a
 * thigh, a twist bone in the thigh, a shin, a foot and its toe. */

namespace
{
	using Place = Math::Vector< 3, float >;
	using Turn = Math::Quaternion< float >;
	using Pose = std::vector< JointPose< float > >;

	constexpr size_t Hips{0};
	constexpr size_t Thigh{1};
	constexpr size_t Twist{2};
	constexpr size_t Shin{3};
	constexpr size_t Foot{4};
	constexpr size_t Toe{5};

	constexpr auto HipScale{1.1F};
	constexpr auto ThighLength{0.45F * HipScale};
	constexpr auto ShinLength{0.40F * HipScale};

	/* A tenth of a millimetre. */
	constexpr auto Near{0.0001F};

	const Skeleton< float > &
	leg ()
	{
		static const auto skeleton = [] {
			const auto joint = [] (const std::string & name, int32_t parentIndex, const Place & translation) {
				Joint< float > made{};
				made.name = name;
				made.parentIndex = parentIndex;
				made.translation = translation;

				return made;
			};

			return Skeleton< float >{std::vector< Joint< float > >{
				joint("Hips", NoParent, {0.2F, 1.0F, -0.3F}),
				joint("Thigh", 0, {0.1F, -0.05F, 0.0F}),
				joint("ThighTwist", 1, {0.0F, -0.2F, 0.0F}),
				joint("Shin", 2, {0.0F, -0.25F, 0.0F}),
				joint("Foot", 3, {0.0F, -0.40F, 0.0F}),
				joint("Toe", 4, {0.0F, -0.05F, 0.15F})
			}};
		}();

		return skeleton;
	}

	const LimbNames Names{.upper = "Thigh", .middle = "Shin", .end = "Foot"};

	Limb
	limb ()
	{
		const auto found = Limb::find(leg(), Names);

		EXPECT_TRUE(found.has_value());

		return found.value_or(Limb{});
	}

	Turn
	turnOf (float degrees, const Place & axis)
	{
		Turn turn;
		turn.fromAngleAxis(degrees * std::numbers::pi_v< float > / 180.0F, axis.normalized());

		return turn;
	}

	/** The pose of a walk: the hips turned, the thigh forward, the knee folded by that many degrees. */
	Pose
	walking (float kneeDegrees)
	{
		Pose pose(leg().jointCount());
		sampleBindPose(leg(), std::span{pose});

		pose[Hips].rotation = turnOf(35.0F, {0.0F, 1.0F, 0.0F});
		pose[Hips].scale = {HipScale, HipScale, HipScale};
		pose[Thigh].rotation = turnOf(-20.0F, {1.0F, 0.0F, 0.0F});
		pose[Twist].rotation = turnOf(8.0F, {0.0F, 1.0F, 0.0F});
		pose[Shin].rotation = turnOf(kneeDegrees, {1.0F, 0.0F, 0.0F});
		pose[Foot].rotation = turnOf(5.0F, {0.0F, 0.0F, 1.0F});

		return pose;
	}

	JointPose< float >
	inCharacter (const Pose & pose, size_t index)
	{
		return jointInCharacter(leg(), std::span< const JointPose< float > >{pose}, index);
	}

	Place
	placeOf (const Pose & pose, size_t index)
	{
		return inCharacter(pose, index).translation;
	}

	/** The target that asks nothing: where the foot of a pose already is. */
	LimbTarget< float >
	targetOf (const Pose & pose)
	{
		const auto foot = inCharacter(pose, Foot);

		return {.position = foot.translation, .rotation = foot.rotation, .bend = {0.0F, 0.0F, 1.0F}};
	}

	void
	reach (Pose & pose, const LimbTarget< float > & target)
	{
		reachWithLimb(leg(), std::span{pose}, limb(), target);
	}

	/** How far two orientations are from each other, in degrees. */
	float
	degreesBetween (const Turn & first, const Turn & second)
	{
		const auto cosine = std::abs(Turn::dotProduct(first, second));

		return 2.0F * Math::arcCosine(std::min(cosine, 1.0F)) * 180.0F / std::numbers::pi_v< float >;
	}
}

TEST(AnimationLimb, FindsALimbByItsJoints)
{
	const auto found = Limb::find(leg(), Names);

	ASSERT_TRUE(found.has_value());

	/* NOTE: ASSERT_TRUE() above is not seen by the analysers. */
	const auto joints = found.value_or(Limb{});

	EXPECT_EQ(joints.upper, Thigh);
	EXPECT_EQ(joints.middle, Shin);
	EXPECT_EQ(joints.end, Foot);
}

TEST(AnimationLimb, RefusesJointsThatAreNotALimb)
{
	EXPECT_FALSE(Limb::find(leg(), {.upper = "Thigh", .middle = "Shin", .end = "Hand"}).has_value());
	EXPECT_FALSE(Limb::find(leg(), {.upper = "Shin", .middle = "Thigh", .end = "Foot"}).has_value());
	EXPECT_FALSE(Limb::find(leg(), {.upper = "Thigh", .middle = "Foot", .end = "Shin"}).has_value());
	EXPECT_FALSE(Limb::find(leg(), {.upper = "Thigh", .middle = "Thigh", .end = "Foot"}).has_value());
	EXPECT_FALSE(Limb::find(leg(), {.upper = "Thigh", .middle = "Foot", .end = "Foot"}).has_value());
	EXPECT_FALSE(Limb::find(Skeleton< float >{}, Names).has_value());
}

TEST(AnimationLimb, TheFootReachesItsPlace)
{
	for ( const auto & offset : {Place{0.1F, 0.0F, 0.0F}, Place{0.0F, 0.12F, 0.05F}, Place{-0.2F, 0.05F, 0.1F}, Place{0.05F, 0.02F, -0.3F}} )
	{
		auto pose = walking(40.0F);
		auto target = targetOf(pose);
		target.position += offset;

		reach(pose, target);

		EXPECT_LT((placeOf(pose, Foot) - target.position).length(), Near);
	}
}

TEST(AnimationLimb, TheBonesKeepTheirLength)
{
	auto pose = walking(40.0F);
	auto target = targetOf(pose);
	target.position += Place{-0.15F, 0.1F, 0.1F};

	reach(pose, target);

	EXPECT_NEAR((placeOf(pose, Shin) - placeOf(pose, Thigh)).length(), ThighLength, Near);
	EXPECT_NEAR((placeOf(pose, Foot) - placeOf(pose, Shin)).length(), ShinLength, Near);
}

TEST(AnimationLimb, TheFootTakesItsOrientation)
{
	auto pose = walking(40.0F);
	auto target = targetOf(pose);
	target.position += Place{0.1F, 0.05F, 0.0F};
	target.rotation = turnOf(70.0F, {0.2F, 1.0F, 0.1F});

	reach(pose, target);

	EXPECT_LT(degreesBetween(inCharacter(pose, Foot).rotation, target.rotation), 0.1F);
}

TEST(AnimationLimb, OnlyTheThreeJointsTurn)
{
	const auto before = walking(40.0F);
	auto pose = before;
	auto target = targetOf(pose);
	target.position += Place{0.1F, 0.05F, 0.0F};

	reach(pose, target);

	for ( size_t index = 0; index < pose.size(); ++index )
	{
		EXPECT_EQ(pose[index].translation, before[index].translation);
		EXPECT_EQ(pose[index].scale, before[index].scale);

		if ( index == Hips || index == Twist || index == Toe )
		{
			EXPECT_EQ(pose[index].rotation, before[index].rotation);
		}
	}
}

TEST(AnimationLimb, AFootAlreadyThereChangesNothing)
{
	const auto before = walking(40.0F);
	auto pose = before;

	reach(pose, targetOf(pose));

	for ( const auto index : {Thigh, Shin, Foot} )
	{
		EXPECT_LT(degreesBetween(pose[index].rotation, before[index].rotation), 0.1F);
	}
}

/* A step of a millimetre is a rotation of a twentieth of a degree: a solver that gives up under a threshold jumps there. */
TEST(AnimationLimb, FollowsTheSmallestMove)
{
	for ( const auto millimetres : {0.5F, 1.0F, 2.0F, 4.0F} )
	{
		auto pose = walking(40.0F);
		auto target = targetOf(pose);
		target.position[Math::X] += millimetres * 0.001F;

		reach(pose, target);

		EXPECT_LT((placeOf(pose, Foot) - target.position).length(), Near * 0.1F);
	}
}

TEST(AnimationLimb, TheKneeKeepsItsSide)
{
	auto pose = walking(40.0F);
	const auto kneeSide = [&pose] {
		const auto thigh = placeOf(pose, Thigh);
		const auto way = (placeOf(pose, Foot) - thigh).normalized();
		const auto knee = placeOf(pose, Shin) - thigh;

		return (knee - (way * Place::dotProduct(knee, way))).normalized();
	};

	const auto before = kneeSide();
	auto target = targetOf(pose);
	target.position += Place{0.0F, 0.15F, 0.0F};
	/* The pose tells where the knee is: what it is told does not count. */
	target.bend = {0.0F, 0.0F, -1.0F};

	reach(pose, target);

	EXPECT_GT(Place::dotProduct(before, kneeSide()), 0.95F);
}

TEST(AnimationLimb, AStraightLegBendsWhereItIsTold)
{
	for ( const auto & bend : {Place{0.0F, 0.0F, 1.0F}, Place{1.0F, 0.0F, 0.0F}, Place{0.0F, 0.0F, -2.0F}} )
	{
		auto pose = walking(0.0F);
		pose[Twist].rotation = Turn{};
		auto target = targetOf(pose);
		target.position = placeOf(pose, Thigh) + Place{0.0F, -0.7F, 0.0F};
		target.bend = bend;

		reach(pose, target);

		EXPECT_LT((placeOf(pose, Foot) - target.position).length(), Near);
		EXPECT_GT(Place::dotProduct(placeOf(pose, Shin) - placeOf(pose, Thigh), bend.normalized()), 0.2F);
	}
}

TEST(AnimationLimb, AFarTargetIsPointedAtByAnAlmostStraightLeg)
{
	auto pose = walking(40.0F);
	auto target = targetOf(pose);
	target.position = placeOf(pose, Thigh) + Place{0.5F, -2.0F, 0.3F};

	reach(pose, target);

	const auto wanted = target.position - placeOf(pose, Thigh);
	const auto got = placeOf(pose, Foot) - placeOf(pose, Thigh);

	EXPECT_NEAR(got.length(), (ThighLength + ShinLength) * 0.999F, Near);
	EXPECT_GT(Place::dotProduct(wanted.normalized(), got.normalized()), 0.9999F);
}

TEST(AnimationLimb, ATargetInsideTheHipIsApproached)
{
	auto pose = walking(40.0F);
	auto target = targetOf(pose);
	target.position = placeOf(pose, Thigh) + Place{0.0F, -0.01F, 0.0F};

	reach(pose, target);

	EXPECT_NEAR((placeOf(pose, Foot) - placeOf(pose, Thigh)).length(), ThighLength - ShinLength, Near);
}

/* What has no solution leaves a pose that can still be drawn: no value that is not a number. */
TEST(AnimationLimb, ATargetOnTheHipLeavesAPose)
{
	auto pose = walking(40.0F);
	auto target = targetOf(pose);
	target.position = placeOf(pose, Thigh);

	reach(pose, target);

	for ( size_t index = 0; index < pose.size(); ++index )
	{
		EXPECT_TRUE(std::isfinite(placeOf(pose, index).length()));
		EXPECT_NEAR(pose[index].rotation.length(), 1.0F, 0.001F);
	}
}

/* The foot goes round and out of reach and back: the knee never jumps from a frame to the next. */
TEST(AnimationLimb, NothingJumpsAlongAWay)
{
	constexpr size_t StepCount{2000};

	auto previous = Place{};
	auto largest = 0.0F;

	for ( size_t step = 0; step <= StepCount; ++step )
	{
		const auto angle = static_cast< float >(step) * 2.0F * std::numbers::pi_v< float > / static_cast< float >(StepCount);
		auto pose = walking(40.0F);
		auto target = targetOf(pose);
		target.position += Place{0.35F * Math::sine(angle), 0.1F * (1.0F - Math::cosine(angle)), 0.45F * Math::cosine(angle)};

		reach(pose, target);

		const auto knee = placeOf(pose, Shin);

		if ( step > 0 )
		{
			largest = std::max(largest, (knee - previous).length());
		}

		previous = knee;
	}

	/* The target itself moves by a millimetre and a half at each step. */
	EXPECT_LT(largest, 0.02F);
}
