/*
 * src/Animation/SkeletonRig.hpp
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

#pragma once

/* STL inclusions. */
#include <algorithm> // IWYU pragma: keep (std::ranges::find_if is <algorithm>'s by the standard; libstdc++ defines it in a header <ranges> re-exports)
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "GaitAnalysis.hpp"
#include "GaitBlend.hpp"
#include "Joint.hpp"
#include "JointPose.hpp"
#include "LimbReach.hpp"
#include "Math/Base.hpp" // IWYU pragma: keep (Math::Radian(), Math::cosine(), reached through the template: one unit asks for it, another asks to remove it)
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"
#include "Skeleton.hpp"
#include "StaticVector.hpp"

namespace EmEn::Base::Animation
{
	/** @brief The side of the body a limb is on. */
	enum class BodySide : uint8_t
	{
		Left,
		Right
	};

	/**
	 * @brief A leg of a skeleton, by the names of its joints.
	 */
	struct LegDescription final
	{
		/** @brief The thigh, the shin, the foot. */
		LimbNames joints;
		/** @brief What the leg stands on when its heel lifts: the base of the toes. Empty for a leg that ends at its foot. */
		std::string toe;
		/** @brief The least and the most its knee folds, in degrees: 0 is the straight leg. */
		float leastFold{0.0F};
		float mostFold{180.0F};
		BodySide side{BodySide::Left};
	};

	/**
	 * @brief An arm of a skeleton, by the names of its joints.
	 */
	struct ArmDescription final
	{
		/** @brief The arm, the forearm, the hand. */
		LimbNames joints;
		/** @brief A joint of the middle finger, or of the fingers together: the palm is half-way from the hand to it. */
		std::string fingers;
		/** @brief Where the thumb side of the hand is in the bind pose, in the character: the way a handle goes through the hand. Ahead for arms
		 * that are spread, the palms down. Never read on the thumb, which some skeletons rest across the palm. */
		Math::Vector< 3, float > thumbSide{0, 0, 1};
		/** @brief The least and the most its elbow folds, in degrees: 0 is the straight arm. */
		float leastFold{0.0F};
		float mostFold{180.0F};
		/** @brief The most its wrist bends from the line of the forearm, in degrees, whatever the side. */
		float wrist{180.0F};
		BodySide side{BodySide::Left};
	};

	/**
	 * @brief A joint that turns for the character to look at something, by its name.
	 */
	struct GazeDescription final
	{
		std::string joint;
		/** @brief The most it turns to a side, in degrees: the same on both. */
		float turn{0.0F};
		/** @brief The most it tilts, up as down, in degrees. */
		float tilt{0.0F};
	};

	/**
	 * @brief A part of the body that has a weight of its own when the physics moves it, by the name of the joint it turns about.
	 */
	struct BodyPartDescription final
	{
		std::string joint;
		/** @brief Its weight beside the others, in any unit: their sum is the whole body. */
		float mass{0.0F};
		/** @brief How far it leans to any side from the middle of its range, in degrees, up to 180. A knee or an elbow has none: it folds as its limb says. */
		float swing{0.0F};
		/** @brief How far it turns about its own length to each side, in degrees, up to 180. */
		float twist{0.0F};
		/** @brief Where it points in the middle of its range, in the character in its bind pose. Nothing: where it points there. */
		std::optional< Math::Vector< 3, float > > middle{std::nullopt};
		/** @brief What the measured width and depth are multiplied by, when the clothes make the part too large. */
		float thickness{1.0F};
		/** @brief The same for the measured length. */
		float length{1.0F};
		/** @brief Whether it is something the character holds, a sword, a shield: it is no part of a character without one, whose meshes have no vertex on that joint. */
		bool isHeld{false};
	};

	/**
	 * @brief What the joints of a skeleton are, by their names: shared by all the characters of that skeleton.
	 */
	struct SkeletonDescription final
	{
		/** @brief The joint that carries the whole body. */
		std::string pelvis;
		/** @brief The legs. The first one of each side are the two the gaits are read on: for a quadruped, the pair whose clips are
		 * consistent. */
		std::vector< LegDescription > legs;
		/** @brief The joints that turn to look at something, from the back to the head: the last one is the one that looks. Empty for a
		 * character that never turns its head. */
		std::vector< GazeDescription > gaze;
		/** @brief The arms whose hands can hold something, one a side at most. Empty for a character that never holds anything. */
		std::vector< ArmDescription > arms;
		/** @brief The parts of the body the physics moves once the character is left to fall, the pelvis among them. Empty for one that never does. */
		std::vector< BodyPartDescription > parts;

		/**
		 * @brief Returns the first leg of a side.
		 * @param side The side.
		 * @return const LegDescription * Null when that side has none.
		 */
		[[nodiscard]]
		const LegDescription *
		firstLeg (BodySide side) const noexcept
		{
			const auto it = std::ranges::find_if(legs, [side] (const auto & leg) {
				return leg.side == side;
			});

			return it != legs.end() ? &*it : nullptr;
		}

		/**
		 * @brief Returns the two joints the gaits are read on: the toes of the first leg of each side, its foot without toes.
		 * @return std::optional< FootJoints > Nothing when a side has no leg.
		 */
		[[nodiscard]]
		std::optional< FootJoints >
		feet () const noexcept
		{
			const auto * left = this->firstLeg(BodySide::Left);
			const auto * right = this->firstLeg(BodySide::Right);

			if ( left == nullptr || right == nullptr )
			{
				return std::nullopt;
			}

			const auto standOf = [] (const LegDescription & leg) {
				return leg.toe.empty() ? leg.joints.end : leg.toe;
			};

			return FootJoints{.left = standOf(*left), .right = standOf(*right)};
		}

		/**
		 * @brief Returns the joints of the first leg of each side: those the gaits put back in place.
		 * @return std::optional< LegJoints > Nothing when a side has no leg.
		 */
		[[nodiscard]]
		std::optional< LegJoints >
		firstLegs () const noexcept
		{
			const auto * left = this->firstLeg(BodySide::Left);
			const auto * right = this->firstLeg(BodySide::Right);

			if ( left == nullptr || right == nullptr )
			{
				return std::nullopt;
			}

			return LegJoints{.left = left->joints, .right = right->joints};
		}
	};

	/**
	 * @brief A leg found in a skeleton.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct RigLeg final
	{
		Limb limb;
		/** @brief What it stands on when its heel lifts: the base of the toes, else the foot. */
		size_t ball{0};
		/** @brief How high the ball is when the leg stands flat on the ground, in the units of the skeleton. */
		precision_t ballHeight{0};
		/** @brief How long the leg is, straight, in the units of the skeleton. */
		precision_t length{0};
		/** @brief Where the knee points when the leg is straight, seen from the foot: as in the bind pose, or the way the character faces
		 * when that one is straight as well. The front legs of an animal bend backward. */
		Math::Vector< 3, precision_t > facing;
		LimbFold< precision_t > fold;
	};

	/**
	 * @brief A joint that turns to look at something, found in a skeleton.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct GazeJoint final
	{
		size_t index{0};
		/** @brief How much of the whole turn is done at this joint, those before it included: 1 for the last one. */
		precision_t turnShare{1};
		/** @brief The same of the whole tilt. */
		precision_t tiltShare{1};
	};

	/**
	 * @brief What turns for a character to look at something.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct RigGaze final
	{
		/** @brief The most joints that turn. */
		static constexpr size_t MaxJoints{8};

		/** @brief The joints, from the back to the head. Empty: the character never turns its head. */
		StaticVector< GazeJoint< precision_t >, MaxJoints > joints;
		/** @brief The joint the first one hangs from: what the limits are counted from. */
		size_t base{0};
		/** @brief Its orientation in the bind pose, in the character. */
		Math::Quaternion< precision_t > baseRest;
		/** @brief Where the last joint looks, seen from it: ahead of the character in the bind pose. */
		Math::Vector< 3, precision_t > ahead;
		/** @brief The most they turn together to a side, in radians. */
		precision_t turn{0};
		/** @brief The most they tilt together, up as down, in radians. */
		precision_t tilt{0};
	};

	/**
	 * @brief An arm found in a skeleton.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct RigArm final
	{
		Limb limb;
		/** @brief How long the arm is, straight, in the units of the skeleton. */
		precision_t length{0};
		/** @brief Where the elbow points when the arm is straight, seen from the arm, whose hinge it is: as in the bind pose, or behind the character
		 * when that one is straight as well. */
		Math::Vector< 3, precision_t > facing;
		LimbFold< precision_t > fold;
		/** @brief The most the wrist bends, in radians. */
		precision_t wrist{0};
		/** @brief The orientation of the hand in the forearm, in the bind pose: where the wrist does not bend. */
		Math::Quaternion< precision_t > rest;
		/** @brief The centre of the palm, in the hand, in the units of the skeleton. */
		Math::Vector< 3, precision_t > palm;
		/** @brief The orientation of the palm in the hand: +Z goes to the fingers, +Y to the thumb side. A left palm faces -X, a right one +X. */
		Math::Quaternion< precision_t > palmRotation;
		BodySide side{BodySide::Left};
	};

	/** @brief A joint, and one it may hang from. */
	struct JointDescent final
	{
		size_t joint;
		size_t ancestor;
	};

	/**
	 * @brief Returns whether a joint is another one, or hangs from it.
	 * @param skeleton The skeleton.
	 * @param descent The two joints.
	 * @pre The skeleton is valid, and has both joints.
	 * @return bool
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	bool
	isUnder (const Skeleton< precision_t > & skeleton, const JointDescent & descent) noexcept
	{
		/* NOTE: A parent comes before its child (isValid()): the walk up ends. */
		for ( auto current = static_cast< int32_t >(descent.joint); current != NoParent; current = skeleton.joint(static_cast< size_t >(current)).parentIndex )
		{
			if ( std::cmp_equal(current, descent.ancestor) )
			{
				return true;
			}
		}

		return false;
	}

	/**
	 * @brief The joints of a skeleton found from its description: what corrects a pose needs, looked up once.
	 * @note Immutable: shared by every character of the skeleton.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class SkeletonRig final
	{
		public:

			/** @brief The most legs a skeleton may have. */
			static constexpr size_t MaxLegs{8};

			/** @brief The most arms a skeleton may have: one a side. */
			static constexpr size_t MaxArms{2};

			/**
			 * @brief Finds the joints of a description in a skeleton.
			 * @param skeleton The skeleton. Its bind pose stands on the ground, at the height 0, and faces +Z.
			 * @param description What its joints are.
			 * @param fault Receives what is wrong, for a person to read. Left alone when nothing is.
			 * @return std::optional< SkeletonRig > Nothing when the skeleton is invalid, when a joint is missing, when the three of a leg
			 * do not hang from one another, or its leg from the pelvis, or its toe from its foot, when a fold is no range of 0 to 180 degrees, without a
			 * leg, or with more than MaxLegs. Nor when a joint of the gaze does not hang from the one before, carries a leg, hangs from nothing, or
			 * turns or tilts out of its range (findGaze()). Nor when an arm carries a leg, has the side of another one, has fingers that do not
			 * hang from its hand, a thumb side along them, or a wrist that bends out of 0 to 180 degrees (findArm()).
			 */
			[[nodiscard]]
			static
			std::optional< SkeletonRig >
			build (const Skeleton< precision_t > & skeleton, const SkeletonDescription & description, std::string & fault) noexcept
			{
				if ( !skeleton.isValid() || skeleton.empty() )
				{
					fault = "the skeleton has no valid joints";

					return std::nullopt;
				}

				if ( description.legs.empty() || description.legs.size() > MaxLegs )
				{
					fault = "a skeleton is described with 1 to " + std::to_string(MaxLegs) + " legs, not " + std::to_string(description.legs.size());

					return std::nullopt;
				}

				const auto pelvis = skeleton.findJoint(description.pelvis);

				if ( pelvis == NoParent )
				{
					fault = "no joint is named '" + description.pelvis + "' (the pelvis)";

					return std::nullopt;
				}

				std::vector< JointPose< precision_t > > bind(skeleton.jointCount());
				sampleBindPose(skeleton, std::span< JointPose< precision_t > >{bind});

				SkeletonRig rig;
				rig.m_pelvis = static_cast< size_t >(pelvis);
				rig.m_jointCount = skeleton.jointCount();

				for ( const auto & leg : description.legs )
				{
					const auto found = findLeg(skeleton, std::span< const JointPose< precision_t > >{bind}, rig.m_pelvis, leg, fault);

					if ( !found.has_value() )
					{
						return std::nullopt;
					}

					/* NOTE: Never full: the count is checked above. */
					rig.m_legs.push_back(*found);
				}

				if ( !rig.findGaze(skeleton, std::span< const JointPose< precision_t > >{bind}, description.gaze, fault) )
				{
					return std::nullopt;
				}

				if ( !rig.findArms(skeleton, std::span< const JointPose< precision_t > >{bind}, description.arms, fault) )
				{
					return std::nullopt;
				}

				return rig;
			}

			/**
			 * @brief Returns the joint that carries the whole body.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			pelvis () const noexcept
			{
				return m_pelvis;
			}

			/**
			 * @brief Returns how many joints the skeleton it was built from has: a pose of another size is not of that skeleton.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			jointCount () const noexcept
			{
				return m_jointCount;
			}

			/**
			 * @brief Returns the legs, in the order of the description.
			 * @return std::span< const RigLeg< precision_t > > One or more.
			 */
			[[nodiscard]]
			std::span< const RigLeg< precision_t > >
			legs () const noexcept
			{
				return std::span{m_legs};
			}

			/**
			 * @brief Returns what turns for the character to look at something.
			 * @return const RigGaze< precision_t > & Without any joint when the description tells none.
			 */
			[[nodiscard]]
			const RigGaze< precision_t > &
			gaze () const noexcept
			{
				return m_gaze;
			}

			/**
			 * @brief Returns the arms whose hands can hold something, in the order of the description.
			 * @return std::span< const RigArm< precision_t > > Empty when the description tells none.
			 */
			[[nodiscard]]
			std::span< const RigArm< precision_t > >
			arms () const noexcept
			{
				return std::span{m_arms};
			}

		private:

			SkeletonRig () noexcept = default;

			/** @brief What a limb must be. */
			struct LimbRequest final
			{
				/** @brief What to call it in a message. */
				const char * kind{""};
				float leastFold{0.0F};
				float mostFold{0.0F};
				/** @brief Where its middle joint points when it is straight in the bind pose as well. */
				Math::Vector< 3, precision_t > straightBend;
			};

			/** @brief A limb, and what its bind pose tells. */
			struct FoundLimb final
			{
				Limb limb;
				LimbFold< precision_t > fold;
				precision_t length{0};
				/** @brief Where its middle joint points, in the character. */
				Math::Vector< 3, precision_t > bend;
			};

			/**
			 * @brief Finds a limb in a skeleton.
			 * @param skeleton The skeleton.
			 * @param bind Its bind pose.
			 * @param pelvis The joint that carries the body.
			 * @param names The names of its joints.
			 * @param request What the limb must be.
			 * @param fault Receives what is wrong.
			 * @return std::optional< FoundLimb >
			 */
			[[nodiscard]]
			static
			std::optional< FoundLimb >
			findLimb (const Skeleton< precision_t > & skeleton, std::span< const JointPose< precision_t > > bind, size_t pelvis, const LimbNames & names, const LimbRequest & request, std::string & fault) noexcept
			{
				using Vector = Math::Vector< 3, precision_t >;

				const auto & [upper, middle, end] = names;
				const std::string kind{request.kind};

				for ( const auto * name : std::array{&upper, &middle, &end} )
				{
					if ( skeleton.findJoint(*name) == NoParent )
					{
						fault = "no joint is named '" + *name + "' (" + kind + ")";

						return std::nullopt;
					}
				}

				const auto limb = Limb::find(skeleton, names);

				if ( !limb.has_value() || !isUnder(skeleton, {.joint = limb->upper, .ancestor = pelvis}) || limb->upper == pelvis )
				{
					fault = "'" + upper + "', '" + middle + "' and '" + end + "' do not hang from one another under the pelvis";

					return std::nullopt;
				}

				const auto fold = LimbFold< precision_t >::fromDegrees(static_cast< precision_t >(request.leastFold), static_cast< precision_t >(request.mostFold));

				if ( !fold.has_value() )
				{
					fault = kind + ", of '" + upper + "', folds from " + std::to_string(request.leastFold) + " to " + std::to_string(request.mostFold) + " degrees, no range of 0 to 180";

					return std::nullopt;
				}

				const auto root = jointInCharacter(skeleton, bind, limb->upper).translation;
				const auto joint = jointInCharacter(skeleton, bind, limb->middle).translation;
				const auto tip = jointInCharacter(skeleton, bind, limb->end).translation;
				const auto length = (joint - root).length() + (tip - joint).length();

				if ( length <= precision_t{0} )
				{
					fault = kind + ", of '" + upper + "', has no length";

					return std::nullopt;
				}

				/* Where the middle joint leaves the line from the root to the tip. */
				const auto line = tip - root;
				const auto along = line.lengthSquared() > precision_t{0} ? Vector::dotProduct(joint - root, line) / line.lengthSquared() : precision_t{0};
				const auto aside = joint - (root + (line * along));
				const auto bend = aside.length() > length * static_cast< precision_t >(0.01) ? aside.normalized() : request.straightBend;

				return FoundLimb{.limb = *limb, .fold = *fold, .length = length, .bend = bend};
			}

			/**
			 * @brief Finds a leg in a skeleton.
			 * @param skeleton The skeleton.
			 * @param bind Its bind pose.
			 * @param pelvis The joint that carries the body.
			 * @param description What the joints of the leg are.
			 * @param fault Receives what is wrong.
			 * @return std::optional< RigLeg< precision_t > >
			 */
			[[nodiscard]]
			static
			std::optional< RigLeg< precision_t > >
			findLeg (const Skeleton< precision_t > & skeleton, std::span< const JointPose< precision_t > > bind, size_t pelvis, const LegDescription & description, std::string & fault) noexcept
			{
				const auto found = findLimb(skeleton, bind, pelvis, description.joints, {.kind = "a leg", .leastFold = description.leastFold, .mostFold = description.mostFold, .straightBend = {0, 0, 1}}, fault);

				if ( !found.has_value() )
				{
					return std::nullopt;
				}

				const auto toe = description.toe.empty() ? static_cast< int32_t >(found->limb.end) : skeleton.findJoint(description.toe);

				if ( toe == NoParent || !isUnder(skeleton, {.joint = static_cast< size_t >(toe), .ancestor = found->limb.end}) )
				{
					fault = "the toe '" + description.toe + "' does not hang from the foot '" + description.joints.end + "'";

					return std::nullopt;
				}

				return RigLeg< precision_t >{
					.limb = found->limb,
					.ball = static_cast< size_t >(toe),
					.ballHeight = jointInCharacter(skeleton, bind, static_cast< size_t >(toe)).translation[Math::Y],
					.length = found->length,
					.facing = jointInCharacter(skeleton, bind, found->limb.end).rotation.normalized().conjugated() * found->bend,
					.fold = found->fold
				};
			}

			/**
			 * @brief Finds the arms of a skeleton. The legs are known.
			 * @param skeleton The skeleton.
			 * @param bind Its bind pose.
			 * @param descriptions The arms. Empty for none.
			 * @param fault Receives what is wrong.
			 * @return bool False when something is.
			 */
			[[nodiscard]]
			bool
			findArms (const Skeleton< precision_t > & skeleton, std::span< const JointPose< precision_t > > bind, const std::vector< ArmDescription > & descriptions, std::string & fault) noexcept
			{
				for ( const auto & description : descriptions )
				{
					if ( std::ranges::any_of(m_arms, [&description] (const auto & arm) { return arm.side == description.side; }) )
					{
						fault = "the arm of '" + description.joints.upper + "' is the second one of its side";

						return false;
					}

					const auto arm = this->findArm(skeleton, bind, description, fault);

					if ( !arm.has_value() )
					{
						return false;
					}

					/* NOTE: Never full: there are two sides. */
					m_arms.push_back(*arm);
				}

				return true;
			}

			/**
			 * @brief Finds an arm in a skeleton. The legs are known.
			 * @param skeleton The skeleton.
			 * @param bind Its bind pose.
			 * @param description What the joints of the arm are.
			 * @param fault Receives what is wrong.
			 * @return std::optional< RigArm< precision_t > >
			 */
			[[nodiscard]]
			std::optional< RigArm< precision_t > >
			findArm (const Skeleton< precision_t > & skeleton, std::span< const JointPose< precision_t > > bind, const ArmDescription & description, std::string & fault) const noexcept
			{
				using Vector = Math::Vector< 3, precision_t >;

				const auto found = findLimb(skeleton, bind, m_pelvis, description.joints, {.kind = "an arm", .leastFold = description.leastFold, .mostFold = description.mostFold, .straightBend = {0, 0, -1}}, fault);

				if ( !found.has_value() )
				{
					return std::nullopt;
				}

				if ( std::ranges::any_of(m_legs, [&skeleton, &found] (const auto & leg) { return isUnder(skeleton, {.joint = leg.limb.upper, .ancestor = found->limb.upper}); }) )
				{
					fault = "'" + description.joints.upper + "' carries a leg, it is no arm";

					return std::nullopt;
				}

				/* NOTE: False for a value that is no number. */
				const auto isBending = description.wrist > 0.0F && description.wrist <= Math::HalfRevolution< float >;

				if ( !isBending )
				{
					fault = "the wrist '" + description.joints.end + "' bends by " + std::to_string(description.wrist) + " degrees, not over 0 and up to 180";

					return std::nullopt;
				}

				const auto fingersJoint = skeleton.findJoint(description.fingers);

				if ( fingersJoint == NoParent || std::cmp_equal(fingersJoint, found->limb.end) || !isUnder(skeleton, {.joint = static_cast< size_t >(fingersJoint), .ancestor = found->limb.end}) )
				{
					fault = "the fingers '" + description.fingers + "' do not hang from the hand '" + description.joints.end + "'";

					return std::nullopt;
				}

				const auto hand = jointInCharacter(skeleton, bind, found->limb.end);
				const auto rotation = hand.rotation.normalized();
				const auto toHand = rotation.conjugated();
				const Vector thumbSide{
					static_cast< precision_t >(description.thumbSide[Math::X]),
					static_cast< precision_t >(description.thumbSide[Math::Y]),
					static_cast< precision_t >(description.thumbSide[Math::Z])
				};
				const auto fingers = toHand * (jointInCharacter(skeleton, bind, static_cast< size_t >(fingersJoint)).translation - hand.translation);
				const auto across = Vector::crossProduct(toHand * thumbSide, fingers);

				/* NOTE: 6 degrees at least between the two. Written so that a value that is no number is refused. */
				if ( !(across.length() > thumbSide.length() * fingers.length() * static_cast< precision_t >(0.1)) || !std::isfinite(across.length()) )
				{
					fault = "the thumb side of the hand '" + description.joints.end + "' is no direction, or that of its fingers";

					return std::nullopt;
				}

				/* NOTE: Three axes at right angles: the fingers as they are, the thumb as near as it can be. */
				const auto forward = fingers.normalized();
				const auto side = across.normalized();

				const Math::Quaternion< precision_t > palmRotation{Math::Matrix< 3, precision_t >{side, Vector::crossProduct(forward, side), forward}};

				return RigArm< precision_t >{
					.limb = found->limb,
					.length = found->length,
					.facing = jointInCharacter(skeleton, bind, found->limb.upper).rotation.normalized().conjugated() * found->bend,
					.fold = found->fold,
					.wrist = Math::Radian(static_cast< precision_t >(description.wrist)),
					.rest = (jointInCharacter(skeleton, bind, found->limb.middle).rotation.normalized().conjugated() * rotation).normalized(),
					.palm = fingers * static_cast< precision_t >(0.5),
					.palmRotation = palmRotation,
					.side = description.side
				};
			}

			/**
			 * @brief Finds what turns to look at something. The legs are known.
			 * @param skeleton The skeleton.
			 * @param bind Its bind pose.
			 * @param description The joints, from the back to the head. Empty for none.
			 * @param fault Receives what is wrong.
			 * @return bool False when something is.
			 */
			[[nodiscard]]
			bool
			findGaze (const Skeleton< precision_t > & skeleton, std::span< const JointPose< precision_t > > bind, const std::vector< GazeDescription > & description, std::string & fault) noexcept
			{
				if ( description.empty() )
				{
					return true;
				}

				if ( description.size() > RigGaze< precision_t >::MaxJoints )
				{
					fault = "at most " + std::to_string(RigGaze< precision_t >::MaxJoints) + " joints turn to look at something, not " + std::to_string(description.size());

					return false;
				}

				precision_t turn{0};
				precision_t tilt{0};

				for ( const auto & part : description )
				{
					const auto joint = skeleton.findJoint(part.joint);

					if ( joint == NoParent )
					{
						fault = "no joint is named '" + part.joint + "' (the gaze)";

						return false;
					}

					const auto index = static_cast< size_t >(joint);
					const auto hangs = m_gaze.joints.empty() ? skeleton.joint(index).parentIndex != NoParent : index != m_gaze.joints.back().index && isUnder(skeleton, {.joint = index, .ancestor = m_gaze.joints.back().index});

					if ( !hangs )
					{
						fault = "'" + part.joint + "' does not hang from the joint of the gaze before it, or from any joint";

						return false;
					}

					/* NOTE: Turning it would take the foot off the ground it was put on. */
					if ( std::ranges::any_of(m_legs, [&skeleton, index] (const auto & leg) { return isUnder(skeleton, {.joint = leg.limb.upper, .ancestor = index}); }) )
					{
						fault = "'" + part.joint + "' carries a leg, it cannot turn to look at something";

						return false;
					}

					/* NOTE: Written so that a value that is no number is refused. */
					const auto turnsWithin = part.turn > 0.0F && part.turn <= MostGazeTurn;
					const auto tiltsWithin = part.tilt > 0.0F && part.tilt <= MostGazeTilt;

					if ( !turnsWithin || !tiltsWithin )
					{
						fault = "'" + part.joint + "' turns by " + std::to_string(part.turn) + " and tilts by " + std::to_string(part.tilt) + " degrees, not over 0 and up to " + std::to_string(MostGazeTurn) + " and " + std::to_string(MostGazeTilt);

						return false;
					}

					turn += Math::Radian(static_cast< precision_t >(part.turn));
					tilt += Math::Radian(static_cast< precision_t >(part.tilt));

					m_gaze.joints.push_back({.index = index, .turnShare = turn, .tiltShare = tilt});
				}

				for ( auto & joint : m_gaze.joints )
				{
					joint.turnShare /= turn;
					joint.tiltShare /= tilt;
				}

				m_gaze.turn = std::min(turn, Math::Radian(static_cast< precision_t >(MostGazeTurn)));
				m_gaze.tilt = std::min(tilt, Math::Radian(static_cast< precision_t >(MostGazeTilt)));
				m_gaze.base = static_cast< size_t >(skeleton.joint(m_gaze.joints.front().index).parentIndex);
				m_gaze.baseRest = jointInCharacter(skeleton, bind, m_gaze.base).rotation.normalized();
				m_gaze.ahead = jointInCharacter(skeleton, bind, m_gaze.joints.back().index).rotation.normalized().conjugated() * Math::Vector< 3, precision_t >{0, 0, 1};

				return true;
			}

			/** @brief The most a character turns its head to a side, in degrees: beyond, what is behind it would be on both sides. */
			static constexpr auto MostGazeTurn{140.0F};

			/** @brief The most it tilts it, in degrees: beyond, up and down have no side. */
			static constexpr auto MostGazeTilt{70.0F};

			StaticVector< RigLeg< precision_t >, MaxLegs > m_legs;
			StaticVector< RigArm< precision_t >, MaxArms > m_arms;
			RigGaze< precision_t > m_gaze;
			size_t m_pelvis{0};
			size_t m_jointCount{0};
	};

	using SkeletonRigF = SkeletonRig< float >;
	using SkeletonRigD = SkeletonRig< double >;
}
