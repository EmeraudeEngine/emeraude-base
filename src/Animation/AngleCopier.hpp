/*
 * src/Animation/AngleCopier.hpp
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
#include <numbers>
#include <optional>
#include <type_traits>

/* Local inclusions. */
#include "Follower.hpp"
#include "Math/Quaternion.hpp"
#include "Math/TwistAngle.hpp"
#include "Math/Vector.hpp"
#include "RangedAngle.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief How an angle is copied. Angles in radians.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct AngleCopySettings final
	{
		/** @brief The own axis of the source whose angle is read: Math::X, Y or Z. */
		size_t sourceAxis{Math::Z};
		/** @brief How much the copy turns when the source makes one turn: -0.5 for a gear twice as large, 0.07 for the wheels of a steering wheel. */
		precision_t ratio{1};
		/** @brief The angle of the copy when the source is at 0. */
		precision_t offset{0};
		/** @brief Between which angles the copy stays. Nothing: no limit. */
		std::optional< AngleRange< precision_t > > range{std::nullopt};
		FollowPace< precision_t > pace{.lag = 0, .fastest = 0};
	};

	/**
	 * @brief Returns whether an angle can be copied that way: a known axis, everything finite, the range in order.
	 * @param settings The settings.
	 * @return bool
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	bool
	isValid (const AngleCopySettings< precision_t > & settings) noexcept
	{
		return
			settings.sourceAxis <= Math::Z && std::isfinite(settings.ratio) && std::isfinite(settings.offset) &&
			(!settings.range.has_value() || isValid(*settings.range)) && isValid(settings.pace);
	}

	/**
	 * @brief Copies the angle of something that turns, times a ratio: a gear and the next one, a needle and its shaft.
	 *
	 * The turns are COUNTED: after ten turns of the source the copy made ten times the ratio, not what is left of the last one. They are a whole
	 * number and an angle read again at every cycle, so nothing adds up.
	 *
	 * @warning A source that makes more than half a turn between two cycles is read as turning backward: 30 turns per second at 60 cycles.
	 * @note One per copy: it remembers the turns.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class AngleCopier final
	{
		public:

			using Settings = AngleCopySettings< precision_t >;

			/**
			 * @brief Sets how the angle is copied.
			 * @param settings The settings. Valid.
			 */
			void
			setSettings (const Settings & settings) noexcept
			{
				m_settings = settings;
			}

			/**
			 * @brief Returns how the angle is copied.
			 * @return const Settings &
			 */
			[[nodiscard]]
			const Settings &
			settings () const noexcept
			{
				return m_settings;
			}

			/**
			 * @brief Reads the source and moves the copy on.
			 * @param source How far the source is turned from its rest. Of unit length.
			 * @param seconds The time elapsed. Above 0.
			 * @return precision_t The angle of the copy, -Pi to Pi: the turns it made are left out.
			 */
			[[nodiscard]]
			precision_t
			copy (const Math::Quaternion< precision_t > & source, precision_t seconds) noexcept
			{
				this->count(static_cast< double >(Math::twistAbout(source, m_settings.sourceAxis)));

				/* NOTE: In double: a wheel that made ten thousand turns is still read to the thousandth of a degree. */
				auto wanted = static_cast< double >(m_settings.offset) + (static_cast< double >(m_settings.ratio) * this->total());

				if ( m_settings.range.has_value() )
				{
					wanted = std::clamp(wanted, static_cast< double >(m_settings.range->least), static_cast< double >(m_settings.range->most));
				}

				if ( m_present.has_value() )
				{
					const auto gap = wanted - *m_present;
					const FollowPace< double > pace{.lag = static_cast< double >(m_settings.pace.lag), .fastest = static_cast< double >(m_settings.pace.fastest)};
					const auto share = shareCovered(std::abs(gap), pace, static_cast< double >(seconds));

					m_present = share < 1.0 ? *m_present + (gap * share) : wanted;
				}
				else
				{
					m_present = wanted;
				}

				return static_cast< precision_t >(std::remainder(*m_present, WholeTurn));
			}

			/**
			 * @brief Forgets the turns.
			 */
			void
			reset () noexcept
			{
				m_former.reset();
				m_present.reset();
				m_turns = 0;
			}

			/**
			 * @brief Returns how far the source turned since the first reading, its turns included.
			 * @return double In radians.
			 */
			[[nodiscard]]
			double
			total () const noexcept
			{
				return m_former.value_or(0.0) + (static_cast< double >(m_turns) * WholeTurn);
			}

		private:

			static constexpr double WholeTurn{2.0 * std::numbers::pi};

			/**
			 * @brief Counts the turns.
			 * @param angle The angle of the source.
			 */
			void
			count (double angle) noexcept
			{
				if ( m_former.has_value() )
				{
					const auto change = angle - *m_former;

					if ( change > std::numbers::pi )
					{
						--m_turns;
					}
					else if ( change < -std::numbers::pi )
					{
						++m_turns;
					}
				}

				m_former = angle;
			}

			Settings m_settings;
			/** @brief The last angle of the source, nothing before the first reading. */
			std::optional< double > m_former;
			/** @brief Where the copy is, its turns included. */
			std::optional< double > m_present;
			int64_t m_turns{0};
	};
}
