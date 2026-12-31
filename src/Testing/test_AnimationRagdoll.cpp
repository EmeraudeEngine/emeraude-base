/*
 * src/Testing/test_AnimationRagdoll.cpp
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
#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "Animation/Joint.hpp"
#include "Animation/JointPose.hpp"
#include "Animation/RagdollRig.hpp"
#include "Animation/Skeleton.hpp"
#include "Animation/SkeletonRig.hpp"
#include "Animation/Skin.hpp"
#include "Math/Base.hpp"
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Space3D/Contacts/BoxBox.hpp"
#include "Math/Space3D/Contacts/CapsuleBox.hpp"
#include "Math/Space3D/Contacts/RoundShapes.hpp"
#include "Math/Vector.hpp"
#include "VertexFactory/Shape.hpp"
#include "VertexFactory/ShapeVertex.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::Animation;

/* A character left to the physics: a trunk, a head, two arms spread, two legs whose knees are bent by 20 degrees, a tail of joints nobody describes.
 * Its joints have axes of their own, and a skeleton in centimetres hangs from a root that is scaled. */

namespace
{
	using Place = Math::Vector< 3, float >;
	using Turn = Math::Quaternion< float >;
	using Pose = std::vector< JointPose< float > >;
	using Rig = RagdollRig< float >;
	using Vertices = std::vector< BoundVertex< float > >;

	constexpr auto KneeBend{20.0F};
	constexpr auto LimbRadius{0.05F};
	constexpr auto Close{1e-4F};

	Turn
	about (const Place & axis, float degrees)
	{
		return Turn{}.fromAngleAxis(Math::Radian(degrees), axis.normalized());
	}

	float
	degreesBetween (const Turn & one, const Turn & other)
	{
		return Math::Degree(2.0F * Math::arcCosine(std::min(1.0F, std::abs(Turn::dotProduct(one.normalized(), other.normalized())))));
	}

	/** Makes a skeleton from joints told in the character: each one keeps axes of its own. */
	class Maker final
	{
		public:

			int32_t
			add (const std::string & name, int32_t parentIndex, const Place & place, const Turn & axes)
			{
				Joint< float > joint{};
				joint.name = name;
				joint.parentIndex = parentIndex;

				if ( parentIndex == NoParent )
				{
					joint.translation = place;
					joint.rotation = axes;
					joint.scale = {0.01F, 0.01F, 0.01F};
				}
				else
				{
					const auto & [from, turn] = m_places[static_cast< size_t >(parentIndex)];

					joint.translation = turn.conjugated() * (place - from) * 100.0F;
					joint.rotation = turn.conjugated() * axes;
				}

				m_places.emplace_back(place, axes);
				m_joints.push_back(joint);

				return static_cast< int32_t >(m_joints.size() - 1);
			}

			[[nodiscard]]
			Skeleton< float >
			skeleton () const
			{
				return Skeleton< float >{std::vector< Joint< float > >{m_joints}};
			}

		private:

			std::vector< std::pair< Place, Turn > > m_places;
			std::vector< Joint< float > > m_joints;
	};

	const Skeleton< float > &
	body ()
	{
		static const auto skeleton = [] {
			const auto rolled = about({1.0F, 2.0F, 0.5F}, 100.0F);
			const auto tilted = about({0.0F, 1.0F, 1.0F}, -70.0F);

			Maker maker;

			const auto root = maker.add("Root", NoParent, {}, {});
			const auto hips = maker.add("Hips", root, {0.0F, 1.0F, 0.0F}, tilted);
			const auto spine = maker.add("Spine", hips, {0.0F, 1.1F, 0.0F}, rolled);
			const auto chest = maker.add("Chest", spine, {0.0F, 1.2F, 0.0F}, tilted);
			maker.add("Head", chest, {0.0F, 1.55F, 0.0F}, rolled);
			const auto tail = maker.add("Tail", hips, {0.0F, 1.0F, -0.1F}, rolled);
			maker.add("TailEnd", tail, {0.0F, 1.0F, -0.5F}, tilted);

			for ( const auto & [side, way] : {std::pair{std::string{"Left"}, 1.0F}, std::pair{std::string{"Right"}, -1.0F}} )
			{
				const auto arm = maker.add(side + "Arm", chest, {0.2F * way, 1.45F, 0.0F}, rolled);
				const auto forearm = maker.add(side + "ForeArm", arm, {0.48F * way, 1.45F, 0.0F}, tilted);
				const auto hand = maker.add(side + "Hand", forearm, {0.74F * way, 1.45F, 0.0F}, rolled);
				maker.add(side + "Fingers", hand, {0.84F * way, 1.45F, 0.0F}, tilted);

				/* The knee is ahead of the line from the hip to the ankle. */
				const auto half = Math::Radian(KneeBend * 0.5F);
				const auto knee = Place{0.1F * way, 0.95F - (0.45F * Math::cosine(half)), 0.45F * Math::sine(half)};
				const auto ankle = Place{0.1F * way, 0.95F - (0.9F * Math::cosine(half)), 0.0F};
				const auto thigh = maker.add(side + "Thigh", hips, {0.1F * way, 0.95F, 0.0F}, tilted);
				const auto shin = maker.add(side + "Shin", thigh, knee, rolled);
				maker.add(side + "Foot", shin, ankle, tilted);
			}

			return maker.skeleton();
		}();

		return skeleton;
	}

	size_t
	indexOf (const std::string & name)
	{
		return static_cast< size_t >(body().findJoint(name));
	}

	Pose
	bindPose ()
	{
		Pose pose(body().jointCount());
		sampleBindPose(body(), std::span{pose});

		return pose;
	}

	JointPose< float >
	inCharacter (const Pose & pose, const std::string & name)
	{
		return jointInCharacter(body(), std::span< const JointPose< float > >{pose}, indexOf(name));
	}

	SkeletonDescription
	description ()
	{
		SkeletonDescription told;
		told.pelvis = "Hips";

		/* In no order: the parts are put in the one of the skeleton. */
		told.parts.push_back({.joint = "Head", .mass = 7.0F, .swing = 40.0F, .twist = 50.0F});
		told.parts.push_back({.joint = "Chest", .mass = 30.0F, .swing = 25.0F, .twist = 20.0F});

		for ( const auto & [side, which] : {std::pair{std::string{"Left"}, BodySide::Left}, std::pair{std::string{"Right"}, BodySide::Right}} )
		{
			told.legs.push_back({.joints = {.upper = side + "Thigh", .middle = side + "Shin", .end = side + "Foot"}, .toe = {}, .leastFold = 5.0F, .mostFold = 150.0F, .side = which});
			told.arms.push_back({.joints = {.upper = side + "Arm", .middle = side + "ForeArm", .end = side + "Hand"}, .fingers = side + "Fingers", .leastFold = 0.0F, .mostFold = 145.0F, .wrist = 75.0F, .side = which});

			told.parts.push_back({.joint = side + "Foot", .mass = 1.0F, .swing = 30.0F, .twist = 10.0F});
			told.parts.push_back({.joint = side + "Shin", .mass = 4.0F});
			told.parts.push_back({.joint = side + "Thigh", .mass = 14.0F, .swing = 60.0F, .twist = 30.0F});
			told.parts.push_back({.joint = side + "Hand", .mass = 1.0F, .swing = 60.0F, .twist = 5.0F});
			told.parts.push_back({.joint = side + "ForeArm", .mass = 2.0F});
			told.parts.push_back({.joint = side + "Arm", .mass = 3.0F, .swing = 90.0F, .twist = 60.0F, .middle = Place{side == "Left" ? 1.0F : -1.0F, -1.0F, 0.5F}});
		}

		told.parts.push_back({.joint = "Hips", .mass = 13.0F});

		return told;
	}

	/** Puts a vertex, told in the character, on a joint. */
	void
	bindTo (Vertices & vertices, const std::string & name, const Place & place)
	{
		static const auto pose = bindPose();
		const auto joint = inCharacter(pose, name);

		vertices.push_back({.position = (joint.rotation.conjugated() * (place - joint.translation)) / joint.scale[Math::X], .joint = indexOf(name)});
	}

	/** A tube round the line between two places. */
	void
	addTube (Vertices & vertices, const std::string & name, const Place & from, const Place & to, float radius)
	{
		const auto along = (to - from).normalized();
		const auto aside = Place::crossProduct(along, std::abs(along[Math::Z]) < 0.9F ? Place{0.0F, 0.0F, 1.0F} : Place{1.0F, 0.0F, 0.0F}).normalized();
		const auto across = Place::crossProduct(along, aside);

		for ( auto ring = 0; ring <= 50; ++ring )
		{
			for ( auto step = 0; step < 36; ++step )
			{
				const auto angle = Math::Radian(static_cast< float >(step) * 10.0F);

				bindTo(vertices, name, from + ((to - from) * (static_cast< float >(ring) / 50.0F)) + (aside * (radius * Math::cosine(angle))) + (across * (radius * Math::sine(angle))));
			}
		}
	}

	/** A block, its vertices on a grid. */
	void
	addBlock (Vertices & vertices, const std::string & name, const Place & centre, const Place & halfSizes)
	{
		for ( auto x = -10; x <= 10; ++x )
		{
			for ( auto y = -10; y <= 10; ++y )
			{
				for ( auto z = -10; z <= 10; ++z )
				{
					bindTo(vertices, name, centre + (Place{static_cast< float >(x), static_cast< float >(y), static_cast< float >(z)} * 0.1F * halfSizes));
				}
			}
		}
	}

	Vertices
	mesh ()
	{
		static const auto vertices = [] {
			Vertices made;
			const auto pose = bindPose();
			const auto at = [&pose] (const std::string & name) {
				return inCharacter(pose, name).translation;
			};

			addBlock(made, "Hips", {0.0F, 1.0F, 0.0F}, {0.17F, 0.1F, 0.1F});
			/* Joints without a body: the belly goes with the pelvis, the fingers with the hand. */
			addBlock(made, "Spine", {0.0F, 1.0F, 0.0F}, {0.17F, 0.1F, 0.1F});
			addBlock(made, "Chest", {0.0F, 1.35F, 0.0F}, {0.2F, 0.15F, 0.1F});
			addTube(made, "Head", at("Head"), {0.0F, 1.8F, 0.0F}, 0.09F);

			for ( const auto & [side, way] : {std::pair{std::string{"Left"}, 1.0F}, std::pair{std::string{"Right"}, -1.0F}} )
			{
				addTube(made, side + "Arm", at(side + "Arm"), at(side + "ForeArm"), LimbRadius);
				addTube(made, side + "ForeArm", at(side + "ForeArm"), at(side + "Hand"), LimbRadius);
				addBlock(made, side + "Fingers", {0.84F * way, 1.45F, 0.0F}, {0.1F, 0.015F, 0.05F});
				addTube(made, side + "Thigh", at(side + "Thigh"), at(side + "Shin"), LimbRadius);
				addTube(made, side + "Shin", at(side + "Shin"), at(side + "Foot"), LimbRadius);
				addBlock(made, side + "Foot", at(side + "Foot") + Place{0.0F, -0.03F, 0.08F}, {0.05F, 0.03F, 0.13F});
			}

			return made;
		}();

		return vertices;
	}

	std::optional< Rig >
	build (const SkeletonDescription & told, const Vertices & vertices, std::string & fault)
	{
		return Rig::build(body(), told, std::span< const BoundVertex< float > >{vertices}, fault);
	}

	Rig
	built (const SkeletonDescription & told, const Vertices & vertices)
	{
		std::string fault;
		const auto rig = build(told, vertices, fault);

		EXPECT_EQ(fault, "");

		if ( !rig.has_value() )
		{
			std::abort();
		}

		return *rig;
	}

	const Rig &
	ragdoll ()
	{
		static const auto rig = built(description(), mesh());

		return rig;
	}

	size_t
	partOf (const Rig & rig, const std::string & name)
	{
		const auto parts = rig.parts();
		const auto it = std::ranges::find_if(parts, [&name] (const auto & part) {
			return part.joint == indexOf(name);
		});

		return static_cast< size_t >(std::distance(parts.begin(), it));
	}

	const RagdollPart< float > &
	part (const Rig & rig, const std::string & name)
	{
		return rig.parts()[partOf(rig, name)];
	}

	bool
	isNear (const Place & one, const Place & other, float gap = 0.001F)
	{
		return std::abs(one[Math::X] - other[Math::X]) <= gap && std::abs(one[Math::Y] - other[Math::Y]) <= gap && std::abs(one[Math::Z] - other[Math::Z]) <= gap;
	}

	/** The rotation the physics reads its angles on: the one of a body from its rest, in its own axes. */
	Turn
	fromRest (const Rig & rig, const Pose & pose, const std::string & name)
	{
		const auto index = partOf(rig, name);
		const auto & part = rig.parts()[index];
		const auto own = rig.placeOf(body(), pose, index).rotation;
		const auto parent = rig.placeOf(body(), pose, part.parent).rotation;

		return ((parent * part.range.rest).conjugated() * own).normalized();
	}

	/** How far a body is turned from its rest about its hinge, in degrees. */
	float
	foldOf (const Rig & rig, const Pose & pose, const std::string & name)
	{
		const auto turned = fromRest(rig, pose, name);
		const auto & axis = rig.parts()[partOf(rig, name)].range.axis;

		return Math::Degree(2.0F * Math::arcTangent2(Place::dotProduct(turned.complex(), axis), turned.real()));
	}

	std::string
	faultOf (const std::function< void (SkeletonDescription &) > & change, const Vertices & vertices)
	{
		auto told = description();
		std::string fault;

		change(told);

		EXPECT_FALSE(build(told, vertices, fault).has_value());

		return fault;
	}

	BodyPartDescription &
	told (SkeletonDescription & description, const std::string & name)
	{
		return *std::ranges::find(description.parts, name, &BodyPartDescription::joint);
	}

	/** How many times two bodies are said to touch. */
	std::ptrdiff_t
	touches (const Rig & rig, const std::string & one, const std::string & other)
	{
		const auto [first, second] = std::minmax({partOf(rig, one), partOf(rig, other)});

		return std::ranges::count_if(rig.touching(), [&] (const auto & pair) {
			return pair.first == first && pair.second == second;
		});
	}

	/** The skin of the left thigh is no more than its knee, or nothing at all. */
	void
	expectThighAsThickAsItsShin (const Vertices & vertices, const char * which)
	{
		const auto rig = built(description(), vertices);
		const auto thigh = part(rig, "LeftThigh");
		const auto whole = part(ragdoll(), "LeftThigh");

		EXPECT_EQ(thigh.shape.form, PartForm::Capsule) << which;
		EXPECT_NEAR(thigh.shape.halfSizes[Math::X], part(rig, "LeftShin").shape.halfSizes[Math::X], Close) << which;
		EXPECT_NEAR(thigh.shape.halfSizes[Math::Y], 0.225F, Close) << which;
		EXPECT_TRUE(isNear(thigh.shape.centre, {0.0F, 0.225F, 0.0F})) << which;
		EXPECT_LT(degreesBetween(thigh.turn, whole.turn), 0.1F) << which;
		/* The others are measured on their own skin. */
		EXPECT_EQ(part(rig, "RightThigh").shape.halfSizes, part(ragdoll(), "RightThigh").shape.halfSizes) << which;
	}

	/** Hands as long as the arms are spread, still flat: each one goes through the chest and reaches the other side. */
	const Rig &
	withLongHands ()
	{
		static const auto rig = [] {
			auto described = description();

			for ( const auto * name : {"LeftHand", "RightHand"} )
			{
				told(described, name).length = 12.0F;
				told(described, name).thickness = 4.0F;
			}

			return built(described, mesh());
		}();

		return rig;
	}
}

TEST(AnimationRagdoll, everyPartComesAfterTheOneItHangsFrom)
{
	const auto parts = ragdoll().parts();

	ASSERT_EQ(parts.size(), 15U);
	EXPECT_EQ(ragdoll().jointCount(), body().jointCount());
	EXPECT_EQ(parts.front().joint, indexOf("Hips"));
	EXPECT_EQ(parts.front().parent, 0U);

	auto misplaced = 0;

	for ( size_t index = 1; index < parts.size(); ++index )
	{
		misplaced += parts[index].parent < index ? 0 : 1;
	}

	EXPECT_EQ(misplaced, 0);
}

TEST(AnimationRagdoll, aPartHangsFromTheNearestOneThatHasABody)
{
	const auto parentOf = [] (const std::string & name) {
		return ragdoll().parts()[part(ragdoll(), name).parent].joint;
	};

	/* The spine has no body: the chest hangs from the pelvis. */
	EXPECT_EQ(parentOf("Chest"), indexOf("Hips"));
	EXPECT_EQ(parentOf("Head"), indexOf("Chest"));
	EXPECT_EQ(parentOf("LeftHand"), indexOf("LeftForeArm"));
	EXPECT_EQ(parentOf("RightFoot"), indexOf("RightShin"));
}

TEST(AnimationRagdoll, theWeightsAreSharesOfTheWhole)
{
	auto whole = 0.0F;

	for ( const auto & each : ragdoll().parts() )
	{
		whole += each.mass;
	}

	EXPECT_NEAR(whole, 1.0F, Close);
	EXPECT_NEAR(part(ragdoll(), "LeftThigh").mass, 14.0F / 100.0F, Close);
}

TEST(AnimationRagdoll, aLimbIsACapsuleOfItsOwnSize)
{
	/* One vertex of 25 is left out at each end: two of the 51 rings, and nothing to speak of on the round. */
	for ( const auto & [name, length] : {std::pair{std::string{"LeftArm"}, 0.28F}, std::pair{std::string{"RightForeArm"}, 0.26F}, std::pair{std::string{"RightThigh"}, 0.45F}, std::pair{std::string{"LeftShin"}, 0.45F}} )
	{
		const auto & shape = part(ragdoll(), name).shape;

		EXPECT_EQ(shape.form, PartForm::Capsule) << name;
		EXPECT_TRUE(isNear(shape.halfSizes, {LimbRadius, length * 0.46F, LimbRadius})) << name << " is " << shape.halfSizes;
		EXPECT_TRUE(isNear(shape.centre, {0.0F, length * 0.5F, 0.0F})) << name << " is at " << shape.centre;
	}
}

TEST(AnimationRagdoll, aBackIsRoundAndLiesAcross)
{
	const auto & chest = part(ragdoll(), "Chest").shape;

	/* 40 centimetres wide, 30 high, 20 deep. */
	EXPECT_EQ(chest.form, PartForm::Capsule);
	EXPECT_TRUE(isNear(chest.halfSizes, {0.2F, 0.125F, 0.125F})) << chest.halfSizes;
	EXPECT_NEAR(chest.radius(), 0.125F, 0.001F);
	EXPECT_TRUE(isNear(chest.toEnd(), {0.075F, 0.0F, 0.0F})) << chest.toEnd();
	EXPECT_TRUE(isNear(chest.centre, {0.0F, 0.15F, 0.0F})) << chest.centre;
}

TEST(AnimationRagdoll, twoEqualPartsHaveTheirWeightHalfwayBetweenThem)
{
	auto pair = description();

	std::erase_if(pair.parts, [] (const auto & told) {
		return told.joint != "Hips" && told.joint != "Chest";
	});

	for ( auto & told : pair.parts )
	{
		told.mass = 1.0F;
	}

	const auto rig = built(pair, mesh());
	const auto pose = bindPose();
	std::vector< Place > centres;

	for ( size_t index = 0; index < rig.parts().size(); ++index )
	{
		const auto place = rig.placeOf(body(), pose, index);

		centres.push_back(place.position + place.rotation.rotatedVector(rig.parts()[index].shape.centre));
	}

	ASSERT_EQ(centres.size(), 2U);
	EXPECT_GT(rig.gyration(), 0.05F);
	EXPECT_NEAR(rig.gyration(), 0.5F * (centres.front() - centres.back()).length(), 0.0001F);
}

TEST(AnimationRagdoll, theLimbsSpreadTheWeightOfAMan)
{
	/* 1.7 metre, the arms open. */
	EXPECT_NEAR(ragdoll().gyration(), 0.4F, 0.1F);
}

TEST(AnimationRagdoll, aFootLiesFlat)
{
	const auto & foot = part(ragdoll(), "LeftFoot").shape;
	const auto axes = ragdoll().placeOf(body(), bindPose(), partOf(ragdoll(), "LeftFoot")).rotation;

	/* Its length ahead, its width across. */
	EXPECT_EQ(foot.form, PartForm::Capsule);
	EXPECT_TRUE(isNear(foot.halfSizes, {0.04F, 0.13F, 0.04F})) << foot.halfSizes;
	EXPECT_TRUE(isNear(axes * Place{0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, Close));
}

TEST(AnimationRagdoll, theFingersAreTheSizeOfAHand)
{
	/* The hand has no vertex of its own. */
	const auto & hand = part(ragdoll(), "RightHand").shape;

	EXPECT_EQ(hand.form, PartForm::Box);
	EXPECT_NEAR(hand.halfSizes[Math::Y], 0.1F, 0.001F);
	EXPECT_NEAR(std::min(hand.halfSizes[Math::X], hand.halfSizes[Math::Z]), 0.015F, 0.001F);
}

TEST(AnimationRagdoll, aBuckleMakesNoPartLarger)
{
	auto vertices = mesh();

	for ( auto step = 0; step < 40; ++step )
	{
		bindTo(vertices, "LeftThigh", {0.5F, 0.7F, 0.6F});
	}

	const auto rig = built(description(), vertices);

	EXPECT_NEAR(part(rig, "LeftThigh").shape.halfSizes[Math::X], LimbRadius, 0.002F);
}

TEST(AnimationRagdoll, theFileCorrectsASize)
{
	auto described = description();
	told(described, "LeftThigh").thickness = 0.5F;
	told(described, "LeftThigh").length = 0.8F;

	const auto rig = built(described, mesh());
	const auto & changed = part(rig, "LeftThigh").shape;
	const auto & other = part(rig, "RightThigh").shape;

	EXPECT_NEAR(changed.halfSizes[Math::X], LimbRadius * 0.5F, 0.001F);
	EXPECT_NEAR(changed.halfSizes[Math::Y], other.halfSizes[Math::Y] * 0.8F, 0.002F);
	EXPECT_NEAR(other.halfSizes[Math::X], LimbRadius, 0.001F);
}

TEST(AnimationRagdoll, aFlatPartKeepsAThickness)
{
	Vertices vertices;

	for ( const auto & vertex : mesh() )
	{
		if ( vertex.joint != indexOf("LeftHand") && vertex.joint != indexOf("LeftFingers") )
		{
			vertices.push_back(vertex);
		}
	}

	for ( auto step = 0; step <= 100; ++step )
	{
		bindTo(vertices, "LeftHand", {0.74F + (static_cast< float >(step) * 0.002F), 1.45F, 0.0F});
	}

	const auto rig = built(description(), vertices);
	const auto & shape = part(rig, "LeftHand").shape;

	EXPECT_NEAR(shape.halfSizes[Math::X], shape.halfSizes[Math::Y] * 0.05F, Close);
}

TEST(AnimationRagdoll, bodiesThatAreApartAreNotNamed)
{
	/* The legs are 20 centimetres apart, 10 wide: nothing touches but what hangs from one another. */
	EXPECT_EQ(touches(ragdoll(), "LeftThigh", "RightThigh"), 0);
	EXPECT_EQ(touches(ragdoll(), "Hips", "LeftThigh"), 0);
}

TEST(AnimationRagdoll, theBodiesThatTouchAreNamedOnce)
{
	auto described = description();
	told(described, "LeftThigh").thickness = 2.5F;
	told(described, "RightThigh").thickness = 2.5F;

	const auto fat = built(described, mesh());

	EXPECT_EQ(touches(fat, "LeftThigh", "RightThigh"), 1);
	EXPECT_EQ(touches(fat, "Hips", "LeftThigh"), 0);
	EXPECT_EQ(touches(fat, "LeftHand", "RightHand"), 0);

	for ( const auto & [first, second] : fat.touching() )
	{
		EXPECT_LT(first, second);
	}
}

TEST(AnimationRagdoll, aLongHandIsStillFlat)
{
	const auto & rig = withLongHands();

	EXPECT_EQ(part(rig, "LeftHand").shape.form, PartForm::Box);
	EXPECT_EQ(part(rig, "Chest").shape.form, PartForm::Capsule);
	EXPECT_EQ(part(rig, "RightArm").shape.form, PartForm::Capsule);
}

TEST(AnimationRagdoll, aFlatBodyTouchesTheRoundOnesAndTheFlatOnes)
{
	const auto & rig = withLongHands();

	EXPECT_EQ(touches(rig, "LeftHand", "RightHand"), 1);
	/* The round one comes first in the skeleton, then the flat one. */
	EXPECT_EQ(touches(rig, "Chest", "LeftHand"), 1);
	EXPECT_EQ(touches(rig, "LeftHand", "RightArm"), 1);
	EXPECT_EQ(touches(rig, "LeftHand", "LeftShin"), 0);
}

TEST(AnimationRagdoll, aKneeCountsFromTheStraightLeg)
{
	for ( const auto * name : {"LeftShin", "RightShin"} )
	{
		const auto & range = part(ragdoll(), name).range;

		EXPECT_TRUE(range.isHinge);
		EXPECT_NEAR(range.axis.length(), 1.0F, Close);

		/* In the bind pose it is bent already. */
		EXPECT_NEAR(foldOf(ragdoll(), bindPose(), name), KneeBend, 0.05F);
	}
}

TEST(AnimationRagdoll, aKneeFoldsAsItsLegSays)
{
	EXPECT_NEAR(Math::Degree(part(ragdoll(), "LeftShin").range.leastFold), 5.0F, 0.01F);
	EXPECT_NEAR(Math::Degree(part(ragdoll(), "LeftShin").range.mostFold), 150.0F, 0.01F);
}

TEST(AnimationRagdoll, aKneeFoldsTheHeelBackward)
{
	const auto & rig = ragdoll();
	auto pose = bindPose();
	const auto index = partOf(rig, "LeftShin");
	const auto thigh = inCharacter(pose, "LeftThigh");
	const auto hinge = (rig.placeOf(body(), pose, index).rotation * rig.parts()[index].range.axis).normalized();

	pose[indexOf("LeftShin")].rotation = (thigh.rotation.conjugated() * (Turn{}.fromAngleAxis(Math::Radian(70.0F), hinge) * inCharacter(bindPose(), "LeftShin").rotation)).normalized();

	EXPECT_NEAR(foldOf(rig, pose, "LeftShin"), KneeBend + 70.0F, 0.05F);
	EXPECT_LT(inCharacter(pose, "LeftFoot").translation[Math::Z], inCharacter(bindPose(), "LeftFoot").translation[Math::Z] - 0.2F);
}

TEST(AnimationRagdoll, anElbowFoldsTheHandForward)
{
	const auto & rig = ragdoll();
	auto pose = bindPose();

	for ( const auto * name : {"LeftForeArm", "RightForeArm"} )
	{
		EXPECT_TRUE(rig.parts()[partOf(rig, name)].range.isHinge);
		EXPECT_NEAR(foldOf(rig, pose, name), 0.0F, 0.05F);
	}

	const auto index = partOf(rig, "RightForeArm");
	const auto hinge = (rig.placeOf(body(), pose, index).rotation * rig.parts()[index].range.axis).normalized();
	const auto arm = inCharacter(pose, "RightArm");

	pose[indexOf("RightForeArm")].rotation = (arm.rotation.conjugated() * (Turn{}.fromAngleAxis(Math::Radian(90.0F), hinge) * inCharacter(bindPose(), "RightForeArm").rotation)).normalized();

	EXPECT_NEAR(foldOf(rig, pose, "RightForeArm"), 90.0F, 0.05F);
	EXPECT_NEAR(inCharacter(pose, "RightHand").translation[Math::Z], 0.26F, 0.001F);
}

TEST(AnimationRagdoll, aShoulderHasTheMiddleItsFileTells)
{
	const auto & rig = ragdoll();
	const auto & arm = rig.parts()[partOf(rig, "LeftArm")];
	const auto chest = rig.placeOf(body(), bindPose(), partOf(rig, "Chest")).rotation;

	/* At rest its length goes where the file says, down and ahead. */
	const auto way = chest * arm.range.rest * Place{0.0F, 1.0F, 0.0F};

	EXPECT_NEAR((way - Place{1.0F, -1.0F, 0.5F}.normalized()).length(), 0.0F, Close);
	EXPECT_FALSE(arm.range.isHinge);
	EXPECT_NEAR(Math::Degree(arm.range.swing), 90.0F, 0.01F);
	EXPECT_NEAR(Math::Degree(arm.range.twist), 60.0F, 0.01F);

	/* Without a middle, at rest it is as in the bind pose. */
	EXPECT_NEAR(degreesBetween(fromRest(rig, bindPose(), "LeftThigh"), {}), 0.0F, 0.1F);
	EXPECT_NEAR(degreesBetween(fromRest(rig, bindPose(), "Head"), {}), 0.0F, 0.1F);
}

TEST(AnimationRagdoll, thePoseOfTheBodiesIsTheOneTheyWerePutIn)
{
	const auto & rig = ragdoll();
	auto told = bindPose();

	/* Every joint turned, the character moved. */
	for ( size_t index = 0; index < told.size(); ++index )
	{
		told[index].rotation = (told[index].rotation * about({1.0F, static_cast< float >(index), 0.5F}, 7.0F * static_cast< float >(index))).normalized();
	}

	told[indexOf("Hips")].translation = {12.0F, 80.0F, -30.0F};

	std::vector< Rig::Place > places;

	for ( size_t index = 0; index < rig.parts().size(); ++index )
	{
		places.push_back(rig.placeOf(body(), told, index));
	}

	/* From the pose of the character: its fingers and its spine are those of `told`, the rest is wrong. */
	auto pose = told;

	for ( const auto & part : rig.parts() )
	{
		pose[part.joint].rotation = about({0.0F, 1.0F, 1.0F}, 77.0F);
	}

	pose[indexOf("Hips")].translation = {};

	ASSERT_TRUE(rig.pose(body(), places, pose));

	for ( const auto & joint : body().joints() )
	{
		const auto expected = inCharacter(told, joint.name);
		const auto found = inCharacter(pose, joint.name);

		EXPECT_NEAR((expected.translation - found.translation).length(), 0.0F, Close) << joint.name;
		EXPECT_NEAR(degreesBetween(expected.rotation, found.rotation), 0.0F, 0.12F) << joint.name;
	}
}

TEST(AnimationRagdoll, aJointThatOpensNeverStretchesTheMesh)
{
	const auto & rig = ragdoll();
	auto pose = bindPose();
	std::vector< Rig::Place > places;

	for ( size_t index = 0; index < rig.parts().size(); ++index )
	{
		places.push_back(rig.placeOf(body(), pose, index));
	}

	places[partOf(rig, "LeftShin")].position[Math::X] += 0.3F;

	ASSERT_TRUE(rig.pose(body(), places, pose));
	EXPECT_NEAR((inCharacter(pose, "LeftFoot").translation - inCharacter(bindPose(), "LeftFoot").translation).length(), 0.0F, Close);

	places[0].position[Math::X] += 0.3F;

	ASSERT_TRUE(rig.pose(body(), places, pose));
	EXPECT_NEAR(inCharacter(pose, "Head").translation[Math::X], 0.3F, Close);
}

TEST(AnimationRagdoll, aPoseOfAnotherSizeIsRefused)
{
	const auto & rig = ragdoll();
	auto pose = bindPose();
	std::vector< Rig::Place > places(rig.parts().size());
	auto shorter = Pose(pose.begin(), std::prev(pose.end()));

	EXPECT_FALSE(rig.pose(body(), std::span{places}.first(3), pose));
	EXPECT_FALSE(rig.pose(body(), places, shorter));
	EXPECT_EQ(pose[indexOf("Hips")].translation, bindPose()[indexOf("Hips")].translation);
}

TEST(AnimationRagdoll, whatIsWrongIsNamed)
{
	constexpr auto NoNumber = std::numeric_limits< float >::quiet_NaN();

	struct Wrong final
	{
		std::function< void (SkeletonDescription &) > change;
		std::string named;
	};

	const std::vector< Wrong > wrongs{
		{.change = [] (auto & all) { all.parts.clear(); }, .named = "1 to 24 parts"},
		{.change = [] (auto & all) { all.parts.resize(25, all.parts.front()); }, .named = "not 25"},
		{.change = [] (auto & all) { told(all, "Head").joint = "Horn"; }, .named = "'Horn'"},
		{.change = [] (auto & all) { told(all, "Head").joint = "Chest"; }, .named = "'Chest' is two parts"},
		{.change = [] (auto & all) { std::erase_if(all.parts, [] (const auto & each) { return each.joint == "Hips"; }); }, .named = "the pelvis is no part"},
		{.change = [] (auto & all) { told(all, "Head").joint = "Root"; }, .named = "the pelvis is no part"},
		{.change = [] (auto & all) { told(all, "Head").mass = 0.0F; }, .named = "'Head'"},
		{.change = [] (auto & all) { told(all, "Head").mass = NoNumber; }, .named = "'Head'"},
		{.change = [] (auto & all) { told(all, "Head").thickness = -1.0F; }, .named = "'Head'"},
		{.change = [] (auto & all) { told(all, "Head").length = std::numeric_limits< float >::infinity(); }, .named = "'Head'"},
		{.change = [] (auto & all) { told(all, "Head").swing = 181.0F; }, .named = "'Head' leans"},
		{.change = [] (auto & all) { told(all, "Head").twist = NoNumber; }, .named = "'Head' leans"},
		{.change = [] (auto & all) { told(all, "Head").middle = Place{}; }, .named = "'Head' is no direction"},
		{.change = [] (auto & all) { told(all, "LeftShin").swing = 10.0F; }, .named = "'LeftShin' folds as its limb says"},
		{.change = [] (auto & all) { all.pelvis = "Pelvis"; }, .named = "'Pelvis'"}
	};

	for ( const auto & wrong : wrongs )
	{
		const auto fault = faultOf(wrong.change, mesh());

		EXPECT_NE(fault.find(wrong.named), std::string::npos) << fault << " / " << wrong.named;
	}
}

TEST(AnimationRagdoll, aPartWithoutASizeIsNamed)
{
	const auto nothing = [] (auto & /*all*/) {};

	EXPECT_NE(faultOf(nothing, {}).find("no vertex follows 'RightFoot'"), std::string::npos);

	Vertices points;

	for ( const auto & joint : body().joints() )
	{
		if ( joint.name != "Spine" )
		{
			bindTo(points, joint.name, inCharacter(bindPose(), joint.name).translation);
		}
	}

	EXPECT_NE(faultOf(nothing, points).find("all at one point"), std::string::npos);
}

TEST(AnimationRagdoll, aThighWithoutSkinGoesToItsKnee)
{
	auto bare = mesh();

	std::erase_if(bare, [] (const auto & vertex) {
		return vertex.joint == indexOf("LeftThigh");
	});

	expectThighAsThickAsItsShin(bare, "no skin");

	const auto knee = inCharacter(bindPose(), "LeftShin").translation;

	for ( const auto height : {0.0F, 0.02F, 0.05F} )
	{
		bindTo(bare, "LeftThigh", knee + Place{0.0F, height, 0.0F});
	}

	expectThighAsThickAsItsShin(bare, "its knee");
}

TEST(AnimationRagdoll, theFileCorrectsASizeTakenFromTheNextPart)
{
	auto bare = mesh();

	std::erase_if(bare, [] (const auto & vertex) {
		return vertex.joint == indexOf("LeftThigh");
	});

	auto corrected = description();
	told(corrected, "LeftThigh").thickness = 1.5F;
	told(corrected, "LeftThigh").length = 0.8F;

	const auto rig = built(corrected, bare);
	const auto sizes = part(rig, "LeftThigh").shape.halfSizes;

	EXPECT_NEAR(sizes[Math::X], part(rig, "LeftShin").shape.halfSizes[Math::X] * 1.5F, Close);
	EXPECT_NEAR(sizes[Math::Y], 0.18F, Close);

	/* A capsule is never thicker than it is long. */
	told(corrected, "LeftThigh").thickness = 10.0F;

	EXPECT_NEAR(part(built(corrected, bare), "LeftThigh").shape.halfSizes[Math::X], 0.18F, Close);
}

TEST(AnimationRagdoll, whatIsHeldIsAPartOfWhoHoldsIt)
{
	auto described = description();
	/* The tail plays the sword: no mesh follows it. */
	described.parts.push_back({.joint = "Tail", .mass = 2.0F, .swing = 10.0F, .twist = 10.0F, .isHeld = true});

	const auto without = built(described, mesh());

	EXPECT_EQ(without.parts().size(), ragdoll().parts().size());
	EXPECT_NEAR(part(without, "Hips").mass, part(ragdoll(), "Hips").mass, Close);

	auto vertices = mesh();
	addTube(vertices, "TailEnd", {0.0F, 1.0F, -0.2F}, {0.0F, 1.0F, -0.8F}, 0.02F);

	const auto with = built(described, vertices);

	EXPECT_EQ(with.parts().size(), ragdoll().parts().size() + 1);
	EXPECT_EQ(with.parts()[part(with, "Tail").parent].joint, indexOf("Hips"));
	EXPECT_NEAR(part(with, "Tail").mass, 2.0F / 102.0F, Close);
}

TEST(AnimationRagdoll, aVertexThatIsNowhereIsLeftOut)
{
	auto vertices = mesh();

	vertices.push_back({.position = {std::numeric_limits< float >::quiet_NaN(), 0.0F, 0.0F}, .joint = indexOf("Head")});
	vertices.push_back({.position = {}, .joint = 5000});
	vertices.push_back({.position = {9000.0F, 0.0F, 0.0F}, .joint = indexOf("Root")});

	const auto rig = built(description(), vertices);

	for ( size_t index = 0; index < rig.parts().size(); ++index )
	{
		EXPECT_EQ(rig.parts()[index].shape.halfSizes, ragdoll().parts()[index].shape.halfSizes);
	}
}

TEST(AnimationRagdoll, aVertexFollowsItsHeaviestJoint)
{
	VertexFactory::Shape< float > shape;

	for ( auto index = 0; index < 5; ++index )
	{
		shape.vertices().emplace_back(Place{static_cast< float >(index), 2.0F, 3.0F});
	}

	shape.setVertexSkinning(0, {0, 1, -1, -1}, {0.3F, 0.7F, 0.0F, 0.0F});
	shape.setVertexSkinning(1, {1, 0, -1, -1}, {0.3F, 0.7F, 0.0F, 0.0F});
	/* No joint, one the skin does not have, one it names as none. */
	shape.setVertexSkinning(2, {-1, -1, -1, -1}, {0.0F, 0.0F, 0.0F, 0.0F});
	shape.setVertexSkinning(3, {9, -1, -1, -1}, {1.0F, 0.0F, 0.0F, 0.0F});
	shape.setVertexSkinning(4, {2, -1, -1, -1}, {1.0F, 0.0F, 0.0F, 0.0F});

	const Skin< float > skin{{4, 7, -1}, {Math::Matrix< 4, float >{}, Math::Matrix< 4, float >::translation(10.0F, 0.0F, 0.0F), Math::Matrix< 4, float >{}}};

	Vertices vertices(1);
	appendBoundVertices(shape, skin, vertices);

	ASSERT_EQ(vertices.size(), 3U);
	EXPECT_EQ(vertices[1].joint, 7U);
	EXPECT_EQ(vertices[1].position, (Place{10.0F, 2.0F, 3.0F}));
	EXPECT_EQ(vertices[2].joint, 4U);
	EXPECT_EQ(vertices[2].position, (Place{1.0F, 2.0F, 3.0F}));
}
