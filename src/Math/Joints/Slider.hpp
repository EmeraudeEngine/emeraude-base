/*
 * src/Math/Joints/Slider.hpp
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
#include <type_traits>

/* Local inclusions for usages. */
#include "AxisSettings.hpp"
#include "DrivenAxis.hpp"
#include "HeldTurn.hpp"
#include "Load.hpp"
#include "Math/Vector.hpp"
#include "Placement.hpp"
#include "Row.hpp"
#include "SlideWithoutTurn.hpp"
#include "Softness.hpp"

namespace EmEn::Base::Math::Joints
{
	/**
	 * @brief A body that slides along an axis of another one without turning: a lift, a sliding door, a drawer.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class Slider final
	{
		public:

			using Settings = AxisSettings< precision_t >;

			/**
			 * @brief Begins a step.
			 * @param start Where the joint is.
			 */
			void
			begin (const Start< precision_t > & start) noexcept
			{
				m_start = start;
				m_value = Slider::valueOf({.a = start.a, .b = start.b, .gap = start.gap});
			}

			/**
			 * @brief Applies again the impulses of the last time.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 */
			template< MovingBody body_t >
			void
			warmStart (body_t & bodyA, body_t & bodyB) const noexcept
			{
				const auto placement = placementOf(m_start, bodyA, bodyB);

				m_axis.warmStart(bodyA, bodyB, Row< precision_t >::slidingAlong(placement, placement.axisOfA()));
				m_turn.warmStart(bodyA, bodyB);
				m_line.warmStart(bodyA, bodyB, Slider::lineOf(placement));
			}

			/**
			 * @brief Holds the bodies, and makes what acts on the axis slide them.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @param settings What acts on the axis. Without fault: faultOf().
			 * @param subStep The time it is solved over.
			 */
			template< MovingBody body_t >
			void
			solve (body_t & bodyA, body_t & bodyB, const Settings & settings, const SubStep< precision_t > & subStep) noexcept
			{
				const auto placement = placementOf(m_start, bodyA, bodyB);

				m_value = Slider::valueOf(placement);

				const SlideWithoutTurn< precision_t > slide{placement, bodyA, bodyB};
				const auto line = Slider::lineOf(placement);

				/* NOTE: What holds the bodies goes last: of what cannot all be satisfied, that is what is kept. */
				{
					const auto alone = slide.impulseAlone(placement.axisOfA());
					const auto given = m_axis.solve(bodyA, bodyB, {.row = slide.rowOf(alone), .value = m_value}, settings, subStep);

					m_turn.take(slide.turnImpulse(alone) * given);
					m_line.take({
						.first = given * Vector< 3, precision_t >::dotProduct(alone, line.first.along),
						.second = given * Vector< 3, precision_t >::dotProduct(alone, line.second.along)
					});
				}

				m_turn.solve(bodyA, bodyB, FreeTurn< precision_t >{slide.turnMasses()}, placement, {}, subStep.firmness());
				m_line.solve(bodyA, bodyB, line, subStep.firmness());
			}

			/**
			 * @brief Returns how far B slid from where the joint was made.
			 * @return precision_t In metres, along the axis.
			 */
			[[nodiscard]]
			precision_t
			value () const noexcept
			{
				return m_value;
			}

			/**
			 * @brief Returns the impulse of the motor, or of the friction, in the last sub-step.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			driveImpulse () const noexcept
			{
				return m_axis.driveImpulse();
			}

			/**
			 * @brief Returns what the joint gave in the last sub-step, its limits included.
			 * @return Load< precision_t >
			 */
			[[nodiscard]]
			Load< precision_t >
			load () const noexcept
			{
				const auto limit = m_axis.limitImpulse();

				return {.impulse = std::sqrt(m_line.squaredImpulse() + (limit * limit)), .turn = std::sqrt(m_turn.squaredImpulse())};
			}

		private:

			[[nodiscard]]
			static
			precision_t
			valueOf (const Placement< precision_t > & placement) noexcept
			{
				return Vector< 3, precision_t >::dotProduct(placement.gap, placement.axisOfA());
			}

			/**
			 * @brief Returns the two ways the point of B may not leave the line.
			 * @param placement Where the joint is.
			 * @return HeldRows< precision_t >::Rows
			 */
			[[nodiscard]]
			static
			typename HeldRows< precision_t >::Rows
			lineOf (const Placement< precision_t > & placement) noexcept
			{
				using Vec3 = Vector< 3, precision_t >;

				const auto across = placement.axisOfA(Y);
				const auto upward = placement.axisOfA(Z);

				return {
					.first = Row< precision_t >::slidingAlong(placement, across),
					.second = Row< precision_t >::slidingAlong(placement, upward),
					.firstError = Vec3::dotProduct(placement.gap, across),
					.secondError = Vec3::dotProduct(placement.gap, upward)
				};
			}

			Start< precision_t > m_start{};
			precision_t m_value{0};
			DrivenAxis< precision_t > m_axis{};
			HeldTurn< precision_t > m_turn{};
			HeldRows< precision_t > m_line{};
	};
}
