/*
 * src/Animation/PlaybackWrap.hpp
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

namespace EmEn::Base::Animation
{
	/**
	 * @brief What a playback does when its time passes the end of the clip.
	 */
	enum class PlaybackWrap : uint8_t
	{
		Once,	/**< Play once and stop at the last frame. */
		Loop,	/**< Loop back to the beginning. */
		PingPong /**< Alternate forward/backward. */
	};

	/**
	 * @brief A time brought back inside a clip.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct PlaybackPosition final
	{
		/** @brief The time to sample the clip at, in seconds, inside [0, duration]. */
		precision_t time{0};
		/** @brief True when a PlaybackWrap::Once playback reached the end of the clip. */
		bool ended{false};
	};

	/**
	 * @brief Brings a playback time back inside a clip, the way its wrap mode says.
	 * @note Total: every finite time has an answer. A negative time (a playback at a negative speed) reads the clip
	 * backwards in the two looping modes, and holds the first frame in PlaybackWrap::Once. A clip without a duration
	 * (no channel, or one pose) answers its only frame, already ended for PlaybackWrap::Once.
	 * @param time The raw playback time, in seconds.
	 * @pre `time` is finite.
	 * @param duration The clip duration, in seconds.
	 * @param wrap The wrap mode.
	 * @return PlaybackPosition< precision_t >
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	PlaybackPosition< precision_t >
	wrapPlaybackTime (precision_t time, precision_t duration, PlaybackWrap wrap) noexcept
	{
		constexpr precision_t Zero{0};

		if ( !(duration > Zero) )
		{
			return {Zero, wrap == PlaybackWrap::Once};
		}

		switch ( wrap )
		{
			case PlaybackWrap::Once :
				if ( time >= duration )
				{
					return {duration, true};
				}

				return {time > Zero ? time : Zero, false};

			case PlaybackWrap::Loop :
			{
				const auto cycle = std::fmod(time, duration);

				return {cycle < Zero ? cycle + duration : cycle, false};
			}

			case PlaybackWrap::PingPong :
			{
				/* NOTE: The way back is the mirror of the way there, so a negative time is its own opposite. */
				const auto cycle = std::fmod(std::abs(time), duration * precision_t{2});

				return {cycle > duration ? (duration * precision_t{2}) - cycle : cycle, false};
			}
		}

		return {Zero, false};
	}
}
