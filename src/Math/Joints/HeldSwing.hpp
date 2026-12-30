/*
 * src/Math/Joints/HeldSwing.hpp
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
#include <type_traits>

/* Local inclusions for usages. */
#include "Math/Base.hpp"
#include "Math/Vector.hpp"
#include "Placement.hpp"
#include "Row.hpp"
#include "Softness.hpp"
#include "TurnAboutPoint.hpp"

namespace EmEn::Base::Math::Joints
{
	/**
	 * @brief How far the axis of a joint on B leans from the one on A: the two directions make a cone.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct Swing final
	{
		/** @brief What B turned about to lean, in the world. Null when it does not lean, or when it leans the other way round. */
		Vector< 3, precision_t > about{};
		/** @brief The angle, 0 to Pi. */
		precision_t angle{0};
	};

	/**
	 * @brief Returns how far B leans from A.
	 * @param placement Where the joint is.
	 * @return Swing< precision_t >
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	Swing< precision_t >
	swingOf (const Placement< precision_t > & placement) noexcept
	{
		using Vec3 = Vector< 3, precision_t >;

		const auto axisA = placement.axisOfA();
		const auto axisB = placement.axisOfB();
		const auto normal = Vec3::crossProduct(axisA, axisB);
		const auto sine = normal.length();
		const auto angle = arcTangent2(sine, Vec3::dotProduct(axisA, axisB));

		return {.about = sine > static_cast< precision_t >(1e-6) ? normal / sine : Vec3{}, .angle = angle};
	}

	/**
	 * @brief Keeps B from leaning too far from A.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class HeldSwing final
	{
		public:

			/**
			 * @brief Applies again the angular impulse of the last time.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @param placement Where the joint is.
			 */
			template< MovingBody body_t >
			void
			warmStart (body_t & bodyA, body_t & bodyB, const Placement< precision_t > & placement) const noexcept
			{
				if ( m_impulse > precision_t{0} )
				{
					Row< precision_t >::about(swingOf(placement).about).apply(bodyA, bodyB, -m_impulse);
				}
			}

			/**
			 * @brief Pushes B back within the cone.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @param turn How they turn once their point is held.
			 * @param placement Where the joint is.
			 * @param most The angle of the cone, from its axis to its side. 0 to Pi.
			 * @param subStep The time it is solved over.
			 * @return Vector< 3, precision_t > The angular impulse it gave.
			 */
			template< MovingBody body_t >
			Vector< 3, precision_t >
			solve (body_t & bodyA, body_t & bodyB, const TurnAboutPoint< precision_t > & turn, const Placement< precision_t > & placement, precision_t most, const SubStep< precision_t > & subStep) noexcept
			{
				const auto swing = swingOf(placement);
				const auto row = turn.rowOf(swing.about);
				const auto mass = row.mass(bodyA, bodyB);

				if ( !(mass > precision_t{0}) )
				{
					m_impulse = precision_t{0};

					return {};
				}

				const auto room = most - swing.angle;
				const auto softness = room > precision_t{0} ? Softness< precision_t >{} : subStep.firmness();
				const auto bias = room > precision_t{0} ? room / subStep.seconds : std::max(room * softness.biasRate, -ReturnSpeed);
				const auto before = m_impulse;

				m_impulse = std::max(before + (mass * softness.massScale * (row.speed(bodyA, bodyB) - bias)) - (softness.impulseScale * before), precision_t{0});

				row.apply(bodyA, bodyB, before - m_impulse);

				return swing.about * (before - m_impulse);
			}

			/**
			 * @brief Returns the square of the angular impulse.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			squaredImpulse () const noexcept
			{
				return m_impulse * m_impulse;
			}

		private:

			/** @brief The fastest B is brought back within the cone, in radians per second. */
			static constexpr precision_t ReturnSpeed{3};

			/** @brief Not negative: it only pushes back. */
			precision_t m_impulse{0};
	};
}
