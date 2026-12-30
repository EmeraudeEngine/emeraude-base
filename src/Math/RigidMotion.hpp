/*
 * src/Math/RigidMotion.hpp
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
#include "CartesianFrame.hpp"
#include "Quaternion.hpp"
#include "Vector.hpp"

namespace EmEn::Base::Math
{
	/**
	 * @brief How a rigid thing moves: the velocity of one of its points, and how it turns about it.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct RigidMotion final
	{
		/** @brief The velocity of the point, in units per second. */
		Vector< 3, precision_t > linear{};
		/** @brief The axis it turns about, as long as the radians per second. */
		Vector< 3, precision_t > angular{};
	};

	/**
	 * @brief Two places of a rigid thing, one after the other. Their scales are not read.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct RigidTravel final
	{
		/** @brief The first place. */
		CartesianFrame< precision_t > from{};
		/** @brief The second one. */
		CartesianFrame< precision_t > to{};
	};

	/**
	 * @brief Returns the motion that takes a rigid thing from a place to another one in a given time.
	 * @note It turns the shortest way: more than half a turn between the two places reads as the rest of the turn, backward.
	 * @param travel The two places.
	 * @param point The point whose velocity is asked, usually the centre of mass: from the origin of the frame, along its axes, in
	 * the unit of the positions.
	 * @param seconds The time between the two. Not over 0, or not finite: no motion.
	 * @return RigidMotion< precision_t >
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	RigidMotion< precision_t >
	motionBetween (const RigidTravel< precision_t > & travel, const Vector< 3, precision_t > & point, precision_t seconds) noexcept
	{
		if ( !(seconds > static_cast< precision_t >(0)) || !std::isfinite(seconds) )
		{
			return {};
		}

		const auto rate = static_cast< precision_t >(1) / seconds;
		const auto fromRotation = travel.from.toQuaternion();
		const auto toRotation = travel.to.toQuaternion();
		const auto firstPoint = travel.from.position() + fromRotation.rotatedVector(point);
		const auto lastPoint = travel.to.position() + toRotation.rotatedVector(point);

		auto turn = toRotation * fromRotation.conjugated();

		if ( turn[W] < static_cast< precision_t >(0) )
		{
			turn = -turn;
		}

		return {.linear = (lastPoint - firstPoint) * rate, .angular = turn.getScaledAxis() * rate};
	}

	/**
	 * @brief Returns where a rigid thing is after it went on moving for a time.
	 * @param place Where it is. Its scale is kept.
	 * @param motion How it moves.
	 * @param point The point motion.linear is the velocity of, as for motionBetween().
	 * @param seconds The time.
	 * @return CartesianFrame< precision_t >
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	CartesianFrame< precision_t >
	afterMotion (const CartesianFrame< precision_t > & place, const RigidMotion< precision_t > & motion, const Vector< 3, precision_t > & point, precision_t seconds) noexcept
	{
		const auto rotation = place.toQuaternion();

		Quaternion< precision_t > turn;
		turn.setFromScaledAxis(motion.angular * seconds);

		auto turned = turn * rotation;
		turned.normalize();

		const auto pointAfter = place.position() + rotation.rotatedVector(point) + (motion.linear * seconds);

		return CartesianFrame< precision_t >::fromQuaternion(pointAfter - turned.rotatedVector(point), turned, place.scalingFactor());
	}
}
