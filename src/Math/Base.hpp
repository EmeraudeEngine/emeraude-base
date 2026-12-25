/*
 * src/Math/Base.hpp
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
#include <array>
#include <bit>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <numeric>
#include <type_traits>
#include <vector>

/* Local inclusions. */
#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
#include "CorrectlyRounded.hpp"
#endif

#define OPTIMIZED

namespace EmEn::Base::Math
{
	/**
	 * @brief The interpolation types.
	 */
	enum class InterpolationType : uint8_t
	{
		Linear,
		Cosine,
		Cubic
	};

	/**
	 * @brief Archimedes's constant.
	 * @tparam number_t The type of floating point number. Default float.
	 */
	template< typename number_t = float >
	requires (std::is_floating_point_v< number_t >)
	[[deprecated("Use std::numbers::pi_v< number_t > instead !")]]
	constexpr number_t Pi = static_cast< number_t >(3.14159265358979323846264338327950288);

	/**
	 * @brief Constant for the golden ratio.
	 * @note (A + B) / A = A / B ('A' must be the biggest) or (1 + std::sqrt(5)) / 2
	 * @tparam number_t The type of floating point number. Default float.
	 */
	template< typename number_t = float >
	requires (std::is_floating_point_v< number_t >)
	[[deprecated("Use std::numbers::phi_v< number_t > instead !")]]
	constexpr number_t Phi = static_cast< number_t >(1.61803398874989484820458683436563811);

	/**
	 * @brief Euleur's constant.
	 * @tparam number_t The type of floating point number. Default float.
	 */
	template< typename number_t = float >
	requires (std::is_floating_point_v< number_t >)
	[[deprecated("Use std::numbers::e_v< number_t > instead !")]]
	constexpr number_t e = static_cast< number_t >(2.71828182845904523536028747135266249);

	/**
	 * @brief Gets the gold number.
	 * @tparam number_t The type of floating point number. Default float.
	 * @return number_t
	 */
	template< typename number_t = float >
	[[nodiscard]]
	[[deprecated("Use std::numbers::phi_v< number_t > instead !")]]
	number_t
	getPhi () noexcept
		requires (std::is_floating_point_v< number_t >)
	{
		return (1 + std::sqrt(static_cast< number_t >(5))) * static_cast< number_t >(0.5);
	}

	/**
	 * @brief 90 degrees constant.
	 * @tparam number_t The type of number. Default float.
	 */
	template< typename number_t = float >
	requires (std::is_arithmetic_v< number_t >)
	constexpr number_t QuartRevolution = static_cast< number_t >(90);

	/**
	 * @brief 180 degrees constant.
	 * @tparam number_t The type of number. Default float.
	 */
	template< typename number_t = float >
	requires (std::is_arithmetic_v< number_t >)
	constexpr number_t HalfRevolution = static_cast< number_t >(180);

	/**
	 * @brief 270 degrees constant.
	 * @tparam number_t The type of number. Default float.
	 */
	template< typename number_t = float >
	requires (std::is_arithmetic_v< number_t >)
	constexpr number_t ThreeQuartsRevolution = static_cast< number_t >(270);

	/**
	 * @brief 360 degrees constant.
	 * @tparam number_t The type of number. Default float.
	 */
	template< typename number_t = float >
	requires (std::is_arithmetic_v< number_t >)
	constexpr number_t FullRevolution = static_cast< number_t >(360);

	/**
	 * @brief Turns degree value into radian value.
	 * @tparam number_t The type of floating point number. Default float.
	 * @param degree The angle to convert in radians.
	 * @return number_t
	 */
	template< typename number_t = float >
	[[nodiscard]]
	constexpr
	number_t
	Radian (number_t degree) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
		return degree * std::numbers::pi_v< number_t > / HalfRevolution< number_t >;
	}

	/**
	 * @brief Turns radian value into degree value.
	 * @tparam number_t The type of floating point number. Default float.
	 * @param radian The angle to convert in degrees.
	 * @return number_t
	 */
	template< typename number_t = float>
	[[nodiscard]]
	constexpr
	number_t
	Degree (number_t radian) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
		return radian / std::numbers::pi_v< number_t > * HalfRevolution< number_t >;
	}

	/**
	 * @brief Clamps a value between two boundaries.
	 * @tparam number_t The type of number. Default float.
	 * @param value The value.
	 * @param min The minimum boundary.
	 * @param max The maximum boundary.
	 * @return number_t
	 */
	template< typename number_t = float >
	[[nodiscard]]
	[[deprecated("Use std::clamp instead !")]]
	constexpr
	number_t
	clamp (number_t value, number_t min, number_t max) noexcept
		requires (std::is_arithmetic_v< number_t >)
	{
		if ( value < min )
		{
			return min;
		}

		if ( value > max )
		{
			return max;
		}

		return value;
	}

	/**
	 * @brief Clamps a value between "0.0" and "1.0".
	 * @tparam number_t The type of floating point number. Default float.
	 * @param value The value.
	 * @return number_t
	 */
	template< typename number_t = float >
	[[nodiscard]]
	constexpr
	number_t
	clampToUnit (number_t value) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
		if ( value < 0 )
		{
			return 0;
		}

		if ( value > 1 )
		{
			return 1;
		}

		return value;
	}

	/**
	 * @brief Clamps a radian value to one cycle.
	 * @tparam number_t The type of floating point number. Default float.
	 * @param radian A reference to the value.
	 * @return bool
	 */
	template< typename number_t = float >
	[[nodiscard]]
	constexpr
	bool
	clampRadian (number_t & radian) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
		const auto limit = Radian(FullRevolution< number_t >);

		/* Too high */
		if ( radian > limit )
		{
			radian -= limit;

			return false;
		}

		/* Too low */
		if ( radian < -limit )
		{
			radian += limit;

			return false;
		}

		/* Inside -360 and +360 */
		return true;
	}

	/**
	 * @brief Clamps a radian value to one cycle.
	 * @tparam number_t The type of floating point number. Default float.
	 * @param radian The angle in radian.
	 * @return bool
	 */
	template< typename number_t = float >
	[[nodiscard]]
	constexpr
	number_t
	getClampedRadian (number_t radian) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
		const auto limit = Radian(FullRevolution< number_t >);

		/* Too high */
		if ( radian > limit )
		{
			return radian - limit;
		}

		/* Too low */
		if ( radian < -limit )
		{
			return radian + limit;
		}

		/* Inside -360 and +360 */
		return radian;
	}

	/**
	 * @brief The sine of an angle in radian.
	 * @note With EMERAUDE_PORTABLE_FLOATING_POINT (docs/integration.md) a float goes to the correctly rounded function of
	 * Math/CorrectlyRounded.hpp: the same bits on every platform, where the C libraries differ (glibc, Apple, MSVC). A
	 * double, and a build without the option, go to the standard library. Use it where the result must be the same on
	 * every OS (the physics step, the rotations it builds).
	 * @tparam number_t The type of floating point number.
	 * @param radian The angle in radian.
	 * @return number_t
	 */
	template< typename number_t >
	[[nodiscard]]
	inline
	number_t
	sine (number_t radian) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
		if constexpr ( std::is_same_v< number_t, float > )
		{
			return CorrectlyRounded::sin(radian);
		}
		else
		{
			return std::sin(radian);
		}
#else
		return std::sin(radian);
#endif
	}

	/**
	 * @brief The cosine of an angle in radian.
	 * @note With EMERAUDE_PORTABLE_FLOATING_POINT (docs/integration.md) a float goes to the correctly rounded function of
	 * Math/CorrectlyRounded.hpp: the same bits on every platform, where the C libraries differ (glibc, Apple, MSVC). A
	 * double, and a build without the option, go to the standard library. Use it where the result must be the same on
	 * every OS (the physics step, the rotations it builds).
	 * @tparam number_t The type of floating point number.
	 * @param radian The angle in radian.
	 * @return number_t
	 */
	template< typename number_t >
	[[nodiscard]]
	inline
	number_t
	cosine (number_t radian) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
		if constexpr ( std::is_same_v< number_t, float > )
		{
			return CorrectlyRounded::cos(radian);
		}
		else
		{
			return std::cos(radian);
		}
#else
		return std::cos(radian);
#endif
	}

	/**
	 * @brief The tangent of an angle in radian.
	 * @note With EMERAUDE_PORTABLE_FLOATING_POINT (docs/integration.md) a float goes to the correctly rounded function of
	 * Math/CorrectlyRounded.hpp: the same bits on every platform, where the C libraries differ (glibc, Apple, MSVC). A
	 * double, and a build without the option, go to the standard library. Use it where the result must be the same on
	 * every OS (the physics step, the rotations it builds).
	 * @tparam number_t The type of floating point number.
	 * @param radian The angle in radian.
	 * @return number_t
	 */
	template< typename number_t >
	[[nodiscard]]
	inline
	number_t
	tangent (number_t radian) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
		if constexpr ( std::is_same_v< number_t, float > )
		{
			return CorrectlyRounded::tan(radian);
		}
		else
		{
			return std::tan(radian);
		}
#else
		return std::tan(radian);
#endif
	}

	/**
	 * @brief The angle in radian of the point (x, y), in [-π, π]: atan2(y, x).
	 * @note With EMERAUDE_PORTABLE_FLOATING_POINT (docs/integration.md) a float goes to the correctly rounded function of
	 * Math/CorrectlyRounded.hpp: the same bits on every platform, where the C libraries differ (glibc, Apple, MSVC). A
	 * double, and a build without the option, go to the standard library. Use it where the result must be the same on
	 * every OS (the physics step, the rotations it builds).
	 * @tparam number_t The type of floating point number.
	 * @param y The ordinate.
	 * @param x The abscissa.
	 * @return number_t
	 */
	template< typename number_t >
	[[nodiscard]]
	inline
	number_t
	arcTangent2 (number_t y, number_t x) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
		if constexpr ( std::is_same_v< number_t, float > )
		{
			return CorrectlyRounded::atan2(y, x);
		}
		else
		{
			return std::atan2(y, x);
		}
#else
		return std::atan2(y, x);
#endif
	}

	/**
	 * @brief The angle in radian, in [0, π], whose cosine is the value: acos(value).
	 * @note With EMERAUDE_PORTABLE_FLOATING_POINT (docs/integration.md) a float goes to the correctly rounded function of
	 * Math/CorrectlyRounded.hpp: the same bits on every platform, where the C libraries differ (glibc, Apple, MSVC). A
	 * double, and a build without the option, go to the standard library. Use it where the result must be the same on
	 * every OS (the physics step, the rotations it builds).
	 * @tparam number_t The type of floating point number.
	 * @param value The cosine, in [-1, 1] (outside it the result is a NaN, as the standard library's).
	 * @return number_t
	 */
	template< typename number_t >
	[[nodiscard]]
	inline
	number_t
	arcCosine (number_t value) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
		if constexpr ( std::is_same_v< number_t, float > )
		{
			return CorrectlyRounded::acos(value);
		}
		else
		{
			return std::acos(value);
		}
#else
		return std::acos(value);
#endif
	}

	/**
	 * @brief The angle in radian, in [-π / 2, π / 2], whose sine is the value: asin(value).
	 * @note With EMERAUDE_PORTABLE_FLOATING_POINT (docs/integration.md) a float goes to the correctly rounded function of
	 * Math/CorrectlyRounded.hpp: the same bits on every platform, where the C libraries differ (glibc, Apple, MSVC). A
	 * double, and a build without the option, go to the standard library. Use it where the result must be the same on
	 * every OS (the physics step, the rotations it builds).
	 * @tparam number_t The type of floating point number.
	 * @param value The sine, in [-1, 1] (outside it the result is a NaN, as the standard library's).
	 * @return number_t
	 */
	template< typename number_t >
	[[nodiscard]]
	inline
	number_t
	arcSine (number_t value) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
		if constexpr ( std::is_same_v< number_t, float > )
		{
			return CorrectlyRounded::asin(value);
		}
		else
		{
			return std::asin(value);
		}
#else
		return std::asin(value);
#endif
	}

	/**
	 * @brief The angle in radian, in [-π / 2, π / 2], whose tangent is the value: atan(value).
	 * @note With EMERAUDE_PORTABLE_FLOATING_POINT (docs/integration.md) a float goes to the correctly rounded function of
	 * Math/CorrectlyRounded.hpp: the same bits on every platform, where the C libraries differ (glibc, Apple, MSVC). A
	 * double, and a build without the option, go to the standard library. Use it where the result must be the same on
	 * every OS (the physics step, the rotations it builds).
	 * @tparam number_t The type of floating point number.
	 * @param value The tangent.
	 * @return number_t
	 */
	template< typename number_t >
	[[nodiscard]]
	inline
	number_t
	arcTangent (number_t value) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
		if constexpr ( std::is_same_v< number_t, float > )
		{
			return CorrectlyRounded::atan(value);
		}
		else
		{
			return std::atan(value);
		}
#else
		return std::atan(value);
#endif
	}

	/**
	 * @brief The natural exponential: e^value, exp(value).
	 * @note With EMERAUDE_PORTABLE_FLOATING_POINT (docs/integration.md) a float goes to the correctly rounded function of
	 * Math/CorrectlyRounded.hpp: the same bits on every platform, where the C libraries differ (glibc, Apple, MSVC). A
	 * double, and a build without the option, go to the standard library. Use it where the result must be the same on
	 * every OS (generated geometry, textures and terrain, the physics step).
	 * @tparam number_t The type of floating point number.
	 * @param value The exponent.
	 * @return number_t
	 */
	template< typename number_t >
	[[nodiscard]]
	inline
	number_t
	exponential (number_t value) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
		if constexpr ( std::is_same_v< number_t, float > )
		{
			return CorrectlyRounded::exp(value);
		}
		else
		{
			return std::exp(value);
		}
#else
		return std::exp(value);
#endif
	}

	/**
	 * @brief The binary exponential: 2^value, exp2(value); exact for an integer value.
	 * @note With EMERAUDE_PORTABLE_FLOATING_POINT (docs/integration.md) a float goes to the correctly rounded function of
	 * Math/CorrectlyRounded.hpp: the same bits on every platform, where the C libraries differ (glibc, Apple, MSVC). A
	 * double, and a build without the option, go to the standard library. Use it where the result must be the same on
	 * every OS (generated geometry, textures and terrain, the physics step).
	 * @tparam number_t The type of floating point number.
	 * @param value The exponent.
	 * @return number_t
	 */
	template< typename number_t >
	[[nodiscard]]
	inline
	number_t
	exponential2 (number_t value) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
		if constexpr ( std::is_same_v< number_t, float > )
		{
			return CorrectlyRounded::exp2(value);
		}
		else
		{
			return std::exp2(value);
		}
#else
		return std::exp2(value);
#endif
	}

	/**
	 * @brief The natural logarithm: log(value). A negative value gives a NaN, ±0 gives -∞.
	 * @note With EMERAUDE_PORTABLE_FLOATING_POINT (docs/integration.md) a float goes to the correctly rounded function of
	 * Math/CorrectlyRounded.hpp: the same bits on every platform, where the C libraries differ (glibc, Apple, MSVC). A
	 * double, and a build without the option, go to the standard library. Use it where the result must be the same on
	 * every OS (generated geometry, textures and terrain, the physics step).
	 * @tparam number_t The type of floating point number.
	 * @param value The argument.
	 * @return number_t
	 */
	template< typename number_t >
	[[nodiscard]]
	inline
	number_t
	logarithm (number_t value) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
		if constexpr ( std::is_same_v< number_t, float > )
		{
			return CorrectlyRounded::log(value);
		}
		else
		{
			return std::log(value);
		}
#else
		return std::log(value);
#endif
	}

	/**
	 * @brief The binary logarithm: log2(value); exact for a power of two. A negative value gives a NaN, ±0 gives -∞.
	 * @note With EMERAUDE_PORTABLE_FLOATING_POINT (docs/integration.md) a float goes to the correctly rounded function of
	 * Math/CorrectlyRounded.hpp: the same bits on every platform, where the C libraries differ (glibc, Apple, MSVC). A
	 * double, and a build without the option, go to the standard library. Use it where the result must be the same on
	 * every OS (generated geometry, textures and terrain, the physics step).
	 * @tparam number_t The type of floating point number.
	 * @param value The argument.
	 * @return number_t
	 */
	template< typename number_t >
	[[nodiscard]]
	inline
	number_t
	logarithm2 (number_t value) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
		if constexpr ( std::is_same_v< number_t, float > )
		{
			return CorrectlyRounded::log2(value);
		}
		else
		{
			return std::log2(value);
		}
#else
		return std::log2(value);
#endif
	}

	/**
	 * @brief The decimal logarithm: log10(value); exact for a power of ten. A negative value gives a NaN, ±0 gives -∞.
	 * @note With EMERAUDE_PORTABLE_FLOATING_POINT (docs/integration.md) a float goes to the correctly rounded function of
	 * Math/CorrectlyRounded.hpp: the same bits on every platform, where the C libraries differ (glibc, Apple, MSVC). A
	 * double, and a build without the option, go to the standard library. Use it where the result must be the same on
	 * every OS (generated geometry, textures and terrain, the physics step).
	 * @tparam number_t The type of floating point number.
	 * @param value The argument.
	 * @return number_t
	 */
	template< typename number_t >
	[[nodiscard]]
	inline
	number_t
	logarithm10 (number_t value) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
		if constexpr ( std::is_same_v< number_t, float > )
		{
			return CorrectlyRounded::log10(value);
		}
		else
		{
			return std::log10(value);
		}
#else
		return std::log10(value);
#endif
	}

	/**
	 * @brief The power: base^exponent, pow(base, exponent), with C's special values (x^0 = 1, 1^y = 1, a negative base with a
	 * non-integer exponent gives a NaN).
	 * @note With EMERAUDE_PORTABLE_FLOATING_POINT (docs/integration.md) a float goes to the correctly rounded function of
	 * Math/CorrectlyRounded.hpp: the same bits on every platform, where the C libraries differ (glibc, Apple, MSVC). A
	 * double, and a build without the option, go to the standard library. Use it where the result must be the same on
	 * every OS (generated geometry, textures and terrain, the physics step).
	 * A structural integer exponent (a square, a cube) is written as multiplications, not through this function.
	 * @tparam number_t The type of floating point number.
	 * @param base The base.
	 * @param exponent The exponent.
	 * @return number_t
	 */
	template< typename number_t >
	[[nodiscard]]
	inline
	number_t
	power (number_t base, number_t exponent) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
		if constexpr ( std::is_same_v< number_t, float > )
		{
			return CorrectlyRounded::pow(base, exponent);
		}
		else
		{
			return std::pow(base, exponent);
		}
#else
		return std::pow(base, exponent);
#endif
	}

	/**
	 * @brief The hyperbolic tangent: tanh(value), in [-1, 1].
	 * @note With EMERAUDE_PORTABLE_FLOATING_POINT (docs/integration.md) a float goes to the correctly rounded function of
	 * Math/CorrectlyRounded.hpp: the same bits on every platform, where the C libraries differ (glibc, Apple, MSVC). A
	 * double, and a build without the option, go to the standard library. Use it where the result must be the same on
	 * every OS (generated geometry, textures and terrain, the physics step).
	 * @tparam number_t The type of floating point number.
	 * @param value The argument.
	 * @return number_t
	 */
	template< typename number_t >
	[[nodiscard]]
	inline
	number_t
	hyperbolicTangent (number_t value) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
		if constexpr ( std::is_same_v< number_t, float > )
		{
			return CorrectlyRounded::tanh(value);
		}
		else
		{
			return std::tanh(value);
		}
#else
		return std::tanh(value);
#endif
	}

	/**
	 * @brief Performs cotan of an angle in degree.
	 * @todo Can be marked 'constexpr' in C++23
	 * @tparam number_t The type of floating point number. Default float.
	 * @param degree The angle to compute.
	 * @return number_t
	 */
	template< typename number_t = float >
	[[nodiscard]]
	number_t
	cotan (number_t degree) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
		degree = Radian(degree);

		return cosine(degree) / sine(degree);
	}

	/**
	 * @brief Performs fast cotan of an angle in degree.
	 * @todo Can be marked 'constexpr' in C++23
	 * @tparam number_t The type of floating point number. Default float.
	 * @param degree The angle to compute.
	 * @return number_t
	 */
	template< typename number_t = float >
	[[nodiscard]]
	number_t
	fastCotan (number_t degree) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
		return tangent(Radian< number_t >(QuartRevolution< number_t >) - Radian(degree));
	}

	/**
	 * @brief An integral or floating point type (std::is_arithmetic_v), as a concept: a type-constraint
	 * (`template< Arithmetic T >`) where a requires-clause would also do.
	 * @note ⚠️ An alias template is constrained by a type-constraint, never by a requires-clause: cppcheck 2.22 (and
	 * its development version, 2026-10-19) cannot parse `template< typename T > requires (...) using X = ...;` and
	 * abandons every translation unit that includes one.
	 * @note Parameter of the concept: `value_t` is the tested type (clang's -Wdocumentation refuses a tparam command on a concept).
	 */
	template< typename value_t >
	concept Arithmetic = std::is_arithmetic_v< value_t >;

	/**
	 * @brief A type linearInterpolation() and cosineInterpolation() accept: `a + (b - a) * t` is defined and gives the
	 * type back — scalars, and the vectors and matrices of this library. The cubic, Catmull-Rom and Hermite
	 * interpolations stay scalar-only.
	 * @note Explicit since 2026-09-26: the constraints used to read `requires (is_arithmetic_v< number_t >, …)`, a COMMA
	 * expression that checked only its second half, and vectors and matrices got in through that hole (the engine's
	 * Sequence.cpp, and this library's CartesianFrame.hpp and Grid.hpp). They are now accepted on purpose, and anything
	 * else is refused.
	 * @note Parameters of the concept: `value_t` is the interpolated type, `scale_t` the type of the interpolation factor.
	 */
	template< typename value_t, typename scale_t >
	concept LinearlyInterpolable = requires (const value_t & operandA, const value_t & operandB, scale_t factor) {
		{ operandA + ((operandB - operandA) * factor) } -> std::convertible_to< value_t >;
	};

	/**
	 * @brief Performs a linear interpolation between values: operandA at factor 0, operandB at factor 1.
	 * @tparam number_t The type of number (or any LinearlyInterpolable type). Default float.
	 * @tparam scale_number_t The type of floating point number for the scale. Default float.
	 * @param operandA The operand A.
	 * @param operandB The operand B.
	 * @param factor The interpolation factor from 0.0 to 1.0.
	 * @return number_t
	 */
	template< typename number_t = float, typename scale_number_t = float >
	[[nodiscard]]
	constexpr
	number_t
	linearInterpolation (number_t operandA, number_t operandB, scale_number_t factor) noexcept
		requires (LinearlyInterpolable< number_t, scale_number_t > && std::is_floating_point_v< scale_number_t >)
	{
		return operandA + ((operandB - operandA) * factor);
	}

	/**
	 * @brief Performs a cosine interpolation between values.
	 * @todo Can be marked 'constexpr' in C++23
	 * @tparam number_t The type of number. Default float.
	 * @tparam scale_number_t The type of floating point number for the scale. Default float.
	 * @param operandA The first value.
	 * @param operandB The second value.
	 * @param factor The interpolation factor from 0.0 to 1.0.
	 * @return number_t
	 */
	template< typename number_t = float, typename scale_number_t = float >
	[[nodiscard]]
	number_t
	cosineInterpolation (number_t operandA, number_t operandB, scale_number_t factor) noexcept
		requires (LinearlyInterpolable< number_t, scale_number_t > && std::is_floating_point_v< scale_number_t >)
	{
		/* Cosine version only modifies 'factor' before performing a simple linear interpolation. */
		factor = (static_cast< scale_number_t >(1) - cosine(factor * std::numbers::pi_v< scale_number_t >)) / static_cast< scale_number_t >(2);

		return linearInterpolation(operandA, operandB, factor);
	}

	/**
	 * @brief Performs a cubic interpolation between values.
	 * @tparam number_t The type of number. Default float.
	 * @tparam scale_number_t The type of floating point number for the scale. Default float.
	 * @param valueA The first value.
	 * @param valueB The second value.
	 * @param valueC The third value.
	 * @param valueD The fourth value.
	 * @param factor The interpolation factor from 0.0 to 1.0.
	 * @return number_t
	 */
	template< typename number_t = float, typename scale_number_t = float >
	[[nodiscard]]
	number_t
	cubicInterpolation (number_t valueA, number_t valueB, number_t valueC, number_t valueD, scale_number_t factor) noexcept
		requires (std::is_arithmetic_v< number_t > && std::is_floating_point_v< scale_number_t >)
	{
		const auto tmpA = valueD - valueC - valueA + valueB;
		const auto tmpB = valueA - valueB - tmpA;
		const auto tmpC = valueC - valueA;
		const auto tmpD = valueB;

#ifdef OPTIMIZED
		return (((((tmpA * factor) + tmpB) * factor) + tmpC) * factor) + tmpD;
#else
		const auto factor2 = factor * factor;

		return tmpA * factor * factor2 + tmpB * factor2 + tmpC * factor + tmpD;
#endif
	}

	/**
	 * @brief Performs 1D cubic interpolation (Catmull-Rom spline).
	 * @tparam data_t The type of number. Default float.
	 * @param p0 Value at x = -1
	 * @param p1 Value at x = 0
	 * @param p2 Value at x = +1
	 * @param p3 Value at x = +2
	 * @param factor Fractional position between p1 and p2 (0 <= t < 1).
	 * @return Interpolated value.
	 */
	template< typename data_t = float >
	[[nodiscard]]
	data_t
	cubicInterpolationCatmullRom (data_t p0, data_t p1, data_t p2, data_t p3, data_t factor) noexcept
		requires (std::is_floating_point_v< data_t >)
	{
		constexpr auto Half = static_cast< data_t >(0.5F);

		const data_t t2 = factor * factor;
		const data_t t3 = t2 * factor;

		data_t result =
			(Half * (-p0 + (static_cast< data_t >(3) * p1) - (static_cast< data_t >(3) * p2) + p3) * t3) +
			(Half * ((static_cast< data_t >(2) * p0) - (static_cast< data_t >(5) * p1) + (static_cast< data_t >(4) * p2) - p3) * t2) +
			(Half * (-p0 + p2) * factor) +
			p1;

		return result;
	}

	/**
	 * @brief Performs a cubic (Catmull-Rom) interpolation between values.
	 * @tparam number_t The type of number. Default float.
	 * @tparam scale_number_t The type of floating point number for the scale. Default float.
	 * @param valueA The first value.
	 * @param valueB The second value.
	 * @param valueC The third value.
	 * @param valueD The fourth value.
	 * @param factor The interpolation factor from 0.0 to 1.0.
	 * @return number_t
	 */
	template< typename number_t = float, typename scale_number_t = float >
	[[nodiscard]]
	number_t
	cubicCatmullRomInterpolation (number_t valueA, number_t valueB, number_t valueC, number_t valueD, scale_number_t factor) noexcept
		requires (std::is_arithmetic_v< number_t > && std::is_floating_point_v< scale_number_t >)
	{
		const auto tmpA = (static_cast< scale_number_t >(-0.5) * valueA) + (static_cast< scale_number_t >(1.5) * valueB) - (static_cast< scale_number_t >(1.5) * valueC) + (static_cast< scale_number_t >(0.5) * valueD);
		const auto tmpB = valueA - (static_cast< scale_number_t >(2.5) * valueB) + (static_cast< scale_number_t >(2) * valueC) - (static_cast< scale_number_t >(0.5) * valueD);
		const auto tmpC = (static_cast< scale_number_t >(-0.5) * valueA) + (static_cast< scale_number_t >(0.5) * valueC);
		const auto tmpD = valueB;

#ifdef OPTIMIZED
		return (((((tmpA * factor) + tmpB) * factor) + tmpC) * factor) + tmpD;
#else
		const auto factor2 = factor * factor;

		return tmpA * factor * factor2 + tmpB * factor2 + tmpC * factor + tmpD;
#endif
	}

	/**
	 * @brief Performs a Hermite interpolation between values.
	 * @tparam number_t The type of number. Default float.
	 * @tparam scale_number_t The type of floating point number for the scale. Default float.
	 * @param valueA The first value.
	 * @param valueB The second value.
	 * @param valueC The third value.
	 * @param valueD The fourth value.
	 * @param factor The factor between 0 and 1.
	 * @param tension 1 is high, 0 normal, -1 is low.
	 * @param bias 0 is even, positive is towards first segment, negative towards the other.
	 * @return number_t
	 */
	template< typename number_t = float, typename scale_number_t = float >
	[[nodiscard]]
	number_t
	hermiteInterpolate (number_t valueA, number_t valueB, number_t valueC, number_t valueD, scale_number_t factor, scale_number_t tension, scale_number_t bias) noexcept
		requires (std::is_arithmetic_v< number_t > && std::is_floating_point_v< scale_number_t >)
	{
		const auto factor2 = factor * factor;
		const auto factor3 = factor2 * factor;

		const auto tmpA = (static_cast< scale_number_t >(2) * factor3) - (static_cast< scale_number_t >(3) * factor2) + static_cast< scale_number_t >(1);
		const auto tmpB = factor3 - (static_cast< scale_number_t >(2) * factor2) + factor;
		const auto tmpC = factor3 - factor2;
		const auto tmpD = (-static_cast< scale_number_t >(2) * factor3) + (static_cast< scale_number_t >(3) * factor2);

		auto mult0 = (valueB - valueA) * (static_cast< scale_number_t >(1) + bias) * (static_cast< scale_number_t >(1) - tension) * static_cast< scale_number_t >(0.5);
		mult0 += (valueC - valueB) * (static_cast< scale_number_t >(1) - bias) * (static_cast< scale_number_t >(1) - tension) * static_cast< scale_number_t >(0.5);

		auto mult1 = (valueC - valueB) * (static_cast< scale_number_t >(1) + bias) * (static_cast< scale_number_t >(1) - tension) * static_cast< scale_number_t >(0.5);
		mult1 += (valueD - valueC) * (static_cast< scale_number_t >(1) - bias) * (static_cast< scale_number_t >(1) - tension) * static_cast< scale_number_t >(0.5);

		return (tmpA * valueB) + (tmpB * mult0) + (tmpC * mult1) + (tmpD * valueC);
	}

	/**
	 * @brief Performs a GLTF-style cubic spline interpolation with explicit in/out tangents.
	 * @note This is the cubic Hermite basis used by the GLTF 2.0 animation samplers. The tangents
	 * are scaled by the segment duration (delta = endTime - startTime), per the specification. For
	 * quaternion rotations the result must be normalized by the caller.
	 * @tparam data_t The interpolated value type — scalar, Vector or Quaternion (anything supporting
	 * data_t + data_t and data_t * scale_number_t).
	 * @tparam scale_number_t The floating point type for the factor and delta. Default float.
	 * @param startValue The value at the start keyframe.
	 * @param startOutTangent The OUT tangent of the start keyframe.
	 * @param endValue The value at the end keyframe.
	 * @param endInTangent The IN tangent of the end keyframe.
	 * @param delta The segment duration (endTime - startTime); scales the tangents.
	 * @param factor The normalized position within the segment, in [0, 1].
	 * @return data_t
	 */
	template< typename data_t, typename scale_number_t = float >
	[[nodiscard]]
	data_t
	cubicSplineInterpolation (const data_t & startValue, const data_t & startOutTangent, const data_t & endValue, const data_t & endInTangent, scale_number_t delta, scale_number_t factor) noexcept
		requires (std::is_floating_point_v< scale_number_t >)
	{
		const auto factor2 = factor * factor;
		const auto factor3 = factor2 * factor;

		/* Hermite basis functions (GLTF cubic). */
		const auto h00 = (static_cast< scale_number_t >(2) * factor3) - (static_cast< scale_number_t >(3) * factor2) + static_cast< scale_number_t >(1);
		const auto h10 = factor3 - (static_cast< scale_number_t >(2) * factor2) + factor;
		const auto h01 = (static_cast< scale_number_t >(-2) * factor3) + (static_cast< scale_number_t >(3) * factor2);
		const auto h11 = factor3 - factor2;

		return (startValue * h00) + (startOutTangent * (h10 * delta)) + (endValue * h01) + (endInTangent * (h11 * delta));
	}

	/**
	 * @brief Normalizes a value.
	 * @tparam input_number_t The type of input number. Default float.
	 * @tparam output_number_t The type of output number. Default float.
	 * @param value The value.
	 * @param scale The scale of the value.
	 * @return output_number_t
	 */
	template< typename input_number_t = float, typename output_number_t = float >
	[[nodiscard]]
	constexpr
	output_number_t
	normalize (input_number_t value, input_number_t scale) noexcept
		requires (std::is_arithmetic_v< input_number_t > && std::is_arithmetic_v< output_number_t >)
	{
		return scale > 0 ? static_cast< output_number_t >(value / scale) : 0;
	}

	/**
	 * @brief Computes a circle circumference.
	 * @tparam number_t The type of floating point number. Default float.
	 * @param radius The radius.
	 * @return number_t
	 */
	template< typename number_t = float >
	[[nodiscard]]
	constexpr
	number_t
	circleCircumference (number_t radius) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
		return radius > 0 ? 2 * std::numbers::pi_v< number_t > * radius : 0;
	}

	/**
	 * @brief Computes a circle area.
	 * @tparam number_t The type of floating point number. Default float.
	 * @param radius The radius.
	 * @return number_t
	 */
	template< typename number_t = float >
	[[nodiscard]]
	constexpr
	number_t
	circleArea (number_t radius) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
		return radius > 0 ? std::numbers::pi_v< number_t > * (radius * radius) : 0;
	}

	/**
	 * @brief Computes a sphere volume.
	 * @note A float radius is cubed by multiplications (the same bits on every OS); a double one through std::pow.
	 * @todo Can be marked 'constexpr' in C++26 (std::pow)
	 * @tparam number_t The type of floating point number. Default float.
	 * @param radius The radius.
	 * @return number_t
	 */
	template< typename number_t = float >
	[[nodiscard]]
	number_t
	sphereVolume (number_t radius) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
		if ( radius <= 0 )
		{
			return 0;
		}

		if constexpr ( std::is_same_v< number_t, float > )
		{
			/* The cube as multiplications in double: a float's square is exact there, so the cube is rounded once, the
			 * bits of a correctly rounded std::pow(radius, 3) — the same on every OS, where the libraries' pow differ. */
			const auto wide = static_cast< double >(radius);

			return static_cast< number_t >(4) / static_cast< number_t >(3) * std::numbers::pi_v< number_t > * static_cast< number_t >((wide * wide) * wide);
		}
		else
		{
			return static_cast< number_t >(4) / static_cast< number_t >(3) * std::numbers::pi_v< number_t > * static_cast< number_t >(std::pow(radius, 3));
		}
	}

	/**
	 * @brief Returns the delta between two numbers.
	 * @tparam number_t The type of number. Default float.
	 * @param operandA The first value.
	 * @param operandB The second value.
	 * @return number_t
	 */
	template< typename number_t = float >
	[[nodiscard]]
	constexpr
	number_t
	delta (number_t operandA, number_t operandB) noexcept
		requires (std::is_arithmetic_v< number_t >)
	{
		return operandA > operandB ? operandA - operandB : operandB - operandA;
	}

	/**
	 * @brief Returns the scale difference between two numbers.
	 * @tparam number_t The type of number. Default float.
	 * @param operandA The first value.
	 * @param operandB The second value.
	 * @return number_t
	 */
	template< typename number_t = float >
	[[nodiscard]]
	constexpr
	number_t
	difference (number_t operandA, number_t operandB) noexcept
		requires (std::is_arithmetic_v< number_t >)
	{
		return operandA > operandB ? (operandA - operandB) / operandB : (operandB - operandA) / operandA;
	}

	/**
	 * @brief Returns the reciprocal.
	 * @tparam number_t The type of floating point number. Default float.
	 * @param value The value.
	 * @return number_t
	 */
	template< typename number_t = float >
	[[nodiscard]]
	constexpr
	number_t
	reciprocal (number_t value) noexcept
		requires (std::is_floating_point_v< number_t >)
	{
		return static_cast< number_t >(1) / value;
	}

	/**
	 * @brief Returns the reciprocal square root.
	 * @todo Can be marked 'constexpr' in C++26 (std::sqrt)
	 * @tparam number_t The type of floating point number. Default float.
	 * @param value The value.
	 * @return number_t
	 */
	template< typename number_t = float >
	[[nodiscard]]
	number_t
	reciprocalSquareRoot (number_t value)
		requires (std::is_floating_point_v< number_t >)
	{
		return static_cast< number_t >(1) / std::sqrt(value);
	}

	/**
	 * @brief Returns the number of time a value is divisible by another without getting into decimal.
	 * @note This is a naive function. Use std::log2().
	 * @tparam integral_t The type of integral number. Default uint32_t.
	 * @param value The value.
	 * @param division The division.
	 * @return size_t
	 */
	template< typename integral_t = uint32_t >
	[[nodiscard]]
	size_t
	timesDivisible (integral_t value, integral_t division) noexcept
		requires (std::is_integral_v< integral_t >)
	{
		size_t count = 0;

		while ( value % division == 0 )
		{
			value /= division;

			count++;
		}

		return count;
	}

	/**
	 * @brief Returns the number of time requested to fit the alignment.
	 * @todo Can be marked 'constexpr' in C++23 (std::ceil)
	 * @tparam integral_t The type of integral number. Default uint32_t.
	 * @param value The value to align.
	 * @param alignment A fixed value for the alignment.
	 * @return size_t
	 */
	template< typename integral_t = uint32_t >
	[[nodiscard]]
	integral_t
	alignCount (integral_t value, integral_t alignment)
		requires (std::is_integral_v< integral_t >)
	{
		return static_cast< integral_t >(std::ceil(static_cast< float >(value) / static_cast< float >(alignment)));
	}

	/**
	 * @brief Returns the average of numbers in a vector.
	 * @tparam number_t A type of number. Default float.
	 * @param numbers A reference to a vector of numbers.
	 * @return number_t
	 */
	template< typename number_t = float >
	[[nodiscard]]
	number_t
	average (const std::vector< number_t > & numbers)
		requires (std::is_arithmetic_v< number_t >)
	{
		if ( numbers.empty() )
		{
			return static_cast< number_t >(0);
		}

		return std::accumulate(numbers.cbegin(), numbers.cend(), number_t{0}) / static_cast< number_t >(numbers.size());
	}

	/**
	 * @brief Checks if a number is a power of two.
	 * @param value The value to check.
	 * @return True if value is a power of two, false otherwise.
	 */
	template< typename integral_t = uint32_t >
	[[nodiscard]]
	static constexpr
	bool
	isPowerOfTwo (integral_t value) noexcept
		requires (std::is_arithmetic_v< integral_t >)
	{
		return value > 0 && (value & (value - 1)) == 0;
	}

	/**
	 * @brief Returns the smallest power of two greater than or equal to a value.
	 * @note Useful for algorithms that require power-of-two sizes (e.g. diamond-square grids):
	 * snap an arbitrary size up to a valid one instead of rejecting it.
	 * @param value The value to round up.
	 * @return The next power of two greater than or equal to value; 1 for 0 or 1.
	 */
	template< typename integral_t = uint32_t >
	[[nodiscard]]
	static constexpr
	integral_t
	nextPowerOfTwo (integral_t value) noexcept
		requires (std::is_unsigned_v< integral_t >)
	{
		return value <= 1 ? integral_t{1} : std::bit_ceil(value);
	}

	/**
	 * @brief Decodes an IEEE 754 binary16 (half-float) bit pattern into a float.
	 * @note Exact for each of the 65 536 patterns: binary16 is a subset of binary32. A signed zero keeps its sign, a
	 * subnormal half becomes a normal float, an infinity stays one, and a NaN keeps its sign and its payload (in the
	 * upper mantissa bits). No loop, no table: usable in a constant expression and per pixel (the read-back of an
	 * R16G16B16A16_SFLOAT image).
	 * @param bits The 16 bits of the half-float.
	 * @return float
	 */
	[[nodiscard]]
	constexpr
	float
	halfToFloat (uint16_t bits) noexcept
	{
		const uint32_t sign = static_cast< uint32_t >(bits & 0x8000U) << 16U;
		const uint32_t exponent = (static_cast< uint32_t >(bits) >> 10U) & 0x1FU;
		const uint32_t mantissa = bits & 0x03FFU;

		if ( exponent == 0x1FU )
		{
			/* An infinity (no mantissa) or a NaN (the payload is kept). */
			return std::bit_cast< float >(sign | 0x7F800000U | (mantissa << 13U));
		}

		if ( exponent != 0U )
		{
			/* A normal number: the exponent changes its bias (127 - 15), the mantissa is widened from 10 to 23 bits. */
			return std::bit_cast< float >(sign | ((exponent + 112U) << 23U) | (mantissa << 13U));
		}

		if ( mantissa == 0U )
		{
			/* A signed zero. */
			return std::bit_cast< float >(sign);
		}

		/* A subnormal half (mantissa x 2^-24) is a NORMAL float: its leading bit, at the position p, is brought to the
		 * implicit position 10, and the exponent is p - 24. std::countl_zero() of a 32-bit value is 31 - p. */
		const auto shift = static_cast< uint32_t >(std::countl_zero(mantissa)) - 21U;

		return std::bit_cast< float >(sign | ((113U - shift) << 23U) | (((mantissa << shift) & 0x03FFU) << 13U));
	}

	/**
	 * @brief Encodes a float as an IEEE 754 binary16 (half-float) bit pattern, rounded to the nearest one, ties to even.
	 * @note The inverse of halfToFloat() on its 65 536 patterns. A magnitude of 65 520 or more becomes an infinity: clamp to
	 * 65 504 first when the value must stay finite. A value too small for a normal half becomes a subnormal one, down to 2^-24.
	 * A NaN stays one (quiet), with its sign. Usable in a constant expression.
	 * @param value The value to encode.
	 * @return uint16_t
	 */
	[[nodiscard]]
	constexpr
	uint16_t
	floatToHalf (float value) noexcept
	{
		const auto bits = std::bit_cast< uint32_t >(value);
		const uint32_t sign = (bits >> 16U) & 0x8000U;
		const uint32_t magnitude = bits & 0x7FFFFFFFU;

		if ( magnitude > 0x7F800000U )
		{
			return static_cast< uint16_t >(sign | 0x7E00U | ((magnitude >> 13U) & 0x01FFU));
		}

		/* 65 520, halfway between the largest finite half and the next power of two. */
		if ( magnitude >= 0x477FF000U )
		{
			return static_cast< uint16_t >(sign | 0x7C00U);
		}

		if ( magnitude >= 0x38800000U )
		{
			/* A normal half: the exponent changes its bias (15 - 127). The rounding may carry into the exponent, which is right. */
			const uint32_t rebased = magnitude - 0x38000000U;

			return static_cast< uint16_t >(sign | ((rebased + 0x0FFFU + ((rebased >> 13U) & 1U)) >> 13U));
		}

		/* Under half of the smallest subnormal, 2^-25. */
		if ( magnitude < 0x33000000U )
		{
			return static_cast< uint16_t >(sign);
		}

		/* A subnormal half counts units of 2^-24: the mantissa is shifted by 14 to 24 bits. */
		const uint32_t shift = 126U - (magnitude >> 23U);
		const uint32_t mantissa = (magnitude & 0x007FFFFFU) | 0x00800000U;
		const uint32_t units = mantissa >> shift;
		const uint32_t rest = mantissa & ((1U << shift) - 1U);
		const uint32_t halfway = 1U << (shift - 1U);
		const uint32_t carry = rest > halfway || (rest == halfway && (units & 1U) != 0U) ? 1U : 0U;

		return static_cast< uint16_t >(sign | (units + carry));
	}

}
