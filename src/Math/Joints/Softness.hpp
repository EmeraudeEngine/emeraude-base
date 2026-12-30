/*
 * src/Math/Joints/Softness.hpp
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
#include <numbers>
#include <type_traits>

namespace EmEn::Base::Math::Joints
{
	/**
	 * @brief A spring told by what is seen of it, whatever the mass at its end.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct Spring final
	{
		/** @brief How many times per second it would swing without damping, in hertz. 0: no spring. */
		precision_t frequency{0};
		/** @brief The damping ratio. 0: it swings for ever, 1: it comes back without passing its rest, above: slower. */
		precision_t damping{1};
	};

	/**
	 * @brief How firmly a constraint is held over a sub-step. Default: rigid, without any correction of the position.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct Softness final
	{
		/** @brief The share of the error taken back per second. */
		precision_t biasRate{0};
		/** @brief The share of the effective mass that answers. */
		precision_t massScale{1};
		/** @brief The share of the accumulated impulse that is given back. */
		precision_t impulseScale{0};
	};

	/**
	 * @brief Returns how firmly a spring holds over a sub-step: it stays stable however stiff it is.
	 * @note E. Catto, "Soft Constraints" (GDC 2011) and "Solver2D" (2024): the implicit integration of a damped spring, written for a
	 * velocity constraint. Box2D v3 (MIT) holds its contacts and its joints by it. The method is followed, no code is copied.
	 * @param spring The spring. Its frequency and its damping are not negative.
	 * @param seconds The sub-step. Above 0.
	 * @return Softness< precision_t > For no spring: one that does nothing.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	Softness< precision_t >
	softnessOf (const Spring< precision_t > & spring, precision_t seconds) noexcept
	{
		const auto omega = precision_t{2} * std::numbers::pi_v< precision_t > * spring.frequency;
		const auto a1 = (precision_t{2} * spring.damping) + (seconds * omega);
		const auto a2 = seconds * omega * a1;
		const auto a3 = precision_t{1} / (precision_t{1} + a2);

		return {
			.biasRate = a1 > precision_t{0} ? omega / a1 : precision_t{0},
			.massScale = a2 * a3,
			.impulseScale = a3
		};
	}

	/**
	 * @brief The time a constraint is solved over.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct SubStep final
	{
		/** @brief Its duration. Above 0. */
		precision_t seconds{static_cast< precision_t >(1.0 / 240.0)};
		/** @brief How firmly what a joint holds is held. */
		Softness< precision_t > held{};
		/** @brief Whether the error of position is taken back, or the velocity alone is settled: the relaxation of the solver. */
		bool isCorrecting{true};

		/**
		 * @brief Returns how firmly what a joint holds is held in this pass.
		 * @return Softness< precision_t >
		 */
		[[nodiscard]]
		Softness< precision_t >
		firmness () const noexcept
		{
			return isCorrecting ? held : Softness< precision_t >{};
		}
	};
}
