/*
 * src/Animation/LimbReach.hpp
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
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <type_traits>

/* Local inclusions. */
#include "Joint.hpp"
#include "JointPose.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"
#include "Skeleton.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief The three joints of a limb of two bones, by name: a leg (thigh, shin, foot) or an arm (arm, forearm, hand).
	 * @note Declared, never guessed: the same name is the thigh of a skeleton and the shin of another.
	 */
	struct LimbNames final
	{
		std::string upper;
		std::string middle;
		std::string end;
	};

	/**
	 * @brief A limb of two bones in a skeleton.
	 */
	struct Limb final
	{
		/** @brief The joint the limb turns around: the hip, the shoulder. */
		size_t upper{0};
		/** @brief The joint that folds: the knee, the elbow. */
		size_t middle{0};
		/** @brief The joint to place: the ankle, the wrist. */
		size_t end{0};

		/**
		 * @brief Finds a limb in a skeleton.
		 * @param skeleton The skeleton.
		 * @param names Its three joints.
		 * @return std::optional< Limb > Nothing when the skeleton is invalid or lacks one of them, or when they do not hang from
		 * one another, in this order. Joints between them (a twist bone) are accepted: they turn with the bone they are on.
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		[[nodiscard]]
		static
		std::optional< Limb >
		find (const Skeleton< precision_t > & skeleton, const LimbNames & names) noexcept
		{
			const auto upper = skeleton.findJoint(names.upper);
			const auto middle = skeleton.findJoint(names.middle);
			const auto end = skeleton.findJoint(names.end);

			if ( upper == NoParent || middle == NoParent || end == NoParent || !skeleton.isValid() )
			{
				return std::nullopt;
			}

			const auto hangsFrom = [&skeleton] (int32_t index, int32_t ancestor) {
				/* NOTE: A parent comes before its child (isValid()): the walk up ends. */
				while ( index != NoParent && index != ancestor )
				{
					index = skeleton.joint(static_cast< size_t >(index)).parentIndex;
				}

				return index == ancestor;
			};

			if ( middle == upper || end == middle || !hangsFrom(middle, upper) || !hangsFrom(end, middle) )
			{
				return std::nullopt;
			}

			return Limb{.upper = static_cast< size_t >(upper), .middle = static_cast< size_t >(middle), .end = static_cast< size_t >(end)};
		}
	};

	/**
	 * @brief Where the end of a limb must go, in the space of the character.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct LimbTarget final
	{
		Math::Vector< 3, precision_t > position;
		/** @brief The orientation of the end joint. Of unit length. */
		Math::Quaternion< precision_t > rotation;
		/** @brief Where the joint in the middle points when the pose does not tell, the limb being straight. Any length but 0. */
		Math::Vector< 3, precision_t > bend;
	};

	/**
	 * @brief How far the middle joint of a limb may fold: 0 degree is the straight limb.
	 * @note A limit of what is asked of a limb, never of its pose: one that folds further already is left at that.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct LimbFold final
	{
		/** @brief The cosine of the least it folds. Default 1, straight. */
		precision_t leastCosine{1};
		/** @brief The cosine of the most it folds. Default -1, no limit. */
		precision_t mostCosine{-1};

		/**
		 * @brief Makes the limits from two angles.
		 * @param least The least it folds, in degrees.
		 * @param most The most it folds, in degrees.
		 * @return std::optional< LimbFold > Nothing unless 0 <= `least` < `most` <= 180.
		 */
		[[nodiscard]]
		static
		std::optional< LimbFold >
		fromDegrees (precision_t least, precision_t most) noexcept
		{
			/* NOTE: Written so that a value that is no number is refused. */
			if ( !(least >= precision_t{0} && least < most && most <= Math::HalfRevolution< precision_t >) )
			{
				return std::nullopt;
			}

			return LimbFold{.leastCosine = Math::cosine(Math::Radian(least)), .mostCosine = Math::cosine(Math::Radian(most))};
		}
	};

	namespace LimbReach
	{
		/** @brief How straight a limb may get, as a share of its length: beyond, the middle joint snaps from a frame to the next. */
		constexpr auto Straightest{0.999};

		/** @brief Under which share of its length a limb is too straight for its pose to tell where it bends. */
		constexpr auto LeastBend{0.001};

		/**
		 * @brief Returns the shortest rotation from a direction to another.
		 * @note Exact down to the smallest angles, unlike Quaternion::rotationFromTo(), which gives up under 0.3 degree: 4 mm at
		 * the end of a leg, a step one would see.
		 * @param from The first direction.
		 * @param to The second one.
		 * @pre Neither is null, and they are not opposite.
		 * @return Math::Quaternion< precision_t >
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		[[nodiscard]]
		Math::Quaternion< precision_t >
		shortestRotation (const Math::Vector< 3, precision_t > & from, const Math::Vector< 3, precision_t > & to) noexcept
		{
			using Vector = Math::Vector< 3, precision_t >;

			/* The half-way quaternion: (from x to, |from| |to| + from . to), brought to unit length. */
			const auto real = std::sqrt(from.lengthSquared() * to.lengthSquared()) + Vector::dotProduct(from, to);
			const auto complex = Vector::crossProduct(from, to);
			const auto length = std::sqrt((real * real) + complex.lengthSquared());

			return length > precision_t{0} ? Math::Quaternion< precision_t >{complex / length, real / length} : Math::Quaternion< precision_t >{};
		}

		/**
		 * @brief Turns a joint in the space of the character, whatever its parents do.
		 * @param skeleton The skeleton.
		 * @param pose The pose to change.
		 * @param index The joint.
		 * @param rotation Its orientation in the character. Of unit length.
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		void
		orient (const Skeleton< precision_t > & skeleton, std::span< JointPose< precision_t > > pose, size_t index, const Math::Quaternion< precision_t > & rotation) noexcept
		{
			const auto parentIndex = skeleton.joint(index).parentIndex;
			auto & joint = pose[index];

			if ( parentIndex == NoParent )
			{
				joint.rotation = rotation;

				return;
			}

			const auto parent = jointInCharacter(skeleton, std::span< const JointPose< precision_t > >{pose}, static_cast< size_t >(parentIndex));

			/* NOTE: The conjugate is the inverse of a rotation of unit length. */
			joint.rotation = (parent.rotation.conjugated() * rotation).normalized();
		}
	}

	/**
	 * @brief Folds a limb of two bones so that its end reaches a place, and turns its end.
	 *
	 * The whole limb first turns toward the target by the shortest way, then its middle joint folds or unfolds in the plane it
	 * already bends in: a knee keeps pointing where the pose puts it. Closed form, without any trigonometry: the same bits on
	 * every platform.
	 *
	 * @note A target out of reach is approached: the limb stops just short of straight (LimbReach::Straightest). A target nearer
	 * than the fold allows is pushed away to the nearest place it can reach.
	 * @note Reference: the two-bone case has one solution for a given plane, by the law of cosines; D. Holden, "Simple Two Joint
	 * IK" (theorangeduck.com, 2017), for turning the pose instead of rebuilding it.
	 * @param skeleton The skeleton.
	 * @param pose The pose to change: the upper, middle and end joints alone.
	 * @param limb The limb.
	 * @param target Where its end goes.
	 * @param fold How far its middle joint may fold. Default no limit.
	 * @pre The skeleton is valid, `limb` comes from Limb::find() on it, `pose` holds all its joints, and `target` is finite.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	void
	reachWithLimb (const Skeleton< precision_t > & skeleton, std::span< JointPose< precision_t > > pose, const Limb & limb, const LimbTarget< precision_t > & target, const LimbFold< precision_t > & fold = {}) noexcept
	{
		using namespace LimbReach;

		using Vector = Math::Vector< 3, precision_t >;

		const std::span< const JointPose< precision_t > > current{pose};
		const auto upper = jointInCharacter(skeleton, current, limb.upper);
		const auto middle = jointInCharacter(skeleton, current, limb.middle);
		const auto end = jointInCharacter(skeleton, current, limb.end);

		const auto upperBone = middle.translation - upper.translation;
		const auto lowerBone = end.translation - middle.translation;
		const auto wholeLimb = end.translation - upper.translation;
		const auto wanted = target.position - upper.translation;

		const auto upperLength = upperBone.length();
		const auto lowerLength = lowerBone.length();
		const auto length = upperLength + lowerLength;
		const auto least = length * static_cast< precision_t >(LeastBend);

		/* NOTE: A limb without a bone, folded onto itself or asked to reach its own root has no direction to turn to: the end is
		 * turned alone. */
		if ( upperLength > least && lowerLength > least && wholeLimb.length() > least && wanted.length() > least )
		{
			const auto way = wanted.normalized();
			/* The law of cosines the other way: how far apart the ends are for a fold. */
			const auto reachAt = [upperLength, lowerLength] (precision_t cosine) {
				return std::sqrt(std::max((upperLength * upperLength) + (lowerLength * lowerLength) + (precision_t{2} * upperLength * lowerLength * cosine), precision_t{0}));
			};
			const auto now = wholeLimb.length();
			const auto reach = std::clamp(
				std::min(wanted.length(), length * static_cast< precision_t >(Straightest)),
				fold.mostCosine > precision_t{-1} ? std::min(reachAt(fold.mostCosine), now) : precision_t{0},
				fold.leastCosine < precision_t{1} ? std::max(reachAt(fold.leastCosine), now) : length
			);

			/* The limb, turned as it is toward its target. */
			const auto turn = shortestRotation(wholeLimb, wanted);
			const auto turnedBone = turn * upperBone;

			/* Where the middle joint is off the line, else where it is told to be. */
			auto aside = turnedBone - (way * Vector::dotProduct(turnedBone, way));

			if ( aside.length() <= least )
			{
				aside = target.bend - (way * Vector::dotProduct(target.bend, way));
			}

			if ( aside.length() > precision_t{0} )
			{
				/* The law of cosines: how far along the line the middle joint is, then how far off it. Nearer than the fold allows,
				 * the two bones lie on the line, one over the other: the end stops at the nearest place it can reach. */
				const auto along = ((upperLength * upperLength) + (reach * reach) - (lowerLength * lowerLength)) / (precision_t{2} * reach);
				const auto off = std::sqrt(std::max((upperLength * upperLength) - (along * along), precision_t{0}));
				const auto newUpperBone = (way * along) + (aside.normalized() * off);
				const auto newLowerBone = (way * reach) - newUpperBone;

				const auto upperTurn = shortestRotation(turnedBone, newUpperBone) * turn;
				const auto lowerTurn = shortestRotation(upperTurn * lowerBone, newLowerBone) * upperTurn;

				orient(skeleton, pose, limb.upper, upperTurn * upper.rotation);
				orient(skeleton, pose, limb.middle, lowerTurn * middle.rotation);
			}
		}

		orient(skeleton, pose, limb.end, target.rotation);
	}

	using LimbFoldF = LimbFold< float >;
	using LimbFoldD = LimbFold< double >;
	using LimbTargetF = LimbTarget< float >;
	using LimbTargetD = LimbTarget< double >;
}
