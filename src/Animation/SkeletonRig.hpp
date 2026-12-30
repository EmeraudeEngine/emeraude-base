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
#include <cstddef>
#include <cstdint>
#include <initializer_list>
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

			/**
			 * @brief Finds the joints of a description in a skeleton.
			 * @param skeleton The skeleton. Its bind pose stands on the ground, at the height 0, and faces +Z.
			 * @param description What its joints are.
			 * @param fault Receives what is wrong, for a person to read. Left alone when nothing is.
			 * @return std::optional< SkeletonRig > Nothing when the skeleton is invalid, when a joint is missing, when the three of a leg
			 * do not hang from one another, or its leg from the pelvis, or its toe from its foot, when a fold is no range of 0 to 180 degrees, without a
			 * leg, or with more than MaxLegs. Nor when a joint of the gaze does not hang from the one before, carries a leg, hangs from nothing, or
			 * turns or tilts out of its range (findGaze()).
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
				return {m_legs.data(), m_legs.size()};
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

		private:

			SkeletonRig () noexcept = default;

			/** @brief A joint, and one it may hang from. */
			struct Descent final
			{
				size_t joint;
				size_t ancestor;
			};

			/**
			 * @brief Returns whether a joint is another one, or hangs from it.
			 * @param skeleton The skeleton. It is valid.
			 * @param descent The two joints.
			 * @return bool
			 */
			[[nodiscard]]
			static
			bool
			isUnder (const Skeleton< precision_t > & skeleton, const Descent & descent) noexcept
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
				using Vector = Math::Vector< 3, precision_t >;

				const auto & [upper, middle, end] = description.joints;

				for ( const auto * name : {&upper, &middle, &end} )
				{
					if ( skeleton.findJoint(*name) == NoParent )
					{
						fault = "no joint is named '" + *name + "' (a leg)";

						return std::nullopt;
					}
				}

				const auto limb = Limb::find(skeleton, description.joints);

				if ( !limb.has_value() || !isUnder(skeleton, {.joint = limb->upper, .ancestor = pelvis}) || limb->upper == pelvis )
				{
					fault = "'" + upper + "', '" + middle + "' and '" + end + "' do not hang from one another under the pelvis";

					return std::nullopt;
				}

				const auto toe = description.toe.empty() ? static_cast< int32_t >(limb->end) : skeleton.findJoint(description.toe);

				if ( toe == NoParent || !isUnder(skeleton, {.joint = static_cast< size_t >(toe), .ancestor = limb->end}) )
				{
					fault = "the toe '" + description.toe + "' does not hang from the foot '" + end + "'";

					return std::nullopt;
				}

				const auto fold = LimbFold< precision_t >::fromDegrees(static_cast< precision_t >(description.leastFold), static_cast< precision_t >(description.mostFold));

				if ( !fold.has_value() )
				{
					fault = "the leg of '" + upper + "' folds from " + std::to_string(description.leastFold) + " to " + std::to_string(description.mostFold) + " degrees, no range of 0 to 180";

					return std::nullopt;
				}

				const auto hip = jointInCharacter(skeleton, bind, limb->upper).translation;
				const auto knee = jointInCharacter(skeleton, bind, limb->middle).translation;
				const auto foot = jointInCharacter(skeleton, bind, limb->end);
				const auto length = (knee - hip).length() + (foot.translation - knee).length();

				if ( length <= precision_t{0} )
				{
					fault = "the leg of '" + upper + "' has no length";

					return std::nullopt;
				}

				/* Where the knee leaves the line from the hip to the foot. */
				const auto line = foot.translation - hip;
				const auto along = line.lengthSquared() > precision_t{0} ? Vector::dotProduct(knee - hip, line) / line.lengthSquared() : precision_t{0};
				const auto aside = knee - (hip + (line * along));
				const auto bend = aside.length() > length * static_cast< precision_t >(0.01) ? aside.normalized() : Vector{0, 0, 1};

				return RigLeg< precision_t >{
					.limb = *limb,
					.ball = static_cast< size_t >(toe),
					.ballHeight = jointInCharacter(skeleton, bind, static_cast< size_t >(toe)).translation[Math::Y],
					.length = length,
					.facing = foot.rotation.normalized().conjugated() * bend,
					.fold = *fold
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
			RigGaze< precision_t > m_gaze;
			size_t m_pelvis{0};
			size_t m_jointCount{0};
	};

	using SkeletonRigF = SkeletonRig< float >;
	using SkeletonRigD = SkeletonRig< double >;
}
