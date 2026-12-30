/*
 * src/Math/Joints/AxisSettings.hpp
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
#include <optional>
#include <string_view>
#include <type_traits>

/* Local inclusions for usages. */
#include "Softness.hpp"

namespace EmEn::Base::Math::Joints
{
	/**
	 * @brief Between which values the axis of a joint stays: radians for a rotation, metres for a slide.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct AxisLimits final
	{
		precision_t least{0};
		precision_t most{0};
	};

	/**
	 * @brief A spring that brings the axis of a joint back to a value.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct AxisSpring final
	{
		/** @brief A frequency of 0: no spring. */
		Spring< precision_t > spring{};
		/** @brief The value it brings the axis back to: radians, or metres. */
		precision_t rest{0};
	};

	/**
	 * @brief What drives the axis of a joint: at a speed, or to a value.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct AxisMotor final
	{
		/** @brief Radians or metres per second. With a goal, the fastest it goes: only its size counts. 0: it holds the axis still. */
		precision_t speed{0};
		/** @brief The most it gives: newton metres for a rotation, newtons for a slide. 0: no motor. */
		precision_t force{0};
		/** @brief The value it goes to and holds: radians, or metres. Nothing: it turns, or slides, at its speed for ever. */
		std::optional< precision_t > goal{std::nullopt};
	};

	/**
	 * @brief What the axis of a joint does: a hinge that turns, a slider that slides.
	 * @tparam precision_t The data precision. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct AxisSettings final
	{
		/** @brief Nothing: it goes as far as it wants. */
		std::optional< AxisLimits< precision_t > > limits{std::nullopt};
		AxisSpring< precision_t > spring{};
		/** @brief What it takes to move it: newton metres for a rotation, newtons for a slide. The motor, when there is one, is told without it. */
		precision_t friction{0};
		AxisMotor< precision_t > motor{};
	};

	/**
	 * @brief Returns what is wrong with a spring.
	 * @param spring The spring.
	 * @return std::string_view Empty when nothing is.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	std::string_view
	faultOf (const Spring< precision_t > & spring) noexcept
	{
		if ( !std::isfinite(spring.frequency) || !std::isfinite(spring.damping) || spring.frequency < precision_t{0} || spring.damping < precision_t{0} )
		{
			return "the frequency and the damping of its spring are finite and not negative";
		}

		return {};
	}

	/**
	 * @brief Returns what is wrong with limits.
	 * @param limits The limits.
	 * @return std::string_view Empty when nothing is.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	std::string_view
	faultOf (const AxisLimits< precision_t > & limits) noexcept
	{
		if ( !std::isfinite(limits.least) || !std::isfinite(limits.most) || limits.least > limits.most )
		{
			return "its limits are finite, the least one first";
		}

		return {};
	}

	/**
	 * @brief Returns what is wrong with a motor.
	 * @param motor The motor.
	 * @return std::string_view Empty when nothing is.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	std::string_view
	faultOf (const AxisMotor< precision_t > & motor) noexcept
	{
		if ( !std::isfinite(motor.speed) || !std::isfinite(motor.force) || motor.force < precision_t{0} )
		{
			return "the speed and the force of its motor are finite, the force not negative";
		}

		if ( motor.goal.has_value() && !std::isfinite(*motor.goal) )
		{
			return "the goal of its motor is finite";
		}

		return {};
	}

	/**
	 * @brief Returns what is wrong with the settings of an axis.
	 * @param settings The settings.
	 * @return std::string_view Empty when nothing is.
	 */
	template< typename precision_t >
	requires (std::is_floating_point_v< precision_t >)
	[[nodiscard]]
	std::string_view
	faultOf (const AxisSettings< precision_t > & settings) noexcept
	{
		if ( settings.limits.has_value() )
		{
			if ( const auto fault = faultOf(*settings.limits); !fault.empty() )
			{
				return fault;
			}
		}

		if ( const auto fault = faultOf(settings.spring.spring); !fault.empty() )
		{
			return fault;
		}

		if ( !std::isfinite(settings.spring.rest) )
		{
			return "the rest of its spring is finite";
		}

		if ( !std::isfinite(settings.friction) || settings.friction < precision_t{0} )
		{
			return "its friction is finite and not negative";
		}

		return faultOf(settings.motor);
	}
}
