/*
 * src/Animation/RangedAngle.hpp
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
#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include <type_traits>

/* Local inclusions. */
#include "Follower.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief Between which angles something turns, in radians. More than a whole turn is allowed: a turret whose cable goes round one time and a half.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct AngleRange final
	{
		precision_t least{0};
		precision_t most{0};
	};

	/**
	 * @brief Returns whether a range can hold an angle: finite, its ends in order.
	 * @param range The range.
	 * @return bool
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	bool
	isValid (const AngleRange< precision_t > & range) noexcept
	{
		return std::isfinite(range.least) && std::isfinite(range.most) && range.least <= range.most;
	}

	/**
	 * @brief An angle that goes to a direction, within a range and at a pace.
	 *
	 * Free to go round, it takes the shortest way. Within a range it never crosses what is forbidden: it goes round the other way. A direction
	 * out of the range leaves it at the nearest end; right between the two ends it does not hesitate, it stays with the one it chose.
	 *
	 * @note One per angle: it remembers where it is.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class RangedAngle final
	{
		public:

			using Range = AngleRange< precision_t >;

			/** @brief How much nearer the other end must be for the angle to change its mind: 10 degrees. */
			static constexpr precision_t Hesitation{static_cast< precision_t >(0.17)};

			/** @brief How the angle goes. */
			struct Way final
			{
				/** @brief Nothing for an angle that goes round freely. Valid. */
				std::optional< Range > range{std::nullopt};
				/** @brief In radians. Valid. */
				FollowPace< precision_t > pace{.lag = 0, .fastest = 0};
				/** @brief The time elapsed, in seconds. Above 0. */
				precision_t seconds{1};
			};

			/**
			 * @brief Moves the angle on.
			 * @param direction The direction it goes to, in radians, whatever its turn. Finite.
			 * @param way How it goes.
			 * @return precision_t Where it is.
			 */
			precision_t
			follow (precision_t direction, const Way & way) noexcept
			{
				/* NOTE: The range may have changed since: it is never left outside. */
				if ( way.range.has_value() )
				{
					m_value = std::clamp(m_value, way.range->least, way.range->most);
				}

				const auto goal = this->goalOf(direction, way.range);
				const auto gap = goal - m_value;
				const auto share = shareCovered(std::abs(gap), way.pace, way.seconds);

				m_value = share < precision_t{1} ? m_value + (gap * share) : goal;

				/* NOTE: It goes round for ever without losing a digit. */
				if ( !way.range.has_value() )
				{
					m_value = std::remainder(m_value, WholeTurn);
				}

				return m_value;
			}

			/**
			 * @brief Puts it on an angle.
			 * @param value The angle.
			 */
			void
			reset (precision_t value) noexcept
			{
				m_value = value;
				m_isAtMost.reset();
			}

			/**
			 * @brief Returns where it is.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			value () const noexcept
			{
				return m_value;
			}

			/**
			 * @brief Returns whether the direction is out of the range: the angle goes to one of its ends.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isBeyond () const noexcept
			{
				return m_isAtMost.has_value();
			}

		private:

			static constexpr precision_t WholeTurn{precision_t{2} * std::numbers::pi_v< precision_t >};

			/**
			 * @brief Returns the angle to go to.
			 * @param direction The direction.
			 * @param range The range.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			goalOf (precision_t direction, const std::optional< Range > & range) noexcept
			{
				const auto nearest = m_value + std::remainder(direction - m_value, WholeTurn);

				if ( !range.has_value() )
				{
					m_isAtMost.reset();

					return nearest;
				}

				const std::array< precision_t, 3 > turns{nearest, nearest - WholeTurn, nearest + WholeTurn};

				for ( const auto candidate : turns )
				{
					if ( candidate >= range->least && candidate <= range->most )
					{
						m_isAtMost.reset();

						return candidate;
					}
				}

				const auto toLeast = std::abs(std::remainder(direction - range->least, WholeTurn));
				const auto toMost = std::abs(std::remainder(direction - range->most, WholeTurn));

				if ( !m_isAtMost.has_value() )
				{
					m_isAtMost = toMost <= toLeast;
				}
				else if ( *m_isAtMost )
				{
					m_isAtMost = toMost <= toLeast + Hesitation;
				}
				else
				{
					m_isAtMost = toMost + Hesitation < toLeast;
				}

				return *m_isAtMost ? range->most : range->least;
			}

			precision_t m_value{0};
			/** @brief Which end it goes to, nothing for a direction within the range. */
			std::optional< bool > m_isAtMost;
	};
}
