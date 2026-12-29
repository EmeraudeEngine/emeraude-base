/*
 * src/Animation/JointPose.hpp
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
#include <cstddef>
#include <span>
#include <type_traits>
#include <utility>

/* Local inclusions. */
#include "AnimationChannel.hpp"
#include "AnimationClip.hpp"
#include "Joint.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"
#include "Skeleton.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief The local transform of one joint, relative to its parent, at one instant.
	 * @note Kept as translation / rotation / scale, never as a matrix: this is the only form two poses can be mixed in.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct JointPose final
	{
		Math::Vector< 3, precision_t > translation;
		Math::Quaternion< precision_t > rotation;
		Math::Vector< 3, precision_t > scale{1, 1, 1};
	};

	/**
	 * @brief Mixes the poses of one joint: the translation and the scale linearly, the rotation along the shortest arc.
	 * @note The mixed rotation is always of unit length, so it never distorts the joint's matrix.
	 * @param from The pose at weight 0, returned as it is at or under 0.
	 * @param to The pose at weight 1, returned as it is at or over 1.
	 * @param weight The share of `to`.
	 * @pre `weight` is not NaN.
	 * @return JointPose< precision_t >
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	JointPose< precision_t >
	mixJointPose (const JointPose< precision_t > & from, const JointPose< precision_t > & to, precision_t weight) noexcept
	{
		if ( weight <= precision_t{0} )
		{
			return from;
		}

		if ( weight >= precision_t{1} )
		{
			return to;
		}

		/* NOTE: Under the threshold (rotations about 36 degrees apart) slerp() answers a plain linear mix, which is not of
		 * unit length: hence normalized(). */
		return {
			from.translation + ((to.translation - from.translation) * weight),
			Math::Quaternion< precision_t >::slerp(from.rotation, to.rotation, weight, static_cast< precision_t >(0.05)).normalized(),
			from.scale + ((to.scale - from.scale) * weight)
		};
	}

	/**
	 * @brief Mixes a whole pose into another one, joint by joint.
	 * @param pose The pose at weight 0, which receives the result.
	 * @param other The pose at weight 1. A joint only one of the two has is left alone.
	 * @param weight The share of `other`.
	 * @pre `weight` is not NaN.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	void
	mixPose (std::span< JointPose< precision_t > > pose, std::span< const JointPose< precision_t > > other, precision_t weight) noexcept
	{
		const auto jointCount = std::min(pose.size(), other.size());

		for ( size_t index = 0; index < jointCount; ++index )
		{
			pose[index] = mixJointPose(pose[index], other[index], weight);
		}
	}

	/**
	 * @brief Writes the bind pose of a skeleton.
	 * @param skeleton The skeleton.
	 * @param pose The pose to write, one element per joint. The joints beyond its size are not written.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	void
	sampleBindPose (const Skeleton< precision_t > & skeleton, std::span< JointPose< precision_t > > pose) noexcept
	{
		const auto jointCount = std::min(skeleton.jointCount(), pose.size());

		for ( size_t index = 0; index < jointCount; ++index )
		{
			const auto & joint = skeleton.joint(index);

			pose[index] = {.translation = joint.translation, .rotation = joint.rotation, .scale = joint.scale};
		}
	}

	/**
	 * @brief Writes the pose a clip gives a skeleton at a time.
	 * @note What the clip does not drive keeps the bind pose: the result is always a whole pose, so it mixes with the pose
	 * of any other clip. A channel that targets no joint of the skeleton is ignored.
	 * @param clip The clip.
	 * @param skeleton The skeleton.
	 * @param time The time, in seconds. Each track clamps it to its own range.
	 * @param pose The pose to write, one element per joint. The joints beyond its size are not written.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	void
	sampleClipPose (const AnimationClip< precision_t > & clip, const Skeleton< precision_t > & skeleton, precision_t time, std::span< JointPose< precision_t > > pose) noexcept
	{
		sampleBindPose(skeleton, pose);

		const auto jointCount = std::min(skeleton.jointCount(), pose.size());

		for ( size_t index = 0; index < clip.channelCount(); ++index )
		{
			const auto & channel = clip.channel(index);

			if ( channel.targetIndex < 0 || std::cmp_greater_equal(channel.targetIndex, jointCount) )
			{
				continue;
			}

			auto & joint = pose[static_cast< size_t >(channel.targetIndex)];

			switch ( channel.target )
			{
				case ChannelTarget::Translation :
					joint.translation = channel.sampleVector(time);
					break;

				case ChannelTarget::Rotation :
					joint.rotation = channel.sampleQuaternion(time);
					break;

				case ChannelTarget::Scale :
					joint.scale = channel.sampleVector(time);
					break;
			}
		}
	}

	/**
	 * @brief Returns the transform of a joint in the space of the character, its parents applied.
	 * @note It walks up to the root: for a few joints, not for a whole pose.
	 * @param skeleton The skeleton.
	 * @param pose The pose, one element per joint.
	 * @param index The joint.
	 * @pre The skeleton is valid, `index` is one of its joints, and `pose` holds them all.
	 * @return JointPose< precision_t > Its scale is the product of those of its parents: exact when they are uniform.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	JointPose< precision_t >
	jointInCharacter (const Skeleton< precision_t > & skeleton, std::span< const JointPose< precision_t > > pose, size_t index) noexcept
	{
		auto joint = pose[index];

		/* NOTE: A parent comes before its child (isValid()): the walk up ends. */
		for ( auto parentIndex = skeleton.joint(index).parentIndex; parentIndex != NoParent; parentIndex = skeleton.joint(static_cast< size_t >(parentIndex)).parentIndex )
		{
			const auto & parent = pose[static_cast< size_t >(parentIndex)];

			joint.translation = (parent.rotation * (joint.translation * parent.scale)) + parent.translation;
			joint.rotation = parent.rotation * joint.rotation;
			joint.scale = joint.scale * parent.scale;
		}

		return joint;
	}

	using JointPoseF = JointPose< float >;
	using JointPoseD = JointPose< double >;
}
