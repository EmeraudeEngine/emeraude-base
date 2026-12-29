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
#include "Animation/PlaybackWrap.hpp"
#include "Animation/Skeleton.hpp"
#include "Math/Base.hpp"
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
		return {.clip = clipOf(name, walk), .leftContact = walk.leftContact, .rightContact = walk.rightContact, .speed = walk.speed};
	}

	/* A walk and a run that have nothing in common: neither their length, nor the instant their feet land, nor an even step.
	 * The stances overlap, so that a foot is down at the same time in both. */
	const Walk Slow{.duration = 1.2F, .speed = 1.5F, .leftContact = 0.10F, .rightContact = 0.58F, .stance = 0.6F, .direction = {0.0F, 0.0F, 1.0F}, .head = 0.6F};
	const Walk Fast{.duration = 0.7F, .speed = 4.0F, .leftContact = 0.75F, .rightContact = 0.29F, .stance = 0.4F, .direction = {0.0F, 0.0F, 1.0F}, .head = 0.8F};

	std::shared_ptr< const Blend >
	locomotion ()
	{
		auto blend = Blend::build("move", restOf(), std::array{gaitOf("walk", Slow), gaitOf("run", Fast)});

		EXPECT_TRUE(blend.has_value());

		return blend.has_value() ? std::make_shared< const Blend >(*std::move(blend)) : nullptr;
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
	expectTimeGoesRound (const Blend & blend, size_t gait)
	{
		const auto duration = blend.gaits()[gait].clip->duration();
		auto before = blend.gaitTime(gait, 0.999F);

		for ( auto step = 0; step < 1000; ++step )
		{
			const auto time = blend.gaitTime(gait, static_cast< float >(step) * 0.001F);

			EXPECT_GE(time, 0.0F);
			EXPECT_LT(time, duration);
			EXPECT_LT(phaseGap(time / duration, before / duration), 0.002F) << gait << " at " << step;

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

		State state{.speed = speed};
		auto before = evaluated(blend, state);
		auto down = 0;

		for ( auto cycle = 0; cycle < 300; ++cycle )
		{
			const auto strideBefore = state.stride;

			blend.advance(state, Cycle, speed);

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

	/** Where 1.7 s in a hundred steps lead, at a settled speed. */
	State
	cutInSteps (const Blend & blend, float speed)
	{
		State state{.speed = speed};

		for ( auto step = 0; step < 100; ++step )
		{
			blend.advance(state, 0.017F, speed);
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
	const auto clip = clipThrough({{0.0F, 0.3F, 0.0F}, {0.2F, 0.0F, 0.0F}, {0.5F, -0.9F, 0.15F}, {0.75F, -0.3F, 0.15F}, {1.0F, 0.3F, 0.0F}}, 0.1F, 0.6F);
	const auto cycle = cycleOf(*clip);

	EXPECT_NEAR(cycle.velocity.length(), 1.5F, 0.02F);
	EXPECT_LT(phaseGap(cycle.leftContact, 0.1F), 0.015F);
	EXPECT_LT(phaseGap(cycle.rightContact, 0.6F), 0.015F);
}

/* A foot that shakes in the air goes back for an instant, before it lands. */
TEST(AnimationGait, AFootThatShakesInTheAirHasNotLanded)
{
	const auto clip = clipThrough({{0.0F, 0.4F, 0.0F}, {0.5F, -0.4F, 0.0F}, {0.7F, 0.0F, 0.15F}, {0.76F, -0.1F, 0.15F}, {1.0F, 0.4F, 0.0F}}, 0.5F, 0.0F);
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
	EXPECT_FALSE(Blend::build("move", restOf(), {}).has_value());

	auto bad = good;
	bad.clip = nullptr;
	EXPECT_FALSE(accepts(bad));

	bad.clip = std::make_shared< const Clip >();
	EXPECT_FALSE(accepts(bad));
}

TEST(AnimationGait, RefusesASpeedOrAPhaseItCannotUse)
{
	const auto good = gaitOf("walk", Slow);

	for ( const auto speed : {0.0F, -1.0F, std::numeric_limits< float >::infinity(), std::numeric_limits< float >::quiet_NaN()} )
	{
		auto bad = good;
		bad.speed = speed;

		EXPECT_FALSE(accepts(bad)) << speed;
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

	for ( size_t index = 0; index <= Blend::MaxGaits; ++index )
	{
		many.push_back(gaitOf("walk", Slow));
		many.back().speed = static_cast< float >(index + 1);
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

	ASSERT_EQ(blend->gaits().size(), 2U);
	EXPECT_EQ(blend->gaits().front().clip->name(), "walk");
	EXPECT_EQ(blend->gaits().back().clip->name(), "run");
	EXPECT_EQ(blend->rest().name(), "rest");
	EXPECT_EQ(blend->name(), "move");
}

TEST(AnimationGait, TheSharesFollowTheSpeed)
{
	const auto blend = locomotion();

	EXPECT_EQ(blend->restWeight(0.0F), 1.0F);
	EXPECT_FLOAT_EQ(blend->restWeight(0.75F), 0.5F);
	EXPECT_FLOAT_EQ(blend->gaitWeight(0, 0.75F), 0.5F);
	EXPECT_EQ(blend->gaitWeight(0, Slow.speed), 1.0F);
	EXPECT_FLOAT_EQ(blend->gaitWeight(0, 2.75F), 0.5F);
	EXPECT_FLOAT_EQ(blend->gaitWeight(1, 2.75F), 0.5F);
	EXPECT_EQ(blend->gaitWeight(1, Fast.speed), 1.0F);
	EXPECT_EQ(blend->gaitWeight(1, 9.0F), 1.0F);
	EXPECT_EQ(blend->gaitWeight(2, 9.0F), 0.0F);
}

TEST(AnimationGait, TheSharesAddUpToOneAtEverySpeed)
{
	const auto blend = locomotion();

	for ( auto step = 0; step <= 60; ++step )
	{
		const auto speed = static_cast< float >(step) * 0.1F;

		EXPECT_NEAR(blend->restWeight(speed) + blend->gaitWeight(0, speed) + blend->gaitWeight(1, speed), 1.0F, 1e-6F) << speed;
	}
}

TEST(AnimationGait, ShowsOneClipAloneAtItsOwnSpeed)
{
	const auto blend = locomotion();

	EXPECT_FLOAT_EQ(headOf(evaluated(*blend, {.speed = 0.0F})), 0.4F);
	EXPECT_FLOAT_EQ(headOf(evaluated(*blend, {.speed = 0.75F})), 0.5F);
	EXPECT_FLOAT_EQ(headOf(evaluated(*blend, {.speed = Slow.speed})), Slow.head);
	EXPECT_FLOAT_EQ(headOf(evaluated(*blend, {.speed = 2.75F})), 0.7F);
	EXPECT_FLOAT_EQ(headOf(evaluated(*blend, {.speed = Fast.speed})), Fast.head);
}

TEST(AnimationGait, TheSameFootLandsInEveryGait)
{
	const auto blend = locomotion();

	EXPECT_NEAR(blend->gaitTime(0, 0.0F), Slow.leftContact * Slow.duration, 1e-6F);
	EXPECT_NEAR(blend->gaitTime(1, 0.0F), Fast.leftContact * Fast.duration, 1e-6F);
	EXPECT_NEAR(blend->gaitTime(0, 0.5F), Slow.rightContact * Slow.duration, 1e-6F);
	EXPECT_NEAR(blend->gaitTime(1, 0.5F), Fast.rightContact * Fast.duration, 1e-6F);
}

TEST(AnimationGait, TheTimeOfAClipGoesRoundWithoutAJump)
{
	const auto blend = locomotion();

	expectTimeGoesRound(*blend, 0);
	expectTimeGoesRound(*blend, 1);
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
		State state{.speed = Fast.speed, .stride = stride};
		blend->advance(state, 0.1F, Fast.speed * Blend::MaxRate);

		State faster{.speed = Fast.speed, .stride = stride};
		blend->advance(faster, 0.1F, Fast.speed * 20.0F);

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

		State whole{.speed = speed};
		blend->advance(whole, 1.7F, speed);

		EXPECT_LT(phaseGap(whole.stride, cut.stride), 1e-4F) << speed;
		EXPECT_NEAR(whole.restTime, cut.restTime, 1e-4F);
		EXPECT_EQ(whole.speed, speed);
		EXPECT_EQ(cut.speed, speed);
	}
}

TEST(AnimationGait, TheLegsFollowASuddenChangeInAFifthOfASecond)
{
	const auto blend = locomotion();

	State state{};
	blend->advance(state, Blend::ResponseTime, 4.0F);

	EXPECT_NEAR(state.speed, 3.8F, 0.01F);

	/* And they arrive: a body at rest plays its rest alone. */
	for ( auto cycle = 0; cycle < 60; ++cycle )
	{
		blend->advance(state, Cycle, 0.0F);
	}

	EXPECT_EQ(state.speed, 0.0F);
	EXPECT_EQ(blend->restWeight(state.speed), 1.0F);
}

TEST(AnimationGait, StandingStillFreezesTheStride)
{
	const auto blend = locomotion();

	State state{.speed = 1.0F, .stride = 0.3F};
	blend->advance(state, 0.05F, 0.0F);

	EXPECT_EQ(state.stride, 0.3F);
	EXPECT_GT(state.speed, 0.0F);
	EXPECT_NEAR(state.restTime, 0.05F, 1e-6F);

	/* And at rest since the beginning, where no step covers any ground. */
	State still{.stride = 0.3F};
	blend->advance(still, 0.05F, 0.0F);

	EXPECT_EQ(still.stride, 0.3F);
	EXPECT_EQ(still.speed, 0.0F);
}

/* The defect this replaces: held back by a crowd at the threshold of the walk, a character changed clip several times a
 * second. */
TEST(AnimationGait, AnUnsteadySpeedNeverShakesThePose)
{
	const auto blend = locomotion();

	State state{.speed = 0.5F};
	auto before = evaluated(*blend, state);
	auto largest = 0.0F;

	for ( auto cycle = 0; cycle < 600; ++cycle )
	{
		/* From 0 to 1 m/s and back, every cycle. */
		blend->advance(state, Cycle, cycle % 2 == 0 ? 1.0F : 0.0F);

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
		blend->advance(state, Cycle, 2.2F);
	}

	auto copy = state;

	for ( auto cycle = 0; cycle < 50; ++cycle )
	{
		blend->advance(state, Cycle, 3.1F);
		blend->advance(copy, Cycle, 3.1F);
	}

	EXPECT_EQ(largestMove(evaluated(*blend, state), evaluated(*blend, copy)), 0.0F);
}

/* --- As a layer of a cross-fader --- */

TEST(AnimationGait, AFaderRefusesABlendOrASpeedItCannotUse)
{
	const auto blend = locomotion();
	Fader fader;

	EXPECT_FALSE(fader.playBlend(nullptr));
	EXPECT_FALSE(fader.playBlend(blend, -1.0F));
	EXPECT_FALSE(fader.playBlend(blend, std::numeric_limits< float >::quiet_NaN()));
	EXPECT_FALSE(fader.setGaitSpeed(-1.0F));
	EXPECT_FALSE(fader.setGaitSpeed(std::numeric_limits< float >::infinity()));
	EXPECT_TRUE(fader.layers().empty());
}

TEST(AnimationGait, AFaderPlaysABlendLikeAClip)
{
	const auto blend = locomotion();
	Fader fader;

	/* It starts at the speed of the body, without the delay of a change. */
	ASSERT_TRUE(fader.setGaitSpeed(Slow.speed));
	ASSERT_TRUE(fader.playBlend(blend));
	EXPECT_EQ(fader.gaitSpeed(), Slow.speed);
	EXPECT_TRUE(fader.isPlaying());
	EXPECT_FALSE(fader.isFading());
	EXPECT_FLOAT_EQ(headOf(evaluated(fader)), Slow.head);

	/* Then it follows it. */
	ASSERT_TRUE(fader.setGaitSpeed(Fast.speed));
	run(fader, 60);

	EXPECT_FLOAT_EQ(headOf(evaluated(fader)), Fast.head);
	EXPECT_TRUE(fader.isPlaying());
}

TEST(AnimationGait, AClipCoversABlendAndGivesItBack)
{
	const auto blend = locomotion();
	const auto blow = restOf(1.4F, 0.5F);
	Fader fader;

	ASSERT_TRUE(fader.setGaitSpeed(Slow.speed));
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

	ASSERT_TRUE(fader.setGaitSpeed(Slow.speed));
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

	ASSERT_TRUE(fader.setGaitSpeed(Slow.speed));
	ASSERT_TRUE(fader.playBlend(blend));
	fader.advance(0.3F);

	ASSERT_TRUE(fader.play(clipOf("walk", Slow), PlaybackWrap::Loop, 0.2F, ClipStart::InPhase));
	EXPECT_EQ(fader.layers().back().time, 0.0F);
	EXPECT_FALSE(fader.layers().front().followsAbove);

	fader.advance(0.1F);
	EXPECT_NEAR(fader.layers().back().time, 0.1F, 1e-6F);
}
