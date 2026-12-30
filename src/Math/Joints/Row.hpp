/*
 * src/Math/Joints/Row.hpp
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
#include <limits>
#include <type_traits>

/* Local inclusions for usages. */
#include "Math/Vector.hpp"
#include "Placement.hpp"
#include "Softness.hpp"

namespace EmEn::Base::Math::Joints
{
	/**
	 * @brief One way two bodies move in relation to each other: along a direction, about an axis, or both.
	 *
	 * An impulse along it pushes B one way and A the other: neither the momentum nor the angular momentum of the two changes.
	 *
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct Row final
	{
		/** @brief The direction B moves in, seen from A. Null for a rotation alone. */
		Vector< 3, precision_t > along{};
		/** @brief What a turn of each body counts for. */
		Vector< 3, precision_t > turnA{};
		Vector< 3, precision_t > turnB{};

		/**
		 * @brief Returns the row of a rotation about an axis.
		 * @param axis The axis, in the world.
		 * @return Row
		 */
		[[nodiscard]]
		static
		Row
		about (const Vector< 3, precision_t > & axis) noexcept
		{
			return {.along = {}, .turnA = axis, .turnB = axis};
		}

		/**
		 * @brief Returns the row of the point of B that moves along a direction carried by A.
		 * @param placement Where the joint is.
		 * @param direction The direction, in the world, of unit length.
		 * @return Row
		 */
		[[nodiscard]]
		static
		Row
		slidingAlong (const Placement< precision_t > & placement, const Vector< 3, precision_t > & direction) noexcept
		{
			using Vec3 = Vector< 3, precision_t >;

			/* NOTE: A turns the direction too: its lever goes to the point of B, not to its own. */
			return {
				.along = direction,
				.turnA = Vec3::crossProduct(placement.a.lever + placement.gap, direction),
				.turnB = Vec3::crossProduct(placement.b.lever, direction)
			};
		}

		/**
		 * @brief Returns how fast the bodies move along the row.
		 * @param bodyA The body A.
		 * @param bodyB The body B.
		 * @return precision_t
		 */
		template< MovingBody body_t >
		[[nodiscard]]
		precision_t
		speed (const body_t & bodyA, const body_t & bodyB) const noexcept
		{
			using Vec3 = Vector< 3, precision_t >;

			return Vec3::dotProduct(along, bodyB.linearVelocity - bodyA.linearVelocity) + Vec3::dotProduct(turnB, bodyB.angularVelocity) - Vec3::dotProduct(turnA, bodyA.angularVelocity);
		}

		/**
		 * @brief Returns how much a unit impulse along another row changes the speed along this one.
		 * @param other The other row. This one: the inverse of its effective mass.
		 * @param bodyA The body A.
		 * @param bodyB The body B.
		 * @return precision_t
		 */
		template< MovingBody body_t >
		[[nodiscard]]
		precision_t
		answerTo (const Row & other, const body_t & bodyA, const body_t & bodyB) const noexcept
		{
			using Vec3 = Vector< 3, precision_t >;

			return (Vec3::dotProduct(along, other.along) * (bodyA.inverseMass + bodyB.inverseMass)) +
				Vec3::dotProduct(turnA, bodyA.inverseInertia * other.turnA) +
				Vec3::dotProduct(turnB, bodyB.inverseInertia * other.turnB);
		}

		/**
		 * @brief Returns the effective mass along the row.
		 * @param bodyA The body A.
		 * @param bodyB The body B.
		 * @return precision_t 0 when nothing can move along it.
		 */
		template< MovingBody body_t >
		[[nodiscard]]
		precision_t
		mass (const body_t & bodyA, const body_t & bodyB) const noexcept
		{
			const auto inverse = this->answerTo(*this, bodyA, bodyB);

			return inverse > precision_t{0} ? precision_t{1} / inverse : precision_t{0};
		}

		/**
		 * @brief Applies an impulse along the row.
		 * @param bodyA The body A.
		 * @param bodyB The body B.
		 * @param impulse The impulse: above 0, B goes along the row and A the other way.
		 */
		template< MovingBody body_t >
		void
		apply (body_t & bodyA, body_t & bodyB, precision_t impulse) const noexcept
		{
			bodyA.linearVelocity -= along * (impulse * bodyA.inverseMass);
			bodyA.angularVelocity -= bodyA.inverseInertia * (turnA * impulse);
			bodyB.linearVelocity += along * (impulse * bodyB.inverseMass);
			bodyB.angularVelocity += bodyB.inverseInertia * (turnB * impulse);
		}
	};

	/**
	 * @brief Two rows held together: nothing moves along them.
	 * @note Solved as a block: one after the other, each would undo a part of what the other did.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class HeldRows final
	{
		public:

			/** @brief The two rows, and how far each one is from where it is held. */
			struct Rows final
			{
				Row< precision_t > first{};
				Row< precision_t > second{};
				precision_t firstError{0};
				precision_t secondError{0};
			};

			/** @brief An impulse along each of the two rows. */
			struct Impulses final
			{
				precision_t first{0};
				precision_t second{0};
			};

			/**
			 * @brief Applies again the impulses of the last time.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @param rows The two rows, as they are now.
			 */
			template< MovingBody body_t >
			void
			warmStart (body_t & bodyA, body_t & bodyB, const Rows & rows) const noexcept
			{
				rows.first.apply(bodyA, bodyB, m_first);
				rows.second.apply(bodyA, bodyB, m_second);
			}

			/**
			 * @brief Holds the two rows.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @param rows The two rows, as they are now.
			 * @param softness How firmly.
			 * @return Impulses What it gave.
			 */
			template< MovingBody body_t >
			Impulses
			solve (body_t & bodyA, body_t & bodyB, const Rows & rows, const Softness< precision_t > & softness) noexcept
			{
				const auto firstAnswer = rows.first.answerTo(rows.first, bodyA, bodyB);
				const auto crossed = rows.first.answerTo(rows.second, bodyA, bodyB);
				const auto secondAnswer = rows.second.answerTo(rows.second, bodyA, bodyB);
				const auto determinant = (firstAnswer * secondAnswer) - (crossed * crossed);

				/* NOTE: Neither body can move along the two: there is nothing to hold. */
				if ( !(determinant > std::numeric_limits< precision_t >::epsilon() * firstAnswer * secondAnswer) )
				{
					return {};
				}

				const auto first = rows.first.speed(bodyA, bodyB) + (rows.firstError * softness.biasRate);
				const auto second = rows.second.speed(bodyA, bodyB) + (rows.secondError * softness.biasRate);
				const auto scale = -softness.massScale / determinant;
				const auto firstImpulse = (scale * ((secondAnswer * first) - (crossed * second))) - (softness.impulseScale * m_first);
				const auto secondImpulse = (scale * ((firstAnswer * second) - (crossed * first))) - (softness.impulseScale * m_second);

				m_first += firstImpulse;
				m_second += secondImpulse;

				rows.first.apply(bodyA, bodyB, firstImpulse);
				rows.second.apply(bodyA, bodyB, secondImpulse);

				return {.first = firstImpulse, .second = secondImpulse};
			}

			/**
			 * @brief Counts impulses something else that acts on the joint gave along the two rows, to keep them held.
			 * @param impulses The impulses.
			 */
			void
			take (const Impulses & impulses) noexcept
			{
				m_first += impulses.first;
				m_second += impulses.second;
			}

			/**
			 * @brief Returns the square of the impulse that holds the two rows.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			squaredImpulse () const noexcept
			{
				return (m_first * m_first) + (m_second * m_second);
			}

		private:

			precision_t m_first{0};
			precision_t m_second{0};
	};
}
