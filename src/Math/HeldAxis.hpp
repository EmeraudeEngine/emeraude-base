/*
 * src/Math/HeldAxis.hpp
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
#include "Quaternion.hpp"
#include "TransformUtils.hpp"
#include "Vector.hpp"

namespace EmEn::Base::Math
{
	/**
	 * @brief Sets the angle of a thing about one of its own axes, again and again, without its axis wandering.
	 *
	 * withAngleAbout() reads the axis on the orientation it is given. Fed with its own result, it adds the rounding of every step: 1.6 degrees
	 * in an hour at 60 cycles per second, 25 in a day (2026-12-30). So the orientation it began with is kept, and each angle is set
	 * from that one: the last cycle is as exact as the first. Something else may turn the thing meanwhile: its new orientation is
	 * the one that is kept then.
	 * @note To use at each cycle: turnedTo() with the orientation the thing has, give it the answer, then leftAs() with the orientation it has now.
	 * @note Thread: none of its own, that of the thing it turns.
	 * @tparam precision_t The type of floating point number. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class HeldAxis final
	{
		public:

			/**
			 * @brief Returns the orientation that makes the angle about the axis.
			 * @param present A reference to the orientation the thing has, unit length. Not the one leftAs() was told: something else turned it.
			 * @param axis The own axis it turns about: X, Y or Z.
			 * @param radians The angle (withAngleAbout()).
			 * @return Quaternion< precision_t >
			 */
			[[nodiscard]]
			Quaternion< precision_t >
			turnedTo (const Quaternion< precision_t > & present, size_t axis, precision_t radians) noexcept
			{
				/* NOTE: To the bit: nothing touched it, or something did. A tolerance would swallow whoever turns it slowly. */
				if ( !m_isHeld || axis != m_axis || !HeldAxis::isSame(present, m_left) )
				{
					m_reference = present;
					m_axis = axis;
					m_isHeld = true;
				}

				return withAngleAbout(m_reference, axis, radians);
			}

			/**
			 * @brief Tells the orientation the thing has once it was given the answer of turnedTo(), as it will be read next time.
			 * @param present A reference to the orientation: its container may round it.
			 */
			void
			leftAs (const Quaternion< precision_t > & present) noexcept
			{
				m_left = present;
			}

		private:

			/**
			 * @brief Returns whether two orientations are the same numbers. Quaternion::operator==() has a tolerance.
			 * @param first A reference to an orientation.
			 * @param second A reference to another one.
			 * @return bool
			 */
			[[nodiscard]]
			static
			bool
			isSame (const Quaternion< precision_t > & first, const Quaternion< precision_t > & second) noexcept
			{
				return first[X] == second[X] && first[Y] == second[Y] && first[Z] == second[Z] && first[W] == second[W];
			}

			Quaternion< precision_t > m_reference;
			Quaternion< precision_t > m_left;
			size_t m_axis{X};
			bool m_isHeld{false};
	};
}
