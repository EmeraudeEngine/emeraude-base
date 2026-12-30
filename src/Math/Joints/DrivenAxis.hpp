/*
 * src/Math/Joints/DrivenAxis.hpp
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

/* Local inclusions for usages. */
#include "AxisSettings.hpp"
#include "Placement.hpp"
#include "Row.hpp"
#include "Softness.hpp"

namespace EmEn::Base::Math::Joints
{
	/**
	 * @brief The one way a joint lets its bodies move, with what acts on it: a spring, a motor or the friction, the limits.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class DrivenAxis final
	{
		public:

			using Settings = AxisSettings< precision_t >;

			/** @brief The fastest the axis is brought back within its limits, in radians or metres per second: that of a contact. */
			static constexpr precision_t ReturnSpeed{3};

			/** @brief A motor slows down in this last share of a second before its goal. */
			static constexpr precision_t SlowingSeconds{static_cast< precision_t >(0.2)};

			/** @brief Where the axis is, and the way the bodies move along it without disturbing what the joint holds. */
			struct Present final
			{
				Row< precision_t > row{};
				/** @brief Radians, or metres. */
				precision_t value{0};
			};

			/**
			 * @brief Applies again the impulse of the last time.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @param row The way the bodies move along the axis.
			 */
			template< MovingBody body_t >
			void
			warmStart (body_t & bodyA, body_t & bodyB, const Row< precision_t > & row) const noexcept
			{
				row.apply(bodyA, bodyB, m_spring + m_drive + m_least - m_most);
			}

			/**
			 * @brief Makes the spring, the motor or the friction, then the limits, act on the bodies.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @param present Where the axis is.
			 * @param settings What acts on it. Without fault: faultOf().
			 * @param subStep The time it is solved over.
			 * @return precision_t The impulse it gave along the row, all together.
			 */
			template< MovingBody body_t >
			precision_t
			solve (body_t & bodyA, body_t & bodyB, const Present & present, const Settings & settings, const SubStep< precision_t > & subStep) noexcept
			{
				const auto & row = present.row;
				const auto mass = row.mass(bodyA, bodyB);
				const auto given = m_spring + m_drive + m_least - m_most;

				if ( !(mass > precision_t{0}) )
				{
					return precision_t{0};
				}

				/* NOTE: The spring in both passes: the relaxation alone would undo its damping. */
				if ( settings.spring.spring.frequency > precision_t{0} )
				{
					const auto softness = softnessOf(settings.spring.spring, subStep.seconds);
					const auto wanted = row.speed(bodyA, bodyB) + ((present.value - settings.spring.rest) * softness.biasRate);
					const auto impulse = (-mass * softness.massScale * wanted) - (softness.impulseScale * m_spring);

					m_spring += impulse;

					row.apply(bodyA, bodyB, impulse);
				}
				else
				{
					m_spring = precision_t{0};
				}

				const auto isDriven = settings.motor.force > precision_t{0};

				if ( const auto most = (isDriven ? settings.motor.force : settings.friction) * subStep.seconds; most > precision_t{0} )
				{
					const auto target = isDriven ? DrivenAxis::speedOf(settings.motor, present.value) : precision_t{0};
					const auto before = m_drive;

					m_drive = std::clamp(before - (mass * (row.speed(bodyA, bodyB) - target)), -most, most);

					row.apply(bodyA, bodyB, m_drive - before);
				}
				else
				{
					m_drive = precision_t{0};
				}

				if ( settings.limits.has_value() )
				{
					const Way way{.mass = mass, .subStep = subStep};

					DrivenAxis::push(m_least, {.room = present.value - settings.limits->least, .speed = row.speed(bodyA, bodyB)}, way, [&] (precision_t impulse) {
						row.apply(bodyA, bodyB, impulse);
					});
					DrivenAxis::push(m_most, {.room = settings.limits->most - present.value, .speed = -row.speed(bodyA, bodyB)}, way, [&] (precision_t impulse) {
						row.apply(bodyA, bodyB, -impulse);
					});
				}
				else
				{
					m_least = precision_t{0};
					m_most = precision_t{0};
				}

				return m_spring + m_drive + m_least - m_most - given;
			}

			/**
			 * @brief Returns the impulse of the limits: above 0 when the least one pushes.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			limitImpulse () const noexcept
			{
				return m_least - m_most;
			}

			/**
			 * @brief Returns the impulse of the motor, or of the friction.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			driveImpulse () const noexcept
			{
				return m_drive;
			}

		private:

			/** @brief What the two limits share. */
			struct Way final
			{
				precision_t mass{0};
				SubStep< precision_t > subStep{};
			};

			/** @brief Where the axis is from one of its limits. */
			struct Margin final
			{
				/** @brief How far the limit is. Under 0: it is passed. */
				precision_t room{0};
				/** @brief How fast the axis goes away from it. */
				precision_t speed{0};
			};

			/**
			 * @brief Returns the speed a motor asks for.
			 * @param motor The motor.
			 * @param value Where the axis is.
			 * @return precision_t
			 */
			[[nodiscard]]
			static
			precision_t
			speedOf (const AxisMotor< precision_t > & motor, precision_t value) noexcept
			{
				if ( !motor.goal.has_value() )
				{
					return motor.speed;
				}

				const auto fastest = std::abs(motor.speed);

				return std::clamp((*motor.goal - value) / SlowingSeconds, -fastest, fastest);
			}

			/**
			 * @brief Pushes the axis back from a limit. It never pulls.
			 * @param accumulated The impulse of this limit, changed.
			 * @param margin Where the axis is from this limit.
			 * @param way What the two limits share.
			 * @param apply Applies an impulse that goes away from the limit.
			 */
			template< typename apply_t >
			static
			void
			push (precision_t & accumulated, const Margin & margin, const Way & way, const apply_t & apply) noexcept
			{
				Softness< precision_t > softness{};
				precision_t bias{0};

				if ( margin.room > precision_t{0} )
				{
					/* NOTE: Not there yet: it may go as far as the limit in this sub-step, no further. */
					bias = margin.room / way.subStep.seconds;
				}
				else if ( way.subStep.isCorrecting )
				{
					softness = way.subStep.held;
					bias = std::max(margin.room * softness.biasRate, -ReturnSpeed);
				}

				const auto before = accumulated;

				accumulated = std::max(before - (way.mass * softness.massScale * (margin.speed + bias)) - (softness.impulseScale * before), precision_t{0});

				apply(accumulated - before);
			}

			precision_t m_spring{0};
			precision_t m_drive{0};
			precision_t m_least{0};
			precision_t m_most{0};
	};
}
