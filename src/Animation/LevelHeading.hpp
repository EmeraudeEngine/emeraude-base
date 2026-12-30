/*
 * src/Animation/LevelHeading.hpp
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
#include <optional>
#include <type_traits>

/* Local inclusions. */
#include "Math/CartesianFrame.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief Where the axes of something go.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct Facing final
	{
		/** @brief Where its own -Z goes. Of unit length. */
		Math::Vector< 3, precision_t > ahead{0, 0, -1};
		/** @brief Where its own +Y goes. Of unit length, square to `ahead`. */
		Math::Vector< 3, precision_t > upward{0, 1, 0};
	};

	/**
	 * @brief Returns the orientation of something that faces some way.
	 * @param facing Where its axes go.
	 * @return Math::Quaternion< precision_t >
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	Math::Quaternion< precision_t >
	rotationFacing (const Facing< precision_t > & facing) noexcept
	{
		return Math::CartesianFrame< precision_t >{Math::Vector< 3, precision_t >{}, facing.upward, -facing.ahead, Math::Vector< 3, precision_t >{1, 1, 1}}.toQuaternion().normalized();
	}

	/**
	 * @brief The way something faces once its pitch and its roll are left out: what a camera behind a car follows.
	 *
	 * Nearly upright on its nose or on its tail a thing faces nowhere: the last way it faced is kept.
	 *
	 * @note One per thing: it remembers that way.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class LevelHeading final
	{
		public:

			using Vector = Math::Vector< 3, precision_t >;
			using Rotation = Math::Quaternion< precision_t >;

			/** @brief Under which level length of its unit forward vector the last way is kept: 78 degrees from the level. */
			static constexpr precision_t LeastLength{static_cast< precision_t >(0.2)};

			/**
			 * @brief Reads where the thing faces.
			 * @param rotation Its orientation: it faces along its own -Z, its top is +Y. Of unit length.
			 * @param up The vertical, in the same space. Of unit length.
			 * @return Rotation The orientation upright, that faces the same way.
			 */
			[[nodiscard]]
			Rotation
			follow (const Rotation & rotation, const Vector & up) noexcept
			{
				const auto ahead = rotation * Vector{0, 0, -1};
				const auto rise = Vector::dotProduct(ahead, up);
				const auto level = ahead - (up * rise);

				if ( level.length() >= LeastLength )
				{
					m_way = level.normalized();
				}
				else
				{
					/* Never seen level yet: on its nose its top faces that way, on its tail it faces away from it. */
					const auto known = m_way.value_or(rotation * Vector{0, rise > precision_t{0} ? precision_t{-1} : precision_t{1}, 0});

					/* NOTE: The vertical may have moved since, in the space of a parent that turns. */
					const auto square = known - (up * Vector::dotProduct(known, up));

					m_way = square.length() > Least ? square.normalized() : anySquareTo(up);
				}

				return rotationFacing< precision_t >({.ahead = *m_way, .upward = up});
			}

			/**
			 * @brief Forgets where the thing faced.
			 */
			void
			reset () noexcept
			{
				m_way.reset();
			}

		private:

			static constexpr precision_t Least{static_cast< precision_t >(1e-3)};

			/**
			 * @brief Returns a direction square to another one.
			 * @param up The direction. Of unit length.
			 * @return Vector Of unit length.
			 */
			[[nodiscard]]
			static
			Vector
			anySquareTo (const Vector & up) noexcept
			{
				/* NOTE: One of the two axes is over 45 degrees from any direction. */
				const Vector axis = up[Math::X] * up[Math::X] < static_cast< precision_t >(0.5) ? Vector{1, 0, 0} : Vector{0, 0, 1};

				return (axis - (up * Vector::dotProduct(axis, up))).normalized();
			}

			std::optional< Vector > m_way;
	};
}
