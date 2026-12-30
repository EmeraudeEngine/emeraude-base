/*
 * src/Testing/test_AnimationAdditive.cpp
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

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "Animation/AnimationChannel.hpp"
#include "Animation/AnimationClip.hpp"
#include "Animation/ClipCrossFader.hpp"
#include "Animation/Joint.hpp"
#include "Animation/JointMask.hpp"
#include "Animation/JointPose.hpp"
#include "Animation/LayeredClipPlayer.hpp"
#include "Animation/LimbReach.hpp" // IWYU pragma: keep (reachWithLimb(), reached through the gait blend: one run asks for it, another asks to remove it)
#include "Animation/PlaybackWrap.hpp"
#include "Animation/PoseDifference.hpp"
#include "Animation/Skeleton.hpp"
#include "Math/Base.hpp"
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::Animation;

/* The clips that are ADDED to what a character does (OverlayMode::Add): what a clip did since a reference pose, on top of any
 * other pose. The expected orientations are products of matrices, and the joints turn around axes of their own: around one axis
 * alone the rotations commute, and a product taken in the wrong order would pass. */

namespace
{
	using Player = LayeredClipPlayer< float >;
	using Mask = JointMask< float >;
	using Clip = AnimationClip< float >;
	using ClipPointer = std::shared_ptr< const Clip >;
	using Pose = std::vector< JointPose< float > >;
	using Turn = Math::Quaternion< float >;
	using Axis = Math::Vector< 3, float >;
	using Turns = std::vector< Turn >;
	using Matrix = Math::Matrix< 4, float >;

	constexpr auto Cycle{1.0F / 60.0F};

	/* A body: the hips carry a leg and a spine, the spine an arm. */
	constexpr size_t Hips{0};
	constexpr size_t Leg{1};
	constexpr size_t Spine{2};
	constexpr size_t Arm{3};
	constexpr size_t JointCount{4};

	Joint< float >
	joint (const std::string & name, int32_t parentIndex)
	{
		Joint< float > made{};
		made.name = name;
		made.parentIndex = parentIndex;

		return made;
	}

	const Skeleton< float > &
	body ()
	{
		static const Skeleton< float > skeleton{std::vector< Joint< float > >{joint("Hips", NoParent), joint("Leg", 0), joint("Spine", 0), joint("Arm", 2)}};

		return skeleton;
	}

	std::shared_ptr< const Mask >
	torso (size_t transitionJoints = 1)
	{
		auto mask = Mask::fromBranch(body(), "Spine", transitionJoints);

		EXPECT_TRUE(mask.has_value());

		if ( !mask.has_value() )
		{
			return nullptr;
		}

		return std::make_shared< const Mask >(*std::move(mask));
	}

	/** A rotation around an axis, which needs no unit length. */
	Turn
	around (const Axis & axis, float degrees)
	{
		const auto half = Math::Radian(degrees * 0.5F);

		return Turn{axis.normalized() * Math::sine(half), Math::cosine(half)};
	}

	Turn
	aroundY (float degrees)
	{
		return around({0.0F, 1.0F, 0.0F}, degrees);
	}

	/** Where a clip starts and where it ends. */
	struct Motion final
	{
		Turns from;
		Turns to;
	};

	/** A clip that turns every joint from one rotation to another in one second, linearly. */
	ClipPointer
	clipOf (const std::string & name, const Motion & motion)
	{
		std::vector< AnimationChannel< float > > channels;
		channels.reserve(JointCount);

		for ( size_t index = 0; index < JointCount; ++index )
		{
			QuaternionKeyFrame< float > first{};
			first.value = motion.from[index];

			QuaternionKeyFrame< float > last{};
			last.time = 1.0F;
			last.value = motion.to[index];

			AnimationChannel< float > channel{};
			channel.targetIndex = static_cast< int32_t >(index);
			channel.target = ChannelTarget::Rotation;
			channel.interpolation = ChannelInterpolation::Linear;
			channel.quaternionKeyFrames = {first, last};
			channels.push_back(std::move(channel));
		}

		return std::make_shared< const Clip >(name, std::move(channels));
	}

	/** The turns of a body whose spine and arm turn around Y, the rest being straight. */
	Turns
	straight (float spineDegrees, float armDegrees)
	{
		return {Turn{}, Turn{}, aroundY(spineDegrees), aroundY(armDegrees)};
	}

	/* Three poses, every joint around an axis of its own. */
	const Turns &
	gait ()
	{
		static const Turns turns{around({0.0F, 1.0F, 0.2F}, 25.0F), around({1.0F, 0.0F, 0.0F}, 40.0F), around({0.3F, 1.0F, 0.0F}, -20.0F), around({1.0F, 0.0F, 1.0F}, 55.0F)};

		return turns;
	}

	const Turns &
	struckFrom ()
	{
		static const Turns turns{around({1.0F, 1.0F, 0.0F}, 30.0F), around({0.0F, 0.0F, 1.0F}, 15.0F), around({0.0F, 0.0F, 1.0F}, 35.0F), around({0.0F, 1.0F, 1.0F}, -70.0F)};

		return turns;
	}

	const Turns &
	struckTo ()
	{
		static const Turns turns{around({0.0F, 1.0F, 0.0F}, 80.0F), around({0.0F, 1.0F, 1.0F}, 45.0F), around({1.0F, 0.0F, 0.4F}, 50.0F), around({1.0F, 0.2F, 0.0F}, 35.0F)};

		return turns;
	}

	Pose
	evaluated (const Player & player)
	{
		LayeredPoseBuffers< float > buffers;
		Pose pose(JointCount);

		player.evaluate(body(), pose, buffers);

		return pose;
	}

	/** The matrix of a joint in the character, its rotations given relative to the parents. */
	template< typename rotation_t >
	Matrix
	inCharacter (size_t index, const rotation_t & rotationOf)
	{
		Matrix made = rotationOf(index).toRotationMatrix4();

		for ( auto parentIndex = body().joint(index).parentIndex; parentIndex != NoParent; parentIndex = body().joint(static_cast< size_t >(parentIndex)).parentIndex )
		{
			made = rotationOf(static_cast< size_t >(parentIndex)).toRotationMatrix4() * made;
		}

		return made;
	}

	Matrix
	inCharacter (size_t index, const Turns & turns)
	{
		return inCharacter(index, [&turns] (size_t of) { return turns[of]; });
	}

	Matrix
	inCharacter (size_t index, const Pose & pose)
	{
		return inCharacter(index, [&pose] (size_t of) { return pose[of].rotation; });
	}

	/** The transposed matrix of a rotation is its inverse. */
	Matrix
	undone (const Matrix & rotation)
	{
		Matrix made;

		for ( size_t column = 0; column < 4; ++column )
		{
			for ( size_t row = 0; row < 4; ++row )
			{
				made[(column * 4) + row] = rotation[(row * 4) + column];
			}
		}

		return made;
	}

	void
	expectSame (const Matrix & obtained, const Matrix & expected, float tolerance = 2e-5F)
	{
		for ( size_t cell = 0; cell < 16; ++cell )
		{
			EXPECT_NEAR(obtained[cell], expected[cell], tolerance) << "cell " << cell;
		}
	}

	/** The angle a joint is turned by around Y relative to its parent, in degrees. */
	float
	degreesOf (const Pose & pose, size_t index)
	{
		const auto & rotation = pose[index].rotation;

		EXPECT_NEAR(rotation.length(), 1.0F, 1e-5F);

		return Math::Degree(2.0F * Math::arcTangent2(rotation.complex()[Math::Y], rotation.real()));
	}

	/** To the bit: the comparisons of a quaternion and of a vector have a tolerance. */
	void
	expectSameBits (const JointPose< float > & obtained, const JointPose< float > & expected, const std::string & what)
	{
		EXPECT_EQ(obtained.rotation.real(), expected.rotation.real()) << what;

		for ( const auto axis : {Math::X, Math::Y, Math::Z} )
		{
			EXPECT_EQ(obtained.rotation.complex()[axis], expected.rotation.complex()[axis]) << what;
			EXPECT_EQ(obtained.translation[axis], expected.translation[axis]) << what;
			EXPECT_EQ(obtained.scale[axis], expected.scale[axis]) << what;
		}
	}

	/** A player whose body holds a pose, its torso given to an overlay that adds. */
	Player
	adding (const Turns & turns, OverlayRotation rotation = OverlayRotation::Parent, size_t transitionJoints = 1)
	{
		Player player;

		EXPECT_TRUE(player.body().play(clipOf("Body", {.from = turns, .to = turns}), PlaybackWrap::Loop));
		EXPECT_TRUE(player.setOverlay(0, torso(transitionJoints), rotation, OverlayMode::Add));

		return player;
	}

	/** Expects a blow on the torso to leave the hips and the leg to the bit where the body puts them. */
	void
	expectUntouchedLegs (OverlayRotation rotation, float hipsDegrees)
	{
		auto turns = gait();
		turns[Hips] = around({0.0F, 1.0F, 0.2F}, hipsDegrees);

		auto player = adding(turns, rotation, 2);
		auto alone = player;

		EXPECT_TRUE(player.playOverlay(0, clipOf("Struck", {.from = struckFrom(), .to = struckTo()}), PlaybackWrap::Loop, {}));

		player.advance(0.7F);
		alone.advance(0.7F);

		const auto pose = evaluated(player);
		const auto expected = evaluated(alone);

		for ( const auto index : {Hips, Leg} )
		{
			expectSameBits(pose[index], expected[index], "joint " + std::to_string(index) + ", hips at " + std::to_string(hipsDegrees));
		}
	}

	/** Expects two poses to have the same rotations. */
	void
	expectSameTurns (const Pose & obtained, const Pose & expected)
	{
		for ( size_t index = 0; index < JointCount; ++index )
		{
			EXPECT_EQ(obtained[index].rotation, expected[index].rotation) << "joint " << index;
		}
	}

	/** The lowest and the highest angle of a joint over logic cycles, in degrees around Y. */
	struct Range final
	{
		float lowest{360.0F};
		float highest{-360.0F};
	};

	Range
	rangeOf (size_t index, Player & player, int cycles)
	{
		Range range;

		for ( auto cycle = 0; cycle < cycles; ++cycle )
		{
			const auto degrees = degreesOf(evaluated(player), index);

			range.lowest = std::min(range.lowest, degrees);
			range.highest = std::max(range.highest, degrees);

			player.advance(Cycle);
		}

		return range;
	}

	/** Lets logic cycles go by and returns the largest turn a joint makes in one of them, in degrees around Y. */
	float
	largestStep (size_t index, Player & player, int cycles)
	{
		auto largest = 0.0F;

		for ( auto cycle = 0; cycle < cycles; ++cycle )
		{
			const auto before = degreesOf(evaluated(player), index);

			player.advance(Cycle);

			largest = std::max(largest, std::abs(degreesOf(evaluated(player), index) - before));
		}

		return largest;
	}
}

/* ---- The difference of two poses ---- */

TEST(AnimationAdditive, aDifferenceAddedToItsReferenceGivesThePose)
{
	const JointPose< float > reference{.translation = {1.0F, 2.0F, 3.0F}, .rotation = around({1.0F, 0.0F, 1.0F}, 50.0F), .scale = {1.0F, 2.0F, 0.5F}};
	const JointPose< float > pose{.translation = {-1.0F, 5.0F, 3.5F}, .rotation = around({0.0F, 1.0F, 0.3F}, -110.0F), .scale = {2.0F, 1.0F, 0.5F}};

	const auto obtained = addDifference(reference, differenceOf(pose, reference), 1.0F);

	expectSame(obtained.rotation.toRotationMatrix4(), pose.rotation.toRotationMatrix4(), 1e-6F);

	for ( const auto axis : {Math::X, Math::Y, Math::Z} )
	{
		EXPECT_NEAR(obtained.translation[axis], pose.translation[axis], 1e-6F);
		EXPECT_NEAR(obtained.scale[axis], pose.scale[axis], 1e-6F);
	}
}

TEST(AnimationAdditive, aPartOfADifferenceIsThatPartOfTheWay)
{
	const JointPose< float > reference{};
	const JointPose< float > pose{.translation = {4.0F, 0.0F, 0.0F}, .rotation = aroundY(80.0F), .scale = {3.0F, 1.0F, 1.0F}};
	const JointPose< float > under{.translation = {0.0F, 1.0F, 0.0F}, .rotation = aroundY(10.0F), .scale = {1.0F, 2.0F, 1.0F}};

	const auto quarter = addDifference(under, differenceOf(pose, reference), 0.25F);

	expectSame(quarter.rotation.toRotationMatrix4(), aroundY(30.0F).toRotationMatrix4(), 1e-6F);
	EXPECT_NEAR(quarter.translation[Math::X], 1.0F, 1e-6F);
	EXPECT_NEAR(quarter.translation[Math::Y], 1.0F, 1e-6F);
	EXPECT_NEAR(quarter.scale[Math::X], 1.5F, 1e-6F);
	EXPECT_NEAR(quarter.scale[Math::Y], 2.0F, 1e-6F);
}

TEST(AnimationAdditive, nothingIsAddedToTheBit)
{
	/* A rotation a hair off the unit length, as the mix of a gait leaves some: writing it again would change it. */
	const JointPose< float > under{.translation = {0.1F, 0.2F, 0.3F}, .rotation = around({1.0F, 2.0F, 3.0F}, 33.0F) * 1.000001F, .scale = {1.1F, 1.2F, 1.3F}};

	expectSameBits(addDifference(under, differenceOf(JointPose< float >{.translation = {}, .rotation = aroundY(90.0F), .scale = {1.0F, 1.0F, 1.0F}}, under), 0.0F), under, "the joint");
}

TEST(AnimationAdditive, aReferenceWithoutScaleLeavesTheScaleAlone)
{
	const JointPose< float > flat{.translation = {}, .rotation = {}, .scale = {0.0F, 1.0F, 1.0F}};
	const JointPose< float > pose{.translation = {}, .rotation = {}, .scale = {1.0F, 3.0F, 1.0F}};

	const auto obtained = addDifference(JointPose< float >{}, differenceOf(pose, flat), 1.0F);

	EXPECT_FLOAT_EQ(obtained.scale[Math::X], 1.0F);
	EXPECT_FLOAT_EQ(obtained.scale[Math::Y], 3.0F);
}

/* ---- The overlay that adds ---- */

TEST(AnimationAdditive, theAnglesAddUp)
{
	/* The body holds its spine at 10 degrees and its arm at -5; the clip takes its own spine from 40 to 70. */
	auto player = adding(straight(10.0F, -5.0F));

	ASSERT_TRUE(player.playOverlay(0, clipOf("Shake", {.from = straight(40.0F, 20.0F), .to = straight(70.0F, 0.0F)}), PlaybackWrap::Loop, {}));

	/* Its first frame is its reference: nothing has moved yet, however far that pose is from the body's. */
	EXPECT_NEAR(degreesOf(evaluated(player), Spine), 10.0F, 1e-3F);
	EXPECT_NEAR(degreesOf(evaluated(player), Arm), -5.0F, 1e-3F);

	player.advance(0.5F);

	EXPECT_NEAR(degreesOf(evaluated(player), Spine), 25.0F, 2e-2F);
	EXPECT_NEAR(degreesOf(evaluated(player), Arm), -15.0F, 2e-2F);
}

TEST(AnimationAdditive, theBodyGoesOnUnderIt)
{
	Player player;

	ASSERT_TRUE(player.body().play(clipOf("Walk", {.from = straight(0.0F, 0.0F), .to = straight(20.0F, 0.0F)}), PlaybackWrap::Once));
	ASSERT_TRUE(player.setOverlay(0, torso(), OverlayRotation::Parent, OverlayMode::Add));
	ASSERT_TRUE(player.playOverlay(0, clipOf("Shake", {.from = straight(0.0F, 0.0F), .to = straight(10.0F, 0.0F)}), PlaybackWrap::Loop, {}));

	player.advance(0.5F);

	/* Both moved: a replacing overlay would answer 5. */
	EXPECT_NEAR(degreesOf(evaluated(player), Spine), 15.0F, 1e-2F);
}

TEST(AnimationAdditive, relativeToTheParentEachJointTurnsAsInTheClipWhateverTheAxes)
{
	auto player = adding(gait(), OverlayRotation::Parent);

	ASSERT_TRUE(player.playOverlay(0, clipOf("Struck", {.from = struckFrom(), .to = struckTo()}), PlaybackWrap::Once, {}));

	/* The last frame, held: no return was asked for, so look just before the end. */
	player.advance(0.999999F);

	const auto pose = evaluated(player);

	for ( const auto index : {Spine, Arm} )
	{
		SCOPED_TRACE(index);
		expectSame(pose[index].rotation.toRotationMatrix4(), struckTo()[index].toRotationMatrix4() * undone(struckFrom()[index].toRotationMatrix4()) * gait()[index].toRotationMatrix4());
	}
}

TEST(AnimationAdditive, relativeToTheCharacterEachJointTurnsAsInTheClipWhateverTheAxes)
{
	auto player = adding(gait(), OverlayRotation::Model);

	ASSERT_TRUE(player.playOverlay(0, clipOf("Struck", {.from = struckFrom(), .to = struckTo()}), PlaybackWrap::Once, {}));

	player.advance(0.999999F);

	const auto pose = evaluated(player);

	for ( const auto index : {Spine, Arm} )
	{
		SCOPED_TRACE(index);
		expectSame(inCharacter(index, pose), inCharacter(index, struckTo()) * undone(inCharacter(index, struckFrom())) * inCharacter(index, gait()));
	}
}

TEST(AnimationAdditive, theLegsNeverFeelIt)
{
	for ( const auto rotation : {OverlayRotation::Model, OverlayRotation::Parent} )
	{
		/* Several poses: a rotation taken to the character and back falls on the same bits now and then. */
		for ( const auto degrees : {5.0F, 10.0F, 15.0F, 20.0F, 25.0F, 30.0F, 35.0F, 40.0F, 45.0F, 50.0F, 55.0F} )
		{
			expectUntouchedLegs(rotation, degrees);
		}
	}
}

TEST(AnimationAdditive, aClipThatStandsStillAddsNothing)
{
	for ( const auto rotation : {OverlayRotation::Model, OverlayRotation::Parent} )
	{
		auto player = adding(gait(), rotation);

		ASSERT_TRUE(player.playOverlay(0, clipOf("Still", {.from = struckTo(), .to = struckTo()}), PlaybackWrap::Loop, {}));

		player.advance(0.4F);

		const auto pose = evaluated(player);

		for ( size_t index = 0; index < JointCount; ++index )
		{
			expectSame(pose[index].rotation.toRotationMatrix4(), gait()[index].toRotationMatrix4(), 1e-6F);
		}
	}
}

TEST(AnimationAdditive, theReferenceMayBeAnInstantOfAnotherClip)
{
	auto player = adding(straight(10.0F, 0.0F));
	const auto rest = clipOf("Rest", {.from = straight(0.0F, 0.0F), .to = straight(8.0F, 0.0F)});

	/* An aim, a pose that does not move: against its own first frame it would add nothing. */
	ASSERT_TRUE(player.playOverlay(0, clipOf("Aim", {.from = straight(30.0F, 0.0F), .to = straight(30.0F, 0.0F)}), PlaybackWrap::Loop, {.reference = {.clip = rest, .time = 0.5F}}));

	EXPECT_NEAR(degreesOf(evaluated(player), Spine), 10.0F + 30.0F - 4.0F, 1e-2F);
}

TEST(AnimationAdditive, theReferenceMayBeALaterInstantOfTheClip)
{
	auto player = adding(straight(10.0F, 0.0F));

	ASSERT_TRUE(player.playOverlay(0, clipOf("Shake", {.from = straight(0.0F, 0.0F), .to = straight(20.0F, 0.0F)}), PlaybackWrap::Loop, {.reference = {.clip = nullptr, .time = 1.0F}}));

	EXPECT_NEAR(degreesOf(evaluated(player), Spine), -10.0F, 1e-2F);
}

TEST(AnimationAdditive, theAmountIsThePartThatIsSeen)
{
	auto player = adding(straight(10.0F, 0.0F));

	ASSERT_TRUE(player.playOverlay(0, clipOf("Shake", {.from = straight(0.0F, 0.0F), .to = straight(60.0F, 0.0F)}), PlaybackWrap::PingPong, {.amount = 0.4F}));

	player.advance(1.0F);

	/* NOTE: 60 degrees: under 36, mixJointPose() mixes linearly, a hundredth of a degree off. */
	EXPECT_FLOAT_EQ(player.overlayWeight(0), 0.4F);
	EXPECT_NEAR(degreesOf(evaluated(player), Spine), 34.0F, 1e-2F);
}

TEST(AnimationAdditive, theAmountHoldsForAnOverlayThatReplaces)
{
	Player player;

	ASSERT_TRUE(player.body().play(clipOf("Body", {.from = straight(10.0F, 0.0F), .to = straight(10.0F, 0.0F)}), PlaybackWrap::Loop));
	ASSERT_TRUE(player.setOverlay(0, torso()));
	ASSERT_TRUE(player.playOverlay(0, clipOf("Guard", {.from = straight(30.0F, 0.0F), .to = straight(30.0F, 0.0F)}), PlaybackWrap::Loop, {.amount = 0.5F}));

	EXPECT_EQ(player.overlayMode(0), OverlayMode::Replace);
	EXPECT_NEAR(degreesOf(evaluated(player), Spine), 20.0F, 1e-2F);
}

TEST(AnimationAdditive, aWrongAmountOrReferenceIsRefusedAndChangesNothing)
{
	constexpr auto NaN = std::numeric_limits< float >::quiet_NaN();
	constexpr auto Infinity = std::numeric_limits< float >::infinity();

	auto player = adding(straight(10.0F, 0.0F));
	const auto shake = clipOf("Shake", {.from = straight(0.0F, 0.0F), .to = straight(30.0F, 0.0F)});

	ASSERT_TRUE(player.playOverlay(0, shake, PlaybackWrap::Loop, {.amount = 0.5F}));

	player.advance(0.5F);

	const auto before = degreesOf(evaluated(player), Spine);

	for ( const auto wrong : {0.0F, -0.5F, 1.01F, NaN, Infinity} )
	{
		EXPECT_FALSE(player.playOverlay(0, shake, PlaybackWrap::Loop, {.amount = wrong})) << wrong;
	}

	for ( const auto wrong : {NaN, Infinity, -Infinity} )
	{
		EXPECT_FALSE(player.playOverlay(0, shake, PlaybackWrap::Loop, {.reference = {.clip = nullptr, .time = wrong}})) << wrong;
	}

	EXPECT_EQ(degreesOf(evaluated(player), Spine), before);
}

TEST(AnimationAdditive, theShareSpreadsAlongTheTransition)
{
	auto player = adding(straight(0.0F, 0.0F), OverlayRotation::Parent, 2);

	ASSERT_TRUE(player.playOverlay(0, clipOf("Shake", {.from = straight(0.0F, 0.0F), .to = straight(30.0F, 30.0F)}), PlaybackWrap::PingPong, {}));

	player.advance(1.0F);

	EXPECT_NEAR(degreesOf(evaluated(player), Spine), 15.0F, 2e-2F);
	EXPECT_NEAR(degreesOf(evaluated(player), Arm), 30.0F, 2e-2F);
}

TEST(AnimationAdditive, theReturnEndsWithTheClipAndLeavesNothing)
{
	auto player = adding(gait(), OverlayRotation::Model);
	const auto before = evaluated(player);

	/* The clip ends far from its first frame: the return hides it. */
	ASSERT_TRUE(player.playOverlay(0, clipOf("Struck", {.from = struckFrom(), .to = struckTo()}), PlaybackWrap::Once, {.fadeSeconds = 0.1F, .returnSeconds = 0.3F}));

	player.advance(0.6F);
	EXPECT_TRUE(player.isOverlayPlaying(0));
	EXPECT_FLOAT_EQ(player.overlayWeight(0), 1.0F);

	player.advance(0.2F);
	EXPECT_FALSE(player.isOverlayPlaying(0));

	player.advance(0.21F);
	EXPECT_EQ(player.overlayWeight(0), 0.0F);

	expectSameTurns(evaluated(player), before);
}

TEST(AnimationAdditive, aSecondBlowTakesOverFromTheFirstWithoutAJump)
{
	auto player = adding(straight(0.0F, 0.0F));
	const auto shake = clipOf("Shake", {.from = straight(0.0F, 0.0F), .to = straight(60.0F, 0.0F)});

	ASSERT_TRUE(player.playOverlay(0, shake, PlaybackWrap::Once, {.fadeSeconds = 0.1F, .returnSeconds = 0.2F}));

	player.advance(0.5F);

	/* Weaker than the first one: the weight goes down to its amount as the clip comes in. */
	ASSERT_TRUE(player.playOverlay(0, shake, PlaybackWrap::Once, {.fadeSeconds = 0.2F, .returnSeconds = 0.2F, .amount = 0.5F}));

	/* 30 degrees to leave in twelve cycles, eased: 4 degrees at most in one of them. */
	EXPECT_LT(largestStep(Spine, player, 12), 4.5F);
	EXPECT_FLOAT_EQ(player.overlayWeight(0), 0.5F);
}

TEST(AnimationAdditive, twoClipsMadeFromFarPosesAreMixedByWhatTheyDo)
{
	/* The first clip starts with the arm at 178 degrees and brings it to 184, the second one holds it at 0. The pose of the
	 * first goes through the half turn, where the shortest way to the second changes side: a mix of the poses would throw the
	 * arm half a turn away, while the two clips together never ask it for more than 6 degrees. */
	auto player = adding(straight(0.0F, 0.0F));

	ASSERT_TRUE(player.playOverlay(0, clipOf("Far", {.from = straight(0.0F, 178.0F), .to = straight(0.0F, 184.0F)}), PlaybackWrap::PingPong, {}));

	player.advance(1.0F);
	EXPECT_NEAR(degreesOf(evaluated(player), Arm), 6.0F, 1e-2F);

	ASSERT_TRUE(player.playOverlay(0, clipOf("Near", {.from = straight(0.0F, 0.0F), .to = straight(0.0F, 0.0F)}), PlaybackWrap::Loop, {.fadeSeconds = 0.5F}));

	const auto arm = rangeOf(Arm, player, 32);

	EXPECT_GT(arm.lowest, -0.01F);
	EXPECT_LT(arm.highest, 6.01F);
	EXPECT_NEAR(degreesOf(evaluated(player), Arm), 0.0F, 1e-2F);
}

TEST(AnimationAdditive, itAddsToTheOverlaysBefore)
{
	auto player = adding(straight(0.0F, 0.0F));

	ASSERT_TRUE(player.setOverlay(0, torso(), OverlayRotation::Parent));
	ASSERT_TRUE(player.setOverlay(1, torso(), OverlayRotation::Parent, OverlayMode::Add));
	ASSERT_TRUE(player.setOverlay(2, torso(), OverlayRotation::Parent, OverlayMode::Add));
	ASSERT_TRUE(player.playOverlay(0, clipOf("Guard", {.from = straight(50.0F, 0.0F), .to = straight(50.0F, 0.0F)}), PlaybackWrap::Loop, {}));
	ASSERT_TRUE(player.playOverlay(1, clipOf("Shake", {.from = straight(0.0F, 0.0F), .to = straight(20.0F, 0.0F)}), PlaybackWrap::PingPong, {}));
	ASSERT_TRUE(player.playOverlay(2, clipOf("Breath", {.from = straight(5.0F, 0.0F), .to = straight(9.0F, 0.0F)}), PlaybackWrap::PingPong, {}));

	player.advance(1.0F);

	EXPECT_EQ(player.overlayMode(0), OverlayMode::Replace);
	EXPECT_EQ(player.overlayMode(1), OverlayMode::Add);
	EXPECT_NEAR(degreesOf(evaluated(player), Spine), 74.0F, 2e-2F);
}

TEST(AnimationAdditive, theStateIsACopyAndTheStepsDoNotMatter)
{
	auto player = adding(gait(), OverlayRotation::Model);

	ASSERT_TRUE(player.playOverlay(0, clipOf("Struck", {.from = struckFrom(), .to = struckTo()}), PlaybackWrap::Once, {.fadeSeconds = 0.25F, .returnSeconds = 0.25F, .amount = 0.75F, .reference = {.clip = clipOf("Gait", {.from = gait(), .to = gait()}), .time = 0.0F}}));

	player.advance(0.125F);

	auto saved = player;

	player.advance(0.25F);
	saved.advance(0.125F);
	saved.advance(0.125F);

	const auto once = evaluated(player);
	const auto twice = evaluated(saved);

	expectSameTurns(once, twice);
}

TEST(AnimationAdditive, anOverlayThatDoesNotExistReplaces)
{
	const Player player;

	EXPECT_EQ(player.overlayMode(0), OverlayMode::Replace);
	EXPECT_EQ(player.overlayMode(Player::MaxOverlays), OverlayMode::Replace);
}
