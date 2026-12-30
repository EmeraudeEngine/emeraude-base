/*
 * src/Math/Joints/Fixed.hpp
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
#include "HeldPoint.hpp"
#include "HeldTurn.hpp"
#include "Load.hpp"
#include "Placement.hpp"
#include "Softness.hpp"
#include "TurnAboutPoint.hpp"

namespace EmEn::Base::Math::Joints
{
	/**
	 * @brief Two bodies that make one: neither moves in relation to the other.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class Fixed final
	{
		public:

			/**
			 * @brief Begins a step.
			 * @param start Where the joint is.
			 */
			void
			begin (const Start< precision_t > & start) noexcept
			{
				m_start = start;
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
				m_turn.warmStart(bodyA, bodyB);
				m_point.warmStart(bodyA, bodyB, placementOf(m_start, bodyA, bodyB));
			}

			/**
			 * @brief Holds the bodies.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @param subStep The time it is solved over.
			 */
			template< MovingBody body_t >
			void
			solve (body_t & bodyA, body_t & bodyB, const SubStep< precision_t > & subStep) noexcept
			{
				const auto placement = placementOf(m_start, bodyA, bodyB);
				const TurnAboutPoint< precision_t > turn{placement, bodyA, bodyB};

				m_point.take(turn.pointImpulse(m_turn.solve(bodyA, bodyB, turn, placement, {}, subStep.firmness())));
				m_point.solve(bodyA, bodyB, placement, turn.pointMasses(), subStep.firmness());
			}

			/**
			 * @brief Returns what the joint gave in the last sub-step.
			 * @return Load< precision_t >
			 */
			[[nodiscard]]
			Load< precision_t >
			load () const noexcept
			{
				return {.impulse = std::sqrt(m_point.squaredImpulse()), .turn = std::sqrt(m_turn.squaredImpulse())};
			}

		private:

			Start< precision_t > m_start{};
			HeldPoint< precision_t > m_point{};
			HeldTurn< precision_t > m_turn{};
	};
}
