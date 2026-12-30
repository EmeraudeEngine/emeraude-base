/*
 * src/Math/Joints/Hinge.hpp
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
#include "CountedAngle.hpp"
#include "DrivenAxis.hpp"
#include "HeldPoint.hpp"
#include "Load.hpp"
#include "Math/Vector.hpp"
#include "Placement.hpp"
#include "Row.hpp"
#include "Softness.hpp"
#include "TurnAboutPoint.hpp"

namespace EmEn::Base::Math::Joints
{
	/**
	 * @brief A body that turns about an axis of another one: a door, a wheel, a lever.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class Hinge final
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
				m_angle.read({.a = start.a, .b = start.b, .gap = start.gap});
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

				m_axis.warmStart(bodyA, bodyB, Row< precision_t >::about(placement.axisOfA()));
				m_direction.warmStart(bodyA, bodyB, Hinge::directionOf(placement));
				m_point.warmStart(bodyA, bodyB, placement);
			}

			/**
			 * @brief Holds the bodies, and makes what acts on the axis turn them.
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
				const TurnAboutPoint< precision_t > turn{placement, bodyA, bodyB};
				auto direction = Hinge::directionOf(placement);

				/* NOTE: What holds the bodies goes last: of what cannot all be satisfied, that is what is kept. */
				{
					const auto alone = turn.turnAlone(placement.axisOfA());
					const auto row = turn.rowOf(alone);
					const auto given = m_axis.solve(bodyA, bodyB, {.row = row, .value = m_angle.read(placement)}, settings, subStep);

					m_direction.take({
						.first = given * Vector< 3, precision_t >::dotProduct(alone, direction.first.turnB),
						.second = given * Vector< 3, precision_t >::dotProduct(alone, direction.second.turnB)
					});
					m_point.take(row.along * given);
				}

				{
					direction.first = turn.rowOf(direction.first.turnB);
					direction.second = turn.rowOf(direction.second.turnB);

					const auto given = m_direction.solve(bodyA, bodyB, direction, subStep.firmness());

					m_point.take((direction.first.along * given.first) + (direction.second.along * given.second));
				}

				m_point.solve(bodyA, bodyB, placement, turn.pointMasses(), subStep.firmness());
			}

			/**
			 * @brief Returns the angle B turned of from where the joint was made, whole turns counted.
			 * @return precision_t In radians, by the right-hand rule about the axis.
			 */
			[[nodiscard]]
			precision_t
			value () const noexcept
			{
				return m_angle.value();
			}

			/**
			 * @brief Returns the angular impulse of the motor, or of the friction, in the last sub-step.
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

				return {.impulse = std::sqrt(m_point.squaredImpulse()), .turn = std::sqrt(m_direction.squaredImpulse() + (limit * limit))};
			}

		private:

			/**
			 * @brief Returns the two ways the axis of B may not leave the one of A.
			 * @param placement Where the joint is.
			 * @return HeldRows< precision_t >::Rows
			 */
			[[nodiscard]]
			static
			typename HeldRows< precision_t >::Rows
			directionOf (const Placement< precision_t > & placement) noexcept
			{
				using Vec3 = Vector< 3, precision_t >;

				const auto across = placement.axisOfA(Y);
				const auto upward = placement.axisOfA(Z);
				const auto lean = Vec3::crossProduct(placement.axisOfA(), placement.axisOfB());

				return {
					.first = Row< precision_t >::about(across),
					.second = Row< precision_t >::about(upward),
					.firstError = Vec3::dotProduct(lean, across),
					.secondError = Vec3::dotProduct(lean, upward)
				};
			}

			Start< precision_t > m_start{};
			CountedAngle< precision_t > m_angle{};
			DrivenAxis< precision_t > m_axis{};
			HeldRows< precision_t > m_direction{};
			HeldPoint< precision_t > m_point{};
	};
}
