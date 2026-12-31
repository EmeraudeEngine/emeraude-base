/*
 * src/Testing/test_AnimationHands.cpp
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
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <limits>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "Animation/HandPlacer.hpp"
#include "Animation/Joint.hpp"
#include "Animation/JointPose.hpp"
#include "Animation/LimbReach.hpp"
#include "Animation/Skeleton.hpp"
#include "Animation/SkeletonRig.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"
#include "PortableRandom.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::Animation;

/* A character that holds things: two arms spread, the palms down, whose axes are not those of the character. */

namespace
{
	using Place = Math::Vector< 3, float >;
	using Turn = Math::Quaternion< float >;
	using Pose = std::vector< JointPose< float > >;
	using Placer = HandPlacer< float >;
	using Rig = SkeletonRig< float >;
	using Target = Placer::Target;

	constexpr auto Cycle{1.0F / 60.0F};
	constexpr auto UpperArm{0.28F};
	constexpr auto Forearm{0.26F};
	constexpr auto PalmFromWrist{0.05F};
	constexpr auto Fade{0.25F};
	/** The cycles of a fade, and one for the rounding of their sum. */
	constexpr auto FadeCycles{16};

	Turn
	about (const Place & axis, float degrees)
	{
		Turn made;

		return made.fromAngleAxis(Math::Radian(degrees), axis);
	}

	const Skeleton< float > &
	body ()
	{
		static const auto skeleton = [] {
			std::vector< Joint< float > > joints;

			const auto add = [&joints] (const std::string & name, int32_t parentIndex, const Place & translation, const Turn & rotation = {}) {
				Joint< float > made{};
				made.name = name;
				made.parentIndex = parentIndex;
				made.translation = translation;
				made.rotation = rotation;

				joints.push_back(made);

				return static_cast< int32_t >(joints.size() - 1);
			};

			const auto hips = add("Hips", NoParent, {0.0F, 1.0F, 0.0F});
			const auto chest = add("Chest", hips, {0.0F, 0.4F, 0.0F});

			/* The axes of the arms are turned as an exporter may leave them. */
			const auto rolled = about(Place{1.0F, 1.0F, 0.0F}.normalized(), 100.0F);
			const auto bent = about(Place{0.0F, 1.0F, 1.0F}.normalized(), -70.0F);

			for ( const auto & [side, way] : {std::pair{std::string{"Left"}, 1.0F}, std::pair{std::string{"Right"}, -1.0F}} )
			{
				const auto toArm = rolled.conjugated();
				const auto toHand = (rolled * bent).conjugated();
				const auto arm = add(side + "Arm", chest, {0.2F * way, 0.05F, 0.0F}, rolled);
				const auto forearm = add(side + "ForeArm", arm, toArm * Place{UpperArm * way, 0.0F, 0.0F});
				const auto hand = add(side + "Hand", forearm, toArm * Place{Forearm * way, 0.0F, 0.0F}, bent);
				add(side + "Fingers", hand, toHand * Place{PalmFromWrist * 2.0F * way, 0.0F, 0.0F});
				add(side + "Thumb", hand, toHand * Place{0.03F * way, -0.03F, 0.04F});

				const auto thigh = add(side + "Thigh", hips, {0.1F * way, 0.0F, 0.0F});
				const auto shin = add(side + "Shin", thigh, {0.0F, -0.45F, 0.0F});
				add(side + "Foot", shin, {0.0F, -0.45F, 0.0F});
			}

			return Skeleton< float >{std::move(joints)};
		}();

		return skeleton;
	}

	size_t
	indexOf (const std::string & name)
	{
		return static_cast< size_t >(body().findJoint(name));
	}

	ArmDescription
	armOf (const std::string & side)
	{
		return {
			.joints = {.upper = side + "Arm", .middle = side + "ForeArm", .end = side + "Hand"},
			.fingers = side + "Fingers",
			.thumbSide = {0.0F, 0.0F, 1.0F},
			.leastFold = 0.0F,
			.mostFold = 150.0F,
			.wrist = 80.0F,
			.side = side == "Left" ? BodySide::Left : BodySide::Right
		};
	}

	SkeletonDescription
	description (std::vector< ArmDescription > arms)
	{
		return {
			.pelvis = "Hips",
			.legs = {
				{.joints = {.upper = "LeftThigh", .middle = "LeftShin", .end = "LeftFoot"}, .toe = {}, .side = BodySide::Left},
				{.joints = {.upper = "RightThigh", .middle = "RightShin", .end = "RightFoot"}, .toe = {}, .side = BodySide::Right}
			},
			.gaze = {},
			.arms = std::move(arms),
			.parts = {}
		};
	}

	Rig
	rigOf (std::vector< ArmDescription > arms)
	{
		std::string fault;
		const auto made = Rig::build(body(), description(std::move(arms)), fault);

		if ( !made.has_value() )
		{
			ADD_FAILURE() << fault;

			std::abort();
		}

		return *made;
	}

	const Rig &
	rig ()
	{
		static const auto built = rigOf({armOf("Left"), armOf("Right")});

		return built;
	}

	std::string
	faultOf (std::vector< ArmDescription > arms)
	{
		std::string fault;

		return Rig::build(body(), description(std::move(arms)), fault).has_value() ? std::string{} : fault;
	}

	JointPose< float >
	jointOf (const Pose & pose, size_t index)
	{
		return jointInCharacter(body(), std::span< const JointPose< float > >{pose}, index);
	}

	Pose
	spread ()
	{
		Pose pose(body().jointCount());
		sampleBindPose(body(), std::span{pose});

		return pose;
	}

	/** The arms hang along the body, the elbows folded forward. */
	Pose
	resting ()
	{
		auto pose = spread();

		for ( const auto & [side, way] : {std::pair{std::string{"Left"}, 1.0F}, std::pair{std::string{"Right"}, -1.0F}} )
		{
			const auto arm = indexOf(side + "Arm");
			const auto forearm = indexOf(side + "ForeArm");
			const auto fold = about({1.0F, 0.0F, 0.0F}, -60.0F);
			const auto down = about({0.0F, 0.0F, 1.0F}, -80.0F * way);
			const auto turn = jointOf(pose, forearm).rotation;

			pose[arm].rotation = down * pose[arm].rotation;
			pose[forearm].rotation = jointOf(pose, arm).rotation.conjugated() * (fold * down * turn);
		}

		return pose;
	}

	/** Where a palm is, in the character: its centre, its axes. */
	JointPose< float >
	palmOf (const Pose & pose, const Rig & owner, size_t index)
	{
		const auto & arm = owner.arms()[index];
		const auto hand = jointOf(pose, arm.limb.end);

		return {.translation = hand.translation + (hand.rotation * arm.palm), .rotation = hand.rotation * arm.palmRotation};
	}

	JointPose< float >
	toWorld (const JointPose< float > & place, const JointPose< float > & character)
	{
		return {.translation = (character.rotation * (place.translation * character.scale)) + character.translation, .rotation = character.rotation * place.rotation};
	}

	float
	degreesBetween (const Turn & first, const Turn & second)
	{
		const auto change = first.conjugated() * second;

		return Math::Degree(2.0F * Math::arcTangent2(change.complex().length(), std::abs(change.real())));
	}

	Target
	inWorld (const Place & place, const Turn & rotation, bool isRound = false)
	{
		return {.grip = Placer::Grip{.joint = std::nullopt, .position = place, .rotation = rotation, .depth = 0.0F, .isRound = isRound}, .fade = Fade};
	}

	const JointPose< float > &
	atOrigin ()
	{
		static const JointPose< float > place{};

		return place;
	}

	/** Runs the placer some cycles on a clip that does not move, and returns the last pose. */
	Pose
	run (Placer & placer, const Rig & owner, const Pose & clip, const std::array< Target, 2 > & targets, int cycles, const JointPose< float > & character = atOrigin())
	{
		auto pose = clip;

		for ( int cycle = 0; cycle < cycles; ++cycle )
		{
			pose = clip;
			placer.place(body(), owner, std::span{pose}, character, targets, Cycle);
		}

		return pose;
	}

	/** In front of the left shoulder, the fingers ahead, the thumb up: as one holds a lever. */
	const Place Lever{0.15F, 1.3F, 0.4F};

	void
	expectSame (const Pose & first, const Pose & second)
	{
		ASSERT_EQ(first.size(), second.size());

		for ( size_t index = 0; index < first.size(); ++index )
		{
			EXPECT_EQ((first[index].translation - second[index].translation).length(), 0.0F) << index;
			EXPECT_EQ((first[index].rotation.complex() - second[index].rotation.complex()).length(), 0.0F) << index;
			EXPECT_EQ(first[index].rotation.real(), second[index].rotation.real()) << index;
		}
	}

	/** An arm of the character that is spread. */
	void
	expectSpreadArm (size_t index)
	{
		const auto pose = spread();
		const auto & arm = rig().arms()[index];
		const auto way = arm.side == BodySide::Left ? 1.0F : -1.0F;
		const auto palm = palmOf(pose, rig(), index);

		EXPECT_NEAR(arm.length, UpperArm + Forearm, 1e-5F);
		EXPECT_NEAR((palm.translation - Place{(0.2F + UpperArm + Forearm + PalmFromWrist) * way, 1.45F, 0.0F}).length(), 0.0F, 1e-5F);
		/* The fingers go away from the body, the thumb ahead. */
		EXPECT_NEAR(((palm.rotation * Place{0.0F, 0.0F, 1.0F}) - Place{way, 0.0F, 0.0F}).length(), 0.0F, 1e-5F);
		EXPECT_NEAR(((palm.rotation * Place{0.0F, 1.0F, 0.0F}) - Place{0.0F, 0.0F, 1.0F}).length(), 0.0F, 1e-5F);
		/* The arm is straight in the bind pose: its elbow points behind. */
		EXPECT_NEAR(((jointOf(pose, arm.limb.upper).rotation * arm.facing) - Place{0.0F, 0.0F, -1.0F}).length(), 0.0F, 1e-5F);
	}

	void
	expectOnlyTheLeftArmMoved (const Pose & pose, const Pose & clip)
	{
		for ( size_t index = 0; index < pose.size(); ++index )
		{
			const auto isOfTheArm = index == indexOf("LeftArm") || index == indexOf("LeftForeArm") || index == indexOf("LeftHand");

			EXPECT_TRUE(isOfTheArm || degreesBetween(pose[index].rotation, clip[index].rotation) == 0.0F) << body().joint(index).name;
			EXPECT_EQ((pose[index].translation - clip[index].translation).length(), 0.0F) << body().joint(index).name;
		}
	}

	/** What each hand does, whatever the order of the arms. */
	struct BothHands final
	{
		Target left;
		Target right;
	};

	/** The right hand is on a grip that moves; the left one holds what the right one carries, a hand further along the handle. */
	void
	expectTheSecondHandFollows (bool isLeftFirst)
	{
		const auto owner = isLeftFirst ? rigOf({armOf("Left"), armOf("Right")}) : rigOf({armOf("Right"), armOf("Left")});
		const size_t left = isLeftFirst ? 0 : 1;
		const size_t right = 1 - left;
		const auto & rightArm = owner.arms()[right];
		/* Along the thumb of the right hand, from its palm: the handle. */
		const Place along{0.0F, -0.12F, 0.0F};

		BothHands hands;
		/* NOTE: The two hands come to the handle from each side: their fingers cross. */
		hands.left = {.grip = Placer::Grip{.joint = rightArm.limb.end, .position = rightArm.palm + (rightArm.palmRotation * along), .rotation = rightArm.palmRotation * about({0.0F, 1.0F, 0.0F}, -100.0F), .depth = 0.0F}, .fade = Fade};

		Placer placer;
		const auto clip = resting();

		for ( int cycle = 0; cycle < 120; ++cycle )
		{
			const auto swing = 0.1F * Math::sine(static_cast< float >(cycle) * 0.1F);
			hands.right = inWorld({swing, 1.3F, 0.3F}, about({0.0F, 1.0F, 0.0F}, 25.0F));

			const auto pose = run(placer, owner, clip, isLeftFirst ? std::array{hands.left, hands.right} : std::array{hands.right, hands.left}, 1);

			/* NOTE: The left hand starts once the right one has brought its grip within its reach. */
			if ( cycle < 2 * FadeCycles )
			{
				continue;
			}

			const auto carrier = palmOf(pose, owner, right);
			const auto expected = carrier.translation + (carrier.rotation * along);

			EXPECT_NEAR((palmOf(pose, owner, left).translation - expected).length(), 0.0F, 3e-5F) << isLeftFirst << ' ' << cycle;
			EXPECT_TRUE(placer.isHolding(left));
		}
	}

	/** Ahead of the left shoulder, at a share of what the arm can reach: the palm is the length of the arm and the half of the hand away. */
	Target
	aheadOfShoulder (float share)
	{
		const auto shoulder = jointOf(spread(), indexOf("LeftArm")).translation;

		return inWorld(shoulder + Place{0.0F, 0.0F, ((UpperArm + Forearm) * share) + PalmFromWrist}, {});
	}

	/** The orientations are of unit length, and the joints where the clip puts them. */
	void
	expectSound (const Pose & pose, const Pose & clip, int cycle)
	{
		for ( size_t index = 0; index < pose.size(); ++index )
		{
			const auto & rotation = pose[index].rotation;

			ASSERT_TRUE(std::isfinite(rotation.real())) << cycle;
			ASSERT_NEAR(std::sqrt(rotation.complex().lengthSquared() + (rotation.real() * rotation.real())), 1.0F, 1e-4F) << cycle;
			ASSERT_EQ((pose[index].translation - clip[index].translation).length(), 0.0F) << cycle;
		}
	}
}

TEST(AnimationHands, TheArmsAreFoundWithTheirPalms)
{
	ASSERT_EQ(rig().arms().size(), 2U);

	EXPECT_EQ(rig().arms().front().side, BodySide::Left);
	EXPECT_EQ(rig().arms().back().side, BodySide::Right);

	expectSpreadArm(0);
	expectSpreadArm(1);
}

TEST(AnimationHands, AnArmThatIsNoneIsRefusedWithItsJoint)
{
	auto missing = armOf("Left");
	missing.joints.middle = "LeftElbow";
	EXPECT_EQ(faultOf({missing}), "no joint is named 'LeftElbow' (an arm)");

	EXPECT_EQ(faultOf({armOf("Left"), armOf("Left")}), "the arm of 'LeftArm' is the second one of its side");

	auto leg = armOf("Left");
	leg.joints = {.upper = "LeftThigh", .middle = "LeftShin", .end = "LeftFoot"};
	EXPECT_EQ(faultOf({leg}), "'LeftThigh' carries a leg, it is no arm");

	auto otherFingers = armOf("Left");
	otherFingers.fingers = "RightFingers";
	EXPECT_EQ(faultOf({otherFingers}), "the fingers 'RightFingers' do not hang from the hand 'LeftHand'");
}

TEST(AnimationHands, AnArmWithAnAbsurdValueIsRefusedWithItsJoint)
{
	constexpr auto NotANumber{std::numeric_limits< float >::quiet_NaN()};
	constexpr auto Endless{std::numeric_limits< float >::infinity()};

	for ( const auto & side : {Place{1.0F, 0.0F, 0.0F}, Place{0.0F, 0.0F, 0.0F}, Place{NotANumber, 0.0F, 1.0F}, Place{0.0F, 0.0F, Endless}} )
	{
		auto oneWay = armOf("Left");
		oneWay.thumbSide = side;
		EXPECT_EQ(faultOf({oneWay}), "the thumb side of the hand 'LeftHand' is no direction, or that of its fingers");
	}

	for ( const auto degrees : {0.0F, -10.0F, 181.0F, std::numeric_limits< float >::quiet_NaN()} )
	{
		auto stiff = armOf("Left");
		stiff.wrist = degrees;
		EXPECT_NE(faultOf({stiff}).find("the wrist 'LeftHand' bends by"), std::string::npos) << degrees;
	}

	auto folded = armOf("Left");
	folded.leastFold = 160.0F;
	EXPECT_NE(faultOf({folded}).find("an arm, of 'LeftArm', folds from"), std::string::npos);
}

TEST(AnimationHands, AHandThatHoldsNothingIsThatOfTheClip)
{
	Placer placer;

	const auto clip = resting();

	expectSame(run(placer, rig(), clip, {}, 5), clip);
	EXPECT_EQ(placer.weight(0), 0.0F);
	EXPECT_EQ(placer.weight(rig().arms().size()), 0.0F);
	EXPECT_FALSE(placer.isHolding(0));
}

TEST(AnimationHands, ThePalmIsOnItsGripOnceTheFadeIsOver)
{
	/* A character that is somewhere, turned, and half as tall again. */
	const JointPose< float > character{.translation = {3.0F, -1.0F, 7.0F}, .rotation = about({0.0F, 1.0F, 0.0F}, 130.0F), .scale = {1.5F, 1.5F, 1.5F}};
	const auto grip = toWorld({.translation = Lever, .rotation = about({0.0F, 1.0F, 0.0F}, -20.0F)}, character);

	Placer placer;
	const auto clip = resting();
	const auto pose = run(placer, rig(), clip, {inWorld(grip.translation, grip.rotation), Target{}}, FadeCycles, character);
	const auto palm = toWorld(palmOf(pose, rig(), 0), character);

	EXPECT_EQ(placer.weight(0), 1.0F);
	EXPECT_TRUE(placer.isHolding(0));
	EXPECT_NEAR((palm.translation - grip.translation).length(), 0.0F, 2e-5F);
	EXPECT_LT(degreesBetween(palm.rotation, grip.rotation), 0.05F);
	EXPECT_LT(placer.gap(0), 2e-5F);

	expectOnlyTheLeftArmMoved(pose, clip);
}

TEST(AnimationHands, AHandComesAndGoesWithoutAJump)
{
	Placer placer;
	const auto clip = resting();
	auto former = palmOf(clip, rig(), 0).translation;
	const auto way = (Lever - former).length();
	auto largest = 0.0F;

	const auto follow = [&] (const Target & target, int cycles) {
		for ( int cycle = 0; cycle < cycles; ++cycle )
		{
			const auto pose = run(placer, rig(), clip, {target, Target{}}, 1);
			const auto palm = palmOf(pose, rig(), 0).translation;

			largest = std::max(largest, (palm - former).length());
			former = palm;
		}
	};

	follow(inWorld(Lever, {}), FadeCycles);
	EXPECT_NEAR((former - Lever).length(), 0.0F, 2e-5F);

	follow({.grip = std::nullopt, .fade = Fade}, FadeCycles);
	EXPECT_EQ((former - palmOf(clip, rig(), 0).translation).length(), 0.0F);

	/* An even pace would take a fifteenth of the way at each cycle; the fastest of an eased one is half as much again. */
	EXPECT_LT(largest, way * 2.5F / 15.0F);
	EXPECT_EQ(placer.weight(0), 0.0F);
	expectSame(run(placer, rig(), clip, {}, 1), clip);
}

TEST(AnimationHands, TheSecondHandFollowsWhatTheFirstOneCarries)
{
	/* Whatever the order the arms are told in. */
	expectTheSecondHandFollows(true);
	expectTheSecondHandFollows(false);
}

TEST(AnimationHands, OutOfReachAHandLetsGoSmoothly)
{
	const auto clip = resting();

	Placer placer;
	run(placer, rig(), clip, {aheadOfShoulder(0.9F), Target{}}, FadeCycles);
	run(placer, rig(), clip, {aheadOfShoulder(0.97F), Target{}}, 1);
	ASSERT_TRUE(placer.isHolding(0));

	auto former = palmOf(run(placer, rig(), clip, {aheadOfShoulder(1.0F), Target{}}, 1), rig(), 0).translation;
	EXPECT_FALSE(placer.isHolding(0));
	EXPECT_GT(placer.weight(0), 0.9F);

	/* The way back is 0.6 m at most, in fifteen cycles: no cycle does a fifth of it. */
	auto largest = 0.0F;

	for ( int cycle = 0; cycle < FadeCycles; ++cycle )
	{
		const auto palm = palmOf(run(placer, rig(), clip, {aheadOfShoulder(1.02F), Target{}}, 1), rig(), 0).translation;

		largest = std::max(largest, (palm - former).length());
		former = palm;
	}

	EXPECT_EQ(placer.weight(0), 0.0F);
	EXPECT_LT(largest, 0.12F);
}

TEST(AnimationHands, AHandThatLetGoComesBackWellWithinReach)
{
	const auto clip = resting();

	Placer placer;
	run(placer, rig(), clip, {aheadOfShoulder(0.9F), Target{}}, FadeCycles);
	ASSERT_TRUE(placer.isHolding(0));

	run(placer, rig(), clip, {aheadOfShoulder(1.02F), Target{}}, FadeCycles + 1);

	/* Where it was still held a moment ago: not yet; well within reach: yes. */
	run(placer, rig(), clip, {aheadOfShoulder(0.96F), Target{}}, 5);
	EXPECT_FALSE(placer.isHolding(0));
	EXPECT_EQ(placer.weight(0), 0.0F);

	run(placer, rig(), clip, {aheadOfShoulder(0.9F), Target{}}, FadeCycles);
	EXPECT_TRUE(placer.isHolding(0));
	EXPECT_EQ(placer.weight(0), 1.0F);
}

TEST(AnimationHands, AHandIsAnywhereAroundARoundHandle)
{
	const auto clip = resting();
	Placer reference;
	const auto expected = run(reference, rig(), clip, {inWorld(Lever, {}, true), Target{}}, FadeCycles);
	const auto thumb = palmOf(expected, rig(), 0).rotation * Place{0.0F, 1.0F, 0.0F};

	EXPECT_NEAR((thumb - Place{0.0F, 1.0F, 0.0F}).length(), 0.0F, 1e-3F);

	for ( const auto degrees : {-150.0F, 40.0F, 180.0F} )
	{
		Placer placer;
		const auto pose = run(placer, rig(), clip, {inWorld(Lever, about({0.0F, 1.0F, 0.0F}, degrees), true), Target{}}, FadeCycles);

		EXPECT_LT(degreesBetween(palmOf(pose, rig(), 0).rotation, palmOf(expected, rig(), 0).rotation), 0.1F) << degrees;
	}
}

TEST(AnimationHands, APalmIsInFrontOfWhatItHolds)
{
	constexpr auto Depth{0.04F};

	/* A handle, its axis upright: each palm faces it, from its own side. */
	const auto clip = resting();
	const Place handle{0.0F, 1.3F, 0.35F};
	const Target held{.grip = Placer::Grip{.joint = std::nullopt, .position = handle, .rotation = {}, .depth = Depth, .isRound = true}, .fade = Fade};

	for ( const auto & [index, faced] : {std::pair{size_t{0}, -1.0F}, std::pair{size_t{1}, 1.0F}} )
	{
		std::array< Target, 2 > targets;
		std::span{targets}[index] = held;

		Placer placer;
		const auto pose = run(placer, rig(), clip, targets, FadeCycles);
		const auto palm = palmOf(pose, rig(), index);

		EXPECT_NEAR((palm.translation + (palm.rotation * Place{Depth * faced, 0.0F, 0.0F}) - handle).length(), 0.0F, 3e-5F) << index;
		/* The palms of a character that is spread face the ground: the file tells it by the thumb. */
		EXPECT_NEAR(((palmOf(spread(), rig(), index).rotation * Place{faced, 0.0F, 0.0F}) - Place{0.0F, -1.0F, 0.0F}).length(), 0.0F, 1e-5F) << index;
	}
}

TEST(AnimationHands, AWristBendsWithinItsLimitAndThePalmIsStillInItsPlace)
{
	/* The fingers toward the character: no wrist does it. */
	const auto turned = about({0.0F, 1.0F, 0.0F}, 170.0F);
	auto stiff = armOf("Left");
	stiff.wrist = 40.0F;
	const auto owner = rigOf({stiff, armOf("Right")});

	Placer placer;
	const auto pose = run(placer, owner, resting(), {inWorld(Lever, turned), Target{}}, FadeCycles);
	const auto & arm = owner.arms()[0];
	const auto forearm = jointOf(pose, arm.limb.middle);
	const auto hand = jointOf(pose, arm.limb.end);
	const auto line = (hand.translation - forearm.translation).normalized();
	const auto inHand = (hand.rotation * arm.rest.conjugated()) * (forearm.rotation.conjugated() * line);
	const auto bend = Math::Degree(Math::arcCosine(std::clamp(Place::dotProduct(inHand, line), -1.0F, 1.0F)));

	/* NOTE: The forearm moves a little when the hand turns back around the palm: the limit holds within a few degrees. */
	EXPECT_LT(bend, 50.0F);
	EXPECT_GT(bend, 30.0F);
	EXPECT_LT(placer.gap(0), 1e-3F);
}

TEST(AnimationHands, TheForearmTakesHalfOfTheRollOfTheHand)
{
	const auto clip = resting();
	const auto grip = palmOf(clip, rig(), 0);
	const auto forearm = indexOf("LeftForeArm");
	const auto line = (jointOf(clip, indexOf("LeftHand")).translation - jointOf(clip, forearm).translation).normalized();

	/* The hand where the clip puts it, rolled around the line of the forearm. */
	for ( const auto degrees : {60.0F, -60.0F} )
	{
		const auto roll = about(line, degrees);
		const auto hand = jointOf(clip, indexOf("LeftHand"));
		const auto place = hand.translation + (roll * (grip.translation - hand.translation));

		Placer placer;
		const auto pose = run(placer, rig(), clip, {inWorld(place, roll * grip.rotation), Target{}}, FadeCycles);
		const auto expected = about(line, degrees * 0.5F) * jointOf(clip, forearm).rotation;

		EXPECT_LT(degreesBetween(jointOf(pose, forearm).rotation, expected), 0.2F) << degrees;
		EXPECT_LT(placer.gap(0), 2e-5F);
		EXPECT_LT(degreesBetween(palmOf(pose, rig(), 0).rotation, roll * grip.rotation), 0.1F);
	}
}

TEST(AnimationHands, AHandTravelsToAnotherGrip)
{
	const auto clip = resting();
	const Place other{0.05F, 1.55F, 0.3F};

	Placer placer;
	auto former = palmOf(run(placer, rig(), clip, {inWorld(Lever, {}), Target{}}, FadeCycles), rig(), 0).translation;
	const auto way = (other - Lever).length();
	ASSERT_GT(way, 0.2F);

	auto largest = 0.0F;

	for ( int cycle = 0; cycle < FadeCycles; ++cycle )
	{
		const auto palm = palmOf(run(placer, rig(), clip, {inWorld(other, {}), Target{}}, 1), rig(), 0).translation;

		largest = std::max(largest, (palm - former).length());
		former = palm;
	}

	EXPECT_LT(largest, way * 2.0F / 15.0F);
	EXPECT_NEAR((former - other).length(), 0.0F, 2e-5F);
}

TEST(AnimationHands, APoseStaysAPoseWhateverIsAsked)
{
	std::mt19937 random{1789};
	Placer placer;

	const auto value = [&random] (float extent) {
		return PortableRandom::uniformReal(random, -extent, extent);
	};

	for ( int cycle = 0; cycle < 4000; ++cycle )
	{
		auto pose = resting();
		const auto clip = pose;

		std::array< Target, 2 > targets;

		if ( cycle % 7 != 0 )
		{
			targets[0] = inWorld({value(0.9F), 1.4F + value(0.9F), value(0.9F)}, Turn{value(1.0F), value(1.0F), value(1.0F), 1.1F + value(1.0F)}.normalized(), cycle % 2 == 0);
		}

		if ( cycle % 5 != 0 )
		{
			targets[1] = {.grip = Placer::Grip{.joint = indexOf(cycle % 3 == 0 ? "LeftHand" : "Chest"), .position = {value(0.4F), value(0.4F), value(0.4F)}, .rotation = Turn{value(1.0F), value(1.0F), value(1.0F), 1.1F + value(1.0F)}.normalized(), .depth = 0.0F}, .fade = Fade};
		}

		placer.place(body(), rig(), std::span{pose}, atOrigin(), targets, Cycle);

		expectSound(pose, clip, cycle);

		if ( testing::Test::HasFatalFailure() )
		{
			return;
		}
	}
}
