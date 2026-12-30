/*
 * src/Animation/Follower.hpp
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
#include <type_traits>

/* Local inclusions. */
#include "Math/Base.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief How a value that follows another one is moved on.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct FollowStep final
	{
		/** @brief The time elapsed, in seconds. Above 0. */
		precision_t seconds{1};
		/** @brief How long it takes to settle on a new value, in seconds: each follower says what is left by then. Above 0. */
		precision_t settling{1};
	};

	/**
	 * @brief A value that follows another one: without any lag when it goes at a steady speed, smoothly when it jumps.
	 * @note The double exponential smoothing of R. G. Brown (1956), which is the critically damped alpha-beta filter: a body that climbs a
	 * slope is followed exactly, the steps of a stair become a slope. It overshoots a lone jump by 13 %.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class SteadyFollower final
	{
		public:

			/**
			 * @brief Puts it on a value, at rest.
			 * @param value The value.
			 */
			void
			reset (precision_t value) noexcept
			{
				m_value = value;
				m_speed = precision_t{0};
			}

			/**
			 * @brief Moves it on.
			 * @param target The value it follows.
			 * @param step The time elapsed, and how long it takes to forget a jump: the time constant.
			 * @return precision_t Where it is.
			 */
			precision_t
			follow (precision_t target, const FollowStep< precision_t > & step) noexcept
			{
				const auto [seconds, settling] = step;
				const auto kept = Math::exponential(-seconds / settling);
				const auto expected = m_value + (m_speed * seconds);
				const auto error = target - expected;

				m_value = expected + ((precision_t{1} - (kept * kept)) * error);
				m_speed += (precision_t{1} - kept) * (precision_t{1} - kept) * error / seconds;

				return m_value;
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
			 * @brief Returns how fast it goes.
			 * @return precision_t Per second.
			 */
			[[nodiscard]]
			precision_t
			speed () const noexcept
			{
				return m_speed;
			}

		private:

			precision_t m_value{0};
			precision_t m_speed{0};
	};

	/**
	 * @brief What a SpringFollower follows.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct SteadyTarget final
	{
		precision_t value{0};
		/** @brief How fast it goes, per second. 0 for a target that jumps from a value to another. */
		precision_t speed{0};
	};

	/**
	 * @brief A value pulled to another one by a critically damped spring: its SPEED never jumps, and it does not overshoot from rest.
	 * @note The exact solution of the spring over the time elapsed: the same way whatever the frame rate. Told how fast its target goes, it
	 * follows it without any lag.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class SpringFollower final
	{
		public:

			/**
			 * @brief Puts it on a value, at rest.
			 * @param value The value.
			 */
			void
			reset (precision_t value) noexcept
			{
				m_value = value;
				m_speed = precision_t{0};
			}

			/**
			 * @brief Moves it on.
			 * @param target The value it follows, and how fast that one goes.
			 * @param step The time elapsed, and how long it takes to cover most of a jump: after twice that time, 9 % of it is left.
			 * @return precision_t Where it is.
			 */
			precision_t
			follow (const SteadyTarget< precision_t > & target, const FollowStep< precision_t > & step) noexcept
			{
				const auto [seconds, settling] = step;
				const auto stiffness = precision_t{2} / settling;
				const auto kept = Math::exponential(-stiffness * seconds);
				const auto gap = m_value + (target.speed * seconds) - target.value;
				const auto pull = ((m_speed - target.speed) + (stiffness * gap)) * seconds;

				m_value = target.value + ((gap + pull) * kept);
				m_speed = target.speed + ((m_speed - target.speed - (stiffness * pull)) * kept);

				return m_value;
			}

			/**
			 * @brief Moves it with what it is counted from: its speed does not change.
			 * @param change How far.
			 */
			void
			shift (precision_t change) noexcept
			{
				m_value += change;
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

		private:

			precision_t m_value{0};
			precision_t m_speed{0};
	};

	/**
	 * @brief How fast something goes to where it is asked to be. By default at once.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct FollowPace final
	{
		/** @brief How long it takes to cover 63 % of a jump, in seconds (a time constant). 0: at once. */
		precision_t lag{0};
		/** @brief The most it goes, per second. 0: no limit. */
		precision_t fastest{0};
	};

	/**
	 * @brief Returns whether a pace can be followed: finite, not negative.
	 * @param pace The pace.
	 * @return bool
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	bool
	isValid (const FollowPace< precision_t > & pace) noexcept
	{
		return std::isfinite(pace.lag) && std::isfinite(pace.fastest) && pace.lag >= precision_t{0} && pace.fastest >= precision_t{0};
	}

	/**
	 * @brief Returns which share of the way that is left is covered in a time.
	 * @note The lag is the exact solution over the time elapsed: the same way whatever the frame rate.
	 * @param way How long the way is, not negative. In the unit of the pace.
	 * @param pace The pace, valid.
	 * @param seconds The time elapsed. Not negative; 0 covers nothing, unless the pace is at once.
	 * @return precision_t 0 to 1; exactly 1 when it is there.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	precision_t
	shareCovered (precision_t way, const FollowPace< precision_t > & pace, precision_t seconds) noexcept
	{
		constexpr precision_t One{1};

		const auto share = pace.lag > precision_t{0} ? One - Math::exponential(-seconds / pace.lag) : One;
		const auto most = pace.fastest * seconds;

		return pace.fastest > precision_t{0} && way * share > most ? most / way : share;
	}

	/**
	 * @brief Where a weight goes, and in how long.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct Fade final
	{
		precision_t weight{1};
		/** @brief How long it takes. Not over 0: at once. */
		precision_t seconds{0};
	};

	/**
	 * @brief A weight that goes to another one over a time, leaving and arriving slowly.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class EasedWeight final
	{
		public:

			/**
			 * @brief Constructs a weight that is there already.
			 * @param weight The weight. Default 1.
			 */
			explicit
			EasedWeight (precision_t weight = precision_t{1}) noexcept
				: m_from{weight},
				m_goal{weight}
			{

			}

			/**
			 * @brief Sends it to another weight, from where it is.
			 * @param fade Where, and in how long. Asked again on the way, it changes nothing.
			 */
			void
			goTo (const Fade< precision_t > & fade) noexcept
			{
				const auto [weight, seconds] = fade;

				if ( !(seconds > precision_t{0}) )
				{
					m_from = weight;
					m_goal = weight;
					m_progress = precision_t{1};

					return;
				}

				if ( weight == m_goal )
				{
					return;
				}

				m_from = this->value();
				m_goal = weight;
				m_progress = precision_t{0};
				m_duration = seconds;
			}

			/**
			 * @brief Moves it on.
			 * @param seconds The time elapsed.
			 */
			void
			advance (precision_t seconds) noexcept
			{
				if ( m_progress < precision_t{1} )
				{
					m_progress = std::min(m_progress + (seconds / m_duration), precision_t{1});
				}
			}

			/**
			 * @brief Returns where it is.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			value () const noexcept
			{
				if ( m_progress >= precision_t{1} )
				{
					return m_goal;
				}

				return m_from + ((m_goal - m_from) * m_progress * m_progress * (precision_t{3} - (precision_t{2} * m_progress)));
			}

			/**
			 * @brief Returns where it goes.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			goal () const noexcept
			{
				return m_goal;
			}

		private:

			precision_t m_from{1};
			precision_t m_goal{1};
			precision_t m_progress{1};
			precision_t m_duration{1};
	};
}
