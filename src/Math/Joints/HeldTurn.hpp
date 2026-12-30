/*
 * src/Math/Joints/HeldTurn.hpp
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
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"
#include "Placement.hpp"
#include "Softness.hpp"

namespace EmEn::Base::Math::Joints
{
	/**
	 * @brief The ways a body turns in relation to another, nothing else held.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class FreeTurn final
	{
		public:

			/**
			 * @brief Constructs the turn of two bodies.
			 * @param masses Their effective inertias.
			 */
			explicit
			FreeTurn (const Matrix< 3, precision_t > & masses) noexcept
				: m_masses{masses}
			{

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
			 * @brief Returns how fast B turns in relation to A.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @return Vector< 3, precision_t >
			 */
			template< MovingBody body_t >
			[[nodiscard]]
			static
			Vector< 3, precision_t >
			speed (const body_t & bodyA, const body_t & bodyB) noexcept
			{
				return bodyB.angularVelocity - bodyA.angularVelocity;
			}

			/**
			 * @brief Gives an angular impulse to B, and takes it from A.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @param turn The angular impulse, in the world.
			 */
			template< MovingBody body_t >
			static
			void
			apply (body_t & bodyA, body_t & bodyB, const Vector< 3, precision_t > & turn) noexcept
			{
				bodyA.angularVelocity -= bodyA.inverseInertia * turn;
				bodyB.angularVelocity += bodyB.inverseInertia * turn;
			}

		private:

			Matrix< 3, precision_t > m_masses;
	};

	/**
	 * @brief The orientation of a body held on the one of another: firmly, by a spring, or by friction alone.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class HeldTurn final
	{
		public:

			/**
			 * @brief Applies again the angular impulse of the last time.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 */
			template< MovingBody body_t >
			void
			warmStart (body_t & bodyA, body_t & bodyB) const noexcept
			{
				FreeTurn< precision_t >::apply(bodyA, bodyB, m_impulse);
			}

			/**
			 * @brief Holds the orientation.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @param turn How they turn in relation to one another: TurnAboutPoint, or FreeTurn.
			 * @param placement Where the joint is.
			 * @param rest How B is turned in the axes of the joint on A, where it is held.
			 * @param softness How firmly.
			 * @return Vector< 3, precision_t > The angular impulse it gave.
			 */
			template< MovingBody body_t, typename turn_t >
			Vector< 3, precision_t >
			solve (body_t & bodyA, body_t & bodyB, const turn_t & turn, const Placement< precision_t > & placement, const Quaternion< precision_t > & rest, const Softness< precision_t > & softness) noexcept
			{
				/* NOTE: Both signs of a quaternion are the same orientation: the one that is less than half a turn away. */
				auto away = placement.b.frame * (placement.a.frame * rest).conjugated();

				if ( away.real() < precision_t{0} )
				{
					away = -away;
				}

				const auto impulse = ((turn.masses() * (turn.speed(bodyA, bodyB) + (away.getScaledAxis() * softness.biasRate))) * -softness.massScale) - (m_impulse * softness.impulseScale);

				m_impulse += impulse;

				turn.apply(bodyA, bodyB, impulse);

				return impulse;
			}

			/**
			 * @brief Slows the rotation of a body in relation to the other, by a bounded angular impulse.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @param turn How they turn in relation to one another, as for solve().
			 * @param most The largest accumulated angular impulse. Not negative.
			 * @return Vector< 3, precision_t > The angular impulse it gave.
			 */
			template< MovingBody body_t, typename turn_t >
			Vector< 3, precision_t >
			rub (body_t & bodyA, body_t & bodyB, const turn_t & turn, precision_t most) noexcept
			{
				auto wanted = m_impulse - (turn.masses() * turn.speed(bodyA, bodyB));

				if ( const auto squared = wanted.lengthSquared(); squared > most * most )
				{
					wanted *= most / std::sqrt(squared);
				}

				const auto impulse = wanted - m_impulse;

				m_impulse = wanted;

				turn.apply(bodyA, bodyB, impulse);

				return impulse;
			}

			/**
			 * @brief Counts an angular impulse something else that acts on the joint gave, to keep the orientation held.
			 * @param impulse The angular impulse.
			 */
			void
			take (const Vector< 3, precision_t > & impulse) noexcept
			{
				m_impulse += impulse;
			}

			/**
			 * @brief Returns the square of the angular impulse.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			squaredImpulse () const noexcept
			{
				return m_impulse.lengthSquared();
			}

		private:

			Vector< 3, precision_t > m_impulse{};
	};
}
