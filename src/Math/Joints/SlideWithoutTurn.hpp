/*
 * src/Math/Joints/SlideWithoutTurn.hpp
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
#include <type_traits>

/* Local inclusions for usages. */
#include "Answers.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"
#include "Placement.hpp"
#include "Row.hpp"

namespace EmEn::Base::Math::Joints
{
	/**
	 * @brief The ways a point of a body slides in relation to another body once neither turns in relation to the other.
	 *
	 * An impulse given here takes with it the angular impulse that keeps the orientation held: a lift whose motor pushes it 2 m away from its middle goes up level.
	 *
	 * @note The counterpart of TurnAboutPoint.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class SlideWithoutTurn final
	{
		public:

			/**
			 * @brief Constructs the slide of two bodies.
			 * @param placement Where the joint is.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 */
			template< MovingBody body_t >
			SlideWithoutTurn (const Placement< precision_t > & placement, const body_t & bodyA, const body_t & bodyB) noexcept
				/* NOTE: The point of B, on both: A carries the line it slides along. */
				: m_leverA{placement.a.lever + placement.gap},
				m_leverB{placement.b.lever}
			{
				const auto answers = answersOf(m_leverA, m_leverB, bodyA, bodyB);

				m_turnMasses = massesOf(answers.turn);
				m_share = m_turnMasses * transposed(answers.crossed);
				m_masses = massesOf(answers.point - (answers.crossed * m_share));
			}

			/**
			 * @brief Returns the effective inertias of a turn of B in relation to A, nothing held.
			 * @return const Matrix< 3, precision_t > &
			 */
			[[nodiscard]]
			const Matrix< 3, precision_t > &
			turnMasses () const noexcept
			{
				return m_turnMasses;
			}

			/**
			 * @brief Returns the angular impulse an impulse at the point takes with it.
			 * @param impulse The impulse, in the world.
			 * @return Vector< 3, precision_t >
			 */
			[[nodiscard]]
			Vector< 3, precision_t >
			turnImpulse (const Vector< 3, precision_t > & impulse) const noexcept
			{
				return m_share * impulse;
			}

			/**
			 * @brief Returns the impulse that makes B slide along an axis and nowhere else.
			 * @param axis The axis, in the world, of unit length.
			 * @return Vector< 3, precision_t > 1 along the axis, and what it takes across it. Null when nothing can slide.
			 */
			[[nodiscard]]
			Vector< 3, precision_t >
			impulseAlone (const Vector< 3, precision_t > & axis) const noexcept
			{
				const auto impulse = m_masses * axis;
				const auto mass = Vector< 3, precision_t >::dotProduct(impulse, axis);

				return mass > precision_t{0} ? impulse / mass : Vector< 3, precision_t >{};
			}

			/**
			 * @brief Returns the row of an impulse, with what it takes with it.
			 * @param impulse The impulse, in the world.
			 * @return Row< precision_t >
			 */
			[[nodiscard]]
			Row< precision_t >
			rowOf (const Vector< 3, precision_t > & impulse) const noexcept
			{
				const auto turn = this->turnImpulse(impulse);

				return {
					.along = impulse,
					.turnA = turn + Vector< 3, precision_t >::crossProduct(m_leverA, impulse),
					.turnB = turn + Vector< 3, precision_t >::crossProduct(m_leverB, impulse)
				};
			}

		private:

			Vector< 3, precision_t > m_leverA{};
			Vector< 3, precision_t > m_leverB{};
			Matrix< 3, precision_t > m_turnMasses{};
			/** @brief The angular impulse for a unit impulse at the point. */
			Matrix< 3, precision_t > m_share{};
			Matrix< 3, precision_t > m_masses{};
	};
}
