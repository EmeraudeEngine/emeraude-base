/*
 * src/Testing/test_AnimationGait.cpp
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
#include <numbers>
#include <optional>
#include <ranges>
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
#include "Animation/GaitAnalysis.hpp"
#include "Animation/GaitBlend.hpp"
#include "Animation/Joint.hpp"
#include "Animation/JointPose.hpp"
#include "Animation/LimbReach.hpp"
#include "Animation/PlaybackWrap.hpp"
#include "Animation/Skeleton.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::Animation;

/* The walk and the run of a character: finding when its feet land and how fast its ground goes by (analyzeGait()), and mixing
 * its rest, its walk and its run by its speed (GaitBlend), alone and as a layer of a ClipCrossFader. The feet are moved by
 * their own translations, so what each one does is written in the test: on the ground it goes back at a constant speed, in the
 * air it comes forward again. */

namespace
{
	using Clip = AnimationClip< float >;
	using ClipPointer = std::shared_ptr< const Clip >;
	using Blend = GaitBlend< float >;
	using State = GaitState< float >;
	using Fader = ClipCrossFader< float >;
	using Direction = Math::Vector< 3, float >;
	using Pose = std::array< JointPose< float >, 4 >;

	/* The logic cycle of the consumers. */
	constexpr auto Cycle{1.0F / 60.0F};

	/* The skeleton: the hips carry the two feet and the head. */
	constexpr size_t LeftFoot{1};
	constexpr size_t RightFoot{2};
	constexpr size_t Head{3};
	constexpr auto HipHeight{1.0F};

	const Skeleton< float > &
	body ()
	{
		static const auto skeleton = [] {
			const auto joint = [] (const std::string & name, int32_t parentIndex, const Direction & translation) {
				Joint< float > made{};
				made.name = name;
				made.parentIndex = parentIndex;
				made.translation = translation;

				return made;
			};

			return Skeleton< float >{std::vector< Joint< float > >{
				joint("Hips", NoParent, {0.0F, HipHeight, 0.0F}),
				joint("LeftFoot", 0, {0.1F, -HipHeight, 0.0F}),
				joint("RightFoot", 0, {-0.1F, -HipHeight, 0.0F}),
				joint("Head", 0, {0.0F, 0.6F, 0.0F})
			}};
		}();

		return skeleton;
	}

	const FootJoints Feet{.left = "LeftFoot", .right = "RightFoot"};

	/** How a test clip walks. */
	struct Walk final
	{
		float duration{1.0F};
		float speed{1.5F};
		float leftContact{0.0F};
		float rightContact{0.5F};
		/** The share of the cycle a foot stays on the ground. */
		float stance{0.6F};
		/** The way the body goes. */
		Direction direction{0.0F, 0.0F, 1.0F};
		/** Where the head is, a mark of the clip: its height over the hips. */
		float head{0.6F};
	};

	/** The channel of one foot: down from its contact, going back at the speed of the walk; then up, coming forward. */
	AnimationChannel< float >
	footOf (const Walk & walk, size_t index)
	{
		constexpr size_t KeyCount{240};

		const auto contact = index == LeftFoot ? walk.leftContact : walk.rightContact;
		const auto side = index == LeftFoot ? 0.1F : -0.1F;
		const auto reach = walk.speed * walk.duration * walk.stance * 0.5F;

		AnimationChannel< float > channel{};
		channel.targetIndex = static_cast< int32_t >(index);
		channel.target = ChannelTarget::Translation;
		channel.interpolation = ChannelInterpolation::Linear;

		for ( size_t key = 0; key <= KeyCount; ++key )
		{
			const auto phase = static_cast< float >(key) / static_cast< float >(KeyCount);
			auto since = phase - contact;
			since -= std::floor(since);

			auto forward = 0.0F;
			auto height = 0.0F;

			if ( since < walk.stance )
			{
				forward = reach * (1.0F - (2.0F * since / walk.stance));
			}
			else
			{
				const auto air = (since - walk.stance) / (1.0F - walk.stance);

				forward = -reach * Math::cosine(air * std::numbers::pi_v< float >);
				height = 0.15F * Math::sine(air * std::numbers::pi_v< float >);
			}

			VectorKeyFrame< float > made{};
			made.time = phase * walk.duration;
			made.value = (walk.direction * forward) + Direction{side, height - HipHeight, 0.0F};

			channel.vectorKeyFrames.push_back(made);
		}

		return channel;
	}

	/** The channel that holds the head at a place over the hips for the whole clip. */
	AnimationChannel< float >
	headAt (const Direction & place, float duration)
	{
		VectorKeyFrame< float > first{};
		first.value = place;

		auto last = first;
		last.time = duration;

		AnimationChannel< float > channel{};
		channel.targetIndex = static_cast< int32_t >(Head);
		channel.target = ChannelTarget::Translation;
		channel.interpolation = ChannelInterpolation::Linear;
		channel.vectorKeyFrames = {first, last};

		return channel;
	}

	ClipPointer
	clipOf (const std::string & name, const Walk & walk)
	{
		return std::make_shared< const Clip >(name, std::vector< AnimationChannel< float > >{footOf(walk, LeftFoot), footOf(walk, RightFoot), headAt({0.0F, walk.head, 0.0F}, walk.duration)});
	}

	/** Where a foot is at some point of its cycle, counted from its landing. */
	struct Place final
	{
		float since{0.0F};
		float forward{0.0F};
		float height{0.0F};
	};

	/** A cycle of one second whose feet follow a line of places, each from its own landing. */
	ClipPointer
	clipThrough (const std::vector< Place > & places, float leftContact, float rightContact)
	{
		constexpr size_t KeyCount{400};

		const auto at = [&places] (float since) {
			const auto next = std::ranges::find_if(places, [since] (const Place & place) {
				return place.since > since;
			});
			const auto & to = *next;
			const auto & from = *std::prev(next);
			const auto share = (since - from.since) / (to.since - from.since);

			return std::array{from.forward + ((to.forward - from.forward) * share), from.height + ((to.height - from.height) * share)};
		};

		std::vector< AnimationChannel< float > > channels;

		for ( const auto index : {LeftFoot, RightFoot} )
		{
			AnimationChannel< float > channel{};
			channel.targetIndex = static_cast< int32_t >(index);
			channel.target = ChannelTarget::Translation;
			channel.interpolation = ChannelInterpolation::Linear;

			for ( size_t key = 0; key <= KeyCount; ++key )
			{
				const auto phase = static_cast< float >(key) / static_cast< float >(KeyCount);
				auto since = phase - (index == LeftFoot ? leftContact : rightContact);
				since -= std::floor(since);

				const auto [forward, height] = at(since);

				VectorKeyFrame< float > made{};
				made.time = phase;
				made.value = {index == LeftFoot ? 0.1F : -0.1F, height - HipHeight, forward};

				channel.vectorKeyFrames.push_back(made);
			}

			channels.push_back(std::move(channel));
		}

		return std::make_shared< const Clip >("cycle", std::move(channels));
	}

	/** A rest: the feet stay under the hips, the head is at a height. */
	ClipPointer
	restOf (float head = 0.4F, float duration = 3.0F)
	{
		return std::make_shared< const Clip >("rest", std::vector< AnimationChannel< float > >{headAt({0.0F, head, 0.0F}, duration)});
	}

	/** The gait the blend needs, from what the clip was made with. */
	Gait< float >
	gaitOf (const std::string & name, const Walk & walk)
	{
		return {.clip = clipOf(name, walk), .leftContact = walk.leftContact, .rightContact = walk.rightContact, .velocity = walk.direction * walk.speed};
	}

	/* A walk and a run that have nothing in common: neither their length, nor the instant their feet land, nor an even step.
	 * The stances overlap, so that a foot is down at the same time in both. */
	const Walk Slow{.duration = 1.2F, .speed = 1.5F, .leftContact = 0.10F, .rightContact = 0.58F, .stance = 0.6F, .direction = {0.0F, 0.0F, 1.0F}, .head = 0.6F};
	const Walk Fast{.duration = 0.7F, .speed = 4.0F, .leftContact = 0.75F, .rightContact = 0.29F, .stance = 0.4F, .direction = {0.0F, 0.0F, 1.0F}, .head = 0.8F};

	/** Straight ahead. */
	Direction
	ahead (float speed)
	{
		return {0.0F, 0.0F, speed};
	}

	/** The share of a clip in the pose, by its name. */
	float
	shareOf (const Blend & blend, const Direction & velocity, const std::string & name)
	{
		auto share = 0.0F;

		for ( const auto & part : blend.parts({.velocity = velocity}) )
		{
			share += part.clip->name() == name ? part.weight : 0.0F;
		}

		return share;
	}

	/** The time inside a clip that is alone at this velocity. */
	float
	timeAt (const Blend & blend, const Direction & velocity, float stride)
	{
		const auto parts = blend.parts({.velocity = velocity, .stride = stride});

		EXPECT_EQ(parts.size(), 1U);

		return parts.front().time;
	}

	std::shared_ptr< const Blend >
	locomotion ()
	{
		auto blend = Blend::build("move", restOf(), std::array{gaitOf("walk", Slow), gaitOf("run", Fast)});

		EXPECT_TRUE(blend.has_value());

		if ( !blend.has_value() )
		{
			return nullptr;
		}

		return std::make_shared< const Blend >(*std::move(blend));
	}

	Pose
	evaluated (const Blend & blend, const State & state)
	{
		Pose pose{};
		Pose scratch{};

		blend.evaluate(state, body(), pose, scratch);

		return pose;
	}

	Pose
	evaluated (const Fader & fader)
	{
		Pose pose{};
		Pose scratch{};
		Pose blendScratch{};

		fader.evaluate(body(), pose, scratch, blendScratch);

		return pose;
	}

	float
	forwardOf (const Pose & pose, size_t foot)
	{
		return pose.at(foot).translation[Math::Z];
	}

	float
	headOf (const Pose & pose)
	{
		return pose.at(Head).translation[Math::Y];
	}

	/** The largest move of a joint between two poses. */
	float
	largestMove (const Pose & before, const Pose & after)
	{
		auto largest = 0.0F;

		for ( size_t index = 0; index < before.size(); ++index )
		{
			largest = std::max(largest, (after.at(index).translation - before.at(index).translation).length());
		}

		return largest;
	}

	/** Runs a fader for some cycles. */
	void
	run (Fader & fader, int cycles)
	{
		for ( auto cycle = 0; cycle < cycles; ++cycle )
		{
			fader.advance(Cycle);
		}
	}

	/** What analyzeGait() finds in a clip that walks. */
	GaitCycle< float >
	cycleOf (const Clip & clip)
	{
		const auto cycle = analyzeGait(clip, body(), Feet);

		EXPECT_TRUE(cycle.has_value());

		return cycle.value_or(GaitCycle< float >{});
	}

	/** Whether a blend can be made of a rest and this gait. */
	bool
	accepts (const Gait< float > & gait)
	{
		return Blend::build("move", restOf(), std::array{gait}).has_value();
	}

	/** The distance between two phases, round the cycle. */
	float
	phaseGap (float first, float second)
	{
		const auto gap = std::abs(first - second);

		return std::min(gap, 1.0F - gap);
	}

	/** The time of a clip never leaves it, and goes round without a jump. */
	void
	expectTimeGoesRound (const Blend & blend, const Walk & gait)
	{
		const auto duration = gait.duration;
		auto before = timeAt(blend, ahead(gait.speed), 0.999F);

		for ( auto step = 0; step < 1000; ++step )
		{
			const auto time = timeAt(blend, ahead(gait.speed), static_cast< float >(step) * 0.001F);

			EXPECT_GE(time, 0.0F);
			EXPECT_LT(time, duration);
			EXPECT_LT(phaseGap(time / duration, before / duration), 0.002F) << gait.speed << " at " << step;

			before = time;
		}
	}

	/**
	 * Walks for five seconds at a settled speed, and checks that the left foot goes back as fast as the body goes forward while
	 * it is down. Returns how many cycles were checked.
	 */
	int
	cyclesWithTheFootDown (const Blend & blend, float speed)
	{
		/* When the left foot leaves the ground in the run, the first of the two clips where it does, as a place in the stride. */
		const auto leaves = 0.5F * Fast.stance / (Fast.rightContact - Fast.leftContact + 1.0F);

		State state{.velocity = ahead(speed)};
		auto before = evaluated(blend, state);
		auto down = 0;

		for ( auto cycle = 0; cycle < 300; ++cycle )
		{
			const auto strideBefore = state.stride;

			blend.advance(state, Cycle, ahead(speed));

			const auto after = evaluated(blend, state);

			if ( strideBefore > 0.02F && state.stride > strideBefore && state.stride < leaves - 0.005F )
			{
				EXPECT_NEAR(forwardOf(before, LeftFoot) - forwardOf(after, LeftFoot), speed * Cycle, speed * Cycle * 0.01F) << "at " << speed << " m/s, stride " << state.stride;
				EXPECT_NEAR(after.at(LeftFoot).translation[Math::Y], -HipHeight, 1e-5F);

				++down;
			}

			before = after;
		}

		return down;
	}

	/** A velocity by its direction, from straight ahead toward the left (+X). */
	Direction
	way (float speed, float degrees)
	{
		constexpr auto RadiansPerDegree{std::numbers::pi_v< float > / 180.0F};

		return {speed * Math::sine(degrees * RadiansPerDegree), 0.0F, speed * Math::cosine(degrees * RadiansPerDegree)};
	}

	/** A walk made for a direction. No two have the same rhythm, nor land at the same instant. */
	Gait< float >
	gaitToward (const std::string & name, float speed, float degrees)
	{
		const auto turn = degrees / 360.0F;
		Walk walk{.duration = 1.2F - (0.05F * speed) - (0.2F * turn), .speed = speed, .leftContact = 0.1F + (0.5F * turn), .rightContact = 0.0F, .stance = 0.6F, .direction = way(1.0F, degrees), .head = 0.6F};
		walk.rightContact = walk.leftContact + 0.5F;
		walk.rightContact -= std::floor(walk.rightContact);

		return gaitOf(name + " " + std::to_string(static_cast< int >(degrees)), walk);
	}

	Pace< float >
	paceOf (float speed, const std::vector< float > & directions)
	{
		Pace< float > pace;

		for ( const auto degrees : directions )
		{
			pace.gaits.push_back(gaitToward("walk", speed, degrees));
		}

		return pace;
	}

	bool
	isRing (const Pace< float > & pace)
	{
		return Blend::build("move", restOf(), std::array{pace}).has_value();
	}

	/** Four walks and four runs, each with its own speed. */
	std::shared_ptr< const Blend >
	compass ()
	{
		const Pace< float > walks{.gaits = {gaitToward("walk", 1.5F, 0.0F), gaitToward("walk", 1.2F, 90.0F), gaitToward("walk", 1.1F, 180.0F), gaitToward("walk", 1.2F, 270.0F)}};
		const Pace< float > runs{.gaits = {gaitToward("run", 4.0F, 0.0F), gaitToward("run", 3.3F, 90.0F), gaitToward("run", 4.2F, 180.0F), gaitToward("run", 3.3F, 270.0F)}};

		auto blend = Blend::build("move", restOf(), std::array{walks, runs});

		EXPECT_TRUE(blend.has_value());

		if ( !blend.has_value() )
		{
			return nullptr;
		}

		return std::make_shared< const Blend >(*std::move(blend));
	}

	/**
	 * Walks for four seconds at a settled velocity: how much a foot slides while it is on the ground, as a share of the way of
	 * the body.
	 */
	float
	slipOf (const Blend & blend, const Skeleton< float > & skeleton, size_t foot, const Direction & velocity)
	{
		constexpr auto OnTheGround{0.002F};

		std::vector< JointPose< float > > pose(skeleton.jointCount());
		auto scratch = pose;
		State state{.velocity = velocity};

		const auto footAt = [&] {
			blend.evaluate(state, skeleton, pose, scratch);

			return jointInCharacter(skeleton, std::span< const JointPose< float > >{pose}, foot).translation;
		};

		const auto advanced = [&velocity] (float seconds) {
			return velocity * seconds;
		};

		/* The feet are moved aside at once in the first step: what is measured is the walk, not its start. */
		blend.advance(state, 0.0F, velocity);

		auto before = footAt();
		auto slipped = 0.0F;
		auto travelled = 0.0F;

		for ( auto cycle = 0; cycle < 240; ++cycle )
		{
			blend.advance(state, Cycle, velocity);

			const auto after = footAt();

			if ( before[Math::Y] < OnTheGround && after[Math::Y] < OnTheGround )
			{
				const auto slip = (after - before) + advanced(Cycle);

				slipped += std::hypot(slip[Math::X], slip[Math::Z]);
				travelled += velocity.length() * Cycle;
			}

			before = after;
		}

		EXPECT_GT(travelled, 0.0F);

		return travelled > 0.0F ? slipped / travelled : 1.0F;
	}

	/* A character with real legs, whose hips turn aside in the steps to the side. */
	constexpr size_t WalkerLeftFoot{3};
	constexpr size_t WalkerRightFoot{6};
	constexpr auto WalkerSpeed{1.2F};

	const LimbNames LeftLeg{.upper = "LeftThigh", .middle = "LeftShin", .end = "LeftFoot"};
	const LimbNames RightLeg{.upper = "RightThigh", .middle = "RightShin", .end = "RightFoot"};

	Joint< float >
	jointOf (const std::string & name, int32_t parentIndex, const Direction & translation)
	{
		Joint< float > made{};
		made.name = name;
		made.parentIndex = parentIndex;
		made.translation = translation;

		return made;
	}

	const Skeleton< float > &
	walker ()
	{
		static const auto skeleton = [] {
			return Skeleton< float >{std::vector< Joint< float > >{
				jointOf("Hips", NoParent, {0.0F, 0.88F, 0.0F}),
				jointOf("LeftThigh", 0, {0.1F, 0.0F, 0.0F}),
				jointOf("LeftShin", 1, {0.0F, -0.48F, 0.02F}),
				jointOf("LeftFoot", 2, {0.0F, -0.48F, -0.02F}),
				jointOf("RightThigh", 0, {-0.1F, 0.0F, 0.0F}),
				jointOf("RightShin", 4, {0.0F, -0.48F, 0.02F}),
				jointOf("RightFoot", 5, {0.0F, -0.48F, -0.02F})
			}};
		}();

		return skeleton;
	}

	/** Where a joint of the walker is, in the character. */
	Direction
	footPlace (const std::vector< JointPose< float > > & pose, size_t index)
	{
		return jointInCharacter(walker(), std::span< const JointPose< float > >{pose}, index).translation;
	}

	std::optional< GaitLegs< float > >
	legsOf (const Skeleton< float > & skeleton)
	{
		return GaitLegs< float >::find(skeleton, {.left = LeftLeg, .right = RightLeg});
	}

	/** A clip of the walker: its hips turned, its feet where the walk puts them, its legs folded to reach them. */
	ClipPointer
	walkerClip (const std::string & name, const Walk & walk, float hipsDegrees)
	{
		constexpr size_t KeyCount{120};

		const auto legs = legsOf(walker());

		if ( !legs.has_value() )
		{
			ADD_FAILURE() << "The walker has no legs";

			return nullptr;
		}

		Math::Quaternion< float > hips;
		hips.fromAngleAxis(hipsDegrees * std::numbers::pi_v< float > / 180.0F, {0.0F, 1.0F, 0.0F});

		const std::array feet{footOf(walk, LeftFoot), footOf(walk, RightFoot)};
		std::vector< AnimationChannel< float > > channels(walker().jointCount());

		for ( size_t index = 0; index < channels.size(); ++index )
		{
			channels[index].targetIndex = static_cast< int32_t >(index);
			channels[index].target = ChannelTarget::Rotation;
			channels[index].interpolation = ChannelInterpolation::Linear;
		}

		for ( size_t key = 0; key <= KeyCount; ++key )
		{
			const auto time = walk.duration * static_cast< float >(key) / static_cast< float >(KeyCount);

			std::vector< JointPose< float > > pose(walker().jointCount());
			sampleBindPose(walker(), std::span{pose});
			pose[0].rotation = hips;

			for ( size_t side = 0; side < feet.size(); ++side )
			{
				/* The feet of footOf() are under hips at HipHeight. */
				const auto place = feet.at(side).sampleVector(time) + Direction{0.0F, HipHeight, 0.0F};

				reachWithLimb(walker(), std::span{pose}, side == 0 ? legs->left.limb : legs->right.limb, {.position = place, .rotation = hips, .bend = hips * Direction{0.0F, 0.0F, 1.0F}});
			}

			for ( size_t index = 0; index < channels.size(); ++index )
			{
				QuaternionKeyFrame< float > made{};
				made.time = time;
				made.value = pose[index].rotation;

				channels[index].quaternionKeyFrames.push_back(made);
			}
		}

		return std::make_shared< const Clip >(name, std::move(channels));
	}

	/** The walker in the four directions: straight ahead and backward, its hips turned by 70 degrees aside. */
	std::shared_ptr< const Blend >
	walkerBlend (bool withLegs)
	{
		Pace< float > walks;

		for ( const auto & [degrees, hips] : {std::pair{0.0F, 0.0F}, std::pair{90.0F, -70.0F}, std::pair{180.0F, 0.0F}, std::pair{270.0F, -70.0F}} )
		{
			const Walk walk{.duration = 1.0F, .speed = WalkerSpeed, .leftContact = 0.0F, .rightContact = 0.5F, .stance = 0.55F, .direction = way(1.0F, degrees), .head = 0.6F};

			walks.gaits.push_back({.clip = walkerClip("walk", walk, hips), .leftContact = walk.leftContact, .rightContact = walk.rightContact, .velocity = walk.direction * walk.speed});
		}

		auto blend = Blend::build("move", std::make_shared< const Clip >("rest", std::vector< AnimationChannel< float > >{}), std::array{walks}, withLegs ? legsOf(walker()) : std::nullopt);

		EXPECT_TRUE(blend.has_value());

		if ( !blend.has_value() )
		{
			return nullptr;
		}

		return std::make_shared< const Blend >(*std::move(blend));
	}

	/** Where 1.7 s in a hundred steps lead, at a settled speed. */
	State
	cutInSteps (const Blend & blend, float speed)
	{
		State state{.velocity = ahead(speed)};

		for ( auto step = 0; step < 100; ++step )
		{
			blend.advance(state, 0.017F, ahead(speed));
		}

		return state;
	}

	/** The largest move of a joint from one step to the next, over 0.11 s in a hundred steps. */
	float
	largestStepOf (Fader & fader)
	{
		auto before = evaluated(fader);
		auto largest = 0.0F;

		for ( auto step = 0; step < 100; ++step )
		{
			fader.advance(0.0011F);

			const auto after = evaluated(fader);

			largest = std::max(largest, largestMove(before, after));
			before = after;
		}

		return largest;
	}
}

/* --- analyzeGait() --- */

TEST(AnimationGait, FindsTheLandingsAndTheSpeed)
{
	for ( const auto & walk : {Slow, Fast} )
	{
		const auto cycle = cycleOf(*clipOf("walk", walk));

		EXPECT_LT(phaseGap(cycle.leftContact, walk.leftContact), 0.015F);
		EXPECT_LT(phaseGap(cycle.rightContact, walk.rightContact), 0.015F);
		EXPECT_NEAR(cycle.velocity.length(), walk.speed, walk.speed * 0.01F);
	}
}

TEST(AnimationGait, FindsTheWayTheClipWalks)
{
	/* Forward, backward, sideways, and on the slant. */
	for ( const auto & direction : {Direction{0.0F, 0.0F, 1.0F}, Direction{0.0F, 0.0F, -1.0F}, Direction{1.0F, 0.0F, 0.0F}, Direction{0.6F, 0.0F, -0.8F}} )
	{
		auto walk = Slow;
		walk.direction = direction;

		const auto cycle = cycleOf(*clipOf("walk", walk));
		const auto expected = direction * walk.speed;

		EXPECT_NEAR(cycle.velocity[Math::X], expected[Math::X], 0.03F);
		EXPECT_EQ(cycle.velocity[Math::Y], 0.0F);
		EXPECT_NEAR(cycle.velocity[Math::Z], expected[Math::Z], 0.03F);
	}
}

/* A leg thrown behind goes back faster than the ground, and for longer than the foot is down. */
TEST(AnimationGait, ReadsTheSpeedWhereTheFootIsFlat)
{
	const auto clip = clipThrough({{.since = 0.0F, .forward = 0.3F, .height = 0.0F}, {.since = 0.2F, .forward = 0.0F, .height = 0.0F}, {.since = 0.5F, .forward = -0.9F, .height = 0.15F}, {.since = 0.75F, .forward = -0.3F, .height = 0.15F}, {.since = 1.0F, .forward = 0.3F, .height = 0.0F}}, 0.1F, 0.6F);
	const auto cycle = cycleOf(*clip);

	EXPECT_NEAR(cycle.velocity.length(), 1.5F, 0.02F);
	EXPECT_LT(phaseGap(cycle.leftContact, 0.1F), 0.015F);
	EXPECT_LT(phaseGap(cycle.rightContact, 0.6F), 0.015F);
}

/* A foot that shakes in the air goes back for an instant, before it lands. */
TEST(AnimationGait, AFootThatShakesInTheAirHasNotLanded)
{
	const auto clip = clipThrough({{.since = 0.0F, .forward = 0.4F, .height = 0.0F}, {.since = 0.5F, .forward = -0.4F, .height = 0.0F}, {.since = 0.7F, .forward = 0.0F, .height = 0.15F}, {.since = 0.76F, .forward = -0.1F, .height = 0.15F}, {.since = 1.0F, .forward = 0.4F, .height = 0.0F}}, 0.5F, 0.0F);
	const auto cycle = cycleOf(*clip);

	EXPECT_NEAR(cycle.velocity.length(), 1.6F, 0.02F);
	EXPECT_LT(phaseGap(cycle.leftContact, 0.5F), 0.015F);
	EXPECT_LT(phaseGap(cycle.rightContact, 0.0F), 0.015F);
}

TEST(AnimationGait, RefusesWhatDoesNotWalk)
{
	EXPECT_FALSE(analyzeGait(*restOf(), body(), Feet).has_value());

	/* A rest whose feet move a little. */
	auto sway = Slow;
	sway.speed = 0.05F;

	EXPECT_FALSE(analyzeGait(*clipOf("sway", sway), body(), Feet).has_value());

	EXPECT_FALSE(analyzeGait(Clip{}, body(), Feet).has_value());
	EXPECT_FALSE(analyzeGait(*clipOf("walk", Slow), body(), FootJoints{.left = "LeftFoot", .right = "Tail"}).has_value());
	EXPECT_FALSE(analyzeGait(*clipOf("walk", Slow), Skeleton< float >{}, Feet).has_value());

	/* A child before its parent. */
	auto joints = body().joints();
	std::swap(joints.at(0), joints.at(1));

	EXPECT_FALSE(analyzeGait(*clipOf("walk", Slow), Skeleton< float >{joints}, Feet).has_value());
}

/* --- GaitBlend --- */

TEST(AnimationGait, RefusesABlendWithoutItsClips)
{
	const auto good = gaitOf("walk", Slow);

	EXPECT_TRUE(accepts(good));
	EXPECT_FALSE(Blend::build("move", nullptr, std::array{good}).has_value());
	EXPECT_FALSE(Blend::build("move", restOf(), std::span< const Gait< float > >{}).has_value());

	auto bad = good;
	bad.clip = nullptr;
	EXPECT_FALSE(accepts(bad));

	bad.clip = std::make_shared< const Clip >();
	EXPECT_FALSE(accepts(bad));
}

TEST(AnimationGait, RefusesAVelocityOrAPhaseItCannotUse)
{
	const auto good = gaitOf("walk", Slow);

	constexpr auto Infinite = std::numeric_limits< float >::infinity();
	constexpr auto NotANumber = std::numeric_limits< float >::quiet_NaN();

	for ( const auto & velocity : {Direction{}, Direction{0.0F, 0.0F, Infinite}, Direction{NotANumber, 0.0F, 1.0F}, Direction{0.0F, NotANumber, 1.0F}, Direction{0.0F, 0.5F, 1.0F}} )
	{
		auto bad = good;
		bad.velocity = velocity;

		EXPECT_FALSE(accepts(bad)) << velocity;
	}

	for ( const auto phase : {-0.1F, 1.0F, std::numeric_limits< float >::quiet_NaN(), good.rightContact} )
	{
		auto bad = good;
		bad.leftContact = phase;

		EXPECT_FALSE(accepts(bad)) << phase;
	}
}

TEST(AnimationGait, HasRoomForItsGaitsAndNoMore)
{
	std::vector< Gait< float > > many;

	for ( size_t index = 0; index <= Blend::MaxPaces; ++index )
	{
		many.push_back(gaitOf("walk", Slow));
		many.back().velocity = ahead(static_cast< float >(index + 1));
	}

	EXPECT_FALSE(Blend::build("move", restOf(), many).has_value());

	many.pop_back();
	EXPECT_TRUE(Blend::build("move", restOf(), many).has_value());
}

TEST(AnimationGait, RefusesARunSlowerThanTheWalk)
{
	const auto walk = gaitOf("walk", Slow);

	EXPECT_FALSE(Blend::build("move", restOf(), std::array{gaitOf("run", Fast), walk}).has_value());
	/* Nor as slow. */
	EXPECT_FALSE(Blend::build("move", restOf(), std::array{walk, walk}).has_value());

	const auto blend = locomotion();

	EXPECT_FALSE(blend->isDirectional());
	EXPECT_FALSE(blend->hasLegs());
	EXPECT_EQ(blend->rest().name(), "rest");
	EXPECT_EQ(blend->name(), "move");
}

TEST(AnimationGait, TheSharesFollowTheSpeed)
{
	const auto blend = locomotion();

	EXPECT_EQ(shareOf(*blend, ahead(0.0F), "rest"), 1.0F);
	EXPECT_FLOAT_EQ(shareOf(*blend, ahead(0.75F), "rest"), 0.5F);
	EXPECT_FLOAT_EQ(shareOf(*blend, ahead(0.75F), "walk"), 0.5F);
	EXPECT_EQ(shareOf(*blend, ahead(Slow.speed), "walk"), 1.0F);
	EXPECT_FLOAT_EQ(shareOf(*blend, ahead(2.75F), "walk"), 0.5F);
	EXPECT_FLOAT_EQ(shareOf(*blend, ahead(2.75F), "run"), 0.5F);
	EXPECT_EQ(shareOf(*blend, ahead(Fast.speed), "run"), 1.0F);
	EXPECT_EQ(shareOf(*blend, ahead(9.0F), "run"), 1.0F);
}

TEST(AnimationGait, TheSharesAddUpToOneAtEverySpeed)
{
	const auto blend = locomotion();

	for ( auto step = 0; step <= 60; ++step )
	{
		const auto speed = static_cast< float >(step) * 0.1F;

		EXPECT_NEAR(shareOf(*blend, ahead(speed), "rest") + shareOf(*blend, ahead(speed), "walk") + shareOf(*blend, ahead(speed), "run"), 1.0F, 1e-6F) << speed;
	}
}

TEST(AnimationGait, ShowsOneClipAloneAtItsOwnSpeed)
{
	const auto blend = locomotion();

	EXPECT_FLOAT_EQ(headOf(evaluated(*blend, {.velocity = ahead(0.0F)})), 0.4F);
	EXPECT_FLOAT_EQ(headOf(evaluated(*blend, {.velocity = ahead(0.75F)})), 0.5F);
	EXPECT_FLOAT_EQ(headOf(evaluated(*blend, {.velocity = ahead(Slow.speed)})), Slow.head);
	EXPECT_FLOAT_EQ(headOf(evaluated(*blend, {.velocity = ahead(2.75F)})), 0.7F);
	EXPECT_FLOAT_EQ(headOf(evaluated(*blend, {.velocity = ahead(Fast.speed)})), Fast.head);
}

TEST(AnimationGait, TheSameFootLandsInEveryGait)
{
	const auto blend = locomotion();

	EXPECT_NEAR(timeAt(*blend, ahead(Slow.speed), 0.0F), Slow.leftContact * Slow.duration, 1e-6F);
	EXPECT_NEAR(timeAt(*blend, ahead(Fast.speed), 0.0F), Fast.leftContact * Fast.duration, 1e-6F);
	EXPECT_NEAR(timeAt(*blend, ahead(Slow.speed), 0.5F), Slow.rightContact * Slow.duration, 1e-6F);
	EXPECT_NEAR(timeAt(*blend, ahead(Fast.speed), 0.5F), Fast.rightContact * Fast.duration, 1e-6F);
}

TEST(AnimationGait, TheTimeOfAClipGoesRoundWithoutAJump)
{
	const auto blend = locomotion();

	expectTimeGoesRound(*blend, Slow);
	expectTimeGoesRound(*blend, Fast);
}

/* What the whole thing is for: whatever the speed, the foot that is down goes back as fast as the body goes forward. */
TEST(AnimationGait, TheFootOnTheGroundDoesNotSlide)
{
	const auto blend = locomotion();

	for ( const auto speed : {0.3F, 0.8F, 1.5F, 2.0F, 2.75F, 3.5F, 4.0F, 5.0F} )
	{
		EXPECT_GT(cyclesWithTheFootDown(*blend, speed), 20) << speed;
	}
}

TEST(AnimationGait, TheFeetSlideRatherThanRaceBeyondTheLastGait)
{
	const auto blend = locomotion();

	/* On the step of each foot. */
	for ( const auto stride : {0.0F, 0.5F} )
	{
		State state{.velocity = ahead(Fast.speed), .stride = stride};
		blend->advance(state, 0.1F, ahead(Fast.speed * Blend::MaxRate));

		State faster{.velocity = ahead(Fast.speed), .stride = stride};
		blend->advance(faster, 0.1F, ahead(Fast.speed * 20.0F));

		EXPECT_NEAR(state.stride, faster.stride, 1e-5F);
		EXPECT_GT(state.stride, stride);
	}
}

TEST(AnimationGait, TheCutOfTheTimeDoesNotMatter)
{
	const auto blend = locomotion();

	for ( const auto speed : {0.4F, 1.5F, 3.0F, 6.0F} )
	{
		const auto cut = cutInSteps(*blend, speed);

		State whole{.velocity = ahead(speed)};
		blend->advance(whole, 1.7F, ahead(speed));

		EXPECT_LT(phaseGap(whole.stride, cut.stride), 1e-4F) << speed;
		EXPECT_NEAR(whole.restTime, cut.restTime, 1e-4F);
		EXPECT_EQ(whole.velocity, ahead(speed));
		EXPECT_EQ(cut.velocity, ahead(speed));
	}
}

TEST(AnimationGait, TheLegsFollowASuddenChangeInAFifthOfASecond)
{
	const auto blend = locomotion();

	State state{};
	blend->advance(state, Blend::ResponseTime, ahead(4.0F));

	EXPECT_NEAR(state.velocity[Math::Z], 3.8F, 0.01F);

	/* And they arrive: a body at rest plays its rest alone. */
	for ( auto cycle = 0; cycle < 60; ++cycle )
	{
		blend->advance(state, Cycle, {});
	}

	EXPECT_EQ(state.velocity, Direction{});
	EXPECT_EQ(shareOf(*blend, state.velocity, "rest"), 1.0F);
}

TEST(AnimationGait, StandingStillFreezesTheStride)
{
	const auto blend = locomotion();

	State state{.velocity = ahead(1.0F), .stride = 0.3F};
	blend->advance(state, 0.05F, {});

	EXPECT_EQ(state.stride, 0.3F);
	EXPECT_GT(state.velocity[Math::Z], 0.0F);
	EXPECT_NEAR(state.restTime, 0.05F, 1e-6F);

	/* And at rest since the beginning, where no step covers any ground. */
	State still{.velocity = {}, .stride = 0.3F};
	blend->advance(still, 0.05F, {});

	EXPECT_EQ(still.stride, 0.3F);
	EXPECT_EQ(still.velocity, Direction{});
}

/* The defect this replaces: held back by a crowd at the threshold of the walk, a character changed clip several times a
 * second. */
TEST(AnimationGait, AnUnsteadySpeedNeverShakesThePose)
{
	const auto blend = locomotion();

	State state{.velocity = ahead(0.5F)};
	auto before = evaluated(*blend, state);
	auto largest = 0.0F;

	for ( auto cycle = 0; cycle < 600; ++cycle )
	{
		/* From 0 to 1 m/s and back, every cycle. */
		blend->advance(state, Cycle, ahead(cycle % 2 == 0 ? 1.0F : 0.0F));

		const auto after = evaluated(*blend, state);

		largest = std::max(largest, largestMove(before, after));
		before = after;
	}

	/* A foot of the walk itself, in the air, moves by about 0.06 m a cycle. */
	EXPECT_LT(largest, 0.06F);
}

TEST(AnimationGait, TheSameStateGivesTheSamePose)
{
	const auto blend = locomotion();

	State state{};

	for ( auto cycle = 0; cycle < 100; ++cycle )
	{
		blend->advance(state, Cycle, ahead(2.2F));
	}

	auto copy = state;

	for ( auto cycle = 0; cycle < 50; ++cycle )
	{
		blend->advance(state, Cycle, ahead(3.1F));
		blend->advance(copy, Cycle, ahead(3.1F));
	}

	EXPECT_EQ(largestMove(evaluated(*blend, state), evaluated(*blend, copy)), 0.0F);
}

/* --- GaitBlend, by direction --- */

TEST(AnimationGait, RefusesARingThatDoesNotGoAround)
{
	const auto ringOf = [] (const std::vector< float > & directions) {
		return isRing(paceOf(1.5F, directions));
	};

	/* One way alone, or all around, in any order. */
	const std::vector< std::vector< float > > rings{{0.0F}, {0.0F, 90.0F, 180.0F, 270.0F}, {0.0F, 120.0F, 240.0F}, {180.0F, 0.0F, 270.0F, 90.0F}, {0.0F, 45.0F, 90.0F, 135.0F, 180.0F, 225.0F, 270.0F, 315.0F}};

	for ( const auto & directions : rings )
	{
		EXPECT_TRUE(ringOf(directions)) << directions.size() << " ways";
	}

	/* Two ways are not a ring, nor are three on one side, nor twice the same way. Nine are too many. */
	const std::vector< std::vector< float > > others{{}, {0.0F, 90.0F}, {0.0F, 180.0F}, {0.0F, 45.0F, 90.0F}, {0.0F, 90.0F, 180.0F}, {0.0F, 0.0F, 120.0F, 240.0F}, {0.0F, 40.0F, 80.0F, 120.0F, 160.0F, 200.0F, 240.0F, 280.0F, 320.0F}};

	for ( const auto & directions : others )
	{
		EXPECT_FALSE(ringOf(directions)) << directions.size() << " ways, the last one at " << (directions.empty() ? 0.0F : directions.back());
	}
}

TEST(AnimationGait, RefusesPacesThatDoNotGoTogether)
{
	const auto walks = paceOf(1.5F, {0.0F, 90.0F, 180.0F, 270.0F});
	const auto accepted = [&walks] (const Pace< float > & runs) {
		return Blend::build("move", restOf(), std::array{walks, runs}).has_value();
	};

	EXPECT_TRUE(accepted(paceOf(4.0F, {0.0F, 90.0F, 180.0F, 270.0F})));
	/* The ways of the runs are not those of the walks. */
	EXPECT_TRUE(accepted(paceOf(4.0F, {30.0F, 150.0F, 270.0F})));
	/* Faster ahead, but not half-way between two of its gaits: 2 m/s at 60 degrees of both is 1 m/s there. */
	EXPECT_FALSE(accepted(paceOf(2.0F, {60.0F, 180.0F, 300.0F})));
	/* A run ahead alone does not tell how to run aside. */
	EXPECT_FALSE(accepted(paceOf(4.0F, {0.0F})));

	/* One backward run slower than the backward walk. */
	auto slowBack = paceOf(4.0F, {0.0F, 90.0F, 180.0F, 270.0F});
	slowBack.gaits[2].velocity = way(1.2F, 180.0F);
	EXPECT_FALSE(accepted(slowBack));

	/* A run of its own way, slower there than the mix of the walks beside it. */
	auto slowBetween = paceOf(4.0F, {0.0F, 45.0F, 90.0F, 180.0F, 270.0F});
	slowBetween.gaits[1].velocity = way(1.0F, 45.0F);
	EXPECT_FALSE(accepted(slowBetween));
}

TEST(AnimationGait, AWayOfItsOwnIsOneClipAlone)
{
	const auto blend = compass();

	ASSERT_TRUE(blend->isDirectional());

	for ( const auto & [name, velocity] : {std::pair{"walk 0", way(1.5F, 0.0F)}, std::pair{"walk 90", way(1.2F, 90.0F)}, std::pair{"walk 180", way(1.1F, 180.0F)}, std::pair{"walk 270", way(1.2F, 270.0F)}, std::pair{"run 0", way(4.0F, 0.0F)}, std::pair{"run 270", way(3.3F, 270.0F)}} )
	{
		EXPECT_NEAR(shareOf(*blend, velocity, name), 1.0F, 1e-4F) << name;
	}

	EXPECT_EQ(shareOf(*blend, {}, "rest"), 1.0F);
}

TEST(AnimationGait, ADirectionMixesTheTwoGaitsBesideIt)
{
	const auto blend = compass();

	/* Half-way between two gaits, a pace goes slower than both: the mean of two velocities is on their chord. The walks go
	 * at 0.94 m/s there, and the runs at 2.56. */
	const auto velocity = way(1.8F, 45.0F);
	const auto parts = blend->parts({.velocity = velocity});

	ASSERT_EQ(parts.size(), 4U);

	for ( const auto * name : {"walk 0", "walk 90", "run 0", "run 90"} )
	{
		EXPECT_GT(shareOf(*blend, velocity, name), 0.1F) << name;
	}

	/* Slower than the walks: the rest and two of them. */
	EXPECT_EQ(blend->parts({.velocity = way(0.6F, 200.0F)}).size(), 3U);
	EXPECT_GT(shareOf(*blend, way(0.6F, 200.0F), "rest"), 0.3F);
}

TEST(AnimationGait, TheSharesAddUpToOneInEveryDirection)
{
	const auto blend = compass();

	for ( auto degrees = -360; degrees <= 360; degrees += 3 )
	{
		for ( const auto speed : {0.0F, 0.5F, 1.2F, 1.5F, 2.5F, 4.0F, 7.0F} )
		{
			auto total = 0.0F;

			for ( const auto & part : blend->parts({.velocity = way(speed, static_cast< float >(degrees))}) )
			{
				EXPECT_GT(part.weight, 0.0F);

				total += part.weight;
			}

			EXPECT_NEAR(total, 1.0F, 1e-5F) << speed << " m/s at " << degrees;
		}
	}
}

/* Turning on itself while it walks, a character never jumps from a mix to the next: not at the way of a gait either, where one
 * neighbour takes over from the other. */
TEST(AnimationGait, NothingJumpsAllAround)
{
	const auto blend = compass();

	for ( const auto speed : {0.7F, 1.3F, 2.5F, 5.0F} )
	{
		auto before = evaluated(*blend, {.velocity = way(speed, 0.0F), .stride = 0.2F});
		auto largest = 0.0F;

		for ( auto step = 1; step <= 3600; ++step )
		{
			const auto after = evaluated(*blend, {.velocity = way(speed, static_cast< float >(step) * 0.1F), .stride = 0.2F});

			largest = std::max(largest, largestMove(before, after));
			before = after;
		}

		EXPECT_LT(largest, 0.004F) << speed;
	}
}

/* What it is for: in every direction, the foot that is down goes back the way the body goes forward, as fast. */
TEST(AnimationGait, TheFootOnTheGroundDoesNotSlideInAnyDirection)
{
	const auto blend = compass();

	for ( auto degrees = 0; degrees < 360; degrees += 15 )
	{
		for ( const auto speed : {0.5F, 1.1F, 2.0F, 3.3F} )
		{
			EXPECT_LT(slipOf(*blend, body(), LeftFoot, way(speed, static_cast< float >(degrees))), 0.02F) << speed << " m/s at " << degrees;
		}
	}
}

TEST(AnimationGait, AnOppositeWayGoesThroughTheRest)
{
	const auto blend = compass();

	State state{.velocity = way(1.5F, 0.0F)};
	auto mostRest = 0.0F;
	auto cycles = 0;

	while ( state.velocity != way(1.1F, 180.0F) && cycles < 120 )
	{
		blend->advance(state, Cycle, way(1.1F, 180.0F));
		mostRest = std::max(mostRest, shareOf(*blend, state.velocity, "rest"));

		/* Never aside. */
		EXPECT_NEAR(state.velocity[Math::X], 0.0F, 1e-5F);

		++cycles;
	}

	EXPECT_GT(mostRest, 0.8F);
	EXPECT_LT(cycles, 40);
}

/* A character with its forward gaits alone keeps walking the way it did, whatever it is told. */
TEST(AnimationGait, AForwardGaitIsPlayedWhateverTheDirection)
{
	const auto blend = locomotion();

	for ( const auto degrees : {0.0F, 90.0F, 180.0F, 250.0F} )
	{
		EXPECT_NEAR(shareOf(*blend, way(Slow.speed, degrees), "walk"), 1.0F, 1e-5F);
	}
}

/* --- GaitBlend, with legs --- */

TEST(AnimationGait, FindsTheLegsOfASkeleton)
{
	EXPECT_TRUE(legsOf(walker()).has_value());
	EXPECT_FALSE(GaitLegs< float >::find(walker(), {.left = LeftLeg, .right = {.upper = "RightThigh", .middle = "RightShin", .end = "RightHand"}}).has_value());
	EXPECT_FALSE(legsOf(body()).has_value());
}

/* The hips of a step to the side are turned aside: mixed joint by joint with a walk ahead, the two legs cancel each other and
 * the foot slides under the body. Its place is what must be mixed. */
TEST(AnimationGait, TheFeetStayInPlaceBetweenTwoWaysWithTheHipsTurned)
{
	const auto withLegs = walkerBlend(true);
	const auto without = walkerBlend(false);

	ASSERT_TRUE(withLegs->hasLegs());

	auto worst = 0.0F;

	for ( const auto degrees : {30.0F, 45.0F, 60.0F, 120.0F, 135.0F, 225.0F, 240.0F, 300.0F, 315.0F} )
	{
		const auto velocity = way(1.2F, degrees);

		EXPECT_LT(slipOf(*withLegs, walker(), WalkerLeftFoot, velocity), 0.03F) << degrees;
		EXPECT_LT(slipOf(*withLegs, walker(), WalkerRightFoot, velocity), 0.03F) << degrees;

		worst = std::max(worst, slipOf(*without, walker(), WalkerLeftFoot, velocity));
	}

	/* What it is without the legs: the proof that this test sees the defect. */
	EXPECT_GT(worst, 0.2F);
}

/* Each foot at ITS place, the mean of the places it has in the clips. */
TEST(AnimationGait, EachFootIsWhereItWasMixed)
{
	const auto blend = walkerBlend(true);

	for ( const auto stride : {0.1F, 0.35F, 0.6F, 0.85F} )
	{
		const State state{.velocity = way(1.0F, 60.0F), .stride = stride};

		std::array< Direction, 2 > wanted{};
		std::vector< JointPose< float > > pose(walker().jointCount());
		auto scratch = pose;

		for ( const auto & part : blend->parts(state) )
		{
			sampleClipPose(*part.clip, walker(), part.time, std::span{pose});

			wanted[0] += footPlace(pose, WalkerLeftFoot) * part.weight;
			wanted[1] += footPlace(pose, WalkerRightFoot) * part.weight;
		}

		blend->evaluate(state, walker(), pose, scratch);

		EXPECT_GT((wanted[0] - wanted[1]).length(), 0.1F) << "nothing would tell the feet apart at " << stride;
		EXPECT_LT((footPlace(pose, WalkerLeftFoot) - wanted[0]).length(), 1e-3F) << stride;
		EXPECT_LT((footPlace(pose, WalkerRightFoot) - wanted[1]).length(), 1e-3F) << stride;
	}
}

/* Two clips whose legs are straight, one of them forward: half-way the foot is nearer the hip, and nothing in the pose tells
 * which way the knee goes. */
TEST(AnimationGait, AStraightLegBendsTheWayTheCharacterFaces)
{
	const Skeleton< float > straight{std::vector< Joint< float > >{
		jointOf("Hips", NoParent, {0.0F, 0.9F, 0.0F}),
		jointOf("LeftThigh", 0, {0.1F, 0.0F, 0.0F}),
		jointOf("LeftShin", 1, {0.0F, -0.45F, 0.0F}),
		jointOf("LeftFoot", 2, {0.0F, -0.45F, 0.0F}),
		jointOf("RightThigh", 0, {-0.1F, 0.0F, 0.0F}),
		jointOf("RightShin", 4, {0.0F, -0.45F, 0.0F}),
		jointOf("RightFoot", 5, {0.0F, -0.45F, 0.0F})
	}};

	/* The left thigh 40 degrees forward, all along the clip. */
	AnimationChannel< float > thigh{};
	thigh.targetIndex = 1;
	thigh.target = ChannelTarget::Rotation;
	thigh.interpolation = ChannelInterpolation::Linear;

	for ( const auto time : {0.0F, 1.0F} )
	{
		QuaternionKeyFrame< float > key{};
		key.time = time;
		key.value = Math::Quaternion< float >{Direction{-Math::sine(0.35F), 0.0F, 0.0F}, Math::cosine(0.35F)};

		thigh.quaternionKeyFrames.push_back(key);
	}

	const std::array gaits{Gait< float >{.clip = std::make_shared< const Clip >("walk", std::vector{thigh}), .leftContact = 0.0F, .rightContact = 0.5F, .velocity = ahead(1.0F)}};
	const auto blend = Blend::build("move", std::make_shared< const Clip >("rest", std::vector< AnimationChannel< float > >{}), std::span< const Gait< float > >{gaits}, legsOf(straight));

	if ( !blend.has_value() )
	{
		FAIL() << "The straight legs cannot be made";
	}

	std::vector< JointPose< float > > pose(straight.jointCount());
	auto scratch = pose;

	blend->evaluate({.velocity = ahead(0.5F)}, straight, pose, scratch);

	const auto placeOf = [&straight, &pose] (size_t index) {
		return jointInCharacter(straight, std::span< const JointPose< float > >{pose}, index).translation;
	};
	const auto foot = placeOf(3) - placeOf(1);
	const auto knee = placeOf(2) - placeOf(1);

	/* How far the knee is off the line from the hip to the foot, and which way. */
	const auto aside = knee - (foot * (Direction::dotProduct(knee, foot) / foot.lengthSquared()));

	EXPECT_GT(foot[Math::Z], 0.1F);
	EXPECT_GT(aside[Math::Z], 0.05F);
}

TEST(AnimationGait, AClipAloneIsPlayedAsItIsMade)
{
	const auto withLegs = walkerBlend(true);
	const auto without = walkerBlend(false);
	const State state{.velocity = withLegs->isDirectional() ? way(WalkerSpeed, 90.0F) : Direction{}, .stride = 0.3F};

	std::vector< JointPose< float > > first(walker().jointCount());
	auto second = first;
	auto scratch = first;

	withLegs->evaluate(state, walker(), first, scratch);
	without->evaluate(state, walker(), second, scratch);

	for ( size_t index = 0; index < first.size(); ++index )
	{
		EXPECT_LT((first[index].rotation - second[index].rotation).length(), 1e-3F) << index;
		EXPECT_EQ(first[index].translation, second[index].translation);
	}
}

/* --- As a layer of a cross-fader --- */

TEST(AnimationGait, AFaderRefusesABlendOrAVelocityItCannotUse)
{
	const auto blend = locomotion();
	Fader fader;

	EXPECT_FALSE(fader.playBlend(nullptr));
	EXPECT_FALSE(fader.playBlend(blend, -1.0F));
	EXPECT_FALSE(fader.playBlend(blend, std::numeric_limits< float >::quiet_NaN()));
	EXPECT_FALSE(fader.setGaitVelocity({std::numeric_limits< float >::quiet_NaN(), 0.0F, 0.0F}));
	EXPECT_FALSE(fader.setGaitVelocity({0.0F, std::numeric_limits< float >::infinity(), 0.0F}));
	EXPECT_FALSE(fader.setGaitVelocity(ahead(std::numeric_limits< float >::infinity())));
	EXPECT_TRUE(fader.layers().empty());
}

/* A body that climbs a slope has a vertical velocity, which no gait covers. */
TEST(AnimationGait, AFaderLeavesOutTheVerticalPartOfAVelocity)
{
	Fader fader;

	ASSERT_TRUE(fader.setGaitVelocity({0.5F, 3.0F, 1.5F}));
	EXPECT_EQ(fader.gaitVelocity(), (Direction{0.5F, 0.0F, 1.5F}));
}

TEST(AnimationGait, AFaderPlaysABlendLikeAClip)
{
	const auto blend = locomotion();
	Fader fader;

	/* It starts at the speed of the body, without the delay of a change. */
	ASSERT_TRUE(fader.setGaitVelocity(ahead(Slow.speed)));
	ASSERT_TRUE(fader.playBlend(blend));
	EXPECT_EQ(fader.gaitVelocity(), ahead(Slow.speed));
	EXPECT_TRUE(fader.isPlaying());
	EXPECT_FALSE(fader.isFading());
	EXPECT_FLOAT_EQ(headOf(evaluated(fader)), Slow.head);

	/* Then it follows it. */
	ASSERT_TRUE(fader.setGaitVelocity(ahead(Fast.speed)));
	run(fader, 60);

	EXPECT_FLOAT_EQ(headOf(evaluated(fader)), Fast.head);
	EXPECT_TRUE(fader.isPlaying());
}

TEST(AnimationGait, AClipCoversABlendAndGivesItBack)
{
	const auto blend = locomotion();
	const auto blow = restOf(1.4F, 0.5F);
	Fader fader;

	ASSERT_TRUE(fader.setGaitVelocity(ahead(Slow.speed)));
	ASSERT_TRUE(fader.playBlend(blend));
	ASSERT_TRUE(fader.play(blow, PlaybackWrap::Once, 0.1F));

	fader.advance(0.05F);

	/* Half-way: as much of the one as of the other. The blend goes on walking under it. */
	EXPECT_NEAR(headOf(evaluated(fader)), (Slow.head + 1.4F) * 0.5F, 1e-4F);
	EXPECT_GT(fader.layers().front().gait.stride, 0.0F);

	/* Given back at once: in step with the one that leaves, not from its beginning. */
	const auto stride = fader.layers().front().gait.stride;

	ASSERT_TRUE(fader.playBlend(blend, 0.1F));
	EXPECT_EQ(fader.layers().back().gait.stride, stride);
	EXPECT_EQ(fader.layers().size(), 3U);

	/* Each step moves a joint by a little, whatever leaves and whatever comes. */
	EXPECT_LT(largestStepOf(fader), 0.03F);
	EXPECT_EQ(fader.layers().size(), 1U);
	EXPECT_FLOAT_EQ(headOf(evaluated(fader)), Slow.head);
}

TEST(AnimationGait, AStoppedClockStopsTheBlend)
{
	const auto blend = locomotion();
	Fader fader;

	ASSERT_TRUE(fader.setGaitVelocity(ahead(Slow.speed)));
	ASSERT_TRUE(fader.playBlend(blend));

	ASSERT_TRUE(fader.setSpeed(0.0F));
	fader.advance(0.2F);
	EXPECT_EQ(fader.layers().front().gait.stride, 0.0F);

	ASSERT_TRUE(fader.setSpeed(-1.0F));
	fader.advance(0.2F);
	EXPECT_EQ(fader.layers().front().gait.stride, 0.0F);

	ASSERT_TRUE(fader.setSpeed(1.0F));
	fader.advance(0.2F);
	EXPECT_GT(fader.layers().front().gait.stride, 0.0F);
}

/* A loop cannot start in phase with a blend, whose strides have no phase of their own: it starts at its first frame. */
TEST(AnimationGait, AClipNeverFollowsThePhaseOfABlend)
{
	const auto blend = locomotion();
	Fader fader;

	ASSERT_TRUE(fader.setGaitVelocity(ahead(Slow.speed)));
	ASSERT_TRUE(fader.playBlend(blend));
	fader.advance(0.3F);

	ASSERT_TRUE(fader.play(clipOf("walk", Slow), PlaybackWrap::Loop, 0.2F, ClipStart::InPhase));
	EXPECT_EQ(fader.layers().back().time, 0.0F);
	EXPECT_FALSE(fader.layers().front().followsAbove);

	fader.advance(0.1F);
	EXPECT_NEAR(fader.layers().back().time, 0.1F, 1e-6F);
}
