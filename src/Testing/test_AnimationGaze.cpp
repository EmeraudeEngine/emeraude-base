/*
 * src/Testing/test_AnimationGaze.cpp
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
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <limits>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "Animation/GazeTurner.hpp"
#include "Animation/Joint.hpp"
#include "Animation/JointPose.hpp"
#include "Animation/LimbReach.hpp"
#include "Animation/Skeleton.hpp"
#include "Animation/SkeletonRig.hpp"
#include "Animation/TwistAngle.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::Animation;

/* A character that looks at something: a back of two joints, a neck, a head, whose axes are not those of the character. */

namespace
{
	using Place = Math::Vector< 3, float >;
	using Turn = Math::Quaternion< float >;
	using Pose = std::vector< JointPose< float > >;
	using Turner = GazeTurner< float >;
	using Rig = SkeletonRig< float >;

	constexpr size_t Hips{0};
	constexpr size_t Spine{1};
	constexpr size_t Chest{2};
	constexpr size_t Neck{3};
	constexpr size_t Head{4};
	constexpr size_t LeftArm{5};
	constexpr size_t LeftThigh{6};

	constexpr auto Cycle{1.0F / 60.0F};
	constexpr auto HeadHeight{1.6F};
	/** The sum of the joints below. */
	constexpr auto MostTurn{90.0F};
	constexpr auto MostTilt{50.0F};

	Turn
	about (const Place & axis, float degrees)
	{
		Turn made;

		return made.fromAngleAxis(Math::Radian(degrees), axis);
	}

	Turn
	aroundUp (float degrees)
	{
		return about({0.0F, 1.0F, 0.0F}, degrees);
	}

	const Skeleton< float > &
	body ()
	{
		static const auto skeleton = [] {
			const auto joint = [] (const std::string & name, int32_t parentIndex, const Place & translation, const Turn & rotation = {}) {
				Joint< float > made{};
				made.name = name;
				made.parentIndex = parentIndex;
				made.translation = translation;
				made.rotation = rotation;

				return made;
			};

			/* The axes of the back, then of the head, are turned as an exporter may leave them. */
			const auto rolled = about(Place{1.0F, 1.0F, 0.0F}.normalized(), 100.0F);
			const auto nod = about({0.0F, 0.0F, 1.0F}, -35.0F);
			const auto straight = rolled.conjugated();

			return Skeleton< float >{std::vector< Joint< float > >{
				joint("Hips", NoParent, {0.0F, 1.0F, 0.0F}),
				joint("Spine", 0, {0.0F, 0.1F, 0.0F}, rolled),
				joint("Chest", 1, straight * Place{0.0F, 0.2F, 0.0F}),
				joint("Neck", 2, straight * Place{0.0F, 0.2F, 0.0F}),
				joint("Head", 3, straight * Place{0.0F, 0.1F, 0.0F}, nod),
				joint("LeftArm", 2, straight * Place{0.2F, 0.15F, 0.0F}),
				joint("LeftThigh", 0, {0.1F, 0.0F, 0.0F}),
				joint("LeftShin", 6, {0.0F, -0.45F, 0.0F}),
				joint("LeftFoot", 7, {0.0F, -0.45F, 0.0F}),
				joint("RightThigh", 0, {-0.1F, 0.0F, 0.0F}),
				joint("RightShin", 9, {0.0F, -0.45F, 0.0F}),
				joint("RightFoot", 10, {0.0F, -0.45F, 0.0F})
			}};
		}();

		return skeleton;
	}

	SkeletonDescription
	description (std::vector< GazeDescription > gaze)
	{
		return {
			.pelvis = "Hips",
			.legs = {
				{.joints = {.upper = "LeftThigh", .middle = "LeftShin", .end = "LeftFoot"}, .toe = {}, .side = BodySide::Left},
				{.joints = {.upper = "RightThigh", .middle = "RightShin", .end = "RightFoot"}, .toe = {}, .side = BodySide::Right}
			},
			.gaze = std::move(gaze),
			.arms = {}
		};
	}

	const std::vector< GazeDescription > &
	fourJoints ()
	{
		static const std::vector< GazeDescription > joints{
			{.joint = "Spine", .turn = 5.0F, .tilt = 4.0F},
			{.joint = "Chest", .turn = 10.0F, .tilt = 6.0F},
			{.joint = "Neck", .turn = 25.0F, .tilt = 15.0F},
			{.joint = "Head", .turn = 50.0F, .tilt = 25.0F}
		};

		return joints;
	}

	const Rig &
	rig ()
	{
		static const auto built = [] {
			std::string fault;
			const auto made = Rig::build(body(), description(fourJoints()), fault);

			if ( !made.has_value() )
			{
				ADD_FAILURE() << fault;

				std::abort();
			}

			return *made;
		}();

		return built;
	}

	std::string
	faultOf (std::vector< GazeDescription > gaze)
	{
		std::string fault;

		return Rig::build(body(), description(std::move(gaze)), fault).has_value() ? std::string{} : fault;
	}

	Pose
	resting ()
	{
		Pose pose(body().jointCount());
		sampleBindPose(body(), std::span{pose});

		return pose;
	}

	JointPose< float >
	jointOf (const Pose & pose, size_t index)
	{
		return jointInCharacter(body(), std::span< const JointPose< float > >{pose}, index);
	}

	JointPose< float >
	facing (float degrees, const Place & place = {}, float scale = 1.0F)
	{
		return {.translation = place, .rotation = aroundUp(degrees), .scale = {scale, scale, scale}};
	}

	Place
	toWorld (const Place & place, const JointPose< float > & character)
	{
		return (character.rotation * (place * character.scale)) + character.translation;
	}

	/** Where the head looks, in the world. */
	Place
	gazeOf (const Pose & pose, const JointPose< float > & character)
	{
		return character.rotation * (jointOf(pose, Head).rotation.normalized() * rig().gaze().ahead);
	}

	float
	degreesBetween (const Place & first, const Place & second)
	{
		const auto cosine = Place::dotProduct(first.normalized(), second.normalized());

		return Math::Degree(Math::arcTangent2(Place::crossProduct(first.normalized(), second.normalized()).length(), cosine));
	}

	/** How far from the target the head looks, in degrees. */
	float
	missOf (const Pose & pose, const JointPose< float > & character, const Place & target)
	{
		return degreesBetween(gazeOf(pose, character), target - toWorld(jointOf(pose, Head).translation, character));
	}

	/** A place seen from the head of a character that stands at the origin and faces +Z. */
	Place
	seenAt (float turn, float tilt, float distance = 3.0F)
	{
		const auto level = Math::cosine(Math::Radian(tilt)) * distance;

		return {level * Math::sine(Math::Radian(turn)), HeadHeight + (distance * Math::sine(Math::Radian(tilt))), level * Math::cosine(Math::Radian(turn))};
	}

	Pose
	cycle (Turner & turner, Pose pose, const JointPose< float > & character, const std::optional< Place > & target)
	{
		turner.turn(body(), rig(), pose, character, {.place = target}, Cycle);

		return pose;
	}

	/** The pose after two seconds of the same. */
	Pose
	settled (Turner & turner, const Pose & pose, const JointPose< float > & character, const std::optional< Place > & target)
	{
		Pose turned;

		for ( auto count = 0; count < 120; ++count )
		{
			turned = cycle(turner, pose, character, target);
		}

		return turned;
	}

	bool
	isSame (const Pose & first, const Pose & second)
	{
		return std::ranges::equal(first, second, [] (const auto & a, const auto & b) {
			return a.translation == b.translation && a.scale == b.scale && Turn::dotProduct(a.rotation, b.rotation) == Turn::dotProduct(b.rotation, b.rotation) && (a.rotation.conjugated() * b.rotation).complex().length() < 1e-6F;
		});
	}
}

TEST(AnimationGaze, looksAtTheTarget)
{
	const auto character = facing(30.0F, {4.0F, 0.5F, -2.0F}, 1.2F);
	auto worst = 0.0F;

	for ( const auto turn : {-85.0F, -40.0F, 0.0F, 15.0F, 60.0F, 88.0F} )
	{
		for ( const auto tilt : {-45.0F, -10.0F, 0.0F, 20.0F, 48.0F} )
		{
			Turner turner;
			const auto target = toWorld(seenAt(turn, tilt, 2.0F), character);

			/* NOTE: A target is first watched well within reach. */
			static_cast< void >(settled(turner, resting(), character, toWorld(seenAt(0.0F, 0.0F), character)));

			const auto pose = settled(turner, resting(), character, target);

			EXPECT_TRUE(turner.isWatching());
			EXPECT_NEAR(turner.weight(), 1.0F, 1e-3F);

			worst = std::max(worst, missOf(pose, character, target));
		}
	}

	RecordProperty("worstMiss", std::to_string(worst));

	/* At 2 m, 45 degrees up: the back that leans moves the head a little from where the way was read. */
	EXPECT_LT(worst, 2.5F);
}

TEST(AnimationGaze, staysLevel)
{
	const auto character = facing(0.0F);
	Turner turner;
	const auto pose = settled(turner, resting(), character, seenAt(70.0F, 40.0F));

	/* The left of the head, as it was in the bind pose: a head that looks aside and up does not lean on a shoulder. */
	const auto left = jointOf(resting(), Head).rotation.normalized().conjugated() * Place{1.0F, 0.0F, 0.0F};

	EXPECT_NEAR((jointOf(pose, Head).rotation.normalized() * left)[Math::Y], 0.0F, 1e-3F);
}

TEST(AnimationGaze, everyJointTakesItsShare)
{
	const auto character = facing(0.0F);
	Turner turner;

	static_cast< void >(settled(turner, resting(), character, seenAt(0.0F, 0.0F, 50.0F)));

	const auto pose = settled(turner, resting(), character, seenAt(MostTurn, 0.0F, 50.0F));
	const auto rest = resting();

	struct Turned
	{
		size_t joint;
		float degrees;
		float tolerance;
	};

	/* Limits of 5, 10, 25 and 50 degrees, one on the other. An arm goes with the chest it hangs from, the legs do not move. */
	for ( const auto & [joint, degrees, tolerance] : std::vector< Turned >{
		{.joint = Spine, .degrees = 5.0F, .tolerance = 0.2F},
		{.joint = Chest, .degrees = 15.0F, .tolerance = 0.2F},
		{.joint = Neck, .degrees = 40.0F, .tolerance = 0.2F},
		{.joint = Head, .degrees = 90.0F, .tolerance = 0.2F},
		{.joint = LeftArm, .degrees = 15.0F, .tolerance = 0.2F},
		{.joint = LeftThigh, .degrees = 0.0F, .tolerance = 0.0F},
		{.joint = Hips, .degrees = 0.0F, .tolerance = 0.0F}
	} )
	{
		const auto change = jointOf(pose, joint).rotation.normalized() * jointOf(rest, joint).rotation.normalized().conjugated();

		EXPECT_NEAR(degreesBetween({0.0F, 0.0F, 1.0F}, change * Place{0.0F, 0.0F, 1.0F}), degrees, tolerance) << "joint " << joint;
	}
}

TEST(AnimationGaze, stopsAtTheLimitThenGivesUp)
{
	const auto character = facing(0.0F);
	Turner turner;
	/* A little out of reach: the head waits at its limit. */
	const auto waiting = settled(turner, resting(), character, seenAt(MostTurn + 15.0F, 0.0F, 50.0F));

	EXPECT_FALSE(turner.isWatching()) << "a target that was never watched must come well within reach";
	EXPECT_TRUE(isSame(waiting, resting()));

	static_cast< void >(settled(turner, resting(), character, seenAt(60.0F, 0.0F, 50.0F)));

	const auto atLimit = settled(turner, resting(), character, seenAt(MostTurn + 15.0F, 0.0F, 50.0F));

	EXPECT_TRUE(turner.isWatching());
	EXPECT_NEAR(degreesBetween(gazeOf(atLimit, character), {0.0F, 0.0F, 1.0F}), MostTurn, 0.5F);

	const auto givenUp = settled(turner, resting(), character, seenAt(MostTurn + 25.0F, 0.0F, 50.0F));

	EXPECT_FALSE(turner.isWatching());
	EXPECT_TRUE(isSame(givenUp, resting()));
}

TEST(AnimationGaze, tooHighIsGivenUpAsWell)
{
	const auto character = facing(0.0F);
	Turner turner;

	static_cast< void >(settled(turner, resting(), character, seenAt(0.0F, 30.0F)));
	EXPECT_TRUE(turner.isWatching());

	const auto pose = settled(turner, resting(), character, seenAt(0.0F, MostTilt + 25.0F));

	EXPECT_FALSE(turner.isWatching());
	EXPECT_TRUE(isSame(pose, resting()));
}

TEST(AnimationGaze, aTargetRoundTheBackNeverThrowsTheHead)
{
	const auto character = facing(0.0F);
	Turner turner;
	auto former = gazeOf(resting(), character);
	auto fastest = 0.0F;
	auto sides = 0;
	auto formerSide = 0.0F;

	/* Twice round the character, in three seconds each. */
	for ( auto count = 0; count < 360; ++count )
	{
		const auto pose = cycle(turner, resting(), character, seenAt(static_cast< float >(count) * 2.0F, 0.0F));
		const auto way = gazeOf(pose, character);

		if ( count > 0 )
		{
			fastest = std::max(fastest, degreesBetween(way, former) / Cycle);
		}

		if ( way[Math::X] * formerSide < 0.0F )
		{
			++sides;
		}

		former = way;
		formerSide = way[Math::X];
	}

	RecordProperty("fastest", std::to_string(fastest));

	/* The target itself goes round at 120 degrees per second. */
	EXPECT_LT(fastest, 420.0F);
	/* Left, right, left, right: the head changes side once a time round behind, once in front. */
	EXPECT_LE(sides, 3);
}

TEST(AnimationGaze, aTargetAtTheLimitDoesNotMakeItHesitate)
{
	const auto character = facing(0.0F);
	Turner turner;
	auto changes = 0;
	auto wasWatching = false;

	for ( auto count = 0; count < 600; ++count )
	{
		const auto sway = 8.0F * Math::sine(static_cast< float >(count) * 0.3F);

		static_cast< void >(cycle(turner, resting(), character, seenAt(MostTurn + sway, 0.0F)));

		if ( turner.isWatching() != wasWatching )
		{
			wasWatching = turner.isWatching();
			++changes;
		}
	}

	EXPECT_LE(changes, 1);
}

TEST(AnimationGaze, aNewTargetDoesNotJerkTheHead)
{
	const auto character = facing(0.0F);
	Turner turner;

	auto former = gazeOf(settled(turner, resting(), character, seenAt(-50.0F, 0.0F)), character);
	auto formerSpeed = 0.0F;
	auto fastest = 0.0F;
	auto sharpest = 0.0F;
	Pose pose;

	for ( auto count = 0; count < 60; ++count )
	{
		pose = cycle(turner, resting(), character, seenAt(50.0F, 10.0F));

		const auto way = gazeOf(pose, character);
		const auto speed = degreesBetween(way, former) / Cycle;

		fastest = std::max(fastest, speed);
		sharpest = std::max(sharpest, std::abs(speed - formerSpeed));
		former = way;
		formerSpeed = speed;
	}

	RecordProperty("fastest", std::to_string(fastest));
	RecordProperty("sharpest", std::to_string(sharpest));

	EXPECT_LT(missOf(pose, character, seenAt(50.0F, 10.0F)), 1.0F);
	EXPECT_LT(fastest, 450.0F);
	/* From one cycle to the next: less than half of the full speed. */
	EXPECT_LT(sharpest, 0.5F * fastest);
}

TEST(AnimationGaze, theEyesStayOnATargetThatMoves)
{
	const auto character = facing(0.0F);
	Turner turner;
	auto worst = 0.0F;

	/* Someone who runs across, 3 m ahead, at 5 m/s. */
	for ( auto count = 0; count < 96; ++count )
	{
		const auto target = Place{-4.0F + (5.0F * Cycle * static_cast< float >(count)), HeadHeight, 3.0F};
		const auto pose = cycle(turner, resting(), character, target);

		if ( count > 40 )
		{
			worst = std::max(worst, missOf(pose, character, target));
		}
	}

	RecordProperty("worstMiss", std::to_string(worst));

	EXPECT_LT(worst, 3.0F);
}

TEST(AnimationGaze, aTorsoThatTwistsLeavesTheEyesOnTheTarget)
{
	const auto character = facing(0.0F);
	const auto target = seenAt(20.0F, 5.0F);
	Turner turner;

	static_cast< void >(settled(turner, resting(), character, target));

	auto worst = 0.0F;

	/* The hips and the chest of a blow: 60 degrees there and back in half a second. */
	for ( auto count = 0; count < 30; ++count )
	{
		const auto twist = 60.0F * Math::sine(static_cast< float >(count) / 30.0F * std::numbers::pi_v< float >);
		auto pose = resting();

		pose[Hips].rotation = aroundUp(twist * 0.4F);
		pose[Chest].rotation = pose[Spine].rotation.conjugated() * aroundUp(twist * 0.6F) * pose[Spine].rotation;

		worst = std::max(worst, missOf(cycle(turner, pose, character, target), character, target));
	}

	RecordProperty("worstMiss", std::to_string(worst));

	EXPECT_LT(worst, 1.5F);
}

TEST(AnimationGaze, hipsTurnedAwayLeaveTheHeadOnTheSideOfTheTarget)
{
	const auto character = facing(0.0F);

	/* A rest that looks around turns the hips by 92 degrees: a target 70 degrees to the other side is 162 degrees from them. */
	for ( const auto side : {1.0F, -1.0F} )
	{
		for ( const auto twist : {0.0F, 20.0F, 45.0F, 70.0F, 92.0F, 110.0F} )
		{
			Turner turner;
			auto pose = resting();
			pose[Hips].rotation = aroundUp(-twist * side);

			const auto turned = settled(turner, pose, character, seenAt(70.0F * side, 0.0F));
			const auto way = gazeOf(turned, character);
			const auto degrees = Math::Degree(Math::arcTangent2(way[Math::X], way[Math::Z]));

			EXPECT_TRUE(turner.isWatching());
			EXPECT_NEAR(degrees * side, std::min(70.0F, MostTurn - twist), 0.5F) << "hips at " << -twist * side;
		}
	}
}

TEST(AnimationGaze, hipsThatGoRoundNeverThrowTheHead)
{
	const auto character = facing(0.0F);
	const auto target = seenAt(30.0F, 5.0F);

	/* A pirouette, then a somersault: a whole turn in one second. */
	for ( const auto & axis : {Place{0.0F, 1.0F, 0.0F}, Place{1.0F, 0.0F, 0.0F}} )
	{
		Turner turner;
		auto before = gazeOf(settled(turner, resting(), character, target), character);
		auto worst = 0.0F;

		for ( auto count = 1; count <= 90; ++count )
		{
			auto pose = resting();
			pose[Hips].rotation = about(axis, 6.0F * static_cast< float >(std::min(count, 60)));

			const auto now = gazeOf(cycle(turner, pose, character, target), character);

			worst = std::max(worst, degreesBetween(before, now));
			before = now;
		}

		RecordProperty("worstTurn", std::to_string(worst));

		/* 6 are those of the hips; the head leaves its limit for the clip, and comes back, in 30 degrees of theirs. */
		EXPECT_LT(worst, 45.0F);
	}
}

TEST(AnimationGaze, aCharacterThatTurnsKeepsItsEyesOnTheTarget)
{
	const auto target = Place{0.0F, HeadHeight, 5.0F};
	Turner turner;

	static_cast< void >(settled(turner, resting(), facing(-70.0F), target));

	auto worst = 0.0F;

	/* 180 degrees per second. */
	for ( auto count = 0; count < 46; ++count )
	{
		const auto character = facing(-70.0F + (3.0F * static_cast< float >(count)));

		worst = std::max(worst, missOf(cycle(turner, resting(), character, target), character, target));
	}

	RecordProperty("worstMiss", std::to_string(worst));

	EXPECT_LT(worst, 1.5F);
}

TEST(AnimationGaze, aClipThatGoesFurtherIsLeftAtThat)
{
	const auto character = facing(0.0F);
	auto pose = resting();

	/* A head the clip turns by 120 degrees, over the shoulder. */
	pose[Neck].rotation = pose[Spine].rotation.conjugated() * aroundUp(120.0F) * pose[Spine].rotation;

	const auto ofClip = gazeOf(pose, character);
	Turner turner;

	/* Asked to look 89 degrees to that side: it comes back. Never pushed to the other limit, never beyond. */
	const auto same = settled(turner, pose, character, seenAt(75.0F, 0.0F, 50.0F));

	EXPECT_NEAR(degreesBetween(ofClip, {0.0F, 0.0F, 1.0F}), 120.0F, 0.1F);
	EXPECT_LT(missOf(same, character, seenAt(75.0F, 0.0F, 50.0F)), 0.5F);

	/* Kept at the limit of the clip while the target is a little beyond the joints' own. */
	static_cast< void >(settled(turner, pose, character, seenAt(75.0F, 0.0F, 50.0F)));

	const auto beyond = settled(turner, pose, character, seenAt(105.0F, 0.0F, 50.0F));

	EXPECT_TRUE(turner.isWatching());
	EXPECT_LT(missOf(beyond, character, seenAt(105.0F, 0.0F, 50.0F)), 0.5F);
}

TEST(AnimationGaze, withoutATargetThePoseIsLeftAlone)
{
	const auto character = facing(12.0F);
	Turner turner;

	EXPECT_TRUE(isSame(cycle(turner, resting(), character, std::nullopt), resting()));

	static_cast< void >(settled(turner, resting(), character, toWorld(seenAt(60.0F, 10.0F), character)));

	/* It goes back without a jump, then nothing is left of it. */
	auto former = gazeOf(cycle(turner, resting(), character, toWorld(seenAt(60.0F, 10.0F), character)), character);
	auto fastest = 0.0F;
	Pose pose;

	for ( auto count = 0; count < 120; ++count )
	{
		pose = cycle(turner, resting(), character, std::nullopt);

		const auto way = gazeOf(pose, character);

		fastest = std::max(fastest, degreesBetween(way, former) / Cycle);
		former = way;
	}

	RecordProperty("fastest", std::to_string(fastest));

	EXPECT_TRUE(isSame(pose, resting()));
	EXPECT_EQ(turner.weight(), 0.0F);
	EXPECT_LT(fastest, 250.0F);
}

TEST(AnimationGaze, aBlowTakesTheHeadAwayFaster)
{
	const auto character = facing(0.0F);
	const auto target = seenAt(60.0F, 0.0F);
	const auto leftAfter = [&character, &target] (float fade) {
		Turner turner;

		static_cast< void >(settled(turner, resting(), character, target));

		auto pose = resting();

		for ( auto count = 0; count < 9; ++count )
		{
			pose = resting();
			turner.turn(body(), rig(), pose, character, {.place = std::nullopt, .fade = fade}, Cycle);
		}

		return degreesBetween(gazeOf(pose, character), {0.0F, 0.0F, 1.0F});
	};

	EXPECT_LT(leftAfter(0.1F), 15.0F);
	EXPECT_GT(leftAfter(0.25F), 30.0F);
}

TEST(AnimationGaze, aTargetInTheHeadIsNone)
{
	const auto character = facing(0.0F);
	Turner turner;

	EXPECT_TRUE(isSame(settled(turner, resting(), character, jointOf(resting(), Head).translation), resting()));
	EXPECT_FALSE(turner.isWatching());
}

TEST(AnimationGaze, straightUpTheHeadDoesNotSpin)
{
	const auto character = facing(0.0F);
	Turner turner;

	static_cast< void >(settled(turner, resting(), character, seenAt(20.0F, 0.0F)));

	auto former = Place{};
	auto fastest = 0.0F;

	/* The clip bends the head backward, through the vertical: a somersault, a fall. */
	for ( auto count = 0; count < 120; ++count )
	{
		auto pose = resting();

		pose[Neck].rotation = pose[Spine].rotation.conjugated() * about({1.0F, 0.0F, 0.0F}, -static_cast< float >(count)) * pose[Spine].rotation;

		const auto way = gazeOf(cycle(turner, pose, character, seenAt(20.0F, 0.0F)), character);

		ASSERT_TRUE(std::isfinite(way[Math::X]) && std::isfinite(way[Math::Y]) && std::isfinite(way[Math::Z]));

		if ( count > 0 )
		{
			fastest = std::max(fastest, degreesBetween(way, former) / Cycle);
		}

		former = way;
	}

	RecordProperty("fastest", std::to_string(fastest));

	/* The clip alone turns it at 60 degrees per second. */
	EXPECT_LT(fastest, 720.0F);
}

TEST(AnimationGaze, aSkeletonWithoutGazeIsLeftAlone)
{
	std::string fault;
	const auto blind = Rig::build(body(), description({}), fault);

	if ( !blind.has_value() )
	{
		FAIL() << fault;
	}

	auto pose = resting();
	Turner turner;

	turner.turn(body(), *blind, pose, facing(0.0F), {.place = seenAt(40.0F, 0.0F)}, Cycle);

	EXPECT_TRUE(isSame(pose, resting()));
	EXPECT_FALSE(turner.isWatching());
}

TEST(AnimationGaze, refusesAnAbsurdDescription)
{
	constexpr auto Nan = std::numeric_limits< float >::quiet_NaN();

	const GazeDescription head{.joint = "Head", .turn = 60.0F, .tilt = 30.0F};

	struct Refusal
	{
		std::vector< GazeDescription > description;
		std::string named;
	};

	std::vector< Refusal > refusals{
		{.description = {{.joint = "Skull", .turn = 60.0F, .tilt = 30.0F}}, .named = "'Skull'"},
		/* From the head to the back, twice the same, a branch that is not the head's. */
		{.description = {head, {.joint = "Neck", .turn = 20.0F, .tilt = 10.0F}}, .named = "'Neck'"},
		{.description = {head, head}, .named = "'Head'"},
		{.description = {{.joint = "LeftArm", .turn = 10.0F, .tilt = 5.0F}, head}, .named = "'Head'"},
		/* What the legs hang from. */
		{.description = {{.joint = "Hips", .turn = 10.0F, .tilt = 5.0F}}, .named = "'Hips'"},
		{.description = {{.joint = "LeftThigh", .turn = 10.0F, .tilt = 5.0F}}, .named = "carries a leg"},
		{.description = std::vector< GazeDescription >(9, head), .named = "at most 8"}
	};

	for ( const auto wrong : {0.0F, -10.0F, 200.0F, Nan} )
	{
		refusals.push_back({.description = {{.joint = "Head", .turn = wrong, .tilt = 30.0F}}, .named = "'Head'"});
		refusals.push_back({.description = {{.joint = "Head", .turn = 60.0F, .tilt = wrong}}, .named = "'Head'"});
	}

	for ( const auto & [description, named] : refusals )
	{
		const auto fault = faultOf(description);

		EXPECT_NE(fault.find(named), std::string::npos) << named << " is not in '" << fault << "'";
	}

	EXPECT_EQ(faultOf(fourJoints()), "");
	EXPECT_EQ(faultOf({head}), "");
}
