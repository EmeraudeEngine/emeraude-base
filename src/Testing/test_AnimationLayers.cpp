/*
 * src/Testing/test_AnimationLayers.cpp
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
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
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

/* The clips over a part of the body: which joints they drive (JointMask), how their rotations sit on the body that carries
 * them, and how an overlay comes and goes without a jump. Every rotation is around Y, so the orientation of a joint in the
 * character is the plain sum of the angles from the root down to it and each expected value can be read; one test, for the
 * order of the products, turns every joint around an axis of its own. */

namespace
{
	using Player = LayeredClipPlayer< float >;
	using Mask = JointMask< float >;
	using Clip = AnimationClip< float >;
	using ClipPointer = std::shared_ptr< const Clip >;

	/* The logic cycle of the consumers. */
	constexpr auto Cycle{1.0F / 60.0F};

	/* A body: the hips carry a leg and a spine of three joints, the last one carries a hand. */
	constexpr size_t Hips{0};
	constexpr size_t Leg{1};
	constexpr size_t Spine{2};
	constexpr size_t Back{3};
	constexpr size_t Chest{4};
	constexpr size_t Hand{5};
	constexpr size_t JointCount{6};

	/** One angle around Y per joint, relative to its parent, in degrees. */
	using Angles = std::array< float, JointCount >;
	using Pose = std::vector< JointPose< float > >;
	/** The rotation of each joint relative to its parent, around any axis. */
	using Rotations = std::vector< Math::Quaternion< float > >;
	/** The matrix of each joint in the character. */
	using Matrices = std::vector< Math::Matrix< 4, float > >;

	/** What a clip does: every joint goes from one set of angles to another. */
	struct Travel final
	{
		Angles from;
		Angles to;
	};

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
		static const Skeleton< float > skeleton{std::vector< Joint< float > >{
			joint("Hips", NoParent), joint("Leg", 0), joint("Spine", 0), joint("Back", 2), joint("Chest", 3), joint("Hand", 4)
		}};

		return skeleton;
	}

	/** The mask of a branch of a skeleton. */
	std::shared_ptr< const Mask >
	branchOf (const Skeleton< float > & skeleton, const std::string & jointName, size_t transitionJoints)
	{
		auto mask = Mask::fromBranch(skeleton, jointName, transitionJoints);

		EXPECT_TRUE(mask.has_value());

		return mask.has_value() ? std::make_shared< const Mask >(*std::move(mask)) : nullptr;
	}

	/** The mask of a branch of the body. */
	std::shared_ptr< const Mask >
	branch (const std::string & jointName, size_t transitionJoints)
	{
		return branchOf(body(), jointName, transitionJoints);
	}

	Math::Quaternion< float >
	aroundY (float degrees)
	{
		const auto half = Math::Radian(degrees * 0.5F);

		return {0.0F, Math::sine(half), 0.0F, Math::cosine(half)};
	}

	/** The channel that turns a joint, linearly between its keys. */
	AnimationChannel< float >
	turning (size_t index, std::vector< QuaternionKeyFrame< float > > keyFrames)
	{
		AnimationChannel< float > channel{};
		channel.targetIndex = static_cast< int32_t >(index);
		channel.target = ChannelTarget::Rotation;
		channel.interpolation = ChannelInterpolation::Linear;
		channel.quaternionKeyFrames = std::move(keyFrames);

		return channel;
	}

	QuaternionKeyFrame< float >
	key (float time, const Math::Quaternion< float > & rotation)
	{
		QuaternionKeyFrame< float > made{};
		made.time = time;
		made.value = rotation;

		return made;
	}

	/** A clip that turns every joint from one set of angles to another. */
	ClipPointer
	turn (const std::string & name, const Travel & travel, float duration)
	{
		const std::span< const float > from{travel.from};
		const std::span< const float > to{travel.to};
		std::vector< AnimationChannel< float > > channels;
		channels.reserve(JointCount);

		for ( size_t index = 0; index < JointCount; ++index )
		{
			channels.push_back(turning(index, {key(0.0F, aroundY(from[index])), key(duration, aroundY(to[index]))}));
		}

		return std::make_shared< const Clip >(name, std::move(channels));
	}

	/** A clip of one key that gives every joint its rotation. */
	ClipPointer
	posed (const std::string & name, const Rotations & rotations)
	{
		std::vector< AnimationChannel< float > > channels;
		channels.reserve(JointCount);

		for ( size_t index = 0; index < JointCount; ++index )
		{
			channels.push_back(turning(index, {key(0.0F, rotations[index])}));
		}

		return std::make_shared< const Clip >(name, std::move(channels));
	}

	/** A clip that holds every joint. */
	ClipPointer
	still (const std::string & name, const Angles & angles, float duration = 1.0F)
	{
		return turn(name, {.from = angles, .to = angles}, duration);
	}

	Pose
	evaluated (const Player & player)
	{
		LayeredPoseBuffers< float > buffers;
		Pose pose(JointCount);

		player.evaluate(body(), pose, buffers);

		return pose;
	}

	/** The angle of a rotation around Y, in degrees. The rotation must be of unit length. */
	float
	degreesOf (const Math::Quaternion< float > & rotation)
	{
		EXPECT_NEAR(rotation.length(), 1.0F, 1e-5F);

		const auto imaginary = rotation.complex();

		return Math::Degree(2.0F * Math::arcTangent2(imaginary[Math::Y], rotation.real()));
	}

	/** The rotation of a joint in the character: its own and those of its ancestors. */
	Math::Quaternion< float >
	turned (const Pose & pose, size_t index)
	{
		auto rotation = pose[index].rotation;

		for ( auto parentIndex = body().joint(index).parentIndex; parentIndex != NoParent; parentIndex = body().joint(static_cast< size_t >(parentIndex)).parentIndex )
		{
			rotation = pose[static_cast< size_t >(parentIndex)].rotation * rotation;
		}

		return rotation.normalized();
	}

	/** The orientation of a joint in the character, in degrees around Y. */
	float
	orientation (const Pose & pose, size_t index)
	{
		return degreesOf(turned(pose, index));
	}

	/** The matrix of each joint in the character: its parent's, then its own. */
	Matrices
	matrices (const Pose & pose)
	{
		Matrices made(JointCount);

		for ( size_t index = 0; index < JointCount; ++index )
		{
			const auto parentIndex = body().joint(index).parentIndex;
			const auto local = pose[index].rotation.toRotationMatrix4();

			made[index] = parentIndex == NoParent ? local : made[static_cast< size_t >(parentIndex)] * local;
		}

		return made;
	}

	/** The matrix of each joint in the character, its orientation half way between those of two poses. */
	Matrices
	halfWay (const Pose & under, const Pose & over)
	{
		Matrices made(JointCount);

		for ( size_t index = 0; index < JointCount; ++index )
		{
			made[index] = Math::Quaternion< float >::slerp(turned(under, index), turned(over, index), 0.5F, 0.0005F).normalized().toRotationMatrix4();
		}

		return made;
	}

	/** Expects the joints of the torso to be oriented alike. */
	void
	expectSameTorso (const Matrices & obtained, const Matrices & expected, float tolerance)
	{
		for ( const auto index : {Spine, Back, Chest, Hand} )
		{
			for ( size_t cell = 0; cell < 16; ++cell )
			{
				EXPECT_NEAR(obtained[index][cell], expected[index][cell], tolerance) << "joint " << index << ", cell " << cell;
			}
		}
	}

	/** To the bit: the comparisons of a quaternion and of a vector have a tolerance. */
	void
	expectSameBits (const JointPose< float > & obtained, const JointPose< float > & expected, size_t index)
	{
		EXPECT_EQ(obtained.rotation.real(), expected.rotation.real()) << "joint " << index;

		for ( const auto axis : {Math::X, Math::Y, Math::Z} )
		{
			EXPECT_EQ(obtained.rotation.complex()[axis], expected.rotation.complex()[axis]) << "joint " << index;
			EXPECT_EQ(obtained.translation[axis], expected.translation[axis]) << "joint " << index;
			EXPECT_EQ(obtained.scale[axis], expected.scale[axis]) << "joint " << index;
		}
	}

	/** Expects joints the overlay does not drive to be exactly, to the bit, where the body puts them. */
	void
	expectUntouched (const Pose & pose, const Player & player, size_t index)
	{
		Pose alone(JointCount);
		Pose scratch(JointCount);
		Pose blend(JointCount);

		player.body().evaluate(body(), alone, scratch, blend);

		expectSameBits(pose[index], alone[index], index);
	}

	/** A player whose body loops a clip. */
	Player
	looping (const ClipPointer & clip)
	{
		Player player;

		EXPECT_TRUE(player.body().play(clip, PlaybackWrap::Loop));

		return player;
	}

	/** Whether a duration is refused wherever one is given. */
	bool
	isRefusedEverywhere (Player & player, const ClipPointer & clip, float seconds)
	{
		return
			!player.playOverlay(0, clip, PlaybackWrap::Loop, {.fadeSeconds = seconds}) &&
			!player.playOverlay(0, clip, PlaybackWrap::Loop, {.returnSeconds = seconds}) &&
			!player.releaseOverlay(0, seconds);
	}

	/** A player whose body holds a pose, with the torso given to overlay 0. */
	Player
	standing (const Angles & angles, OverlayRotation rotation, size_t transitionJoints = 1)
	{
		auto player = looping(still("Stand", angles));

		EXPECT_TRUE(player.setOverlay(0, branch("Spine", transitionJoints), rotation));

		return player;
	}

	/** Lets logic cycles go by and returns the largest turn the chest makes in one of them, in degrees. */
	float
	largestStep (Player & player, int cycles)
	{
		auto largest = 0.0F;

		for ( auto cycle = 0; cycle < cycles; ++cycle )
		{
			const auto before = orientation(evaluated(player), Chest);

			player.advance(Cycle);

			largest = std::max(largest, std::abs(orientation(evaluated(player), Chest) - before));
		}

		return largest;
	}

	/* The hips of the body turn by 20 degrees and its torso stands straight on them; the blow turns its own hips by -30, and
	 * its torso by 10, 10 and 10 more, so its chest looks at 0. */
	constexpr Angles RunPose{20.0F, 5.0F, 0.0F, 0.0F, 0.0F, 0.0F};
	constexpr Angles BlowPose{-30.0F, 40.0F, 10.0F, 10.0F, 10.0F, 25.0F};
}

TEST(AnimationLayers, aMaskCoversTheBranchAndSpreadsItsBorder)
{
	const auto mask = branch("Spine", 3);

	ASSERT_NE(mask, nullptr);
	EXPECT_EQ(mask->jointCount(), JointCount);
	EXPECT_EQ(mask->weight(Hips), 0.0F);
	EXPECT_EQ(mask->weight(Leg), 0.0F);
	EXPECT_FLOAT_EQ(mask->weight(Spine), 1.0F / 3.0F);
	EXPECT_FLOAT_EQ(mask->weight(Back), 2.0F / 3.0F);
	EXPECT_EQ(mask->weight(Chest), 1.0F);
	EXPECT_EQ(mask->weight(Hand), 1.0F);
	EXPECT_EQ(mask->weight(JointCount), 0.0F);
}

TEST(AnimationLayers, aMaskWithoutTransitionIsSharp)
{
	const auto mask = branch("Back", 1);

	ASSERT_NE(mask, nullptr);
	EXPECT_EQ(mask->weight(Spine), 0.0F);
	EXPECT_EQ(mask->weight(Back), 1.0F);
	EXPECT_EQ(mask->weight(Hand), 1.0F);
}

TEST(AnimationLayers, aMaskOfTheRootCoversEverything)
{
	const auto mask = branch("Hips", 1);

	ASSERT_NE(mask, nullptr);

	for ( size_t index = 0; index < JointCount; ++index )
	{
		EXPECT_EQ(mask->weight(index), 1.0F);
	}
}

TEST(AnimationLayers, aMaskThatCannotBeBuiltIsRefused)
{
	EXPECT_FALSE(Mask::fromBranch(body(), "Tail", 1).has_value());
	EXPECT_FALSE(Mask::fromBranch(body(), "Spine", 0).has_value());
	EXPECT_FALSE(Mask::fromBranch(Skeleton< float >{}, "Spine", 1).has_value());

	/* The child before its parent: one pass from the root would read a rank not computed yet. */
	const Skeleton< float > disordered{std::vector< Joint< float > >{joint("Hand", 1), joint("Chest", NoParent)}};

	EXPECT_FALSE(Mask::fromBranch(disordered, "Chest", 1).has_value());
}

TEST(AnimationLayers, theBodyAloneIsTheCrossFader)
{
	const auto player = standing(RunPose, OverlayRotation::Model);
	const auto pose = evaluated(player);

	for ( size_t index = 0; index < JointCount; ++index )
	{
		expectUntouched(pose, player, index);
	}

	EXPECT_EQ(player.overlayWeight(0), 0.0F);
	EXPECT_FALSE(player.isOverlayPlaying(0));
}

TEST(AnimationLayers, theLegsNeverFeelTheOverlay)
{
	for ( const auto rotation : {OverlayRotation::Model, OverlayRotation::Parent} )
	{
		auto player = standing(RunPose, rotation, 3);

		ASSERT_TRUE(player.playOverlay(0, still("Blow", BlowPose), PlaybackWrap::Loop, {.fadeSeconds = 0.1F}));

		for ( auto cycle = 0; cycle < 12; ++cycle )
		{
			player.advance(Cycle);

			const auto pose = evaluated(player);

			expectUntouched(pose, player, Hips);
			expectUntouched(pose, player, Leg);
		}
	}
}

TEST(AnimationLayers, inModelSpaceTheTorsoKeepsTheOrientationOfItsClip)
{
	auto player = standing(RunPose, OverlayRotation::Model);

	ASSERT_TRUE(player.playOverlay(0, still("Blow", BlowPose), PlaybackWrap::Loop, {}));

	const auto pose = evaluated(player);

	/* The clip's own: -30 + 10, then 10 more each time, whatever the 20 degrees of the hips that carry it. */
	EXPECT_NEAR(orientation(pose, Spine), -20.0F, 1e-2F);
	EXPECT_NEAR(orientation(pose, Back), -10.0F, 1e-2F);
	EXPECT_NEAR(orientation(pose, Chest), 0.0F, 1e-2F);
	EXPECT_NEAR(orientation(pose, Hand), 25.0F, 1e-2F);
}

/* Rotations around one axis commute: they would hide a product taken in the wrong order. Here every joint turns around an
 * axis of its own, and the orientations are read on the matrices a renderer skins with, not on the quaternions. */
TEST(AnimationLayers, inModelSpaceTheOrientationIsTheClipsWhateverTheAxes)
{
	const auto tilted = [] (float x, float y, float z, float w) {
		return Math::Quaternion< float >{x, y, z, w}.normalized();
	};

	const auto run = posed("Run", {tilted(0.3F, 0.5F, -0.2F, 0.8F), tilted(-0.4F, 0.1F, 0.2F, 0.9F), tilted(0.2F, -0.3F, 0.4F, 0.8F), tilted(0.1F, 0.6F, 0.1F, 0.7F), tilted(-0.5F, 0.2F, 0.3F, 0.6F), tilted(0.4F, 0.4F, -0.1F, 0.5F)});
	const auto blow = posed("Blow", {tilted(-0.2F, -0.6F, 0.1F, 0.7F), tilted(0.3F, 0.3F, 0.3F, 0.8F), tilted(0.5F, 0.1F, -0.4F, 0.6F), tilted(-0.3F, 0.2F, 0.5F, 0.7F), tilted(0.1F, -0.5F, 0.2F, 0.9F), tilted(-0.1F, 0.3F, 0.6F, 0.4F)});

	auto layered = looping(run);
	ASSERT_TRUE(layered.setOverlay(0, branch("Spine", 1), OverlayRotation::Model));
	ASSERT_TRUE(layered.playOverlay(0, blow, PlaybackWrap::Loop, {}));

	const auto under = evaluated(looping(run));
	const auto over = evaluated(looping(blow));

	expectSameTorso(matrices(evaluated(layered)), matrices(over), 1e-5F);

	/* Half way, each orientation is half way between the two characters', the hips of neither coming into it twice. */
	ASSERT_TRUE(layered.releaseOverlay(0, 0.2F));
	layered.advance(0.1F);
	ASSERT_NEAR(layered.overlayWeight(0), 0.5F, 1e-5F);

	expectSameTorso(matrices(evaluated(layered)), halfWay(under, over), 1e-4F);
}

TEST(AnimationLayers, relativeToTheParentTheTorsoTurnsWithTheHips)
{
	auto player = standing(RunPose, OverlayRotation::Parent);

	ASSERT_TRUE(player.playOverlay(0, still("Blow", BlowPose), PlaybackWrap::Loop, {}));

	const auto pose = evaluated(player);

	/* The hips of the body, 20, then the clip's own angles over them. */
	EXPECT_NEAR(orientation(pose, Spine), 30.0F, 1e-2F);
	EXPECT_NEAR(orientation(pose, Chest), 50.0F, 1e-2F);
	EXPECT_NEAR(orientation(pose, Hand), 75.0F, 1e-2F);
}

TEST(AnimationLayers, theTransitionSharesTheTwistAlongTheSpine)
{
	auto player = standing(RunPose, OverlayRotation::Model, 3);

	ASSERT_TRUE(player.playOverlay(0, still("Blow", BlowPose), PlaybackWrap::Loop, {}));

	const auto pose = evaluated(player);

	/* From the body's 20 to the clip's -20 by a third, from 20 to -10 by two thirds, then the clip's own 0. */
	EXPECT_NEAR(orientation(pose, Spine), 20.0F - (40.0F / 3.0F), 0.05F);
	EXPECT_NEAR(orientation(pose, Back), 20.0F - 20.0F, 0.05F);
	EXPECT_NEAR(orientation(pose, Chest), 0.0F, 0.05F);
}

TEST(AnimationLayers, anOverlayComesInOverItsFade)
{
	auto player = standing(RunPose, OverlayRotation::Model);

	ASSERT_TRUE(player.playOverlay(0, still("Blow", BlowPose), PlaybackWrap::Loop, {.fadeSeconds = 0.2F}));
	EXPECT_NEAR(orientation(evaluated(player), Chest), 20.0F, 1e-2F);

	player.advance(0.1F);
	EXPECT_NEAR(player.overlayWeight(0), 0.5F, 1e-5F);
	EXPECT_NEAR(orientation(evaluated(player), Chest), 10.0F, 0.05F);

	player.advance(0.1F);
	EXPECT_EQ(player.overlayWeight(0), 1.0F);
	EXPECT_NEAR(orientation(evaluated(player), Chest), 0.0F, 1e-2F);
}

TEST(AnimationLayers, theReturnOfAOnceClipEndsWithTheClip)
{
	auto player = standing(RunPose, OverlayRotation::Model);

	ASSERT_TRUE(player.playOverlay(0, still("Blow", BlowPose, 1.0F), PlaybackWrap::Once, {.fadeSeconds = 0.1F, .returnSeconds = 0.2F}));

	player.advance(0.79F);
	EXPECT_TRUE(player.isOverlayPlaying(0));
	EXPECT_EQ(player.overlayWeight(0), 1.0F);

	/* Half of the return, the clip still running: no pose is held. */
	player.advance(0.11F);
	EXPECT_FALSE(player.isOverlayPlaying(0));
	EXPECT_NEAR(player.overlayWeight(0), 0.5F, 1e-4F);
	EXPECT_TRUE(player.overlayClips(0)->isPlaying());

	player.advance(0.11F);
	EXPECT_EQ(player.overlayWeight(0), 0.0F);
	EXPECT_TRUE(player.overlayClips(0)->layers().empty());
	expectUntouched(evaluated(player), player, Chest);
}

TEST(AnimationLayers, theReturnDoesNotDependOnTheSteps)
{
	/* The same 0.9 s: in one step, in ten, in ninety. */
	std::vector< float > weights;

	for ( const auto steps : {1, 10, 90} )
	{
		auto player = standing(RunPose, OverlayRotation::Model);

		ASSERT_TRUE(player.playOverlay(0, still("Blow", BlowPose, 1.0F), PlaybackWrap::Once, {.fadeSeconds = 0.1F, .returnSeconds = 0.2F}));

		for ( auto step = 0; step < steps; ++step )
		{
			player.advance(0.9F / static_cast< float >(steps));
		}

		weights.push_back(player.overlayWeight(0));
	}

	for ( const auto weight : weights )
	{
		EXPECT_NEAR(weight, 0.5F, 1e-4F);
	}
}

TEST(AnimationLayers, aClipShorterThanItsFadesNeverJumps)
{
	auto player = standing(RunPose, OverlayRotation::Model);

	/* 0.1 s of clip for a fade of 0.2 s and a return of 0.3 s: it goes back before it ever fully came. */
	ASSERT_TRUE(player.playOverlay(0, still("Blow", BlowPose, 0.1F), PlaybackWrap::Once, {.fadeSeconds = 0.2F, .returnSeconds = 0.3F}));

	EXPECT_LT(largestStep(player, 12), 1.0F);
	EXPECT_EQ(player.overlayWeight(0), 0.0F);
	EXPECT_NEAR(orientation(evaluated(player), Chest), 20.0F, 1e-2F);
}

TEST(AnimationLayers, aClipWithoutReturnGivesTheJointsBackAtItsEnd)
{
	auto player = standing(RunPose, OverlayRotation::Model);

	ASSERT_TRUE(player.playOverlay(0, still("Blow", BlowPose, 0.5F), PlaybackWrap::Once, {}));

	player.advance(0.4F);
	EXPECT_EQ(player.overlayWeight(0), 1.0F);

	player.advance(0.2F);
	EXPECT_EQ(player.overlayWeight(0), 0.0F);
	EXPECT_TRUE(player.overlayClips(0)->layers().empty());
}

TEST(AnimationLayers, aBlowStartedDuringTheReturnOfAnotherNeverJumps)
{
	auto player = standing(RunPose, OverlayRotation::Model);

	ASSERT_TRUE(player.playOverlay(0, still("First", BlowPose, 1.0F), PlaybackWrap::Once, {.fadeSeconds = 0.2F, .returnSeconds = 0.2F}));

	player.advance(0.9F);

	const auto before = orientation(evaluated(player), Chest);

	ASSERT_TRUE(player.playOverlay(0, still("Second", {0.0F, 0.0F, -20.0F, -20.0F, 0.0F, 0.0F}, 1.0F), PlaybackWrap::Once, {.fadeSeconds = 0.2F, .returnSeconds = 0.2F}));
	EXPECT_NEAR(orientation(evaluated(player), Chest), before, 1e-2F);
	EXPECT_TRUE(player.isOverlayPlaying(0));

	/* 60 degrees at most from one end to the other, over 12 cycles: an eased fade never does more than 1.5 times its mean. */
	EXPECT_LT(largestStep(player, 12), 60.0F / 12.0F * 1.6F);
	EXPECT_NEAR(orientation(evaluated(player), Chest), -40.0F, 0.05F);
}

TEST(AnimationLayers, aLoopStaysUntilItIsReleased)
{
	auto player = standing(RunPose, OverlayRotation::Model);

	ASSERT_TRUE(player.playOverlay(0, still("Guard", BlowPose, 0.5F), PlaybackWrap::Loop, {.fadeSeconds = 0.1F, .returnSeconds = 0.2F}));

	player.advance(10.0F);
	EXPECT_EQ(player.overlayWeight(0), 1.0F);
	EXPECT_TRUE(player.isOverlayPlaying(0));

	ASSERT_TRUE(player.releaseOverlay(0, 0.2F));
	EXPECT_FALSE(player.isOverlayPlaying(0));
	EXPECT_EQ(player.overlayWeight(0), 1.0F);

	player.advance(0.1F);
	EXPECT_NEAR(player.overlayWeight(0), 0.5F, 1e-5F);

	player.advance(0.11F);
	EXPECT_TRUE(player.overlayClips(0)->layers().empty());
}

TEST(AnimationLayers, aReleaseInTheMiddleOfAFadeStartsFromWhereItIs)
{
	auto player = standing(RunPose, OverlayRotation::Model);

	ASSERT_TRUE(player.playOverlay(0, still("Guard", BlowPose), PlaybackWrap::Loop, {.fadeSeconds = 0.2F}));
	player.advance(0.1F);

	ASSERT_TRUE(player.releaseOverlay(0, 0.2F));
	EXPECT_NEAR(player.overlayWeight(0), 0.5F, 1e-5F);

	player.advance(0.1F);
	EXPECT_NEAR(player.overlayWeight(0), 0.25F, 1e-5F);
}

TEST(AnimationLayers, theLastOverlayCoversTheOnesBefore)
{
	auto player = standing(RunPose, OverlayRotation::Model);

	ASSERT_TRUE(player.setOverlay(1, branch("Chest", 1), OverlayRotation::Model));
	ASSERT_TRUE(player.playOverlay(1, still("Reaction", {0.0F, 0.0F, 0.0F, 0.0F, 70.0F, 0.0F}), PlaybackWrap::Loop, {}));
	ASSERT_TRUE(player.playOverlay(0, still("Blow", BlowPose), PlaybackWrap::Loop, {}));

	const auto pose = evaluated(player);

	EXPECT_NEAR(orientation(pose, Back), -10.0F, 1e-2F);
	EXPECT_NEAR(orientation(pose, Chest), 70.0F, 1e-2F);
}

TEST(AnimationLayers, theBodyKeepsItsOwnFadesUnderAnOverlay)
{
	auto player = standing(RunPose, OverlayRotation::Model);

	ASSERT_TRUE(player.playOverlay(0, still("Blow", BlowPose), PlaybackWrap::Loop, {}));
	ASSERT_TRUE(player.body().play(still("Idle", {0.0F, 45.0F, 0.0F, 0.0F, 0.0F, 0.0F}), PlaybackWrap::Loop, 0.2F));

	player.advance(0.1F);

	const auto pose = evaluated(player);

	EXPECT_NEAR(orientation(pose, Hips), 10.0F, 0.05F);
	EXPECT_NEAR(orientation(pose, Chest), 0.0F, 1e-2F);

	player.body().clear();
	EXPECT_TRUE(player.isActive());
}

TEST(AnimationLayers, theStateIsACopy)
{
	auto player = standing(RunPose, OverlayRotation::Model, 3);

	ASSERT_TRUE(player.playOverlay(0, turn("Blow", {.from = RunPose, .to = BlowPose}, 1.0F), PlaybackWrap::Once, {.fadeSeconds = 0.1F, .returnSeconds = 0.2F}));
	player.advance(0.45F);

	auto saved = player;

	/* The first one goes on, is interrupted, then the saved one replays the same cycles. */
	player.advance(0.4F);

	const auto expected = evaluated(player);

	ASSERT_TRUE(player.releaseOverlay(0, 0.0F));

	saved.advance(0.4F);

	const auto replayed = evaluated(saved);

	for ( size_t index = 0; index < JointCount; ++index )
	{
		expectSameBits(replayed[index], expected[index], index);
	}
}

TEST(AnimationLayers, anOverlayThatDoesNotExistIsRefused)
{
	auto player = standing(RunPose, OverlayRotation::Model);

	EXPECT_FALSE(player.setOverlay(Player::MaxOverlays, branch("Spine", 1)));
	EXPECT_FALSE(player.playOverlay(Player::MaxOverlays, still("Blow", BlowPose), PlaybackWrap::Loop, {}));
	EXPECT_FALSE(player.releaseOverlay(Player::MaxOverlays, 0.0F));
	EXPECT_FALSE(player.isOverlayPlaying(Player::MaxOverlays));
	EXPECT_EQ(player.overlayWeight(Player::MaxOverlays), 0.0F);
	EXPECT_EQ(player.overlayClips(Player::MaxOverlays), nullptr);
}

TEST(AnimationLayers, anOverlayWithoutJointsOrWithoutClipIsRefusedAndChangesNothing)
{
	auto player = standing(RunPose, OverlayRotation::Model);
	const auto blow = still("Blow", BlowPose);

	EXPECT_FALSE(player.playOverlay(1, blow, PlaybackWrap::Loop, {})) << "an overlay without joints";
	EXPECT_EQ(player.overlayClips(1), nullptr);

	ASSERT_TRUE(player.playOverlay(0, blow, PlaybackWrap::Loop, {}));

	EXPECT_FALSE(player.setOverlay(0, nullptr));
	EXPECT_FALSE(player.playOverlay(0, nullptr, PlaybackWrap::Loop, {}));
	EXPECT_EQ(player.overlayWeight(0), 1.0F);
	ASSERT_EQ(player.overlayClips(0)->layers().size(), 1U);
}

TEST(AnimationLayers, aWrongDurationIsRefusedAndChangesNothing)
{
	auto player = standing(RunPose, OverlayRotation::Model);
	const auto blow = still("Blow", BlowPose);

	ASSERT_TRUE(player.playOverlay(0, blow, PlaybackWrap::Loop, {}));

	for ( const auto wrong : {-0.1F, std::numeric_limits< float >::quiet_NaN(), std::numeric_limits< float >::infinity()} )
	{
		EXPECT_TRUE(isRefusedEverywhere(player, blow, wrong));

		player.advance(wrong);
	}

	EXPECT_EQ(player.overlayWeight(0), 1.0F);
	ASSERT_EQ(player.overlayClips(0)->layers().size(), 1U);
	EXPECT_EQ(player.overlayClips(0)->layers().front().time, 0.0F);
}

TEST(AnimationLayers, aMaskOfAnotherSkeletonIsNotDrawn)
{
	const Skeleton< float > other{std::vector< Joint< float > >{joint("Hips", NoParent), joint("Spine", 0)}};
	auto player = standing(RunPose, OverlayRotation::Model);

	ASSERT_TRUE(player.setOverlay(0, branchOf(other, "Spine", 1)));
	ASSERT_TRUE(player.playOverlay(0, still("Blow", BlowPose), PlaybackWrap::Loop, {}));

	expectUntouched(evaluated(player), player, Chest);
}

TEST(AnimationLayers, clearDropsTheClipsAndKeepsTheJoints)
{
	auto player = standing(RunPose, OverlayRotation::Model);

	ASSERT_TRUE(player.playOverlay(0, still("Blow", BlowPose), PlaybackWrap::Loop, {}));

	player.clearOverlays();
	EXPECT_EQ(player.overlayWeight(0), 0.0F);
	EXPECT_TRUE(player.isActive()) << "the body still plays";

	player.clear();
	EXPECT_FALSE(player.isActive());

	/* Its joints are still its own; new ones drop what it plays. */
	ASSERT_TRUE(player.playOverlay(0, still("Blow", BlowPose), PlaybackWrap::Loop, {}));
	EXPECT_TRUE(player.isOverlayPlaying(0));
	ASSERT_TRUE(player.setOverlay(0, branch("Chest", 1), OverlayRotation::Parent));
	EXPECT_FALSE(player.isOverlayPlaying(0));
}
