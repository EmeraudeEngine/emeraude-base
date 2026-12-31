/*
 * src/Testing/test_AnimationFeet.cpp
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
#include <functional>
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
#include "Animation/Follower.hpp"
#include "Animation/FootPlacer.hpp"
#include "Animation/GroundPoint.hpp"
#include "Animation/Joint.hpp"
#include "Animation/JointPose.hpp"
#include "Animation/LimbReach.hpp"
#include "Animation/Skeleton.hpp"
#include "Animation/SkeletonRig.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::Animation;

/* A character that stands, walks, climbs and turns on a ground given by a function, its feet placed by a FootPlacer. */

namespace
{
	using Place = Math::Vector< 3, float >;
	using Turn = Math::Quaternion< float >;
	using Pose = std::vector< JointPose< float > >;
	using Placer = FootPlacer< float >;
	using Rig = SkeletonRig< float >;
	using HeightFunction = std::function< float (float x, float z) >;

	constexpr size_t Hips{0};
	constexpr size_t LeftFoot{3};
	constexpr size_t LeftToe{4};
	constexpr size_t RightFoot{7};
	constexpr size_t RightToe{8};

	constexpr auto AnkleHeight{0.09F};
	constexpr auto ToeHeight{0.02F};
	constexpr auto ToeAhead{0.13F};
	constexpr auto LegLength{0.86F};
	constexpr auto HipHeight{0.86F};
	constexpr auto Cycle{1.0F / 60.0F};

	const Skeleton< float > &
	body ()
	{
		static const auto skeleton = [] {
			const auto joint = [] (const std::string & name, int32_t parentIndex, const Place & translation) {
				Joint< float > made{};
				made.name = name;
				made.parentIndex = parentIndex;
				made.translation = translation;

				return made;
			};

			const auto toe = Place{0.0F, ToeHeight - AnkleHeight, ToeAhead};

			return Skeleton< float >{std::vector< Joint< float > >{
				joint("Hips", NoParent, {0.0F, AnkleHeight + LegLength, 0.0F}),
				joint("LeftThigh", 0, {0.1F, 0.0F, 0.0F}),
				joint("LeftShin", 1, {0.0F, -0.44F, 0.0F}),
				joint("LeftFoot", 2, {0.0F, -0.42F, 0.0F}),
				joint("LeftToe", 3, toe),
				joint("RightThigh", 0, {-0.1F, 0.0F, 0.0F}),
				joint("RightShin", 5, {0.0F, -0.44F, 0.0F}),
				joint("RightFoot", 6, {0.0F, -0.42F, 0.0F}),
				joint("RightToe", 7, toe)
			}};
		}();

		return skeleton;
	}

	SkeletonDescription
	description ()
	{
		return {
			.pelvis = "Hips",
			.legs = {
				{.joints = {.upper = "LeftThigh", .middle = "LeftShin", .end = "LeftFoot"}, .toe = "LeftToe", .leastFold = 0.0F, .mostFold = 150.0F, .side = BodySide::Left},
				{.joints = {.upper = "RightThigh", .middle = "RightShin", .end = "RightFoot"}, .toe = "RightToe", .leastFold = 0.0F, .mostFold = 150.0F, .side = BodySide::Right}
			},
			.gaze = {},
			.arms = {},
			.parts = {}
		};
	}

	const Rig &
	rig ()
	{
		static const auto built = [] {
			std::string fault;
			const auto made = Rig::build(body(), description(), fault);

			if ( !made.has_value() )
			{
				ADD_FAILURE() << fault;

				std::abort();
			}

			return *made;
		}();

		return built;
	}

	Place
	placeOf (const Pose & pose, size_t index)
	{
		return jointInCharacter(body(), std::span< const JointPose< float > >{pose}, index).translation;
	}

	/** The pose of the clip: the hips a little low, each ankle where it is told, flat. */
	Pose
	clipPose (const Place & leftAnkle, const Place & rightAnkle)
	{
		Pose pose(body().jointCount());
		sampleBindPose(body(), std::span{pose});

		pose[Hips].translation = {0.0F, HipHeight, 0.0F};

		const auto put = [&pose] (size_t leg, const Place & ankle) {
			reachWithLimb(body(), std::span{pose}, rig().legs()[leg].limb, {.position = ankle, .rotation = Turn{}, .bend = {0.0F, 0.0F, 1.0F}});
		};

		put(0, leftAnkle);
		put(1, rightAnkle);

		return pose;
	}

	Pose
	standing ()
	{
		return clipPose({0.1F, AnkleHeight, 0.0F}, {-0.1F, AnkleHeight, 0.0F});
	}

	/** A moment of a walk in place: a share of its cycle of one second, and how fast the ground goes back. */
	struct Moment final
	{
		float phase;
		float speed;
	};

	/** A walk in place: a foot goes back with the ground for 60 % of the cycle, then swings ahead. */
	Pose
	walking (const Moment & moment)
	{
		const auto [phase, speed] = moment;
		constexpr auto Stance{0.6F};
		constexpr auto Duration{1.0F};
		const auto stride = speed * Duration * Stance;

		const auto ankle = [stride] (float footPhase, float side) {
			footPhase -= std::floor(footPhase);

			if ( footPhase < Stance )
			{
				return Place{side, AnkleHeight, stride * (0.5F - (footPhase / Stance))};
			}

			const auto swing = (footPhase - Stance) / (1.0F - Stance);

			return Place{side, AnkleHeight + (0.12F * Math::sine(swing * std::numbers::pi_v< float >)), stride * (swing - 0.5F)};
		};

		return clipPose(ankle(phase, 0.1F), ankle(phase + 0.5F, -0.1F));
	}

	/** The ground of a function: its height, and the slope it has over a millimetre. */
	GroundPoint< float >
	groundOf (const HeightFunction & height, const Place & point)
	{
		constexpr auto Step{0.001F};
		const auto x = point[Math::X];
		const auto z = point[Math::Z];

		return {
			.position = {x, height(x, z), z},
			.normal = Place{height(x - Step, z) - height(x + Step, z), 2.0F * Step, height(x, z - Step) - height(x, z + Step)}.normalized()
		};
	}

	/** The way a character faces, and its size. */
	struct Bearing final
	{
		float degrees{0.0F};
		float scale{1.0F};
	};

	JointPose< float >
	at (const Place & place, const Bearing & bearing = {})
	{
		JointPose< float > made;
		made.translation = place;
		made.rotation.fromAngleAxis(Math::Radian(bearing.degrees), {0.0F, 1.0F, 0.0F});
		made.scale = {bearing.scale, bearing.scale, bearing.scale};

		return made;
	}

	/** Where a joint of a pose is in the world. */
	Place
	inWorld (const Pose & pose, size_t index, const JointPose< float > & character)
	{
		return (character.rotation * (placeOf(pose, index) * character.scale)) + character.translation;
	}

	/** One cycle of a character on a ground. */
	Pose
	cycle (Placer & placer, Pose pose, const JointPose< float > & character, const HeightFunction & height, bool isStanding = true)
	{
		const auto & points = placer.look(body(), rig(), pose, character);
		std::vector< Placer::Ground > grounds;

		for ( const auto & point : points )
		{
			const auto ground = groundOf(height, point);

			grounds.push_back(std::abs(ground.position[Math::Y] - point[Math::Y]) <= placer.searchReach() ? Placer::Ground{ground} : std::nullopt);
		}

		placer.place(body(), rig(), pose, grounds, Cycle, isStanding ? 1.0F : 0.0F);

		return pose;
	}

	/** The pose of a character that stands still for a second. */
	Pose
	settled (Placer & placer, const Pose & pose, const JointPose< float > & character, const HeightFunction & height)
	{
		Pose placed;

		for ( auto count = 0; count < 60; ++count )
		{
			placed = cycle(placer, pose, character, height);
		}

		return placed;
	}

	float
	farthest (const Pose & first, const Pose & second)
	{
		auto distance = 0.0F;

		for ( size_t index = 0; index < first.size(); ++index )
		{
			distance = std::max(distance, (placeOf(first, index) - placeOf(second, index)).length());
		}

		return distance;
	}

	float
	flat (float /*x*/, float /*z*/)
	{
		return 0.0F;
	}

	/** Steps of 17 cm every 30 cm, from z = 1. */
	float
	stair (float /*x*/, float z)
	{
		return std::clamp(std::floor((z - 1.0F) / 0.30F) + 1.0F, 0.0F, 10.0F) * 0.17F;
	}

	/** Ten steps of 15 cm every 30 cm down to the floor, from z = 1. */
	float
	stairDown (float /*x*/, float z)
	{
		return (10.0F - std::clamp(std::floor((z - 1.0F) / 0.30F) + 1.0F, 0.0F, 10.0F)) * 0.15F;
	}

	/** How a character crosses a ground: its speed, and how far ahead of it the place is whose height its base takes. */
	struct Crossing final
	{
		float speed;
		float ahead;
	};

	/** A foot being watched: its toe, its leg in the rig, how high it was. */
	struct WatchedFoot final
	{
		size_t toe{0};
		size_t leg{0};
		float formerHeight{0.0F};
	};

	/** What a walk of four seconds measured. */
	struct Walk final
	{
		/** The fastest the hips, the base and a foot went up or down, in metres per second. */
		float fastestHip{0.0F};
		float fastestBase{0.0F};
		float fastestFoot{0.0F};
		/** How deep in the ground a foot went: held, then swinging. */
		float deepest{0.0F};
		float deepestSwing{0.0F};
	};

	/**
	 * How deep a toe is in the ground: the least of how deep it is and of how far it is from the nearest way out. A toe pushed 2 cm into the
	 * front of the next step is 2 cm in it, not a whole step.
	 */
	float
	depthOf (const Place & toe, const HeightFunction & height)
	{
		auto depth = height(0.0F, toe[Math::Z]) + ToeHeight - toe[Math::Y];

		for ( const auto aside : {0.01F, 0.02F, 0.03F, 0.04F, 0.05F, 0.06F, 0.08F, 0.10F} )
		{
			if ( std::min(height(0.0F, toe[Math::Z] - aside), height(0.0F, toe[Math::Z] + aside)) + ToeHeight - toe[Math::Y] < 0.01F )
			{
				depth = std::min(depth, aside);
			}
		}

		return depth;
	}

	Walk
	walkOver (const HeightFunction & height, const Crossing & crossing, const FootPlacementSettings< float > & settings = {})
	{
		Walk walk;
		Placer placer;
		placer.setSettings(settings);

		std::optional< Place > formerHip;
		std::array< WatchedFoot, 2 > feet{{{.toe = LeftToe, .leg = 0}, {.toe = RightToe, .leg = 1}}};
		auto formerBase = 0.0F;

		for ( auto count = 0; count < 240; ++count )
		{
			const auto time = static_cast< float >(count) * Cycle;
			const auto z = crossing.speed * time;
			const auto base = height(0.0F, z + crossing.ahead);
			const auto character = at({0.0F, base, z});
			const auto placed = cycle(placer, walking({.phase = time, .speed = crossing.speed}), character, height);
			const auto hip = inWorld(placed, Hips, character);

			if ( formerHip.has_value() )
			{
				walk.fastestHip = std::max(walk.fastestHip, std::abs(hip[Math::Y] - (*formerHip)[Math::Y]) / Cycle);
				walk.fastestBase = std::max(walk.fastestBase, std::abs(base - formerBase) / Cycle);
			}

			for ( auto & foot : feet )
			{
				const auto place = inWorld(placed, foot.toe, character);

				if ( formerHip.has_value() )
				{
					walk.fastestFoot = std::max(walk.fastestFoot, std::abs(place[Math::Y] - foot.formerHeight) / Cycle);
				}

				foot.formerHeight = place[Math::Y];

				auto & deepest = placer.isHeld(foot.leg) ? walk.deepest : walk.deepestSwing;

				deepest = std::max(deepest, depthOf(place, height));
			}

			formerHip = hip;
			formerBase = base;
		}

		return walk;
	}
}

TEST(AnimationFeet, ARigIsRefusedWithWhatIsWrong)
{
	const auto faultOf = [] (const std::function< void (SkeletonDescription &) > & change) {
		auto changed = description();
		change(changed);

		std::string fault;

		EXPECT_FALSE(Rig::build(body(), changed, fault).has_value());

		return fault;
	};

	/* What is changed, and what the fault names. */
	struct Fault final
	{
		std::function< void (SkeletonDescription &) > change;
		std::string named;
	};

	const std::vector< Fault > faults{
		{.change = [] (auto & d) { d.pelvis = "Pelvis"; }, .named = "'Pelvis'"},
		{.change = [] (auto & d) { d.legs[1].joints.middle = "RightKnee"; }, .named = "'RightKnee'"},
		{.change = [] (auto & d) { d.legs[0].joints.end = "RightFoot"; }, .named = "'RightFoot'"},
		{.change = [] (auto & d) { d.legs[0].toe = "RightToe"; }, .named = "'RightToe'"},
		{.change = [] (auto & d) { d.pelvis = "LeftShin"; }, .named = "LeftThigh"},
		{.change = [] (auto & d) { d.legs.clear(); }, .named = "not 0"},
		{.change = [] (auto & d) { d.legs.resize(9, d.legs[0]); }, .named = "not 9"},
		{.change = [] (auto & d) { d.legs[0].mostFold = 190.0F; }, .named = "190"},
		{.change = [] (auto & d) { d.legs[0].leastFold = 150.0F; }, .named = "LeftThigh"},
		{.change = [] (auto & d) { d.legs[0].mostFold = std::numeric_limits< float >::quiet_NaN(); }, .named = "LeftThigh"}
	};

	for ( const auto & [change, named] : faults )
	{
		const auto fault = faultOf(change);

		EXPECT_NE(fault.find(named), std::string::npos) << "'" << fault << "' does not name " << named;
	}
}

TEST(AnimationFeet, ALegThatEndsAtItsFootStandsOnIt)
{
	auto changed = description();
	changed.legs[0].toe.clear();

	std::string fault;
	const auto built = Rig::build(body(), changed, fault);

	if ( !built.has_value() )
	{
		FAIL() << fault;
	}

	EXPECT_EQ(built->legs()[0].ball, LeftFoot);
	EXPECT_NEAR(built->legs()[0].ballHeight, AnkleHeight, 1e-5F);
	EXPECT_EQ(built->legs()[1].ball, RightToe);
	EXPECT_NEAR(built->legs()[1].length, LegLength, 1e-5F);
}

TEST(AnimationFeet, AFlatGroundChangesNothing)
{
	Placer placer;
	const auto pose = standing();

	EXPECT_LT(farthest(pose, settled(placer, pose, at({3.0F, 0.0F, -2.0F}, {.degrees = 40.0F}), flat)), 1e-4F);

	/* A walk at the speed of the ground, for ten seconds. */
	Placer walker;

	for ( auto count = 0; count < 600; ++count )
	{
		const auto time = static_cast< float >(count) * Cycle;
		const auto clip = walking({.phase = time, .speed = 1.2F});

		/* A foot lifts between two cycles: it is let go one cycle late, by a few millimetres. */
		ASSERT_LT(farthest(clip, cycle(walker, clip, at({0.0F, 0.0F, 1.2F * time}), flat)), 0.006F) << count;
	}
}

TEST(AnimationFeet, BothFeetStandOnASlopeAndLeanWithIt)
{
	/* 20 degrees, across the character: a foot is higher than the other. */
	const auto slope = [] (float x, float /*z*/) {
		return x * 0.364F;
	};

	Placer placer;
	const auto character = at({0.0F, 0.0F, 0.0F});
	const auto placed = settled(placer, standing(), character, slope);

	for ( const auto [foot, toe] : {std::array{LeftFoot, LeftToe}, std::array{RightFoot, RightToe}} )
	{
		const auto toePlace = inWorld(placed, toe, character);
		const auto anklePlace = inWorld(placed, foot, character);
		const auto normal = Place{-0.364F, 1.0F, 0.0F}.normalized();

		/* The distance to the slope is what it is to the ground in the clip. */
		EXPECT_NEAR(Place::dotProduct(toePlace, normal), ToeHeight, 0.004F);
		EXPECT_NEAR(Place::dotProduct(anklePlace, normal), AnkleHeight, 0.004F);
	}

	/* Both legs reach: the body stays at its base, between its feet. */
	EXPECT_NEAR(placer.bodyShift(), 0.0F, 0.001F);
	EXPECT_TRUE(placer.isHeld(0));
	EXPECT_TRUE(placer.isHeld(1));
}

TEST(AnimationFeet, AFootOverAnEdgeStandsOnTheStepAndDoesNotLean)
{
	/* The heel is on the step, the ball over the void. */
	const auto step = [] (float /*x*/, float z) {
		return z > 0.05F ? -0.17F : 0.0F;
	};

	Placer placer;
	const auto character = at({0.0F, 0.0F, 0.0F});
	const auto placed = settled(placer, standing(), character, step);

	EXPECT_NEAR(inWorld(placed, LeftFoot, character)[Math::Y], AnkleHeight, 0.002F);
	EXPECT_NEAR(inWorld(placed, LeftToe, character)[Math::Y], ToeHeight, 0.002F);
}

namespace
{
	/** The ground of the left foot is lower than the one of the right foot. */
	HeightFunction
	lowerOnTheLeftBy (float depth)
	{
		return [depth] (float x, float /*z*/) {
			return x > 0.0F ? -depth : 0.0F;
		};
	}
}

TEST(AnimationFeet, AFootOnALowerStepRaisesItsHeel)
{
	/* 12 cm: the leg straight, then its heel raised, are enough. */
	const auto character = at({});
	Placer placer;
	const auto placed = settled(placer, standing(), character, lowerOnTheLeftBy(0.12F));

	EXPECT_NEAR(placer.bodyShift(), 0.0F, 0.002F);
	EXPECT_NEAR(inWorld(placed, LeftToe, character)[Math::Y], ToeHeight - 0.12F, 0.012F);
	EXPECT_GT(inWorld(placed, LeftFoot, character)[Math::Y], AnkleHeight - 0.115F);
}

TEST(AnimationFeet, AFootOnAMuchLowerStepLowersTheBody)
{
	/* 30 cm: the body goes down too, and the other knee folds. */
	const auto character = at({});
	Placer placer;
	const auto placed = settled(placer, standing(), character, lowerOnTheLeftBy(0.30F));

	EXPECT_LT(placer.bodyShift(), -0.08F);
	EXPECT_NEAR(inWorld(placed, LeftToe, character)[Math::Y], ToeHeight - 0.30F, 0.012F);
	EXPECT_NEAR(inWorld(placed, RightToe, character)[Math::Y], ToeHeight, 0.002F);

	placer.reset();

	EXPECT_EQ(placer.bodyShift(), 0.0F);
	EXPECT_FALSE(placer.isHeld(0));
}

TEST(AnimationFeet, AHeldFootStaysWhileTheBodyTurns)
{
	Placer placer;
	const auto pose = standing();
	auto placed = settled(placer, pose, at({}), flat);
	const auto before = inWorld(placed, LeftToe, at({}));

	/* 20 degrees in half a second: the toe of the clip goes 5 cm away. */
	for ( auto count = 1; count <= 30; ++count )
	{
		const auto character = at({}, {.degrees = static_cast< float >(count) * 20.0F / 30.0F});
		placed = cycle(placer, pose, character, flat);

		ASSERT_LT((inWorld(placed, LeftToe, character) - before).length(), 0.002F) << count;
	}

	EXPECT_TRUE(placer.isHeld(0));
	EXPECT_GT((inWorld(pose, LeftToe, at({}, {.degrees = 20.0F})) - before).length(), 0.04F);
}

TEST(AnimationFeet, AFootHeldTooFarIsLetGoWithoutAJump)
{
	Placer placer;
	const auto pose = standing();
	auto placed = settled(placer, pose, at({}), flat);
	auto former = inWorld(placed, LeftToe, at({}));
	auto wasReleased = false;
	auto fastest = 0.0F;

	/* Pushed to the side at 0.3 m/s for two seconds. */
	for ( auto count = 1; count <= 120; ++count )
	{
		const auto character = at({static_cast< float >(count) * 0.3F * Cycle, 0.0F, 0.0F});
		placed = cycle(placer, pose, character, flat);

		const auto now = inWorld(placed, LeftToe, character);

		fastest = std::max(fastest, (now - former).length() / Cycle);
		former = now;
		wasReleased = wasReleased || !placer.isHeld(0);

		ASSERT_LT((now - inWorld(pose, LeftToe, character)).length(), 0.23F) << count;
	}

	EXPECT_TRUE(wasReleased);

	/* 21 cm caught up in a tenth of a second: a quick step, no jump. */
	EXPECT_LT(fastest, 3.5F);
}

TEST(AnimationFeet, ALongSlopeIsFollowedWithoutAnyLag)
{
	const auto slope = [] (float /*x*/, float z) {
		return z * 0.3F;
	};

	Placer placer;

	for ( auto count = 0; count < 300; ++count )
	{
		const auto time = static_cast< float >(count) * Cycle;
		const auto z = 1.2F * time;
		const auto character = at({0.0F, slope(0.0F, z), z});
		const auto placed = cycle(placer, walking({.phase = time, .speed = 1.2F}), character, slope);

		if ( count < 60 )
		{
			continue;
		}

		/* No foot goes through the slope, and one of the two is on it. */
		auto lowest = 1.0F;

		for ( const auto toe : {LeftToe, RightToe} )
		{
			const auto place = inWorld(placed, toe, character);

			lowest = std::min(lowest, place[Math::Y] - slope(0.0F, place[Math::Z]) - ToeHeight);
		}

		ASSERT_NEAR(lowest, 0.0F, 0.012F) << count;
	}
}

TEST(AnimationFeet, TheBodyClimbsAStairWithoutTheJoltsOfItsBase)
{
	/* The base of the body is put on each step at once, ahead of it. */
	const auto walk = walkOver(stair, {.speed = 0.9F, .ahead = 0.2F});

	RecordProperty("hipSpeed", std::to_string(walk.fastestHip));
	RecordProperty("baseSpeed", std::to_string(walk.fastestBase));
	RecordProperty("footSpeed", std::to_string(walk.fastestFoot));
	RecordProperty("deepest", std::to_string(walk.deepest));
	RecordProperty("deepestSwing", std::to_string(walk.deepestSwing));

	EXPECT_GT(walk.fastestBase, 9.0F);
	EXPECT_LT(walk.fastestHip, 1.5F);
	EXPECT_LT(walk.fastestFoot, 5.0F);
	EXPECT_LT(walk.deepest, 0.05F);
}

TEST(AnimationFeet, TheBodyGoesDownAStairWithoutFalling)
{
	/* The base of the body leaves each step at once, behind it. */
	const auto walk = walkOver(stairDown, {.speed = 1.1F, .ahead = -0.2F});

	RecordProperty("hipSpeed", std::to_string(walk.fastestHip));
	RecordProperty("baseSpeed", std::to_string(walk.fastestBase));
	RecordProperty("footSpeed", std::to_string(walk.fastestFoot));
	RecordProperty("deepest", std::to_string(walk.deepest));
	RecordProperty("deepestSwing", std::to_string(walk.deepestSwing));

	EXPECT_GT(walk.fastestBase, 8.0F);
	EXPECT_LT(walk.fastestHip, 1.5F);
	EXPECT_LT(walk.fastestFoot, 3.0F);
	EXPECT_LT(walk.deepest, 0.05F);
}

TEST(AnimationFeet, AFootThatIsDownKeepsItsGroundWhenItsHeelLifts)
{
	/* The heel is on the step, 3 cm from its edge; the ball over the void. */
	const auto step = [] (float /*x*/, float z) {
		return z > 0.03F ? -0.17F : 0.0F;
	};

	Placer placer;
	const auto character = at({});

	settled(placer, standing(), character, step);

	/* The heel rises by 30 degrees around the ball: it goes past the edge. */
	for ( auto count = 1; count <= 30; ++count )
	{
		const auto angle = static_cast< float >(count) * std::numbers::pi_v< float > / 180.0F;
		const Place ball{0.1F, ToeHeight, ToeAhead};
		Turn turn;
		turn.fromAngleAxis(angle, {1.0F, 0.0F, 0.0F});

		auto pose = standing();
		reachWithLimb(body(), std::span{pose}, rig().legs()[0].limb, {.position = ball + (turn * Place{0.0F, AnkleHeight - ToeHeight, -ToeAhead}), .rotation = turn, .bend = {0.0F, 0.0F, 1.0F}});

		const auto placed = cycle(placer, pose, character, step);

		ASSERT_TRUE(placer.isHeld(0)) << count;
		ASSERT_NEAR(inWorld(placed, LeftToe, character)[Math::Y], ToeHeight, 0.003F) << count;
	}
}

TEST(AnimationFeet, AFootThatACrossFadeThrowsDoesNotLookFarAhead)
{
	/* A step 90 cm ahead of a foot that a fade moves by 40 cm in 4 cycles, then leaves there. */
	const auto step = [] (float /*x*/, float z) {
		return z > ToeAhead + 0.90F ? 0.40F : 0.0F;
	};

	Placer placer;
	const auto character = at({});

	settled(placer, standing(), character, step);

	for ( auto count = 1; count <= 10; ++count )
	{
		const auto pose = clipPose({0.1F, AnkleHeight, 0.1F * static_cast< float >(std::min(count, 4))}, {-0.1F, AnkleHeight, 0.0F});
		const auto placed = cycle(placer, pose, character, step);

		ASSERT_LT(inWorld(placed, LeftToe, character)[Math::Y], ToeHeight + 0.01F) << count;
	}
}

TEST(AnimationFeet, InTheAirThePoseGoesBackToItsClipWithoutAJump)
{
	const auto step = [] (float x, float /*z*/) {
		return x > 0.0F ? 0.15F : 0.0F;
	};

	Placer placer;
	const auto pose = standing();
	auto former = settled(placer, pose, at({}), step);

	EXPECT_GT(farthest(pose, former), 0.1F);

	for ( auto count = 0; count < 30; ++count )
	{
		const auto placed = cycle(placer, pose, at({}), step, false);

		ASSERT_LT(farthest(former, placed), 0.05F) << count;

		former = placed;
	}

	EXPECT_EQ(placer.weight(), 0.0F);
	EXPECT_LT(farthest(pose, former), 1e-6F);
}

TEST(AnimationFeet, WithoutGroundUnderAFootTheClipKeepsIt)
{
	/* A cliff: nothing within reach on the left. */
	const auto cliff = [] (float x, float /*z*/) {
		return x > 0.0F ? -50.0F : 0.0F;
	};

	Placer placer;
	const auto pose = standing();

	EXPECT_LT(farthest(pose, settled(placer, pose, at({}), cliff)), 1e-3F);
}

TEST(AnimationFeet, ABodyPutElsewhereForgetsItsFeet)
{
	Placer placer;
	const auto pose = standing();

	settled(placer, pose, at({}), flat);

	const auto character = at({40.0F, 0.0F, 7.0F}, {.degrees = 90.0F});
	const auto placed = cycle(placer, pose, character, flat);

	EXPECT_LT((inWorld(placed, LeftToe, character) - inWorld(pose, LeftToe, character)).length(), 1e-3F);
}

TEST(AnimationFeet, ASmallCharacterIsPlacedLikeABigOne)
{
	const auto slope = [] (float x, float /*z*/) {
		return x * 0.3F;
	};

	Placer big;
	Placer small;

	/* The same model, drawn at 1 and at 0.1: on a ground that is a plane, the poses are the same ones. */
	EXPECT_LT(farthest(settled(big, standing(), at({}), slope), settled(small, standing(), at({}, {.scale = 0.1F}), slope)), 1e-3F);
}

TEST(AnimationFeet, AKneeFoldsNoFurtherThanItMay)
{
	/* A ground 60 cm above the body: the leg would fold more than a leg does. */
	const auto fold = LimbFold< float >::fromDegrees(0.0F, 100.0F);

	ASSERT_TRUE(fold.has_value());

	const auto & leg = rig().legs()[0];
	const auto foldOf = [] (const Pose & pose) {
		const auto thigh = placeOf(pose, 2) - placeOf(pose, 1);
		const auto shin = placeOf(pose, 3) - placeOf(pose, 2);

		return Math::Degree(Math::arcCosine(std::clamp(Place::dotProduct(thigh.normalized(), shin.normalized()), -1.0F, 1.0F)));
	};

	auto pose = standing();
	const LimbTarget< float > target{.position = {0.1F, HipHeight - 0.2F, 0.0F}, .rotation = Turn{}, .bend = {0.0F, 0.0F, 1.0F}};

	reachWithLimb(body(), std::span{pose}, leg.limb, target, fold.value_or(LimbFold< float >{}));
	EXPECT_NEAR(foldOf(pose), 100.0F, 0.1F);

	/* Without a limit it folds as asked: 0.2 between bones of 0.44 and 0.42. */
	reachWithLimb(body(), std::span{pose}, leg.limb, target);
	EXPECT_GT(foldOf(pose), 150.0F);

	/* A pose that folds further already keeps its fold: a limit never undoes a clip. */
	const auto folded = foldOf(pose);

	reachWithLimb(body(), std::span{pose}, leg.limb, target, fold.value_or(LimbFold< float >{}));
	EXPECT_NEAR(foldOf(pose), folded, 0.1F);
}

TEST(AnimationFeet, ASteadyFollowerHasNoLagAndForgetsAJump)
{
	SteadyFollower< float > follower;
	follower.reset(0.0F);

	auto target = 0.0F;

	for ( auto count = 0; count < 120; ++count )
	{
		target += 0.02F;
		follower.follow(target, {.seconds = Cycle, .settling = 0.1F});
	}

	EXPECT_NEAR(follower.value(), target, 1e-3F);

	/* Alone, a jump is overshot by 13 %, then forgotten. */
	follower.reset(0.0F);

	auto highest = 0.0F;

	for ( auto count = 0; count < 120; ++count )
	{
		highest = std::max(highest, follower.follow(1.0F, {.seconds = Cycle, .settling = 0.1F}));
	}

	EXPECT_GT(highest, 1.05F);
	EXPECT_LT(highest, 1.14F);
	EXPECT_NEAR(follower.value(), 1.0F, 1e-3F);
}

TEST(AnimationFeet, TheSpeedOfASpringFollowerDoesNotJump)
{
	SpringFollower< float > follower;
	follower.reset(0.0F);

	/* Its speed starts from 0 whatever the jump: in a millisecond it has only begun to move. */
	EXPECT_LT(follower.follow({.value = 1.0F}, {.seconds = 0.001F, .settling = 0.1F}), 0.00021F);
}

TEST(AnimationFeet, ASpringFollowerDoesNotOvershoot)
{
	SpringFollower< float > follower;
	follower.reset(0.0F);

	std::vector< float > values;
	values.reserve(60);

	for ( auto count = 0; count < 60; ++count )
	{
		values.push_back(follower.follow({.value = 1.0F}, {.seconds = Cycle, .settling = 0.1F}));
	}

	EXPECT_TRUE(std::ranges::is_sorted(values));
	EXPECT_LE(values.back(), 1.0F + 1e-5F);
	EXPECT_NEAR(values.back(), 1.0F, 1e-4F);
	/* Twice the settling time: 9 % is left. */
	EXPECT_NEAR(values[11], 1.0F - 0.0916F, 1e-3F);
}

TEST(AnimationFeet, ASpringFollowerHasNoLagOnATargetWhoseSpeedItKnows)
{
	constexpr auto Speed{1.2F};

	SpringFollower< float > told;
	SpringFollower< float > untold;
	told.reset(0.0F);
	untold.reset(0.0F);

	auto target = 0.0F;

	for ( auto count = 1; count <= 60; ++count )
	{
		target = Speed * Cycle * static_cast< float >(count);

		told.follow({.value = target, .speed = Speed}, {.seconds = Cycle, .settling = 0.1F});
		untold.follow({.value = target}, {.seconds = Cycle, .settling = 0.1F});
	}

	EXPECT_NEAR(told.value(), target, 1e-4F);
	EXPECT_GT(target - untold.value(), 0.05F);
}

TEST(AnimationFeet, ASpringFollowerGoesTheSameWayAtAnyFrameRate)
{
	SpringFollower< float > slow;
	SpringFollower< float > fast;
	slow.reset(0.0F);
	fast.reset(0.0F);

	for ( auto count = 0; count < 12; ++count )
	{
		slow.follow({.value = 1.0F}, {.seconds = Cycle, .settling = 0.1F});
		fast.follow({.value = 1.0F}, {.seconds = Cycle * 0.5F, .settling = 0.1F});
		fast.follow({.value = 1.0F}, {.seconds = Cycle * 0.5F, .settling = 0.1F});

		EXPECT_NEAR(slow.value(), fast.value(), 1e-5F);
	}
}
