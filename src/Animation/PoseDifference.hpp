/*
 * src/Animation/PoseDifference.hpp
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
#include <cmath>
#include <cstddef>
#include <limits>
#include <span>
#include <type_traits>

/* Local inclusions. */
#include "Joint.hpp"
#include "JointPose.hpp"
#include "Math/Vector.hpp"
#include "Skeleton.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief What a joint did since a reference pose, which can be added to any other pose of it.
	 * @note A type of its own: a difference drawn as a pose, or a pose added as a difference, is a character folded on itself.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct JointDifference final
	{
		/**
		 * @brief The translation to add, the rotation to turn by, the factors of the scale. Default: nothing.
		 * @note The rotation is made in the frame the two poses were given in, not in the frame of the joint: an arm that swings
		 * forward swings forward, whatever the way it hangs.
		 */
		JointPose< precision_t > change;
	};

	/**
	 * @brief Returns what a joint did since a reference pose.
	 * @param pose The pose.
	 * @param reference The reference, in the same frame.
	 * @pre Both rotations are of unit length.
	 * @return JointDifference< precision_t > Along an axis where the reference has no scale, the scale is left alone.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	JointDifference< precision_t >
	differenceOf (const JointPose< precision_t > & pose, const JointPose< precision_t > & reference) noexcept
	{
		const auto factor = [] (precision_t scale, precision_t from) {
			return std::abs(from) > std::numeric_limits< precision_t >::epsilon() ? scale / from : precision_t{1};
		};

		return {.change = {
			.translation = pose.translation - reference.translation,
			.rotation = (pose.rotation * reference.rotation.conjugated()).normalized(),
			.scale = {
				factor(pose.scale[Math::X], reference.scale[Math::X]),
				factor(pose.scale[Math::Y], reference.scale[Math::Y]),
				factor(pose.scale[Math::Z], reference.scale[Math::Z])
			}
		}};
	}

	/**
	 * @brief Adds a difference to the pose of a joint.
	 * @param pose The pose, in the frame the difference was taken in.
	 * @param difference The difference.
	 * @param amount How much of it. The pose is returned as it is at or under 0; the whole difference is added at or over 1.
	 * @pre `amount` is not NaN.
	 * @return JointPose< precision_t >
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	JointPose< precision_t >
	addDifference (const JointPose< precision_t > & pose, const JointDifference< precision_t > & difference, precision_t amount) noexcept
	{
		if ( amount <= precision_t{0} )
		{
			return pose;
		}

		const auto change = mixJointPose(JointPose< precision_t >{}, difference.change, amount);

		return {
			pose.translation + change.translation,
			(change.rotation * pose.rotation).normalized(),
			pose.scale * change.scale
		};
	}

	/**
	 * @brief Mixes two differences of a joint.
	 * @note The differences, never the poses they come from: two poses half a turn apart are mixed one way round or the other for
	 * a hair's breadth, and what was taken from their mix would jump.
	 * @param from The difference at weight 0.
	 * @param to The difference at weight 1.
	 * @param weight The share of `to`.
	 * @pre `weight` is not NaN.
	 * @return JointDifference< precision_t >
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	JointDifference< precision_t >
	mixDifferences (const JointDifference< precision_t > & from, const JointDifference< precision_t > & to, precision_t weight) noexcept
	{
		return {.change = mixJointPose(from.change, to.change, weight)};
	}

	/**
	 * @brief Turns the rotations of a pose, relative to the parent of each joint, into rotations relative to the character. The
	 * translations and the scales stay relative to the parent.
	 * @note The scales are not taken into the rotations: a mirrored joint (a negative scale) is not supported here.
	 * @param skeleton The skeleton.
	 * @param pose The pose.
	 * @pre The skeleton is valid (Skeleton::isValid()): the parents come before their children. `pose` holds all its joints.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	void
	turnRotationsToCharacter (const Skeleton< precision_t > & skeleton, std::span< JointPose< precision_t > > pose) noexcept
	{
		for ( size_t index = 0; index < skeleton.jointCount(); ++index )
		{
			if ( const auto parentIndex = skeleton.joint(index).parentIndex; parentIndex != NoParent )
			{
				pose[index].rotation = pose[static_cast< size_t >(parentIndex)].rotation * pose[index].rotation;
			}
		}
	}

	using JointDifferenceF = JointDifference< float >;
	using JointDifferenceD = JointDifference< double >;
}
