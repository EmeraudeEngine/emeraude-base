/*
 * src/Math/Joints/Placement.hpp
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
#include <cstddef>
#include <type_traits>

/* Local inclusions for usages. */
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"

namespace EmEn::Base::Math::Joints
{
	/**
	 * @brief What a joint reads and changes of a body: its velocities, how it moved since the start of the step, and how it resists.
	 * @note One that nothing moves has an inverse mass and an inverse inertia of 0: it may still have a velocity, as a platform.
	 */
	template< typename body_t >
	concept MovingBody = requires (body_t body)
	{
		/* The velocity of the centre of mass, and the turn about it, in the world. */
		body.linearVelocity;
		body.angularVelocity;
		/* From the start of the step, in the world. The rotation is applied on the left. */
		body.deltaPosition;
		body.deltaRotation;
		body.inverseMass;
		/* In the world. */
		body.inverseInertia;
	};

	/**
	 * @brief Where a joint is on one of its two bodies, at the start of the step.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct Side final
	{
		/** @brief From the centre of mass of the body to the point of the joint, along the axes of the world. */
		Vector< 3, precision_t > lever{};
		/** @brief How the axes of the joint are turned in the world. Its X axis is the one the joint turns about, or slides along. */
		Quaternion< precision_t > frame{};
	};

	/**
	 * @brief Where a joint is at the start of the step.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct Start final
	{
		Side< precision_t > a{};
		Side< precision_t > b{};
		/** @brief From the point of the joint on A to the one on B, in the world. */
		Vector< 3, precision_t > gap{};
	};

	/**
	 * @brief Where a joint is now, in the course of the step.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct Placement final
	{
		Side< precision_t > a{};
		Side< precision_t > b{};
		Vector< 3, precision_t > gap{};

		/**
		 * @brief Returns an axis of the joint as the body A carries it, in the world.
		 * @param axis X, the axis of the joint, Y or Z.
		 * @return Vector< 3, precision_t > Of unit length.
		 */
		[[nodiscard]]
		Vector< 3, precision_t >
		axisOfA (size_t axis = X) const noexcept
		{
			return Placement::axisOf(a.frame, axis);
		}

		/**
		 * @brief Returns an axis of the joint as the body B carries it, in the world.
		 * @param axis X, the axis of the joint, Y or Z.
		 * @return Vector< 3, precision_t > Of unit length.
		 */
		[[nodiscard]]
		Vector< 3, precision_t >
		axisOfB (size_t axis = X) const noexcept
		{
			return Placement::axisOf(b.frame, axis);
		}

		private:

			[[nodiscard]]
			static
			Vector< 3, precision_t >
			axisOf (const Quaternion< precision_t > & frame, size_t axis) noexcept
			{
				return frame.rotatedVector(Vector< 3, precision_t >{
					axis == X ? precision_t{1} : precision_t{0},
					axis == Y ? precision_t{1} : precision_t{0},
					axis == Z ? precision_t{1} : precision_t{0}
				});
			}
	};

	/**
	 * @brief Returns where a joint is once its bodies moved from the start of the step.
	 * @param start Where it was.
	 * @param bodyA The body A.
	 * @param bodyB The body B.
	 * @return Placement< precision_t >
	 */
	template< typename precision_t, MovingBody body_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	Placement< precision_t >
	placementOf (const Start< precision_t > & start, const body_t & bodyA, const body_t & bodyB) noexcept
	{
		const Side< precision_t > a{.lever = bodyA.deltaRotation.rotatedVector(start.a.lever), .frame = bodyA.deltaRotation * start.a.frame};
		const Side< precision_t > b{.lever = bodyB.deltaRotation.rotatedVector(start.b.lever), .frame = bodyB.deltaRotation * start.b.frame};

		/* NOTE: What moved is added to the gap of the start: the positions, large far from the origin, are not read again. */
		return {
			.a = a,
			.b = b,
			.gap = start.gap + (bodyB.deltaPosition - bodyA.deltaPosition) + (b.lever - start.b.lever) - (a.lever - start.a.lever)
		};
	}
}
