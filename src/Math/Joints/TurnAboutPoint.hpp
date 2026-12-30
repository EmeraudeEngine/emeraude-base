/*
 * src/Math/Joints/TurnAboutPoint.hpp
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
	 * @brief The ways a body turns in relation to another once a point of the one is held on a point of the other.
	 *
	 * An angular impulse given here takes with it the impulse at the point that keeps it held. Without it a spring, a motor or a limit moves each body about its own middle,
	 * and what holds the point then takes a part of it back: a door, four times as hard to turn about its hinge as about its middle, swings on its spring at half of the
	 * frequency asked for.
	 *
	 * @note The two are solved as one block: what the impulse disturbs is eliminated beforehand, not corrected afterwards.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class TurnAboutPoint final
	{
		public:

			/**
			 * @brief Constructs the turn of two bodies.
			 * @param placement Where the joint is.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 */
			template< MovingBody body_t >
			TurnAboutPoint (const Placement< precision_t > & placement, const body_t & bodyA, const body_t & bodyB) noexcept
				: m_leverA{placement.a.lever},
				m_leverB{placement.b.lever}
			{
				const auto answers = answersOf(m_leverA, m_leverB, bodyA, bodyB);

				m_pointMasses = massesOf(answers.point);
				m_share = m_pointMasses * answers.crossed;
				m_masses = massesOf(answers.turn - (transposed(answers.crossed) * m_share));
			}

			/**
			 * @brief Returns the effective masses at the point.
			 * @return const Matrix< 3, precision_t > &
			 */
			[[nodiscard]]
			const Matrix< 3, precision_t > &
			pointMasses () const noexcept
			{
				return m_pointMasses;
			}

			/**
			 * @brief Returns the effective inertias of the turn.
			 * @return const Matrix< 3, precision_t > &
			 */
			[[nodiscard]]
			const Matrix< 3, precision_t > &
			masses () const noexcept
			{
				return m_masses;
			}

			/**
			 * @brief Returns the impulse at the point an angular impulse takes with it.
			 * @param turn The angular impulse, in the world.
			 * @return Vector< 3, precision_t >
			 */
			[[nodiscard]]
			Vector< 3, precision_t >
			pointImpulse (const Vector< 3, precision_t > & turn) const noexcept
			{
				return m_share * turn;
			}

			/**
			 * @brief Returns the angular impulse that turns B about an axis and about nothing else.
			 * @param axis The axis, in the world, of unit length.
			 * @return Vector< 3, precision_t > 1 along the axis, and what it takes across it. Null when nothing can turn.
			 */
			[[nodiscard]]
			Vector< 3, precision_t >
			turnAlone (const Vector< 3, precision_t > & axis) const noexcept
			{
				const auto turn = m_masses * axis;
				const auto inertia = Vector< 3, precision_t >::dotProduct(turn, axis);

				return inertia > precision_t{0} ? turn / inertia : Vector< 3, precision_t >{};
			}

			/**
			 * @brief Returns the row of an angular impulse, with what it takes with it.
			 * @param turn The angular impulse, in the world.
			 * @return Row< precision_t >
			 */
			[[nodiscard]]
			Row< precision_t >
			rowOf (const Vector< 3, precision_t > & turn) const noexcept
			{
				const auto impulse = this->pointImpulse(turn);

				return {
					.along = impulse,
					.turnA = turn + Vector< 3, precision_t >::crossProduct(m_leverA, impulse),
					.turnB = turn + Vector< 3, precision_t >::crossProduct(m_leverB, impulse)
				};
			}

			/**
			 * @brief Returns how fast B turns in relation to A, once their point is held.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @return Vector< 3, precision_t >
			 */
			template< MovingBody body_t >
			[[nodiscard]]
			Vector< 3, precision_t >
			speed (const body_t & bodyA, const body_t & bodyB) const noexcept
			{
				using Vec3 = Vector< 3, precision_t >;

				const auto slip = (bodyB.linearVelocity + Vec3::crossProduct(bodyB.angularVelocity, m_leverB)) - (bodyA.linearVelocity + Vec3::crossProduct(bodyA.angularVelocity, m_leverA));

				return bodyB.angularVelocity - bodyA.angularVelocity + (transposed(m_share) * slip);
			}

			/**
			 * @brief Gives an angular impulse to B, and takes it from A, with what it takes with it.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @param turn The angular impulse, in the world.
			 */
			template< MovingBody body_t >
			void
			apply (body_t & bodyA, body_t & bodyB, const Vector< 3, precision_t > & turn) const noexcept
			{
				this->rowOf(turn).apply(bodyA, bodyB, precision_t{1});
			}

		private:

			Vector< 3, precision_t > m_leverA{};
			Vector< 3, precision_t > m_leverB{};
			Matrix< 3, precision_t > m_pointMasses{};
			/** @brief The impulse at the point for a unit angular impulse. */
			Matrix< 3, precision_t > m_share{};
			Matrix< 3, precision_t > m_masses{};
	};
}
