/*
 * src/Math/Joints/CountedAngle.hpp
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
#include <numbers>
#include <type_traits>

/* Local inclusions for usages. */
#include "Math/TwistAngle.hpp"
#include "Math/Vector.hpp"
#include "Placement.hpp"

namespace EmEn::Base::Math::Joints
{
	/**
	 * @brief The angle B turned of about the axis of a joint, its whole turns counted.
	 * @note It is read between two orientations, which tell less than a turn: more than half a turn between two readings is counted the other way.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class CountedAngle final
	{
		public:

			/**
			 * @brief Reads the angle again.
			 * @param placement Where the joint is.
			 * @return precision_t In radians, by the right-hand rule about the axis.
			 */
			precision_t
			read (const Placement< precision_t > & placement) noexcept
			{
				const auto angle = twistAbout(placement.a.frame.conjugated() * placement.b.frame, X);

				/* NOTE: std::remainder() is exact: the same bits everywhere, and nothing adds up from one reading to the next. */
				m_value += std::remainder(angle - m_value, precision_t{2} * std::numbers::pi_v< precision_t >);

				return m_value;
			}

			/**
			 * @brief Returns the angle as it was last read.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			value () const noexcept
			{
				return m_value;
			}

		private:

			precision_t m_value{0};
	};
}
