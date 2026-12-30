/*
 * src/Animation/TwistAngle.hpp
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
#include <cstddef>
#include <type_traits>

/* Local inclusions for usages. */
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief Returns how far an orientation is turned about an axis, whatever else it does.
	 * @note The twist of a swing-twist decomposition.
	 * @param rotation The orientation. Of unit length.
	 * @param axis The axis: Math::X, Y or Z. Any other value reads as Z.
	 * @return precision_t -Pi to Pi, by the right-hand rule.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	precision_t
	twistAbout (const Math::Quaternion< precision_t > & rotation, size_t axis) noexcept
	{
		const auto side = rotation[std::min< size_t >(axis, Math::Z)];
		const auto real = rotation.real();

		/* NOTE: Both signs of a quaternion are the same orientation: the one that gives less than half a turn. */
		return precision_t{2} * (real < precision_t{0} ? Math::arcTangent2(-side, -real) : Math::arcTangent2(side, real));
	}
}
