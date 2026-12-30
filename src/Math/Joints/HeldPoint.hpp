/*
 * src/Math/Joints/HeldPoint.hpp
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
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"
#include "Placement.hpp"
#include "Softness.hpp"

namespace EmEn::Base::Math::Joints
{
	/**
	 * @brief A point of a body held on a point of another one. They turn freely about it.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class HeldPoint final
	{
		public:

			/**
			 * @brief Applies again the impulse of the last time.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @param placement Where the joint is.
			 */
			template< MovingBody body_t >
			void
			warmStart (body_t & bodyA, body_t & bodyB, const Placement< precision_t > & placement) const noexcept
			{
				HeldPoint::apply(bodyA, bodyB, placement, m_impulse);
			}

			/**
			 * @brief Holds the point.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @param placement Where the joint is.
			 * @param masses Their effective masses at the point: massesOf().
			 * @param softness How firmly.
			 */
			template< MovingBody body_t >
			void
			solve (body_t & bodyA, body_t & bodyB, const Placement< precision_t > & placement, const Matrix< 3, precision_t > & masses, const Softness< precision_t > & softness) noexcept
			{
				const auto speed = (bodyB.linearVelocity + Vec3::crossProduct(bodyB.angularVelocity, placement.b.lever)) - (bodyA.linearVelocity + Vec3::crossProduct(bodyA.angularVelocity, placement.a.lever));
				const auto impulse = ((masses * (speed + (placement.gap * softness.biasRate))) * -softness.massScale) - (m_impulse * softness.impulseScale);

				m_impulse += impulse;

				HeldPoint::apply(bodyA, bodyB, placement, impulse);
			}

			/**
			 * @brief Counts an impulse something else that acts on the joint gave at the point, to keep it held.
			 * @param impulse The impulse.
			 */
			void
			take (const Vector< 3, precision_t > & impulse) noexcept
			{
				m_impulse += impulse;
			}

			/**
			 * @brief Returns the square of the impulse that holds the point.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			squaredImpulse () const noexcept
			{
				return m_impulse.lengthSquared();
			}

		private:

			using Vec3 = Vector< 3, precision_t >;

			template< MovingBody body_t >
			static
			void
			apply (body_t & bodyA, body_t & bodyB, const Placement< precision_t > & placement, const Vec3 & impulse) noexcept
			{
				bodyA.linearVelocity -= impulse * bodyA.inverseMass;
				bodyA.angularVelocity -= bodyA.inverseInertia * Vec3::crossProduct(placement.a.lever, impulse);
				bodyB.linearVelocity += impulse * bodyB.inverseMass;
				bodyB.angularVelocity += bodyB.inverseInertia * Vec3::crossProduct(placement.b.lever, impulse);
			}

			/** @brief On B, in the world. */
			Vec3 m_impulse{};
	};
}
