/*
 * src/Math/Joints/Answers.hpp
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
#include "Math/RigidBody.hpp"
#include "Math/Vector.hpp"
#include "Placement.hpp"

namespace EmEn::Base::Math::Joints
{
	/**
	 * @brief How two bodies answer an impulse one receives and the other gives, nothing held.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct Answers final
	{
		/** @brief The turn of B in relation to A for a unit angular impulse. */
		Matrix< 3, precision_t > turn{};
		/** @brief The velocity of the point of B in relation to the one of A for a unit impulse there. */
		Matrix< 3, precision_t > point{};
		/** @brief The velocity of the point for a unit angular impulse, its sign changed. Transposed: the turn for a unit impulse at the point, its sign changed. */
		Matrix< 3, precision_t > crossed{};
	};

	/**
	 * @brief Returns the masses, or the inertias, that give an answer.
	 * @param answer How the bodies answer.
	 * @return Matrix< 3, precision_t > Zero when nothing can move.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	Matrix< 3, precision_t >
	massesOf (const Matrix< 3, precision_t > & answer) noexcept
	{
		return answer.tryInverse().value_or(Matrix< 3, precision_t >{0, 0, 0, 0, 0, 0, 0, 0, 0});
	}

	/**
	 * @brief Returns a transposed copy.
	 * @param matrix The matrix.
	 * @return Matrix< 3, precision_t >
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	Matrix< 3, precision_t >
	transposed (Matrix< 3, precision_t > matrix) noexcept
	{
		matrix.transpose();

		return matrix;
	}

	/**
	 * @brief Returns how two bodies answer at a point.
	 * @param leverA From the centre of mass of A to the point.
	 * @param leverB From the centre of mass of B to the point.
	 * @param bodyA The body A.
	 * @param bodyB The body B.
	 * @return Answers< precision_t >
	 */
	template< typename precision_t, MovingBody body_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	Answers< precision_t >
	answersOf (const Vector< 3, precision_t > & leverA, const Vector< 3, precision_t > & leverB, const body_t & bodyA, const body_t & bodyB) noexcept
	{
		const auto inverseMass = bodyA.inverseMass + bodyB.inverseMass;
		const Matrix< 3, precision_t > translation{
			inverseMass, 0, 0,
			0, inverseMass, 0,
			0, 0, inverseMass
		};
		const auto skewA = RigidBody::skewSymmetric(leverA);
		const auto skewB = RigidBody::skewSymmetric(leverB);
		const auto crossedA = skewA * bodyA.inverseInertia;
		const auto crossedB = skewB * bodyB.inverseInertia;

		return {
			.turn = bodyA.inverseInertia + bodyB.inverseInertia,
			.point = translation - (crossedA * skewA) - (crossedB * skewB),
			.crossed = crossedA + crossedB
		};
	}
}
