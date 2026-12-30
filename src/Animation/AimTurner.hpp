/*
 * src/Animation/AimTurner.hpp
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
#include <numbers>
#include <optional>
#include <type_traits>

/* Local inclusions. */
#include "Follower.hpp"
#include "LevelHeading.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"
#include "RangedAngle.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief How something aims. Angles in radians, counted from its rest: the turn to its left, the lift upward.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct AimSettings final
	{
		/** @brief The own axis that is pointed at the target. */
		Math::Vector< 3, precision_t > ahead{0, 0, -1};
		/** @brief The own axis it turns about: its top. Not along the other one; what is not square to it is left out. */
		Math::Vector< 3, precision_t > upward{0, 1, 0};
		/** @brief How far it turns. Nothing: all round. Both ends at 0 for a barrel that only goes up and down. */
		std::optional< AngleRange< precision_t > > turn{std::nullopt};
		/** @brief How far it goes up and down, within a quarter of a turn each way. Both ends at 0 for a mount that only turns. */
		AngleRange< precision_t > lift{.least = -std::numbers::pi_v< precision_t > / 2, .most = std::numbers::pi_v< precision_t > / 2};
		FollowPace< precision_t > turnPace{.lag = 0, .fastest = 0};
		FollowPace< precision_t > liftPace{.lag = 0, .fastest = 0};
	};

	/**
	 * @brief Returns whether something can aim that way.
	 * @param settings The settings.
	 * @return bool False for an axis that is null or not finite, two axes along the same line, a range out of order, a lift beyond the vertical, a
	 * pace that is negative or not finite.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	bool
	isValid (const AimSettings< precision_t > & settings) noexcept
	{
		constexpr auto Quarter = std::numbers::pi_v< precision_t > / 2;
		constexpr auto Least = static_cast< precision_t >(1e-3);

		const auto ahead = settings.ahead.length();
		const auto upward = settings.upward.length();

		/* NOTE: Written so that what is not a number is refused. */
		if ( !(ahead > Least) || !(upward > Least) || !std::isfinite(ahead) || !std::isfinite(upward) )
		{
			return false;
		}

		if ( !(Math::Vector< 3, precision_t >::crossProduct(settings.ahead / ahead, settings.upward / upward).length() > Least) )
		{
			return false;
		}

		return
			(!settings.turn.has_value() || isValid(*settings.turn)) &&
			isValid(settings.lift) && settings.lift.least >= -Quarter && settings.lift.most <= Quarter &&
			isValid(settings.turnPace) && isValid(settings.liftPace);
	}

	/**
	 * @brief Turns something toward a target by two angles, as a turret does: it turns about its top, then goes up and down. It never rolls.
	 *
	 * Out of reach it stops at the edge. A target straight above has no turn: the last one is kept.
	 *
	 * @note One per thing that aims: it remembers its angles. It begins at rest.
	 * @note The same service as Unity's Aim Constraint, which has neither range nor pace, and as Unreal Engine 5's Aim node of Control Rig.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class AimTurner final
	{
		public:

			using Vector = Math::Vector< 3, precision_t >;
			using Rotation = Math::Quaternion< precision_t >;
			using Settings = AimSettings< precision_t >;

			/** @brief Constructs what aims with its own -Z, all round. */
			AimTurner () noexcept = default;

			/**
			 * @brief Sets how it aims.
			 * @param settings The settings. Valid.
			 */
			void
			setSettings (const Settings & settings) noexcept
			{
				m_settings = settings;

				const auto ahead = settings.ahead.normalized();

				m_axes = rotationFacing< precision_t >({.ahead = ahead, .upward = (settings.upward - (ahead * Vector::dotProduct(ahead, settings.upward))).normalized()});
			}

			/**
			 * @brief Returns how it aims.
			 * @return const Settings &
			 */
			[[nodiscard]]
			const Settings &
			settings () const noexcept
			{
				return m_settings;
			}

			/**
			 * @brief Turns it on toward its target.
			 * @param rest Its orientation when both angles are 0. Of unit length.
			 * @param way From it to its target, in the same space. Finite. Nothing, or no length: it stays as it is.
			 * @param seconds The time elapsed. Above 0.
			 * @return Rotation Its orientation.
			 */
			[[nodiscard]]
			Rotation
			aim (const Rotation & rest, const std::optional< Vector > & way, precision_t seconds) noexcept
			{
				const auto base = rest * m_axes;

				if ( way.has_value() )
				{
					this->follow(base.conjugated() * *way, seconds);
				}

				Rotation turn;
				Rotation lift;

				const auto angles = turn.fromAngleAxis(m_turn.value(), {0, 1, 0}) * lift.fromAngleAxis(m_lift.value(), {1, 0, 0});

				if ( way.has_value() )
				{
					const auto pointed = angles * Vector{0, 0, -1};
					const auto wanted = base.conjugated() * *way;

					m_miss = Math::arcTangent2(Vector::crossProduct(pointed, wanted).length(), Vector::dotProduct(pointed, wanted));
				}

				return (base * angles * m_axes.conjugated()).normalized();
			}

			/**
			 * @brief Returns the orientation upright that faces the same way: the rest of what keeps the horizon level.
			 * @param rotation An orientation of the thing. Of unit length.
			 * @param up The vertical, in the same space. Of unit length.
			 * @return Rotation
			 */
			[[nodiscard]]
			Rotation
			levelled (const Rotation & rotation, const Vector & up) noexcept
			{
				return (m_heading.follow(rotation * m_axes, up) * m_axes.conjugated()).normalized();
			}

			/**
			 * @brief Puts it back to its rest.
			 */
			void
			reset () noexcept
			{
				m_turn.reset(precision_t{0});
				m_lift.reset(precision_t{0});
				m_heading.reset();
				m_seenTurn = precision_t{0};
				m_miss = precision_t{0};
			}

			/**
			 * @brief Returns how far it turned, to its left.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			turn () const noexcept
			{
				return m_turn.value();
			}

			/**
			 * @brief Returns how far it went up.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			lift () const noexcept
			{
				return m_lift.value();
			}

			/**
			 * @brief Returns the angle between where it points and its target: whether it is time to shoot.
			 * @return precision_t 0 to Pi.
			 */
			[[nodiscard]]
			precision_t
			miss () const noexcept
			{
				return m_miss;
			}

			/**
			 * @brief Returns whether the target is out of its ranges: it stopped at the edge, or it goes there.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isBeyondReach () const noexcept
			{
				return m_turn.isBeyond() || m_lift.isBeyond();
			}

		private:

			/** @brief Under which share of its distance a target has no side: 0.06 degree from straight above. */
			static constexpr precision_t LeastSide{static_cast< precision_t >(1e-3)};

			/**
			 * @brief Follows the target.
			 * @param way The way to it, seen from the rest.
			 * @param seconds The time elapsed.
			 */
			void
			follow (const Vector & way, precision_t seconds) noexcept
			{
				const auto distance = way.length();

				if ( !(distance > precision_t{0}) )
				{
					return;
				}

				const auto aside = std::sqrt((way[Math::X] * way[Math::X]) + (way[Math::Z] * way[Math::Z]));

				if ( aside > distance * LeastSide )
				{
					m_seenTurn = Math::arcTangent2(-way[Math::X], -way[Math::Z]);
				}

				m_turn.follow(m_seenTurn, {.range = m_settings.turn, .pace = m_settings.turnPace, .seconds = seconds});
				m_lift.follow(Math::arcTangent2(way[Math::Y], aside), {.range = m_settings.lift, .pace = m_settings.liftPace, .seconds = seconds});
			}

			Settings m_settings;
			/** @brief From -Z and +Y to the axes of the settings. */
			Rotation m_axes;
			RangedAngle< precision_t > m_turn;
			RangedAngle< precision_t > m_lift;
			LevelHeading< precision_t > m_heading;
			precision_t m_seenTurn{0};
			precision_t m_miss{0};
	};
}
