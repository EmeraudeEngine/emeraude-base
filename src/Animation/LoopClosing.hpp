/*
 * src/Animation/LoopClosing.hpp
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
#include <cstdint>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "AnimationChannel.hpp"
#include "AnimationClip.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief How far a clip ends from where it starts: what is seen at every turn when it is played in a loop.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct LoopGap final
	{
		/** @brief The widest rotation from the last key of a target to its first one, in radians, relative to its parent. */
		precision_t angle{0};
		/** @brief The target that has it (AnimationChannel::targetIndex). -1 when no rotation has any. */
		int32_t targetIndex{-1};
	};

	namespace LoopClosing
	{
		/**
		 * @brief The rotation from the last key of a track to its first one, by the shortest way.
		 * @tparam precision_t Floating point type.
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		struct Turn final
		{
			/** @brief Of unit length. */
			Math::Vector< 3, precision_t > axis{0, 1, 0};
			/** @brief In radians, 0 to pi. 0 for a track that ends where it starts, or that holds a key which is no rotation. */
			precision_t angle{0};
		};

		/**
		 * @brief Returns the rotation that closes a track, in the frame of the parent.
		 * @param keyFrames Its keys. One or more.
		 * @return Turn< precision_t >
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		[[nodiscard]]
		Turn< precision_t >
		turnThatCloses (const std::vector< QuaternionKeyFrame< precision_t > > & keyFrames) noexcept
		{
			const auto gap = keyFrames.front().value * keyFrames.back().value.conjugated();
			const auto side = gap.complex().length();

			/* NOTE: The comparison is false for a key that is no number as well. */
			if ( !(side > precision_t{0}) )
			{
				return {};
			}

			/* NOTE: A quaternion and its opposite are the same rotation: the one under half a turn. */
			const auto sign = gap.real() < precision_t{0} ? precision_t{-1} : precision_t{1};

			return {.axis = gap.complex() * (sign / side), .angle = precision_t{2} * Math::arcTangent2(side, std::abs(gap.real()))};
		}

		/**
		 * @brief Returns whether a track can be closed: it goes from a value to another one over some time.
		 * @note A track that jumps from key to key (ChannelInterpolation::Step) jumps on purpose.
		 * @param interpolation How the track goes from a key to the next.
		 * @param keyFrames Its keys.
		 * @return bool
		 */
		template< typename keyframe_t >
		[[nodiscard]]
		bool
		isOpen (ChannelInterpolation interpolation, const std::vector< keyframe_t > & keyFrames) noexcept
		{
			return interpolation != ChannelInterpolation::Step && keyFrames.size() > 1 && keyFrames.back().time > keyFrames.front().time;
		}

		/**
		 * @brief Closes a translation or a scale track.
		 * @param keyFrames Its keys.
		 * @pre isOpen().
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		void
		close (std::vector< VectorKeyFrame< precision_t > > & keyFrames) noexcept
		{
			const auto start = keyFrames.front().time;
			const auto span = keyFrames.back().time - start;
			const auto gap = keyFrames.front().value - keyFrames.back().value;

			/* NOTE: A key that is no number is left where it is, it is not spread over the others. */
			if ( !std::isfinite(gap.lengthSquared()) )
			{
				return;
			}

			for ( auto & keyFrame : keyFrames )
			{
				keyFrame.value += gap * ((keyFrame.time - start) / span);
				keyFrame.inTangent += gap / span;
				keyFrame.outTangent += gap / span;
			}
		}

		/**
		 * @brief Closes a rotation track.
		 * @param keyFrames Its keys.
		 * @pre isOpen().
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		void
		close (std::vector< QuaternionKeyFrame< precision_t > > & keyFrames) noexcept
		{
			using Rotation = Math::Quaternion< precision_t >;

			const auto start = keyFrames.front().time;
			const auto span = keyFrames.back().time - start;
			const auto turn = turnThatCloses(keyFrames);

			if ( !(turn.angle > precision_t{0}) )
			{
				return;
			}

			/* How fast the correction turns, as the derivative of a quaternion: half the rotation per second. */
			const Rotation speed{turn.axis * (turn.angle / (precision_t{2} * span)), precision_t{0}};

			for ( auto & keyFrame : keyFrames )
			{
				Rotation change;
				change.fromAngleAxis(turn.angle * ((keyFrame.time - start) / span), turn.axis);

				keyFrame.value = change * keyFrame.value;

				const auto drift = speed * keyFrame.value;

				keyFrame.inTangent = (change * keyFrame.inTangent) + drift;
				keyFrame.outTangent = (change * keyFrame.outTangent) + drift;
			}
		}
	}

	/**
	 * @brief Returns how far a clip ends from where it starts.
	 * @param clip The clip.
	 * @return LoopGap< precision_t > The tracks that jump from key to key (ChannelInterpolation::Step) are not counted.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	LoopGap< precision_t >
	loopGapOf (const AnimationClip< precision_t > & clip) noexcept
	{
		LoopGap< precision_t > widest;

		for ( const auto & channel : clip.channels() )
		{
			if ( channel.target != ChannelTarget::Rotation || !LoopClosing::isOpen(channel.interpolation, channel.quaternionKeyFrames) )
			{
				continue;
			}

			const auto turn = LoopClosing::turnThatCloses(channel.quaternionKeyFrames);

			if ( turn.angle > widest.angle )
			{
				widest = {.angle = turn.angle, .targetIndex = channel.targetIndex};
			}
		}

		return widest;
	}

	/**
	 * @brief Makes a clip end where it starts, so that it plays in a loop without a jump: what separates its last key from its first
	 * one is spread over the whole clip, track by track.
	 *
	 * Nothing changes at the start of the clip, everything at its end; in between, each instant is moved by its share of the time.
	 *
	 * @note The POSES meet, not the speeds: a clip that slows down at its end still starts again at its own pace.
	 * @note A clip that goes somewhere (a pelvis that travels, a character that turns round) comes back to its start: never
	 * close one whose travel is wanted.
	 * @note The same service as the Loop Pose of Unity's import of a clip.
	 * @param clip The clip.
	 * @return AnimationClip< precision_t > The clip, of the same name, the same keys at the same times.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	AnimationClip< precision_t >
	closeLoop (const AnimationClip< precision_t > & clip) noexcept
	{
		auto channels = clip.channels();

		for ( auto & channel : channels )
		{
			if ( channel.target == ChannelTarget::Rotation )
			{
				if ( LoopClosing::isOpen(channel.interpolation, channel.quaternionKeyFrames) )
				{
					LoopClosing::close(channel.quaternionKeyFrames);
				}
			}
			else if ( LoopClosing::isOpen(channel.interpolation, channel.vectorKeyFrames) )
			{
				LoopClosing::close(channel.vectorKeyFrames);
			}
		}

		return {clip.name(), std::move(channels)};
	}

	using LoopGapF = LoopGap< float >;
	using LoopGapD = LoopGap< double >;
}
