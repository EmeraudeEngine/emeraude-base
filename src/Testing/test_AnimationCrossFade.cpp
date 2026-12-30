/*
 * src/Testing/test_AnimationCrossFade.cpp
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
#include <initializer_list>
#include <iterator>
#include <limits>
#include <memory>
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
#include "Animation/JointPose.hpp"
#include "Animation/LimbReach.hpp" // IWYU pragma: keep (reachWithLimb(), reached through the gait blend: one run asks for it, another asks to remove it)
#include "Animation/PlaybackWrap.hpp"
#include "Animation/Skeleton.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::Animation;

/* The cross-fade between two clips: the mix of two joint poses, the time of a clip, and the stack of the clips that leave
 * while a new one takes over. The point of a cross-fade is that NOTHING jumps, an interruption included: most of these
 * tests follow one joint cycle by cycle and bound the largest step it makes. */

namespace
{
	using Fader = ClipCrossFader< float >;
	using Clip = AnimationClip< float >;
	using ClipPointer = std::shared_ptr< const Clip >;

	/* The logic cycle of the consumers. */
	constexpr auto Cycle{1.0F / 60.0F};

	/** One joint, its bind pose at x = -5. */
	Skeleton< float >
	oneJointSkeleton ()
	{
		Joint< float > joint{};
		joint.name = "Root";
		joint.translation = {-5.0F, 0.0F, 0.0F};

		return Skeleton< float >{std::vector< Joint< float > >{joint}};
	}

	/** The two ends of a movement along X. */
	struct Travel final
	{
		float from{0.0F};
		float to{0.0F};
	};

	/** A clip that moves the joint along X over `duration` seconds. */
	ClipPointer
	slide (const std::string & name, const Travel & travel, float duration)
	{
		AnimationChannel< float > channel{};
		channel.targetIndex = 0;
		channel.target = ChannelTarget::Translation;
		channel.interpolation = ChannelInterpolation::Linear;

		VectorKeyFrame< float > first{};
		first.time = 0.0F;
		first.value = {travel.from, 0.0F, 0.0F};

		VectorKeyFrame< float > last{};
		last.time = duration;
		last.value = {travel.to, 0.0F, 0.0F};

		channel.vectorKeyFrames = {first, last};

		return std::make_shared< const Clip >(name, std::vector< AnimationChannel< float > >{channel});
	}

	/** A clip of one second that holds the joint at one place. */
	ClipPointer
	hold (const std::string & name, float place)
	{
		return slide(name, {.from = place, .to = place}, 1.0F);
	}

	/** Starts a clip; an order refused fails the test. */
	void
	start (Fader & fader, ClipPointer clip, PlaybackWrap wrap, float fadeSeconds = 0.0F, ClipStart how = ClipStart::FromBeginning)
	{
		EXPECT_TRUE(fader.play(std::move(clip), wrap, fadeSeconds, how));
	}

	/** Lets logic cycles go by. */
	void
	run (Fader & fader, int cycles)
	{
		for ( auto cycle = 0; cycle < cycles; ++cycle )
		{
			fader.advance(Cycle);
		}
	}

	/** Where the mixed pose puts the joint. */
	float
	place (const Fader & fader)
	{
		static const auto skeleton = oneJointSkeleton();

		std::array< JointPose< float >, 1 > pose{};
		std::array< JointPose< float >, 1 > scratch{};
		std::array< JointPose< float >, 1 > blendScratch{};

		fader.evaluate(skeleton, pose, scratch, blendScratch);

		return pose[0].translation[Math::X];
	}

	float
	weightSum (const Fader & fader)
	{
		auto sum = 0.0F;

		for ( size_t index = 0; index < fader.layers().size(); ++index )
		{
			sum += fader.weight(index);
		}

		return sum;
	}

	Math::Quaternion< float >
	aroundY (float degrees)
	{
		const auto half = Math::Radian(degrees * 0.5F);

		return {0.0F, Math::sine(half), 0.0F, Math::cosine(half)};
	}

	/** Expects a rotation of unit length around Y, written by q or by -q. */
	void
	expectAroundY (const Math::Quaternion< float > & rotation, float degrees)
	{
		EXPECT_NEAR(rotation.length(), 1.0F, 1e-5F);
		/* |dot| = cos(half the angle between them): 1e-6 is about 0.16 degree. */
		EXPECT_GT(std::abs(Math::Quaternion< float >::dotProduct(rotation, aroundY(degrees))), 1.0F - 1e-6F) << degrees << " degrees";
	}

	/** The signed moves of the joint, one per cycle. */
	struct Steps final
	{
		float lowest{std::numeric_limits< float >::max()};
		float highest{std::numeric_limits< float >::lowest()};
	};

	/** Lets logic cycles go by one at a time and follows the joint. The shares of the clips always add up to 1. */
	Steps
	follow (Fader & fader, int cycles)
	{
		Steps steps{};

		for ( auto cycle = 0; cycle < cycles; ++cycle )
		{
			const auto before = place(fader);

			fader.advance(Cycle);

			const auto step = place(fader) - before;

			steps.lowest = std::min(steps.lowest, step);
			steps.highest = std::max(steps.highest, step);

			EXPECT_NEAR(weightSum(fader), 1.0F, 1e-6F);
		}

		return steps;
	}

	/** Expects so many clips being mixed, all of them at the same phase. */
	void
	expectInPhase (const Fader & fader, size_t clipCount)
	{
		const auto layers = fader.layers();

		ASSERT_EQ(layers.size(), clipCount);

		const auto & newest = layers.back();

		for ( const auto & layer : layers )
		{
			EXPECT_NEAR(layer.time / layer.clip->duration(), newest.time / newest.clip->duration(), 1e-6F);
		}
	}

	/** Sends the joint back and forth, a new clip every few cycles, never one finished fade: the largest jump at an order. */
	float
	largestJumpAtAnOrder (int cyclesBetween)
	{
		Fader fader;

		start(fader, hold("Start", 0.0F), PlaybackWrap::Loop);
		fader.advance(Cycle);

		auto largestJump = 0.0F;

		for ( auto order = 1; order <= 40; ++order )
		{
			const auto before = place(fader);

			start(fader, hold("Clip", order % 2 == 0 ? 0.0F : 1.0F), PlaybackWrap::Loop, 0.2F);
			EXPECT_LE(fader.layers().size(), Fader::MaxLayers);
			EXPECT_NEAR(weightSum(fader), 1.0F, 1e-6F);

			largestJump = std::max(largestJump, std::abs(place(fader) - before));

			run(fader, cyclesBetween);
		}

		return largestJump;
	}
}

/* ---- The time of a clip ---- */

TEST(AnimationPlaybackWrap, onceHoldsTheLastFrameAndSaysSo)
{
	const auto inside = wrapPlaybackTime(0.4F, 1.0F, PlaybackWrap::Once);

	EXPECT_FLOAT_EQ(inside.time, 0.4F);
	EXPECT_FALSE(inside.ended);

	const auto end = wrapPlaybackTime(1.0F, 1.0F, PlaybackWrap::Once);

	EXPECT_FLOAT_EQ(end.time, 1.0F);
	EXPECT_TRUE(end.ended);
	EXPECT_FLOAT_EQ(wrapPlaybackTime(7.0F, 1.0F, PlaybackWrap::Once).time, 1.0F);
	EXPECT_FLOAT_EQ(wrapPlaybackTime(-3.0F, 1.0F, PlaybackWrap::Once).time, 0.0F);
}

TEST(AnimationPlaybackWrap, loopAndPingPongStayInsideInBothDirections)
{
	EXPECT_FLOAT_EQ(wrapPlaybackTime(2.25F, 1.0F, PlaybackWrap::Loop).time, 0.25F);
	EXPECT_FLOAT_EQ(wrapPlaybackTime(-0.25F, 1.0F, PlaybackWrap::Loop).time, 0.75F);
	EXPECT_FLOAT_EQ(wrapPlaybackTime(1.25F, 1.0F, PlaybackWrap::PingPong).time, 0.75F);
	EXPECT_FLOAT_EQ(wrapPlaybackTime(2.25F, 1.0F, PlaybackWrap::PingPong).time, 0.25F);
	EXPECT_FLOAT_EQ(wrapPlaybackTime(-0.25F, 1.0F, PlaybackWrap::PingPong).time, 0.25F);
	EXPECT_FALSE(wrapPlaybackTime(9.0F, 1.0F, PlaybackWrap::Loop).ended);
	EXPECT_FALSE(wrapPlaybackTime(9.0F, 1.0F, PlaybackWrap::PingPong).ended);
}

TEST(AnimationPlaybackWrap, aClipWithoutDurationIsItsOnlyFrame)
{
	/* A consumer waits for the end of a Once clip: one that never ended would hold it for ever. */
	EXPECT_TRUE(wrapPlaybackTime(0.0F, 0.0F, PlaybackWrap::Once).ended);
	EXPECT_FALSE(wrapPlaybackTime(3.0F, 0.0F, PlaybackWrap::Loop).ended);
	EXPECT_FLOAT_EQ(wrapPlaybackTime(3.0F, 0.0F, PlaybackWrap::Loop).time, 0.0F);
	EXPECT_FLOAT_EQ(wrapPlaybackTime(3.0F, 0.0F, PlaybackWrap::PingPong).time, 0.0F);
}

/* ---- The mix of two poses ---- */

TEST(AnimationJointPose, theEndsAreTheTwoPosesUntouched)
{
	const JointPose< float > from{.translation = {1.0F, 2.0F, 3.0F}, .rotation = aroundY(10.0F), .scale = {1.0F, 1.0F, 1.0F}};
	const JointPose< float > to{.translation = {5.0F, 6.0F, 7.0F}, .rotation = aroundY(80.0F), .scale = {2.0F, 2.0F, 2.0F}};

	EXPECT_EQ(mixJointPose(from, to, 0.0F).translation, from.translation);
	EXPECT_EQ(mixJointPose(from, to, 0.0F).rotation, from.rotation);
	EXPECT_EQ(mixJointPose(from, to, 1.0F).translation, to.translation);
	EXPECT_EQ(mixJointPose(from, to, 1.0F).rotation, to.rotation);
	EXPECT_EQ(mixJointPose(from, to, 1.0F).scale, to.scale);
}

TEST(AnimationJointPose, theMiddleIsHalfWay)
{
	const JointPose< float > from{.translation = {1.0F, 2.0F, 3.0F}, .rotation = aroundY(10.0F), .scale = {1.0F, 1.0F, 1.0F}};
	const JointPose< float > to{.translation = {5.0F, 6.0F, 7.0F}, .rotation = aroundY(80.0F), .scale = {2.0F, 3.0F, 4.0F}};
	const auto middle = mixJointPose(from, to, 0.5F);
	const auto expected = aroundY(45.0F);

	EXPECT_FLOAT_EQ(middle.translation[Math::X], 3.0F);
	EXPECT_FLOAT_EQ(middle.translation[Math::Z], 5.0F);
	EXPECT_FLOAT_EQ(middle.scale[Math::Y], 2.0F);
	EXPECT_NEAR(middle.rotation[Math::Y], expected[Math::Y], 1e-6F);
	EXPECT_NEAR(middle.rotation[Math::W], expected[Math::W], 1e-6F);
}

TEST(AnimationJointPose, theRotationTakesTheShortArcAndStaysOfUnitLength)
{
	/* The same rotation is written by q and by -q: a mix that forgets it turns the joint the long way round. */
	const JointPose< float > from{.translation = {}, .rotation = aroundY(10.0F), .scale = {1.0F, 1.0F, 1.0F}};

	for ( const auto degrees : {10.0F, 12.0F, 30.0F, 44.0F, 90.0F, 179.0F} )
	{
		const auto target = aroundY(10.0F + degrees);

		for ( const auto & rotation : {target, -target} )
		{
			const JointPose< float > to{.translation = {}, .rotation = rotation, .scale = {1.0F, 1.0F, 1.0F}};

			for ( const auto weight : {0.1F, 0.5F, 0.9F} )
			{
				expectAroundY(mixJointPose(from, to, weight).rotation, 10.0F + (degrees * weight));
			}
		}
	}
}

TEST(AnimationJointPose, whatAClipDoesNotDriveKeepsTheBindPose)
{
	auto channels = std::vector< AnimationChannel< float > >(2);
	channels[0].targetIndex = 7;
	channels[0].target = ChannelTarget::Translation;
	channels[1].targetIndex = 0;
	channels[1].target = ChannelTarget::Scale;
	channels[1].vectorKeyFrames.resize(1);
	channels[1].vectorKeyFrames[0].value = {2.0F, 2.0F, 2.0F};

	std::array< JointPose< float >, 1 > pose{};

	sampleClipPose(Clip{"Scale", channels}, oneJointSkeleton(), 0.0F, std::span< JointPose< float > >{pose});

	EXPECT_FLOAT_EQ(pose[0].translation[Math::X], -5.0F);
	EXPECT_FLOAT_EQ(pose[0].scale[Math::X], 2.0F);
}

TEST(AnimationJointPose, aRotationTrackStaysOfUnitLengthBetweenItsKeys)
{
	/* Two keys 30 degrees apart are under the slerp's linear threshold. */
	AnimationChannel< float > channel{};
	channel.target = ChannelTarget::Rotation;
	channel.interpolation = ChannelInterpolation::Linear;
	channel.quaternionKeyFrames.resize(2);
	channel.quaternionKeyFrames[0].time = 0.0F;
	channel.quaternionKeyFrames[0].value = aroundY(0.0F);
	channel.quaternionKeyFrames[1].time = 1.0F;
	channel.quaternionKeyFrames[1].value = aroundY(30.0F);

	EXPECT_NEAR(channel.sampleQuaternion(0.5F).length(), 1.0F, 1e-6F);
}

/* ---- The stack of clips ---- */

TEST(AnimationCrossFade, nothingPlayingIsTheBindPose)
{
	Fader fader;

	fader.advance(Cycle);

	EXPECT_FALSE(fader.isPlaying());
	EXPECT_FALSE(fader.isFading());
	EXPECT_FLOAT_EQ(fader.weight(0), 0.0F);
	EXPECT_FLOAT_EQ(place(fader), -5.0F);
}

TEST(AnimationCrossFade, theFirstClipDoesNotFadeInFromTheBindPose)
{
	Fader fader;

	start(fader, hold("Idle", 1.0F), PlaybackWrap::Loop, 0.5F);
	EXPECT_FLOAT_EQ(place(fader), 1.0F);
	EXPECT_FALSE(fader.isFading());
}

TEST(AnimationCrossFade, withoutAFadeAClipReplacesTheOtherAtOnce)
{
	Fader fader;

	start(fader, hold("Idle", 1.0F), PlaybackWrap::Loop);
	fader.advance(Cycle);
	start(fader, hold("Hit", 2.0F), PlaybackWrap::Once);

	EXPECT_EQ(fader.layers().size(), 1U);
	EXPECT_FLOAT_EQ(place(fader), 2.0F);
}

TEST(AnimationCrossFade, aFadeGoesFromOneClipToTheOtherWithoutAStep)
{
	Fader fader;

	start(fader, hold("Idle", 0.0F), PlaybackWrap::Loop);
	start(fader, hold("Walk", 1.0F), PlaybackWrap::Loop, 0.2F);
	EXPECT_FLOAT_EQ(place(fader), 0.0F);

	/* 0.2 s are 12 cycles, one more for the rounding of their sum; the steepest slope of the ease is 1.5. */
	const auto steps = follow(fader, 11);

	EXPECT_GE(steps.lowest, 0.0F);
	EXPECT_LE(steps.highest, (1.5F / 12.0F) + 1e-4F);
	EXPECT_TRUE(fader.isFading());

	const auto lastSteps = follow(fader, 2);

	EXPECT_GE(lastSteps.lowest, 0.0F);
	EXPECT_LE(lastSteps.highest, (1.5F / 12.0F) + 1e-4F);
	EXPECT_FLOAT_EQ(place(fader), 1.0F);
	EXPECT_EQ(fader.layers().size(), 1U);
}

TEST(AnimationCrossFade, theClipThatLeavesKeepsPlaying)
{
	Fader fader;

	start(fader, slide("Walk", {.from = 0.0F, .to = 10.0F}, 10.0F), PlaybackWrap::Loop);
	start(fader, hold("Idle", 0.0F), PlaybackWrap::Loop, 1.0F);

	run(fader, 30);

	EXPECT_NEAR(fader.layers()[0].time, 0.5F, 1e-5F);
	EXPECT_NEAR(place(fader), 0.5F * 0.5F, 1e-4F);
}

TEST(AnimationCrossFade, anInterruptedFadeDoesNotJump)
{
	Fader fader;

	start(fader, hold("Idle", 0.0F), PlaybackWrap::Loop);
	start(fader, hold("Walk", 1.0F), PlaybackWrap::Loop, 0.2F);

	run(fader, 6);

	const auto before = place(fader);

	EXPECT_NEAR(before, 0.5F, 1e-4F);

	start(fader, hold("Hit", -1.0F), PlaybackWrap::Once, 0.1F);
	EXPECT_FLOAT_EQ(place(fader), before);
	EXPECT_EQ(fader.layers().size(), 3U);
	EXPECT_NEAR(weightSum(fader), 1.0F, 1e-6F);

	/* 2 units at most between the two ends, over 6 cycles, at the steepest slope; plus the first fade still going. */
	constexpr auto LargestStep = (2.0F * 1.5F / 6.0F) + (1.5F / 12.0F);
	const auto steps = follow(fader, 12);

	EXPECT_GE(steps.lowest, -LargestStep);
	EXPECT_LE(steps.highest, LargestStep);
	EXPECT_FLOAT_EQ(place(fader), -1.0F);
	EXPECT_EQ(fader.layers().size(), 1U);
}

TEST(AnimationCrossFade, aClipNeverSeenLeavesNothingToFadeFrom)
{
	Fader fader;

	start(fader, hold("Idle", 0.0F), PlaybackWrap::Loop);
	fader.advance(Cycle);

	/* Three orders in the same cycle: only the last one counts. */
	start(fader, hold("Walk", 1.0F), PlaybackWrap::Loop, 0.2F);
	start(fader, hold("Run", 2.0F), PlaybackWrap::Loop, 0.2F);
	start(fader, hold("Hit", 3.0F), PlaybackWrap::Once, 0.2F);

	ASSERT_EQ(fader.layers().size(), 2U);
	EXPECT_EQ(fader.layers()[0].clip->name(), "Idle");
	EXPECT_EQ(fader.layers()[1].clip->name(), "Hit");
}

TEST(AnimationCrossFade, theStackIsBoundedAndDroppingAClipHardlyShows)
{
	/* 0.066 at the worst, every three cycles. Dropping the OLDEST clip instead of the lightest jumps by 0.77. */
	for ( const auto cyclesBetween : {1, 2, 3, 5} )
	{
		EXPECT_LE(largestJumpAtAnOrder(cyclesBetween), 0.07F) << "an order every " << cyclesBetween << " cycles";
	}
}

TEST(AnimationCrossFade, aOnceClipEndsWhileItStillFades)
{
	Fader fader;

	start(fader, hold("Idle", 0.0F), PlaybackWrap::Loop);
	start(fader, slide("Twitch", {.from = 0.0F, .to = 1.0F}, 0.05F), PlaybackWrap::Once, 0.2F);

	run(fader, 4);

	EXPECT_FALSE(fader.isPlaying());
	EXPECT_TRUE(fader.isFading());

	run(fader, 12);

	EXPECT_FALSE(fader.isPlaying());
	EXPECT_FALSE(fader.isFading());
	EXPECT_FLOAT_EQ(place(fader), 1.0F);
}

TEST(AnimationCrossFade, twoGaitsInPhaseStayInPhaseDuringTheWholeFade)
{
	Fader fader;

	/* A walk of 1 s and a run of 0.6 s: each one's place is its own phase. */
	start(fader, slide("Walk", {.from = 0.0F, .to = 1.0F}, 1.0F), PlaybackWrap::Loop);

	run(fader, 21);

	const auto phase = place(fader);

	start(fader, slide("Run", {.from = 0.0F, .to = 1.0F}, 0.6F), PlaybackWrap::Loop, 0.2F, ClipStart::InPhase);
	EXPECT_NEAR(fader.layers().back().time / 0.6F, phase, 1e-6F);

	for ( auto cycle = 0; cycle < 11; ++cycle )
	{
		fader.advance(Cycle);
		expectInPhase(fader, 2U);
	}

	/* The new gait leads: its own rate, not the rate of the one that leaves. */
	EXPECT_NEAR(fader.layers().back().time, (phase * 0.6F) + (11.0F * Cycle), 1e-5F);

	/* Interrupted on the way back: still in phase, all three of them. */
	start(fader, slide("Walk", {.from = 0.0F, .to = 1.0F}, 1.0F), PlaybackWrap::Loop, 0.2F, ClipStart::InPhase);
	expectInPhase(fader, 3U);
	fader.advance(Cycle * 0.5F);
	expectInPhase(fader, 3U);
}

TEST(AnimationCrossFade, aOnceClipHasNoPhaseToFollow)
{
	Fader fader;

	start(fader, slide("Walk", {.from = 0.0F, .to = 1.0F}, 1.0F), PlaybackWrap::Loop);

	run(fader, 21);

	start(fader, slide("Hit", {.from = 0.0F, .to = 1.0F}, 1.0F), PlaybackWrap::Once, 0.2F, ClipStart::InPhase);
	ASSERT_EQ(fader.layers().size(), 2U);
	EXPECT_FLOAT_EQ(fader.layers()[1].time, 0.0F);
	EXPECT_FALSE(fader.layers()[0].followsAbove);
}

TEST(AnimationCrossFade, theSpeedIsTheNewestClipsAlone)
{
	Fader fader;

	ASSERT_TRUE(fader.setSpeed(2.0F));
	start(fader, slide("Run", {.from = 0.0F, .to = 0.0F}, 100.0F), PlaybackWrap::Loop);
	start(fader, slide("Idle", {.from = 1.0F, .to = 1.0F}, 100.0F), PlaybackWrap::Loop, 1.0F);
	ASSERT_TRUE(fader.setSpeed(0.5F));

	run(fader, 30);

	ASSERT_EQ(fader.layers().size(), 2U);
	EXPECT_NEAR(fader.layers()[0].time, 1.0F, 1e-5F);
	EXPECT_NEAR(fader.layers()[1].time, 0.25F, 1e-5F);
	EXPECT_NEAR(fader.weight(1), 0.5F, 1e-5F);
}

TEST(AnimationCrossFade, aCopyIsACompleteSavedState)
{
	/* What a rollback needs: from the same state and the same steps, the same pose to the last bit. */
	Fader fader;

	start(fader, slide("Walk", {.from = 0.0F, .to = 3.0F}, 1.0F), PlaybackWrap::Loop);
	fader.advance(Cycle);
	start(fader, slide("Run", {.from = 7.0F, .to = 11.0F}, 0.6F), PlaybackWrap::Loop, 0.2F, ClipStart::InPhase);
	fader.advance(Cycle);
	start(fader, slide("Hit", {.from = -3.0F, .to = 5.0F}, 0.5F), PlaybackWrap::Once, 0.1F);
	fader.advance(Cycle);

	const auto saved = fader;
	std::vector< float > first;

	for ( auto cycle = 0; cycle < 20; ++cycle )
	{
		fader.advance(Cycle);
		first.push_back(place(fader));
	}

	fader = saved;

	for ( auto cycle = 0; cycle < 20; ++cycle )
	{
		fader.advance(Cycle);
		EXPECT_EQ(place(fader), first[static_cast< size_t >(cycle)]);
	}
}

TEST(AnimationCrossFade, theCoverageIsWhatAClipHidesOfTheOlderOnes)
{
	Fader fader;

	EXPECT_EQ(fader.coverage(0), 0.0F);

	start(fader, hold("Idle", 0.0F), PlaybackWrap::Loop);
	start(fader, hold("Walk", 1.0F), PlaybackWrap::Loop, 0.2F);
	fader.advance(0.05F);

	/* The oldest one has nothing under it to show; the other is at a quarter of its fade, eased. */
	EXPECT_EQ(fader.coverage(0), 1.0F);
	EXPECT_NEAR(fader.coverage(1), 0.15625F, 1e-6F);
	EXPECT_FLOAT_EQ(fader.weight(0), 1.0F - fader.coverage(1));
	EXPECT_EQ(fader.coverage(2), 0.0F);
}

TEST(AnimationCrossFade, badOrdersAreRefusedAndChangeNothing)
{
	constexpr auto NaN = std::numeric_limits< float >::quiet_NaN();
	constexpr auto Infinity = std::numeric_limits< float >::infinity();

	Fader fader;

	start(fader, hold("Idle", 1.0F), PlaybackWrap::Loop);
	fader.advance(Cycle);

	const auto time = fader.layers()[0].time;

	EXPECT_FALSE(fader.play(nullptr, PlaybackWrap::Loop));
	EXPECT_FALSE(fader.play(hold("Walk", 2.0F), PlaybackWrap::Loop, -0.1F));
	EXPECT_FALSE(fader.play(hold("Walk", 2.0F), PlaybackWrap::Loop, NaN));
	EXPECT_FALSE(fader.play(hold("Walk", 2.0F), PlaybackWrap::Loop, Infinity));
	EXPECT_FALSE(fader.setSpeed(NaN));
	EXPECT_FALSE(fader.setSpeed(Infinity));

	fader.advance(NaN);
	fader.advance(-1.0F);

	ASSERT_EQ(fader.layers().size(), 1U);
	EXPECT_EQ(fader.layers()[0].time, time);
	EXPECT_FLOAT_EQ(fader.speed(), 1.0F);
	EXPECT_FLOAT_EQ(place(fader), 1.0F);
}
