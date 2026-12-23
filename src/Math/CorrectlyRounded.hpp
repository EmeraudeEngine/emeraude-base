/*
 * src/Math/CorrectlyRounded.hpp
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
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <numbers>
#include <optional>
#include <ranges>
#include <span>

/**
 * @brief Correctly rounded single-precision sine, cosine, tangent, two-argument arc tangent, arc cosine, arc sine, arc
 * tangent, natural and binary exponentials, natural, binary and decimal logarithms, power and hyperbolic tangent: the
 * float nearest to the exact mathematical value, for every float input — hence the SAME bits on every platform and
 * compiler.
 * @note The C libraries' sinf / cosf / tanf / atan2f are not correctly rounded and differ from each other (glibc 2.41,
 * Apple's libm and the MSVC UCRT give three different results on millions of inputs, small angles included: emeraude-
 * engine run `2026-12-17-multi-libm-float-trig-cross-os-drift`). A computation that must give the same bits on Linux,
 * macOS and Windows (the engine's physics) calls these instead, through the dispatching wrappers of Math/Base.hpp
 * (`Math::sine()`, `cosine()`, `tangent()`, `arcTangent2()`, `arcCosine()`, `arcSine()`, `arcTangent()`, `exponential()`,
 * `exponential2()`, `logarithm()`, `logarithm2()`, `logarithm10()`, `power()`, `hyperbolicTangent()`) under
 * EMERAUDE_PORTABLE_FLOATING_POINT (docs/integration.md, source-tree doc 32).
 *
 * Ported from the CORE-MATH project, https://core-math.gitlabpages.inria.fr/ (INRIA), commit bc3d0280 (2026-12-17):
 * src/binary32/sin/sinf.c, cos/cosf.c and tan/tanf.c (Copyright (c) 2022-2025 Alexei Sibidanov) and
 * atan2/atan2f.c (Copyright (c) 2022-2025 Alexei Sibidanov and Paul Zimmermann); the same commit's acos/acosf.c and
 * asin/asinf.c (Copyright (c) 2023 Alexei Sibidanov) and atan/atanf.c (Copyright (c) 2022-2025 Alexei Sibidanov), ported
 * 2026-12-20; the same commit's exp/expf.c, exp2/exp2f.c and tanh/tanhf.c (Copyright (c) 2023-2025 / 2022-2025 Alexei
 * Sibidanov), log/logf.c (Copyright (c) 2023-2026 Alexei Sibidanov and Paul Zimmermann), log2/log2f.c and log10/log10f.c
 * (Copyright (c) 2022-2026 Alexei Sibidanov) and pow/powf.c (Copyright (c) 2022-2025 Alexei Sibidanov and Paul
 * Zimmermann), ported 2026-12-20. MIT license, reproduced here as it requires (compatible with the LGPLv3 of this file):
 *
 *   Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
 *   documentation files (the "Software"), to deal in the Software without restriction, including without limitation
 *   the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
 *   permit persons to whom the Software is furnished to do so, subject to the following conditions:
 *
 *   The above copyright notice and this permission notice shall be included in all copies or substantial portions of
 *   the Software.
 *
 *   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO
 *   THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
 *   TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *   SOFTWARE.
 *
 * The port keeps every floating-point expression of the original in the same order and grouping (its authors state
 * the correct rounding of that code with or without FMA contraction used "either everywhere or nowhere", and
 * recommend -ffp-contract=off or on: GCC's default -ffp-contract=fast, which fuses across statements, is not covered,
 * CORE-MATH README § FMA contraction; Linux arm64 GCC gave sin(π) one ulp off with it, 2026-12-19. The base's
 * EMERAUDE_COMPILE_OPTIONS carry -ffp-contract=off unconditionally, docs/integration.md). What
 * changed: the type punning goes through std::bit_cast (no union), the 128-bit products through a portable 64 × 64 →
 * 128 multiplication (MSVC has no __int128), roundeven through the 1.5 × 2^52 shift (the same integer, no library
 * call), the integer wrap-arounds through unsigned arithmetic (a signed overflow is undefined behaviour in C++), errno
 * and the floating-point exceptions are not raised (an overflow, an underflow or a division by zero returns its
 * infinity or zero directly; powf.c's save and restore of the inexact flag is gone), and the NaN returned for an
 * invalid argument (an infinity for the sine, cosine and tangent, an argument outside [-1, 1] for the arc cosine and the
 * arc sine, a negative one for the logarithms, a negative base with a non-integer exponent for the power) is
 * std::numeric_limits< float >::quiet_NaN() (the original's 0.0f / 0.0f is 0xFFC00000 on x86-64 and 0x7FC00000 on
 * arm64). A coefficient that equals a std::numbers constant bit for bit is written as that constant (ln 2, log2 e,
 * log10 e, √2 in the exponentials and logarithms: the same double). The rounding mode is assumed to be the default one
 * (to nearest, ties to even), as everywhere in the cascade.
 * Proof: the base suite's golden values (test_MathCorrectlyRounded.cpp), generated by the original C code, and the
 * comparison of the port with the original on every float (source-tree doc 32).
 */
namespace EmEn::Base::Math::CorrectlyRounded
{
	namespace Detail
	{
		/** @brief A 128-bit unsigned value as two 64-bit halves (MSVC has no __int128). */
		struct UInt128 final
		{
			uint64_t low{0};
			uint64_t high{0};
		};

		/** @brief 2 / π, 256 bits, the least significant word first (CORE-MATH's ipi). */
		inline constexpr std::array< uint64_t, 4 > InversePi{0xFE5163ABDEBBC562U, 0xDB6295993C439041U, 0xFC2757D1F534DDC0U, 0xA2F9836E4E441529U};

		/**
		 * @brief The exact 128-bit product of a mantissa and one word of 2 / π, from 32-bit partial products.
		 * @tparam word_t The word of InversePi.
		 * @param mantissa The float's mantissa with its implicit bit (24 bits).
		 * @return UInt128
		 */
		template< std::size_t word_t >
		[[nodiscard]]
		constexpr
		UInt128
		multiplyInversePi (uint64_t mantissa) noexcept
		{
			constexpr uint64_t Factor = InversePi[word_t];
			constexpr uint64_t FactorLow = Factor & 0xFFFFFFFFU;
			constexpr uint64_t FactorHigh = Factor >> 32U;

			const uint64_t mantissaLow = mantissa & 0xFFFFFFFFU;
			const uint64_t mantissaHigh = mantissa >> 32U;

			const uint64_t lowLow = mantissaLow * FactorLow;
			const uint64_t lowHigh = mantissaLow * FactorHigh;
			const uint64_t highLow = mantissaHigh * FactorLow;
			const uint64_t highHigh = mantissaHigh * FactorHigh;

			/* The middle column: at most 3 × (2^32 - 1), no overflow of 64 bits. */
			const uint64_t middle = (lowLow >> 32U) + (lowHigh & 0xFFFFFFFFU) + (highLow & 0xFFFFFFFFU);

			return {
				.low = (middle << 32U) | (lowLow & 0xFFFFFFFFU),
				.high = highHigh + (lowHigh >> 32U) + (highLow >> 32U) + (middle >> 32U)
			};
		}

		/**
		 * @brief Adds a 64-bit value to a 128-bit one (the original's `p += q >> 64`).
		 * @param value The 128-bit value.
		 * @param addend The 64-bit value to add.
		 * @return UInt128
		 */
		[[nodiscard]]
		constexpr
		UInt128
		add (UInt128 value, uint64_t addend) noexcept
		{
			const uint64_t low = value.low + addend;

			return {.low = low, .high = value.high + (low < addend ? 1U : 0U)};
		}

		/** @brief An argument reduced by π / 2 or π / 4: the fraction left and the low bits of the quotient. */
		struct Reduction final
		{
			double fraction{0.0};
			int quotient{0};
		};

		/**
		 * @brief Reads a constant table at an index computed at run time, through a fixed-extent span.
		 * @pre index < count_t (every caller masks or selects it in range).
		 * @param table The table.
		 * @param index The index.
		 * @return value_t
		 */
		template< typename value_t, std::size_t count_t >
		[[nodiscard]]
		constexpr
		value_t
		tableAt (const std::array< value_t, count_t > & table, std::size_t index) noexcept
		{
			return std::span< const value_t, count_t >{table}[index];
		}

		/** @brief 1.5 × 2^52: a double in [2^52, 2^53) has a unit spacing, so adding this shift rounds to an integer. */
		inline constexpr double RoundingShift{0x1.8p52};

		/**
		 * @brief Rounds to the nearest integer, ties to even: (x + 1.5 × 2^52) - 1.5 × 2^52 (the same integer as CORE-MATH's
		 * roundeven_finite()).
		 * @pre |value| < 2^51 (here below 2^31) and the default rounding mode (to nearest, ties to even).
		 * @note Without -ffast-math (refused by the paranoid build) no compiler folds the two additions away.
		 * @param value A finite value.
		 * @param shifted Receives value + 1.5 × 2^52, whose low 32 bits are the integer modulo 2^32.
		 * @return double
		 */
		[[nodiscard]]
		inline
		double
		roundEven (double value, double & shifted) noexcept
		{
			shifted = value + RoundingShift;

			return shifted - RoundingShift;
		}

		/**
		 * @brief The argument reduction of a large float (|x| >= 2^28) by π / 2 (sine, cosine) or π / 4 (tangent):
		 * returns the fractional part and the low bits of the quotient. CORE-MATH's rbig().
		 * @tparam exponentOffset_t 124 for the sine and the cosine, 127 for the tangent.
		 * @param bits The float's bits.
		 * @return Reduction
		 */
		template< int exponentOffset_t >
		[[nodiscard]]
		inline
		Reduction
		reduceLarge (uint32_t bits) noexcept
		{
			const int exponent = static_cast< int >((bits >> 23U) & 0xFFU);
			const uint64_t mantissa = (bits & (~0U >> 9U)) | (1U << 23U);
			const UInt128 p0 = multiplyInversePi< 0 >(mantissa);
			const UInt128 p1 = add(multiplyInversePi< 1 >(mantissa), p0.high);
			const UInt128 p2 = add(multiplyInversePi< 2 >(mantissa), p1.high);
			const UInt128 p3 = add(multiplyInversePi< 3 >(mantissa), p2.high);
			const uint64_t p3h = p3.high;
			const uint64_t p3l = p3.low;
			const uint64_t p2l = p2.low;
			const uint64_t p1l = p1.low;
			/* Called for 127 + 28 <= e < 0xFF, thus 155 <= e <= 254, 28 <= k <= 127 and 5 <= s <= 104 (sine, cosine). */
			const int shift = exponent - exponentOffset_t - 23;
			uint64_t integerBits = 0;
			uint64_t fractionBits = 0;

			if ( shift < 64 )
			{
				integerBits = (p3h << static_cast< unsigned >(shift)) | (p3l >> static_cast< unsigned >(64 - shift));
				fractionBits = (p3l << static_cast< unsigned >(shift)) | (p2l >> static_cast< unsigned >(64 - shift));
			}
			else if ( shift == 64 )
			{
				integerBits = p3l;
				fractionBits = p2l;
			}
			else
			{
				integerBits = (p3l << static_cast< unsigned >(shift - 64)) | (p2l >> static_cast< unsigned >(128 - shift));
				fractionBits = (p2l << static_cast< unsigned >(shift - 64)) | (p1l >> static_cast< unsigned >(128 - shift));
			}

			/* The original's `int i` keeps the low 32 bits; its arithmetic is done unsigned (it wraps). */
			const auto fraction = static_cast< int64_t >(fractionBits);
			const uint32_t sign = (bits >> 31U) != 0 ? 0xFFFFFFFFU : 0U;
			const uint32_t fractionSign = fraction < 0 ? 0xFFFFFFFFU : 0U;
			auto integer = static_cast< uint32_t >(integerBits);

			integer -= fractionSign;

			const double result = static_cast< double >(fraction ^ static_cast< int64_t >(static_cast< int32_t >(sign))) * 0x1p-64;

			integer = (integer ^ sign) - sign;

			return {.fraction = result, .quotient = static_cast< int >(integer)};
		}

		/**
		 * @brief The argument reduction of the sine and the cosine for |x| < 2^28 (CORE-MATH's rltl()).
		 * @param value The float.
		 * @return Reduction
		 */
		[[nodiscard]]
		inline
		Reduction
		reduceSineCosine (float value) noexcept
		{
			const auto x = static_cast< double >(value);
			const double idl = -0x1.b1bbead603d8bp-29 * x;
			const double idh = 0x1.45f306ep+2 * x;
			double shifted = 0.0;
			const double integer = roundEven(idh, shifted);

			/* The original reads the bits of 0x1.8p52 + integer, which is shifted exactly. */
			return {.fraction = (idh - integer) + idl, .quotient = static_cast< int >(static_cast< uint32_t >(std::bit_cast< uint64_t >(shifted)))};
		}

		/**
		 * @brief The argument reduction of the sine and the cosine for the smaller arguments (CORE-MATH's rltl0()).
		 * @param x The argument.
		 * @return Reduction
		 */
		[[nodiscard]]
		inline
		Reduction
		reduceSineCosineSmall (double x) noexcept
		{
			const double idh = 0x1.45f306dc9c883p+2 * x;
			double shifted = 0.0;
			const double integer = roundEven(idh, shifted);

			/* The original reads the bits of 0x1.8p52 + integer, which is shifted exactly. */
			return {.fraction = idh - integer, .quotient = static_cast< int >(static_cast< uint32_t >(std::bit_cast< uint64_t >(shifted)))};
		}

		/** @brief An input whose correct rounding the polynomial misses, with its value as two floats. */
		struct HardCase final
		{
			uint32_t bits{0};
			float high{0.0F};
			float low{0.0F};
		};

		/** @brief The table index of a quotient (the original's `ia & 31`, two's complement). */
		[[nodiscard]]
		constexpr
		std::size_t
		tableIndex (int quotient, uint32_t offset) noexcept
		{
			return static_cast< std::size_t >((static_cast< uint32_t >(quotient) + offset) & 31U);
		}

		/* The polynomials and the table shared by the sine and the cosine. */
		inline constexpr std::array< double, 4 > SineCosineB{0x1.3bd3cc9be45dcp-6, -0x1.03c1f081b0833p-14, 0x1.55d3c6fc9ac1fp-24, -0x1.e1d3ff281b40dp-35};
		inline constexpr std::array< double, 4 > SineCosineA{0x1.921fb54442d17p-3, -0x1.4abbce6256a39p-10, 0x1.466bc5a518c16p-19, -0x1.32bdc61074ff6p-29};
		/* sin(k π / 16), k = 0..31 (the cosine reads it shifted by 8). */
		inline constexpr std::array< double, 32 > SineTable{
			0x0p+0, 0x1.8f8b83c69a60bp-3, 0x1.87de2a6aea963p-2, 0x1.1c73b39ae68c8p-1,
			0x1.6a09e667f3bcdp-1, 0x1.a9b66290ea1a3p-1, 0x1.d906bcf328d46p-1, 0x1.f6297cff75cbp-1,
			0x1p+0, 0x1.f6297cff75cbp-1, 0x1.d906bcf328d46p-1, 0x1.a9b66290ea1a3p-1,
			0x1.6a09e667f3bcdp-1, 0x1.1c73b39ae68c8p-1, 0x1.87de2a6aea963p-2, 0x1.8f8b83c69a60bp-3,
			0x0p+0, -0x1.8f8b83c69a60bp-3, -0x1.87de2a6aea963p-2, -0x1.1c73b39ae68c8p-1,
			-0x1.6a09e667f3bcdp-1, -0x1.a9b66290ea1a3p-1, -0x1.d906bcf328d46p-1, -0x1.f6297cff75cbp-1,
			-0x1p+0, -0x1.f6297cff75cbp-1, -0x1.d906bcf328d46p-1, -0x1.a9b66290ea1a3p-1,
			-0x1.6a09e667f3bcdp-1, -0x1.1c73b39ae68c8p-1, -0x1.87de2a6aea963p-2, -0x1.8f8b83c69a60bp-3
		};
		/* cos(k π / 16), k = 0..31 (the sine reads it shifted by 8). */
		inline constexpr std::array< double, 32 > CosineTable{
			0x1p+0, 0x1.f6297cff75cbp-1, 0x1.d906bcf328d46p-1, 0x1.a9b66290ea1a3p-1,
			0x1.6a09e667f3bcdp-1, 0x1.1c73b39ae68c8p-1, 0x1.87de2a6aea963p-2, 0x1.8f8b83c69a60bp-3,
			0x0p+0, -0x1.8f8b83c69a60bp-3, -0x1.87de2a6aea963p-2, -0x1.1c73b39ae68c8p-1,
			-0x1.6a09e667f3bcdp-1, -0x1.a9b66290ea1a3p-1, -0x1.d906bcf328d46p-1, -0x1.f6297cff75cbp-1,
			-0x1p+0, -0x1.f6297cff75cbp-1, -0x1.d906bcf328d46p-1, -0x1.a9b66290ea1a3p-1,
			-0x1.6a09e667f3bcdp-1, -0x1.1c73b39ae68c8p-1, -0x1.87de2a6aea963p-2, -0x1.8f8b83c69a60bp-3,
			0x0p+0, 0x1.8f8b83c69a60bp-3, 0x1.87de2a6aea963p-2, 0x1.1c73b39ae68c8p-1,
			0x1.6a09e667f3bcdp-1, 0x1.a9b66290ea1a3p-1, 0x1.d906bcf328d46p-1, 0x1.f6297cff75cbp-1
		};

		/** @brief The four inputs the sine's polynomial misses (CORE-MATH's as_sinf_database()). */
		inline constexpr std::array< HardCase, 4 > SineHardCases{{
			{.bits = std::bit_cast< uint32_t >(0x1.33333p+13F), .high = -0x1.63f4bap-2F, .low = -0x1p-27F},
			{.bits = std::bit_cast< uint32_t >(0x1.75b8a2p-1F), .high = 0x1.55688ap-1F, .low = -0x1p-26F},
			{.bits = std::bit_cast< uint32_t >(0x1.4f0654p+0F), .high = 0x1.ee836cp-1F, .low = -0x1p-26F},
			{.bits = std::bit_cast< uint32_t >(0x1.2d97c8p+3F), .high = -0x1.99bc5ap-26F, .low = -0x1p-51F}
		}};

		/** @brief The five inputs the cosine's polynomial misses (CORE-MATH's as_cosf_database()). */
		inline constexpr std::array< HardCase, 5 > CosineHardCases{{
			{.bits = std::bit_cast< uint32_t >(0x1.2d97c8p+2F), .high = 0x1.99bc5cp-27F, .low = -0x1p-52F},
			{.bits = std::bit_cast< uint32_t >(0x1.4555p+51F), .high = 0x1.115d7ep-1F, .low = -0x1p-26F},
			{.bits = std::bit_cast< uint32_t >(0x1.48a858p+54F), .high = 0x1.f48148p-2F, .low = 0x1p-27F},
			{.bits = std::bit_cast< uint32_t >(0x1.3170fp+63F), .high = 0x1.fe2976p-1F, .low = 0x1p-26F},
			{.bits = std::bit_cast< uint32_t >(0x1.2b9622p+67F), .high = 0x1.f0285ep-1F, .low = -0x1p-26F}
		}};

		/**
		 * @brief The sine of a hard case, nothing when the input is not one.
		 * @param x The float.
		 * @return std::optional< float >
		 */
		[[nodiscard]]
		inline
		std::optional< float >
		sineHardCase (float x) noexcept
		{
			const uint32_t magnitude = std::bit_cast< uint32_t >(x) & (~0U >> 1U);

			for ( const auto & hardCase : SineHardCases )
			{
				if ( hardCase.bits == magnitude )
				{
					const float sign = std::copysign(1.0F, x);

					return (sign * hardCase.high) + (sign * hardCase.low);
				}
			}

			return std::nullopt;
		}

		/**
		 * @brief The cosine of a hard case, nothing when the input is not one.
		 * @param x The float.
		 * @return std::optional< float >
		 */
		[[nodiscard]]
		inline
		std::optional< float >
		cosineHardCase (float x) noexcept
		{
			const uint32_t magnitude = std::bit_cast< uint32_t >(x) & (~0U >> 1U);

			for ( const auto & hardCase : CosineHardCases )
			{
				if ( hardCase.bits == magnitude )
				{
					return hardCase.high + hardCase.low;
				}
			}

			return std::nullopt;
		}

		/**
		 * @brief The sine for |x| > 2^26 and the non-finite values (CORE-MATH's as_sinf_big()).
		 * @param x The float.
		 * @return float
		 */
		[[nodiscard]]
		inline
		float
		sineLarge (float x) noexcept
		{
			const auto bits = std::bit_cast< uint32_t >(x);

			if ( (bits << 1U) >= (0xFFU << 24U) )
			{
				/* A NaN (propagated) or an infinity (invalid). */
				return (bits << 9U) != 0 ? x + x : std::numeric_limits< float >::quiet_NaN();
			}

			const auto [z, quotient] = reduceLarge< 124 >(bits);
			const double z2 = z * z;
			const double z4 = z2 * z2;
			const double aa = (SineCosineA[0] + (z2 * SineCosineA[1])) + (z4 * (SineCosineA[2] + (z2 * SineCosineA[3])));
			const double bb = (SineCosineB[0] + (z2 * SineCosineB[1])) + (z4 * (SineCosineB[2] + (z2 * SineCosineB[3])));
			const double s0 = tableAt(SineTable, tableIndex(quotient, 0U));
			const double c0 = tableAt(SineTable, tableIndex(quotient, 8U));

			return static_cast< float >(s0 + (z * ((aa * c0) - (bb * (z * s0)))));
		}

		/**
		 * @brief The cosine for |x| > 2^26 and the non-finite values (CORE-MATH's as_cosf_big()).
		 * @param x The float.
		 * @return float
		 */
		[[nodiscard]]
		inline
		float
		cosineLarge (float x) noexcept
		{
			const auto bits = std::bit_cast< uint32_t >(x);

			if ( (bits << 1U) >= (0xFFU << 24U) )
			{
				return (bits << 9U) != 0 ? x + x : std::numeric_limits< float >::quiet_NaN();
			}

			const auto [z, quotient] = reduceLarge< 124 >(bits);
			const double z2 = z * z;
			const double z4 = z2 * z2;
			const double aa = (SineCosineA[0] + (z2 * SineCosineA[1])) + (z4 * (SineCosineA[2] + (z2 * SineCosineA[3])));
			const double bb = (SineCosineB[0] + (z2 * SineCosineB[1])) + (z4 * (SineCosineB[2] + (z2 * SineCosineB[3])));
			const double s0 = tableAt(CosineTable, tableIndex(quotient, 8U));
			const double c0 = tableAt(CosineTable, tableIndex(quotient, 0U));
			const double r = c0 + (z * ((aa * s0) - (bb * (z * c0))));
			const uint64_t tail = (std::bit_cast< uint64_t >(r) + 6U) & (~uint64_t{0} >> 36U);

			if ( tail <= 12U )
			{
				if ( const auto hardCase = cosineHardCase(x) )
				{
					return *hardCase;
				}
			}

			return static_cast< float >(r);
		}

		/**
		 * @brief The argument reduction of the tangent for |x| < 2^28 (CORE-MATH tanf.c's rltl()).
		 * @param value The float.
		 * @return Reduction
		 */
		[[nodiscard]]
		inline
		Reduction
		reduceTangent (float value) noexcept
		{
			const auto x = static_cast< double >(value);
			/* idh is representable on 28 bits and x on 24: idh is exact. */
			const double idl = -0x1.b1bbead603d8bp-32 * x;
			const double idh = 0x1.45f306ep-1 * x;
			double shifted = 0.0;
			const double integer = roundEven(idh, shifted);

			return {.fraction = (idh - integer) + idl, .quotient = static_cast< int >(static_cast< int64_t >(integer))};
		}

		/** @brief The eight inputs the tangent's rational approximation misses. */
		inline constexpr std::array< HardCase, 8 > TangentHardCases{{
			{.bits = std::bit_cast< uint32_t >(0x1.143ec4p+0F), .high = 0x1.ddf9f6p+0F, .low = -0x1.891d24p-52F},
			{.bits = std::bit_cast< uint32_t >(0x1.ada6aap+27F), .high = 0x1.e80304p-3F, .low = 0x1.419f46p-58F},
			{.bits = std::bit_cast< uint32_t >(0x1.af61dap+48F), .high = 0x1.60d1c8p-2F, .low = -0x1.2d6c3ap-55F},
			{.bits = std::bit_cast< uint32_t >(0x1.0088bcp+52F), .high = 0x1.ca1edp+0F, .low = 0x1.f6053p-53F},
			{.bits = std::bit_cast< uint32_t >(0x1.f90dfcp+72F), .high = 0x1.597f9cp-1F, .low = 0x1.925978p-53F},
			{.bits = std::bit_cast< uint32_t >(0x1.cc4e22p+85F), .high = -0x1.f33584p+1F, .low = 0x1.d7254ap-51F},
			{.bits = std::bit_cast< uint32_t >(0x1.a6ce12p+86F), .high = -0x1.c5612ep-1F, .low = -0x1.26c33ep-53F},
			{.bits = std::bit_cast< uint32_t >(0x1.6a0b76p+102F), .high = -0x1.e42a1ep+0F, .low = -0x1.1dc906p-52F}
		}};

		/* The two-argument arc tangent's helpers (double-double arithmetic). */

		/** @brief An unevaluated sum high + low, |low| <= ulp(high) / 2 (a double-double). */
		struct DoubleDouble final
		{
			double high{0.0};
			double low{0.0};
		};

		/**
		 * @brief Fast two-sum: high + low = augend + addend exactly (CORE-MATH's fast_two_sum()).
		 * @pre |augend| >= |addend|.
		 * @param augend The larger term.
		 * @param addend The smaller term.
		 * @return DoubleDouble
		 */
		[[nodiscard]]
		inline
		DoubleDouble
		fastTwoSum (double augend, double addend) noexcept
		{
			const double s = augend + addend;
			const double z = s - augend;

			return {.high = s, .low = addend - z};
		}

		/**
		 * @brief The sum of two double-double values (CORE-MATH's fast_sum()).
		 * @pre |augend.high| >= |addend.high|.
		 * @param augend The larger value.
		 * @param addend The smaller value.
		 * @return DoubleDouble
		 */
		[[nodiscard]]
		inline
		DoubleDouble
		fastSum (DoubleDouble augend, DoubleDouble addend) noexcept
		{
			const DoubleDouble sum = fastTwoSum(augend.high, addend.high);

			return {.high = sum.high, .low = (augend.low + addend.low) + sum.low};
		}

		/**
		 * @brief The product of two double-double values (CORE-MATH's muldd()).
		 * @param value The first factor.
		 * @param factor The second factor.
		 * @return DoubleDouble
		 */
		[[nodiscard]]
		inline
		DoubleDouble
		multiplyDouble (DoubleDouble value, DoubleDouble factor) noexcept
		{
			const double ahhh = factor.high * value.high;

			return {.high = ahhh, .low = ((factor.high * value.low) + (factor.low * value.high)) + std::fma(factor.high, value.high, -ahhh)};
		}

		/** @brief The arc tangent's accurate polynomial, 40 double-double coefficients. */
		inline constexpr std::array< std::array< double, 2 >, 40 > ArcTangentAccurate{{
			{0x1p+0, -0x1.f54b39202367p-108}, {-0x1.5555555555555p-2, -0x1.5555555553c5bp-56},
			{0x1.999999999999ap-3, -0x1.999999a03b7b1p-57}, {-0x1.2492492492492p-3, -0x1.249243845da75p-57},
			{0x1.c71c71c71c71cp-4, 0x1.c71758a0994cfp-58}, {-0x1.745d1745d1746p-4, 0x1.773a136088f0cp-59},
			{0x1.3b13b13b13b14p-4, -0x1.80e1a68002b5ap-58}, {-0x1.111111111110fp-4, 0x1.509ec760b1712p-58},
			{0x1.e1e1e1e1e1d9fp-5, 0x1.ac329985f21c6p-59}, {-0x1.af286bca1a4fbp-5, -0x1.733f50c077ddap-59},
			{0x1.861861860df4bp-5, -0x1.e3d7be4c4f7efp-59}, {-0x1.642c8590271acp-5, -0x1.f507c4cd57f3dp-59},
			{0x1.47ae1474e5e95p-5, -0x1.2a2236f400b31p-63}, {-0x1.2f684ba2df0d2p-5, 0x1.c8917e625652ep-60},
			{0x1.1a7b9462444aep-5, 0x1.9f014770ba99ap-59}, {-0x1.08420542dfdf2p-5, -0x1.269b5b87ea3c6p-60},
			{0x1.f07b9d85e9e7ap-6, -0x1.382cb6d9e62aap-63}, {-0x1.d41abbafee9bcp-6, -0x1.e34acb821089ap-60},
			{0x1.bac495a191284p-6, 0x1.71c573cb85acp-60}, {-0x1.a3f05da330b5cp-6, 0x1.89f376cc690d7p-60},
			{0x1.8f0f71dd71f45p-6, 0x1.d9ec721225064p-61}, {-0x1.7b649e65046fbp-6, -0x1.8fdde9c5935eap-61},
			{0x1.67ccaafe6a94ep-6, 0x1.01ecd1b84b532p-61}, {-0x1.528df69730b57p-6, -0x1.d8251501b2b7p-60},
			{0x1.396309aafbd36p-6, 0x1.8bbcce2773e0cp-60}, {-0x1.19fe2fc6ddc6ap-6, -0x1.c40d6f4eeee8bp-61},
			{0x1.e624313891fc1p-7, 0x1.20cc7590c1a1ep-64}, {-0x1.8af3578592d2fp-7, 0x1.de3b15c37f067p-64},
			{0x1.296bd710c7f77p-7, 0x1.5c3e4434f420fp-61}, {-0x1.98784ba29866cp-8, 0x1.3a6200b2f6dc8p-62},
			{0x1.f768a067c89a6p-9, -0x1.ac1c06c977a74p-64}, {-0x1.11f0c2a247746p-9, 0x1.d551cfc3d45bdp-65},
			{0x1.02e03a233033dp-10, -0x1.23564e0d06dbp-69}, {-0x1.a0dc69bc309bfp-12, 0x1.f756430f06439p-72},
			{0x1.177dfa90ec884p-13, -0x1.db3bfc5776783p-67}, {-0x1.2ef944b87e2d2p-15, 0x1.19318d105a999p-71},
			{0x1.fd49cf4251e6ep-18, -0x1.3bf24affec5adp-72}, {-0x1.36fab0b722d3ap-20, 0x1.f3a497841e34ap-75},
			{0x1.ea66b8828c9d9p-24, -0x1.7fefc41e5a088p-79}, {-0x1.767ab6da14ccfp-28, 0x1.418403c6477f4p-84}
		}};

		/**
		 * @brief Evaluates the accurate polynomial at a double-double value, by Horner's scheme from the highest degree
		 * (CORE-MATH's polydd()).
		 * @param value The variable.
		 * @return DoubleDouble
		 */
		[[nodiscard]]
		inline
		DoubleDouble
		evaluateAccurate (DoubleDouble value) noexcept
		{
			DoubleDouble result{.high = ArcTangentAccurate.back()[0], .low = ArcTangentAccurate.back()[1]};

			for ( const auto & coefficient : ArcTangentAccurate | std::views::reverse | std::views::drop(1) )
			{
				result = multiplyDouble(value, result);
				result = fastSum({.high = coefficient[0], .low = coefficient[1]}, result);
			}

			return result;
		}

		/** @brief π, π / 2 and the low part of π / 2. */
		inline constexpr double Pi{std::numbers::pi};
		inline constexpr double HalfPi{0x1.921fb54442d18p+0};
		inline constexpr double HalfPiLow{0x1.1a62633145c07p-54};
		/** @brief The offset of each octant, and its low part. */
		inline constexpr std::array< double, 8 > OctantOffset{0.0, HalfPi, Pi, HalfPi, -0.0, -HalfPi, -Pi, -HalfPi};
		inline constexpr std::array< double, 8 > OctantOffsetLow{0.0, HalfPiLow, 2 * HalfPiLow, HalfPiLow, -0.0, -HalfPiLow, -2 * HalfPiLow, -HalfPiLow};
		inline constexpr std::array< double, 2 > Sign{1.0, -1.0};

		/** @brief The two arguments of atan2(y, x), kept together so that no helper can swap them. */
		struct ArcTangent2Arguments final
		{
			float y{0.0F};
			float x{0.0F};
		};

		/** @brief Where atan2(y, x) lands: the octant's index, and whether |y| > |x| (1) or not (0). */
		struct ArcTangent2Octant final
		{
			uint32_t index{0};
			uint32_t greater{0};
		};

		/**
		 * @brief The arc tangent of y / x when |y / x| is tiny: z - z^3 / 3 (CORE-MATH's cr_atan2f_tiny()).
		 * @param arguments The ordinate and the abscissa.
		 * @return float
		 */
		[[nodiscard]]
		inline
		float
		arcTangent2Tiny (ArcTangent2Arguments arguments) noexcept
		{
			const auto dy = static_cast< double >(arguments.y);
			const auto dx = static_cast< double >(arguments.x);
			const double z = dy / dx;
			/* z * x + e = y thus y / x = z + e / x. */
			double e = std::fma(-z, dx, dy);
			/* -1/3 rounded to nearest. */
			constexpr double c = -0x1.5555555555555p-2;
			const double zz = z * z;
			const double cz = c * z;

			e = (e / dx) + (cz * zz);

			auto bits = std::bit_cast< uint64_t >(z);

			if ( (bits & 0xFFFFFFFU) == 0 )
			{
				/* A boundary case: z and e of the same sign (resp. different signs) increase (resp. decrease) the
				 * significand by 1, to avoid a double rounding to binary32. */
				if ( z * e > 0 )
				{
					bits += 1;
				}
				else
				{
					bits -= 1;
				}
			}

			return static_cast< float >(std::bit_cast< double >(bits));
		}

		/**
		 * @brief The arc tangent when x or y is a NaN or an infinity.
		 * @param arguments The ordinate and the abscissa.
		 * @return float
		 */
		[[nodiscard]]
		inline
		float
		arcTangent2NonFinite (ArcTangent2Arguments arguments) noexcept
		{
			const auto y = std::bit_cast< uint32_t >(arguments.y);
			const auto x = std::bit_cast< uint32_t >(arguments.x);
			const uint32_t ay = y & (~0U >> 1U);
			const uint32_t ax = x & (~0U >> 1U);
			const double sign = tableAt(Sign, y >> 31U);

			/* x + y: the invalid exception for (qNaN, sNaN) or (sNaN, qNaN). */
			if ( ay > (0xFFU << 23U) || ax > (0xFFU << 23U) )
			{
				return arguments.x + arguments.y;
			}

			const bool yInfinite = ay == (0xFFU << 23U);
			const bool xInfinite = ax == (0xFFU << 23U);

			if ( yInfinite && xInfinite )
			{
				/* ±3π/4 or ±π/4. */
				return static_cast< float >((x >> 31U) != 0 ? 0x1.2d97c7f3321d2p+1 * sign : 0x1.921fb54442d18p-1 * sign);
			}

			if ( xInfinite )
			{
				return static_cast< float >((x >> 31U) != 0 ? Pi * sign : 0.0 * sign);
			}

			return static_cast< float >(HalfPi * sign);
		}

		/**
		 * @brief The arc tangent's accurate path, when the fast one may round wrongly.
		 * @param arguments The ordinate and the abscissa.
		 * @param octant Where the result lands.
		 * @return double
		 */
		[[nodiscard]]
		inline
		double
		arcTangent2Accurate (ArcTangent2Arguments arguments, ArcTangent2Octant octant) noexcept
		{
			const auto zx = static_cast< double >(arguments.x);
			const auto zy = static_cast< double >(arguments.y);
			DoubleDouble z{};

			if ( octant.greater == 0 )
			{
				z.high = zy / zx;
				z.low = std::fma(z.high, -zx, zy) / zx;
			}
			else
			{
				z.high = zx / zy;
				z.low = std::fma(z.high, -zy, zx) / zy;
			}

			const DoubleDouble z2 = multiplyDouble(z, z);
			DoubleDouble p = evaluateAccurate(z2);
			const double sign = tableAt(Sign, octant.greater);

			z.high *= sign;
			z.low *= sign;
			p = multiplyDouble(z, p);

			const double offset = tableAt(OctantOffset, octant.index);
			const double sh = p.high + offset;
			const double sl = ((((offset - sh) + p.high) + p.low) + tableAt(OctantOffsetLow, octant.index));
			const DoubleDouble s = fastTwoSum(sh, sl);

			auto bits = std::bit_cast< uint64_t >(s.high);

			if ( s.high + (s.high * 0x1p-60) == s.high - (s.high * 0x1p-60) )
			{
				if ( s.high * s.low < 0 )
				{
					bits -= (bits & 0xFFFFFFFU) == 0 ? 1U : 0U;
				}

				if ( s.high * s.low > 0 )
				{
					bits |= 1U;
				}
			}

			return std::bit_cast< double >(bits);
		}

		/**
		 * @brief The arc sine's and the arc cosine's degree-11 polynomial (CORE-MATH acosf.c / asinf.c's poly12()), every
		 * operation in the original's order.
		 * @param z The variable.
		 * @param c The 12 coefficients.
		 * @return double
		 */
		[[nodiscard]]
		inline
		double
		polynomial12 (double z, const std::array< double, 12 > & c) noexcept
		{
			const double z2 = z * z;
			const double z4 = z2 * z2;
			double c0 = c[0] + (z * c[1]);
			const double c2 = c[2] + (z * c[3]);
			double c4 = c[4] + (z * c[5]);
			const double c6 = c[6] + (z * c[7]);
			double c8 = c[8] + (z * c[9]);
			const double c10 = c[10] + (z * c[11]);

			c0 += c2 * z2;
			c4 += c6 * z2;
			c8 += z2 * c10;
			c0 += z4 * (c4 + (z4 * c8));

			return c0;
		}

		/**
		 * @brief The degree-31 odd polynomial of the fast path of the arc sine and the arc cosine (CORE-MATH's inline
		 * evaluation), every operation in the original's order.
		 * @param z The argument.
		 * @param b The 16 coefficients.
		 * @return double
		 */
		[[nodiscard]]
		inline
		double
		arcSineFastPolynomial (double z, const std::array< double, 16 > & b) noexcept
		{
			const double z2 = z * z;
			const double z4 = z2 * z2;
			const double z8 = z4 * z4;
			const double z16 = z8 * z8;

			return z * ((((b[0] + (z2 * b[1])) + (z4 * (b[2] + (z2 * b[3])))) + (z8 * ((b[4] + (z2 * b[5])) + (z4 * (b[6] + (z2 * b[7])))))) +
				(z16 * (((b[8] + (z2 * b[9])) + (z4 * (b[10] + (z2 * b[11])))) + (z8 * ((b[12] + (z2 * b[13])) + (z4 * (b[14] + (z2 * b[15]))))))));
		}

		/** @brief The accurate polynomial of the arc sine and the arc cosine for |x| < 1/2 (the same in both files). */
		inline constexpr std::array< double, 12 > ArcSineCentral{
			0x1.555555555529cp-3, 0x1.333333337e0ddp-4, 0x1.6db6db3b4465ep-5, 0x1.f1c72e13ac306p-6,
			0x1.6e89cebe06bc4p-6, 0x1.1c6dcf5289094p-6, 0x1.c6dbbcc7c6315p-7, 0x1.8f8dc2615e996p-7,
			0x1.a5833b7bf15e8p-8, 0x1.43f44ace1665cp-6, -0x1.0fb17df881c73p-6, 0x1.07520c026b2d6p-5
		};

		/** @brief The accurate polynomial in 1 - |x| of the arc sine and the arc cosine for |x| >= 1/2 (the same in both files). */
		inline constexpr std::array< double, 12 > ArcSineNearOne{
			0x1.6a09e667f3bcbp+0, 0x1.e2b7dddff2db9p-4, 0x1.b27247ab42dbcp-6, 0x1.02995cc4e0744p-7,
			0x1.5ffb0276ec8eap-9, 0x1.033885a928decp-10, 0x1.911f2be23f8c7p-12, 0x1.4c3c55d2437fdp-13,
			0x1.af477e1d7b461p-15, 0x1.abd6bdff67dcbp-15, -0x1.1717e86d0fa28p-16, 0x1.6ff526de46023p-16
		};

		/**
		 * @brief The arc cosine of ±1 and of the arguments outside [-1, 1] (CORE-MATH acosf.c's as_special()).
		 * @param x A float with |x| >= 1, or a NaN.
		 * @return float
		 */
		[[nodiscard]]
		inline
		float
		arcCosineSpecial (float x) noexcept
		{
			/* NOTE: The float nearest π (0x1.921fb6p+1, the original's literal: the same bits) and its error. */
			constexpr float PiHigh = std::numbers::pi_v< float >;
			constexpr float PiLow = -0x1p-24F;
			const auto bits = std::bit_cast< uint32_t >(x);

			if ( bits == (0x7FU << 23U) )
			{
				/* x = 1. */
				return 0.0F;
			}

			if ( bits == (0x17FU << 23U) )
			{
				/* x = -1. */
				return PiHigh + PiLow;
			}

			if ( (bits << 1U) > (0xFFU << 24U) )
			{
				/* A NaN propagates. */
				return x + x;
			}

			/* |x| > 1 or an infinity: the original's 0.0f / 0.0f, its sign bit chosen explicitly. */
			return std::numeric_limits< float >::quiet_NaN();
		}

		/**
		 * @brief The arc sine outside [-1, 1] (CORE-MATH asinf.c's as_special()).
		 * @param x A float with |x| > 1, or a NaN.
		 * @return float
		 */
		[[nodiscard]]
		inline
		float
		arcSineSpecial (float x) noexcept
		{
			if ( (std::bit_cast< uint32_t >(x) << 1U) > (0xFFU << 24U) )
			{
				/* A NaN propagates. */
				return x + x;
			}

			/* |x| > 1 or an infinity: the original's 0.0f / 0.0f, its sign bit chosen explicitly. */
			return std::numeric_limits< float >::quiet_NaN();
		}
	}

	/**
	 * @brief The correctly rounded sine of a float (CORE-MATH's cr_sinf()).
	 * @param x An angle in radian.
	 * @return float
	 */
	[[nodiscard]]
	inline
	float
	sin (float x) noexcept
	{
		using namespace Detail;

		const uint32_t ax = std::bit_cast< uint32_t >(x) << 1U;
		const auto z0 = static_cast< double >(x);

		if ( ax > 0x99000000U || ax < 0x73000000U )
		{
			/* |x| > 2^26 or |x| < 2^-12. */
			if ( ax < 0x73000000U )
			{
				if ( ax < 0x66000000U )
				{
					/* |x| < 2^-25. */
					if ( ax == 0 )
					{
						return x;
					}

					return std::fma(-x, std::fabs(x), x);
				}

				return ((-0x1.555556p-3F * x) * (x * x)) + x;
			}

			return sineLarge(x);
		}

		/* The original catches these three hard cases (two below 0x822D97C8, one above) before the polynomial. */
		if ( ax == 0x7E75B8A2U || ax == 0x7F4F0654U || ax == 0x8C333330U )
		{
			return sineHardCase(x).value_or(0.0F);
		}

		const auto [z, quotient] = ax < 0x822D97C8U ? reduceSineCosineSmall(z0) : reduceSineCosine(x);

		const double z2 = z * z;
		const double z4 = z2 * z2;
		const double aa = (SineCosineA[0] + (z2 * SineCosineA[1])) + (z4 * (SineCosineA[2] + (z2 * SineCosineA[3])));
		const double bb = (SineCosineB[0] + (z2 * SineCosineB[1])) + (z4 * (SineCosineB[2] + (z2 * SineCosineB[3])));
		const double s0 = tableAt(SineTable, tableIndex(quotient, 0U));
		const double c0 = tableAt(SineTable, tableIndex(quotient, 8U));

		return static_cast< float >((s0 + (aa * (z * c0))) - (bb * (z2 * s0)));
	}

	/**
	 * @brief The correctly rounded cosine of a float (CORE-MATH's cr_cosf()).
	 * @param x An angle in radian.
	 * @return float
	 */
	[[nodiscard]]
	inline
	float
	cos (float x) noexcept
	{
		using namespace Detail;

		const uint32_t ax = std::bit_cast< uint32_t >(x) << 1U;
		const auto z0 = static_cast< double >(x);

		if ( ax > 0x99000000U || ax < 0x74000000U )
		{
			/* |x| > 2^26 or |x| < 2^-11. */
			if ( ax < 0x74000000U )
			{
				/* For |x| < 2^-11, cos(x) rounds to the same value as 1 - x^2/2 for every rounding mode; fma(x/2, -x, 1)
				 * would raise a spurious underflow for x/2, which this form avoids. */
				return 0.5F * std::fma(x, -x, 2.0F);
			}

			return cosineLarge(x);
		}

		/* The original catches this hard case (below 0x82A41896) before the polynomial. */
		if ( ax == 0x812D97C8U )
		{
			return cosineHardCase(x).value_or(0.0F);
		}

		const auto [z, quotient] = ax < 0x82A41896U ? reduceSineCosineSmall(z0) : reduceSineCosine(x);

		const double z2 = z * z;
		const double z4 = z2 * z2;
		const double aa = (SineCosineA[0] + (z2 * SineCosineA[1])) + (z4 * (SineCosineA[2] + (z2 * SineCosineA[3])));
		const double bb = (SineCosineB[0] + (z2 * SineCosineB[1])) + (z4 * (SineCosineB[2] + (z2 * SineCosineB[3])));
		const double c0 = tableAt(CosineTable, tableIndex(quotient, 0U));
		const double s0 = tableAt(CosineTable, tableIndex(quotient, 8U));

		return static_cast< float >((c0 + (aa * (z * s0))) - (bb * (z2 * c0)));
	}

	/**
	 * @brief The correctly rounded tangent of a float (CORE-MATH's cr_tanf()).
	 * @param x An angle in radian.
	 * @return float
	 */
	[[nodiscard]]
	inline
	float
	tan (float x) noexcept
	{
		using namespace Detail;

		const auto bits = std::bit_cast< uint32_t >(x);
		const int exponent = static_cast< int >((bits >> 23U) & 0xFFU);
		Reduction reduction{};

		if ( exponent < 127 + 28 )
		{
			/* |x| < 2^28. */
			if ( exponent < 115 )
			{
				/* |x| < 2^-13. */
				if ( exponent < 102 )
				{
					/* |x| < 2^-26. */
					return std::fma(x, std::fabs(x), x);
				}

				const float x2 = x * x;

				return std::fma(x, 0x1.555556p-2F * x2, x);
			}

			reduction = reduceTangent(x);
		}
		else if ( exponent < 0xFF )
		{
			reduction = reduceLarge< 127 >(bits);
		}
		else
		{
			/* A NaN (propagated) or an infinity (invalid). */
			return (bits << 9U) != 0 ? x + x : std::numeric_limits< float >::quiet_NaN();
		}

		static constexpr std::array< double, 4 > Numerator{0x1.921fb54442d18p+0, -0x1.fd226e573289fp-2, 0x1.b7a60c8dac9f6p-6, -0x1.725beb40f33e5p-13};
		static constexpr std::array< double, 4 > Denominator{0x1p+0, -0x1.2395347fb829dp+0, 0x1.2313660f29c36p-3, -0x1.9a707ab98d1c1p-9};
		static constexpr std::array< double, 2 > Selector{0.0, 1.0};

		const double z = reduction.fraction;
		const double z2 = z * z;
		const double z4 = z2 * z2;
		double n = Numerator[0] + (z2 * Numerator[1]);
		const double n2 = Numerator[2] + (z2 * Numerator[3]);

		n += z4 * n2;

		double d = Denominator[0] + (z2 * Denominator[1]);
		const double d2 = Denominator[2] + (z2 * Denominator[3]);

		d += z4 * d2;
		n *= z;

		const auto odd = static_cast< std::size_t >(static_cast< uint32_t >(reduction.quotient) & 1U);
		const double s0 = tableAt(Selector, odd);
		const double s1 = tableAt(Selector, 1 - odd);
		const double r1 = ((n * s1) - (d * s0)) / ((n * s0) + (d * s1));
		const uint64_t tail = (std::bit_cast< uint64_t >(r1) + 7U) & (~uint64_t{0} >> 35U);

		if ( tail <= 14U )
		{
			const uint32_t magnitude = bits & (~0U >> 1U);

			for ( const auto & hardCase : TangentHardCases )
			{
				if ( hardCase.bits == magnitude )
				{
					return (bits >> 31U) != 0 ? -hardCase.high - hardCase.low : hardCase.high + hardCase.low;
				}
			}
		}

		return static_cast< float >(r1);
	}

	/**
	 * @brief The correctly rounded two-argument arc tangent of floats, atan2(y, x) (CORE-MATH's cr_atan2f()).
	 * @param y The ordinate.
	 * @param x The abscissa.
	 * @return float
	 */
	[[nodiscard]]
	inline
	float
	atan2 (float y, float x) noexcept
	{
		using namespace Detail;

		static constexpr std::array< double, 7 > Numerator{0x1p+0, 0x1.40e0698f94c35p+1, 0x1.248c5da347f0dp+1, 0x1.d873386572976p-1, 0x1.46fa40b20f1dp-3, 0x1.33f5e041eed0fp-7, 0x1.546bbf28667c5p-14};
		static constexpr std::array< double, 7 > Denominator{0x1p+0, 0x1.6b8b143a3f6dap+1, 0x1.8421201d18ed5p+1, 0x1.8221d086914ebp+0, 0x1.670657e3a07bap-2, 0x1.0f4951fd1e72dp-5, 0x1.b3874b8798286p-11};
		static constexpr std::array< double, 2 > Mask{0.0, 1.0};

		const auto ux = std::bit_cast< uint32_t >(x);
		const auto uy = std::bit_cast< uint32_t >(y);
		const uint32_t ax = ux & (~0U >> 1U);
		const uint32_t ay = uy & (~0U >> 1U);

		if ( ay >= (0xFFU << 23U) || ax >= (0xFFU << 23U) )
		{
			return arcTangent2NonFinite({.y = y, .x = x});
		}

		if ( ay == 0 )
		{
			if ( ax == 0 )
			{
				const uint32_t index = ((uy >> 31U) * 4U) + ((ux >> 31U) * 2U);

				return static_cast< float >((ux >> 31U) != 0 ? tableAt(OctantOffset, index) + tableAt(OctantOffsetLow, index) : tableAt(OctantOffset, index));
			}

			if ( (ux >> 31U) == 0 )
			{
				return static_cast< float >(0.0 * tableAt(Sign, uy >> 31U));
			}
		}

		const uint32_t greater = ay > ax ? 1U : 0U;
		const uint32_t octant = ((uy >> 31U) * 4U) + ((ux >> 31U) * 2U) + greater;
		const auto zx = static_cast< double >(x);
		const auto zy = static_cast< double >(y);
		/* z = x / y if |y| > |x|, and z = y / x otherwise. */
		const double mask = tableAt(Mask, greater);
		const double complement = tableAt(Mask, 1U - greater);
		double z = ((mask * zx) + (complement * zy)) / ((mask * zy) + (complement * zx));
		double r = 1.0;
		const int distance = static_cast< int >(ax) - static_cast< int >(ay);

		if ( distance < (27 << 23) && distance > -(27 << 23) )
		{
			/* z2 cannot underflow; z4 and z8 might (a spurious underflow exception only). */
			const double z2 = z * z;
			const double z4 = z2 * z2;
			const double z8 = z4 * z4;
			double cn0 = Numerator[0] + (z2 * Numerator[1]);
			const double cn2 = Numerator[2] + (z2 * Numerator[3]);
			double cn4 = Numerator[4] + (z2 * Numerator[5]);
			const double cn6 = Numerator[6];

			cn0 += z4 * cn2;
			cn4 += z4 * cn6;
			cn0 += z8 * cn4;

			double cd0 = Denominator[0] + (z2 * Denominator[1]);
			const double cd2 = Denominator[2] + (z2 * Denominator[3]);
			double cd4 = Denominator[4] + (z2 * Denominator[5]);
			const double cd6 = Denominator[6];

			cd0 += z4 * cd2;
			cd4 += z4 * cd6;
			cd0 += z8 * cd4;
			r = cn0 / cd0;
		}

		z *= tableAt(Sign, greater);
		r = (z * r) + tableAt(OctantOffset, octant);

		if ( ((std::bit_cast< uint64_t >(r) + 8U) & 0xFFFFFFFU) <= 16U )
		{
			/* A tiny y / x. */
			if ( ay < ax && ((ax - ay) >> 23U) >= 25U )
			{
				return arcTangent2Tiny({.y = y, .x = x});
			}

			r = arcTangent2Accurate({.y = y, .x = x}, {.index = octant, .greater = greater});
		}

		return static_cast< float >(r);
	}

	/**
	 * @brief The correctly rounded arc cosine of a float, in [0, π] (CORE-MATH's cr_acosf()).
	 * @param x The cosine, in [-1, 1]; outside it (or an infinity) the result is a NaN, a NaN propagates.
	 * @return float
	 */
	[[nodiscard]]
	inline
	float
	acos (float x) noexcept
	{
		using namespace Detail;

		/* π / 2, and the 0 or π added for 1 - |x| (indexed by the sign). */
		static constexpr double HalfPiApproximation{0x1.921fb54442d18p+0};
		static constexpr std::array< double, 2 > Offset{0.0, std::numbers::pi};
		static constexpr std::array< double, 16 > Fast{
			0x1.fffffffd9ccb8p-1, 0x1.5555c94838007p-3, 0x1.32ded4b7c20fap-4, 0x1.8566df703309ep-5,
			-0x1.980c959bec9a3p-6, 0x1.56fbb04998344p-1, -0x1.403d8e4c49f52p+2, 0x1.b06c3e9f311eap+4,
			-0x1.9ea97c4e2c21fp+6, 0x1.200b8261cc61bp+8, -0x1.2274c2799a5c7p+9, 0x1.a558a59cc19d3p+9,
			-0x1.aca4b6a529ffp+9, 0x1.228744703f813p+9, -0x1.d7dbb0b322228p+7, 0x1.5c2018c0c0105p+5
		};

		const auto xs = static_cast< double >(x);
		const auto bits = std::bit_cast< uint32_t >(x);
		const uint32_t ax = bits << 1U;
		double r = 0.0;

		if ( ax >= (0x7FU << 24U) )
		{
			return arcCosineSpecial(x);
		}

		if ( ax < 0x7EC2A1DCU )
		{
			/* |x| < 0x1.c2a1dcp-1. */
			if ( ax < 0x40000000U )
			{
				/* |x| < 2^-63: π / 2 rounded (the original adds its two halves to raise the inexact flag). */
				constexpr float FloatHalfPiHigh = 0x1.921fb6p+0F;
				constexpr float FloatHalfPiLow = -0x1.777a5cp-25F;

				return FloatHalfPiHigh + FloatHalfPiLow;
			}

			r = arcSineFastPolynomial(xs, Fast);

			const auto upper = static_cast< float >(0x1.921fb54574191p+0 - r);
			const auto lower = static_cast< float >(0x1.921fb543118ap+0 - r);

			if ( upper == lower )
			{
				return upper;
			}
		}

		/* The accurate path. */
		if ( ax < (0x7EU << 24U) )
		{
			/* |x| < 1/2: the two inputs the polynomial misses. */
			if ( bits == 0x328885A3U )
			{
				return 0x1.921fb6p+0F + 0x1p-25F;
			}

			if ( bits == 0x39826222U )
			{
				return 0x1.920f6ap+0F + 0x1p-25F;
			}

			const double x2 = xs * xs;

			r = (HalfPiApproximation - xs) - ((xs * x2) * polynomial12(x2, ArcSineCentral));
		}
		else
		{
			const double bx = std::fabs(xs);
			const double z = 1.0 - bx;
			const double s = std::copysign(std::sqrt(z), xs);

			r = tableAt(Offset, bits >> 31U) + (s * polynomial12(z, ArcSineNearOne));
		}

		return static_cast< float >(r);
	}

	/**
	 * @brief The correctly rounded arc sine of a float, in [-π / 2, π / 2] (CORE-MATH's cr_asinf()).
	 * @param x The sine, in [-1, 1]; outside it (or an infinity) the result is a NaN, a NaN propagates.
	 * @return float
	 */
	[[nodiscard]]
	inline
	float
	asin (float x) noexcept
	{
		using namespace Detail;

		/* NOTE: π / 2 is Detail::HalfPi (0x1.921fb54442d18p+0, the original's literal: the same bits). */
		static constexpr std::array< double, 16 > Fast{
			0x1.0000000000005p+0, 0x1.55557aeca105dp-3, 0x1.3314ec3db7d12p-4, 0x1.775738a5a6f92p-5,
			0x1.5d5f7ce1c8538p-8, 0x1.605c6d58740fp-2, -0x1.5728b732d73c6p+1, 0x1.f152170f151ebp+3,
			-0x1.f962ea3ca992ep+5, 0x1.71971e17375ap+7, -0x1.860512b4ba23p+8, 0x1.26a3b8d4bdb14p+9,
			-0x1.36f2ea5698b51p+9, 0x1.b3d722aebfa2ep+8, -0x1.6cf89703b1289p+7, 0x1.1518af6a65e2dp+5
		};

		const auto xs = static_cast< double >(x);
		const uint32_t ax = std::bit_cast< uint32_t >(x) << 1U;
		double r = 0.0;

		if ( ax > (0x7FU << 24U) )
		{
			return arcSineSpecial(x);
		}

		if ( ax < 0x7EC29000U )
		{
			if ( ax < (115U << 24U) )
			{
				/* |x| < 2^-12. */
				return std::fma(x, 0x1p-25F, x);
			}

			r = arcSineFastPolynomial(xs, Fast);

			const auto upper = static_cast< float >(r);
			const auto lower = static_cast< float >(r - (xs * 0x1.efa8ebp-31));

			if ( upper == lower )
			{
				return upper;
			}
		}

		if ( ax < (0x7EU << 24U) )
		{
			/* |x| < 1/2. */
			const double z = xs;
			const double z2 = z * z;
			const double c0 = polynomial12(z2, ArcSineCentral);

			r = z + ((z * z2) * c0);
		}
		else
		{
			/* The two inputs the polynomial misses. */
			if ( ax == 0x7E55688AU )
			{
				return std::copysign(0x1.75b8a2p-1F, x) + std::copysign(0x1p-26F, x);
			}

			if ( ax == 0x7E107434U )
			{
				return std::copysign(0x1.1f4b64p-1F, x) + std::copysign(0x1p-26F, x);
			}

			const double bx = std::fabs(xs);
			const double z = 1.0 - bx;
			const double s = std::sqrt(z);

			r = HalfPi - (s * polynomial12(z, ArcSineNearOne));
			r = std::copysign(r, xs);
		}

		return static_cast< float >(r);
	}

	/**
	 * @brief The correctly rounded arc tangent of a float, in [-π / 2, π / 2] (CORE-MATH's cr_atanf()).
	 * @param x The tangent; ±∞ gives ±π / 2 rounded, a NaN propagates.
	 * @return float
	 */
	[[nodiscard]]
	inline
	float
	atan (float x) noexcept
	{
		/* A rational approximation (rminimax), the original's coefficients; cd[0] slightly reduced by the authors to avoid an
		 * exceptional case at |x| = 0x1.1ad646p-4. */
		static constexpr double HalfPi{0x1.921fb54442d18p+0};
		static constexpr std::array< double, 7 > Numerator{
			0x1.51eccde075d67p-2, 0x1.a76bb5637f2f2p-1, 0x1.81e0eed20de88p-1,
			0x1.376c8ca67d11dp-2, 0x1.aec7b69202ac6p-5, 0x1.9561899acc73ep-9,
			0x1.bf9fa5b67e6p-16
		};
		static constexpr std::array< double, 7 > Denominator{
			0x1.51eccde075d66p-2, 0x1.dfbdd7b392d28p-1, 0x1p+0,
			0x1.fd22bf0e89b54p-2, 0x1.d91ff8b576282p-4, 0x1.653ea99fc9bbp-7,
			0x1.1e7fcc202340ap-12
		};
		/* π / 2 as a high part and a low part (the original's PI_OVER2_H, PI_OVER2_L). */
		static constexpr double HalfPiHigh{0x1.9p0};
		static constexpr double HalfPiLow{0x1.0fdaa22168c23p-7};

		const auto bits = std::bit_cast< uint32_t >(x);
		const uint32_t exponent = (bits >> 23U) & 0xFFU;
		const bool greater = exponent >= 127U;
		const uint32_t ta = bits & 0x7FFFFFFFU;

		if ( ta >= 0x4C700518U )
		{
			/* |x| >= 0x1.e00a3p+25. */
			if ( ta > 0x7F800000U )
			{
				/* A NaN propagates. */
				return x + x;
			}

			/* An infinity or |x| >= 0x1.e00a3p+25. */
			return static_cast< float >(std::copysign(HalfPi, static_cast< double >(x)));
		}

		if ( exponent < 127U - 13U )
		{
			/* |x| < 2^-13. */
			if ( exponent < 127U - 25U )
			{
				/* |x| < 2^-25. */
				if ( (bits << 1U) == 0 )
				{
					return x;
				}

				return std::fma(-x, std::fabs(x), x);
			}

			return std::fma(-0x1.5555555555555p-2F * x, x * x, x);
		}

		/* Now |x| >= 2^-13. */
		auto z = static_cast< double >(x);

		if ( greater )
		{
			/* |x| >= 1. */
			z = 1 / z;
		}

		const double z2 = z * z;
		const double z4 = z2 * z2;
		const double z8 = z4 * z4;
		double cn0 = Numerator[0] + (z2 * Numerator[1]);
		const double cn2 = Numerator[2] + (z2 * Numerator[3]);
		double cn4 = Numerator[4] + (z2 * Numerator[5]);
		const double cn6 = Numerator[6];

		cn0 += z4 * cn2;
		cn4 += z4 * cn6;
		cn0 += z8 * cn4;
		cn0 *= z;

		double cd0 = Denominator[0] + (z2 * Denominator[1]);
		const double cd2 = Denominator[2] + (z2 * Denominator[3]);
		double cd4 = Denominator[4] + (z2 * Denominator[5]);
		const double cd6 = Denominator[6];

		cd0 += z4 * cd2;
		cd4 += z4 * cd6;
		cd0 += z8 * cd4;

		double r = cn0 / cd0;

		if ( !greater )
		{
			/* For |x| < 1, (float) r is correctly rounded. */
			return static_cast< float >(r);
		}

		/* r approximates atan(1 / x): atan(x) + atan(1 / x) = sign(x) π / 2. */
		r = (std::copysign(HalfPiLow, z) - r) + std::copysign(HalfPiHigh, z);

		return static_cast< float >(r);
	}

	namespace Detail
	{
		/** @brief 2^(i / 64), i in [0, 64), as bits (expf.c's tb, the same values as exp2f.c's). */
		inline constexpr std::array< uint64_t, 64 > ExponentTable{
			0x3FF0000000000000U, 0x3FF02C9A3E778061U, 0x3FF059B0D3158574U, 0x3FF0874518759BC8U,
			0x3FF0B5586CF9890FU, 0x3FF0E3EC32D3D1A2U, 0x3FF11301D0125B51U, 0x3FF1429AAEA92DE0U,
			0x3FF172B83C7D517BU, 0x3FF1A35BEB6FCB75U, 0x3FF1D4873168B9AAU, 0x3FF2063B88628CD6U,
			0x3FF2387A6E756238U, 0x3FF26B4565E27CDDU, 0x3FF29E9DF51FDEE1U, 0x3FF2D285A6E4030BU,
			0x3FF306FE0A31B715U, 0x3FF33C08B26416FFU, 0x3FF371A7373AA9CBU, 0x3FF3A7DB34E59FF7U,
			0x3FF3DEA64C123422U, 0x3FF4160A21F72E2AU, 0x3FF44E086061892DU, 0x3FF486A2B5C13CD0U,
			0x3FF4BFDAD5362A27U, 0x3FF4F9B2769D2CA7U, 0x3FF5342B569D4F82U, 0x3FF56F4736B527DAU,
			0x3FF5AB07DD485429U, 0x3FF5E76F15AD2148U, 0x3FF6247EB03A5585U, 0x3FF6623882552225U,
			0x3FF6A09E667F3BCDU, 0x3FF6DFB23C651A2FU, 0x3FF71F75E8EC5F74U, 0x3FF75FEB564267C9U,
			0x3FF7A11473EB0187U, 0x3FF7E2F336CF4E62U, 0x3FF82589994CCE13U, 0x3FF868D99B4492EDU,
			0x3FF8ACE5422AA0DBU, 0x3FF8F1AE99157736U, 0x3FF93737B0CDC5E5U, 0x3FF97D829FDE4E50U,
			0x3FF9C49182A3F090U, 0x3FFA0C667B5DE565U, 0x3FFA5503B23E255DU, 0x3FFA9E6B5579FDBFU,
			0x3FFAE89F995AD3ADU, 0x3FFB33A2B84F15FBU, 0x3FFB7F76F2FB5E47U, 0x3FFBCC1E904BC1D2U,
			0x3FFC199BDD85529CU, 0x3FFC67F12E57D14BU, 0x3FFCB720DCEF9069U, 0x3FFD072D4A07897CU,
			0x3FFD5818DCFBA487U, 0x3FFDA9E603DB3285U, 0x3FFDFC97337B9B5FU, 0x3FFE502EE78B3FF6U,
			0x3FFEA4AFA2A490DAU, 0x3FFEFA1BEE615A27U, 0x3FFF50765B6E4540U, 0x3FFFA7C1819E90D8U
		};

		/** @brief The fast polynomial of 2^h, |h| <= 1/128 (expf.c's and exp2f.c's b). */
		inline constexpr std::array< double, 4 > ExponentFast{
			1.0, 0x1.62e42fef4c4e7p-1, 0x1.ebfd1b232f475p-3, 0x1.c6b19384ecd93p-5
		};

		/** @brief The accurate polynomial of 2^h - 1 divided by h (expf.c's and exp2f.c's c). */
		inline constexpr std::array< double, 6 > ExponentAccurate{
			std::numbers::ln2, 0x1.ebfbdff82c58fp-3, 0x1.c6b08d702e0edp-5,
			0x1.3b2ab6fb92e5ep-7, 0x1.5d886e6d54203p-10, 0x1.430976b8ce6efp-13
		};

		/** @brief The reciprocal of 1 + i / 64, i in [0, 64], rounded to 29 bits (logf.c's tr, log2f.c's ix and log10f.c's tr). */
		inline constexpr std::array< double, 65 > LogarithmReciprocal{
			0x1p+0, 0x1.f81f82p-1, 0x1.f07c1fp-1, 0x1.e9131acp-1,
			0x1.e1e1e1ep-1, 0x1.dae6077p-1, 0x1.d41d41dp-1, 0x1.cd85689p-1,
			0x1.c71c71cp-1, 0x1.c0e0704p-1, 0x1.bacf915p-1, 0x1.b4e81b5p-1,
			0x1.af286bdp-1, 0x1.a98ef6p-1, 0x1.a41a41ap-1, 0x1.9ec8e95p-1,
			0x1.999999ap-1, 0x1.948b0fdp-1, 0x1.8f9c19p-1, 0x1.8acb90fp-1,
			0x1.8618618p-1, 0x1.8181818p-1, 0x1.7d05f41p-1, 0x1.78a4c81p-1,
			0x1.745d174p-1, 0x1.702e05cp-1, 0x1.6c16c17p-1, 0x1.6816817p-1,
			0x1.642c859p-1, 0x1.605816p-1, 0x1.5c9882cp-1, 0x1.58ed231p-1,
			0x1.5555555p-1, 0x1.51d07ebp-1, 0x1.4e5e0a7p-1, 0x1.4afd6ap-1,
			0x1.47ae148p-1, 0x1.446f865p-1, 0x1.4141414p-1, 0x1.3e22cbdp-1,
			0x1.3b13b14p-1, 0x1.3813814p-1, 0x1.3521cfbp-1, 0x1.323e34ap-1,
			0x1.2f684bep-1, 0x1.2c9fb4ep-1, 0x1.29e412ap-1, 0x1.27350b9p-1,
			0x1.2492492p-1, 0x1.21fb781p-1, 0x1.1f7047ep-1, 0x1.1cf06aep-1,
			0x1.1a7b961p-1, 0x1.1811812p-1, 0x1.15b1e5fp-1, 0x1.135c811p-1,
			0x1.1111111p-1, 0x1.0ecf56cp-1, 0x1.0c9715p-1, 0x1.0a6810ap-1,
			0x1.0842108p-1, 0x1.0624dd3p-1, 0x1.041041p-1, 0x1.0204081p-1,
			0.5
		};

		/** @brief -log(LogarithmReciprocal[i]), with an offset (logf.c's tl). */
		inline constexpr std::array< double, 65 > NaturalLogarithmTable{
			-0x1.3b40815cd0628p-45, 0x1.fc0a890fbb514p-7, 0x1.f829b1e780b98p-6, 0x1.77458f532c948p-5,
			0x1.f0a30c2114ef2p-5, 0x1.341d793bbc7f7p-4, 0x1.6f0d28d256172p-4, 0x1.a926d3a6acb89p-4,
			0x1.e2707722ae90cp-4, 0x1.0d77e7a90896cp-3, 0x1.29552f6fff036p-3, 0x1.44d2b6c5b7831p-3,
			0x1.5ff306ee78ee7p-3, 0x1.7ab890410d41cp-3, 0x1.9525a9e3451c7p-3, 0x1.af3c94ed0bb06p-3,
			0x1.c8ff7c59a9535p-3, 0x1.e27076d5aedf9p-3, 0x1.fb9186b5e393ep-3, 0x1.0a324e38b8e6dp-2,
			0x1.1675cacaba398p-2, 0x1.22941fc0f76efp-2, 0x1.2e8e2bc311abap-2, 0x1.3a64c56b14373p-2,
			0x1.4618bc31c5c4cp-2, 0x1.51aad874df5b7p-2, 0x1.5d1bdbea80754p-2, 0x1.686c81d331238p-2,
			0x1.739d7f6dbcd9p-2, 0x1.7eaf83c82ad4dp-2, 0x1.89a3385813fe4p-2, 0x1.947941aa91484p-2,
			0x1.9f323edbf95d5p-2, 0x1.a9cec9a4205d3p-2, 0x1.b44f77c5c8cecp-2, 0x1.beb4d9ea71905p-2,
			0x1.c8ff7c69a97abp-2, 0x1.d32fe7f38e95fp-2, 0x1.dd46a0501c22ap-2, 0x1.e7442617e8511p-2,
			0x1.f128f5eaf0476p-2, 0x1.faf588dd8f0a8p-2, 0x1.02552a5edcfc4p-1, 0x1.0723e5c64de05p-1,
			0x1.0be72e3852947p-1, 0x1.109f39d554b5cp-1, 0x1.154c3d2c4d4aep-1, 0x1.19ee6b38bc834p-1,
			0x1.1e85f5ef03f95p-1, 0x1.23130d7fabe07p-1, 0x1.2795e1219afep-1, 0x1.2c0e9ec9c8d5p-1,
			0x1.307d7337f0f83p-1, 0x1.34e289cb4e098p-1, 0x1.393e0d42e28dep-1, 0x1.3d9026ad555bfp-1,
			0x1.41d8fe8667173p-1, 0x1.4618bc1ec5d87p-1, 0x1.4a4f85d303d8p-1, 0x1.4e7d8127f5a75p-1,
			0x1.52a2d26dbc47p-1, 0x1.56bf9d597f25ep-1, 0x1.5ad404cb59df2p-1, 0x1.5ee02a928153ap-1,
			0x1.62e42fefa38b4p-1
		};

		/** @brief The fast polynomial of log(1 + z) (logf.c's b). */
		inline constexpr std::array< double, 3 > NaturalLogarithmFast{
			0x1.00000006342eap+0, -0x1.0001f7fdc3977p-1, 0x1.554a4e5cae9cfp-2
		};

		/** @brief The accurate polynomial of log(1 + z) (logf.c's c). */
		inline constexpr std::array< double, 7 > NaturalLogarithmAccurate{
			-0x1p-1, 0x1.55555555571cap-2, -0x1.0000000002d85p-2, 0x1.9999987d0c963p-3,
			-0x1.555554059a8bbp-3, 0x1.24aebcf71a38fp-3, -0x1.001c73915d758p-3
		};

		/** @brief log2(LogarithmReciprocal[i]) (log2f.c's lix). */
		inline constexpr std::array< double, 65 > BinaryLogarithmTable{
			0x0p+0, -0x1.6e7966ead8ac5p-6, -0x1.6bad38119a13ap-5, -0x1.0eb389ee9f56p-4,
			-0x1.663f6fc3a678dp-4, -0x1.bc8423d408321p-4, -0x1.08c588e79f8e9p-3, -0x1.32ae9e28fc362p-3,
			-0x1.5c01a3cde7f74p-3, -0x1.84c2bccf005a9p-3, -0x1.acf5e2c156d8fp-3, -0x1.d49ee4b90c47cp-3,
			-0x1.fbc16b67c143bp-3, -0x1.11307dc445fecp-2, -0x1.24407abf4dc03p-2, -0x1.37124cede831fp-2,
			-0x1.49a784a5bc715p-2, -0x1.5c01a3965cc38p-2, -0x1.6e221cc2bb868p-2, -0x1.800a564aa10b6p-2,
			-0x1.91bba8a906b7fp-2, -0x1.a33760adbb56ep-2, -0x1.b47ebf91d417cp-2, -0x1.c592faf028f8ep-2,
			-0x1.d6753e1a43e85p-2, -0x1.e726aa2157f61p-2, -0x1.f7a8567cd1cbdp-2, -0x1.03fda8a93ea1cp-1,
			-0x1.0c10500ed4feep-1, -0x1.140c9fb5a8f7fp-1, -0x1.1bf311daefb44p-1, -0x1.23c41d317edc1p-1,
			-0x1.2b80347f8250cp-1, -0x1.3327c6a752222p-1, -0x1.3abb3fb080128p-1, -0x1.423b07f5114e5p-1,
			-0x1.49a784b14715p-1, -0x1.5101187e9b871p-1, -0x1.5848226c6c7c3p-1, -0x1.5f7cff3de8f2ap-1,
			-0x1.66a008d8ede91p-1, -0x1.6db19694a04aap-1, -0x1.74b1fd6b5e715p-1, -0x1.7ba18f99ce2a5p-1,
			-0x1.82809d4d79ba9p-1, -0x1.894f749cf5047p-1, -0x1.900e615bac2f7p-1, -0x1.96bdad16f516p-1,
			-0x1.9d5d9fe08baefp-1, -0x1.a3ee7f3e4a7ebp-1, -0x1.aa708f4de7fep-1, -0x1.b0e4125ca68fep-1,
			-0x1.b74948f9a72bp-1, -0x1.bda071b77c9e2p-1, -0x1.c3e9ca4193f99p-1, -0x1.ca258dd397814p-1,
			-0x1.d053f6d543325p-1, -0x1.d6753dfedaa39p-1, -0x1.dc899aa874b31p-1, -0x1.e29142f2e8b3dp-1,
			-0x1.e88c6b41b14aep-1, -0x1.ee7b4718b4414p-1, -0x1.f45e08c87b09p-1, -0x1.fa34e117d8785p-1,
			-0x1p+0
		};

		/** @brief The fast polynomial of log2(1 + z) (log2f.c's b). */
		inline constexpr std::array< double, 3 > BinaryLogarithmFast{
			0x1.7154765bab2b5p+0, -0x1.71574d6939f6cp-1, 0x1.ec60b584ca47fp-2
		};

		/** @brief The accurate polynomial of log2(1 + z) (log2f.c's c). */
		inline constexpr std::array< double, 6 > BinaryLogarithmAccurate{
			0x1.71547652b8314p+0, -0x1.71547652b7f67p-1, 0x1.ec709db872c63p-2,
			-0x1.715476b064cdfp-2, 0x1.277c72c15441fp-2, -0x1.ec4ff35b64c31p-3
		};

		/** @brief -log10(LogarithmReciprocal[i]), with an offset (log10f.c's tl). */
		inline constexpr std::array< double, 65 > DecimalLogarithmTable{
			-0x1.2p-46, 0x1.b947689310dfap-8, 0x1.b5e909c96d11bp-7, 0x1.45f4f59ed1e08p-6,
			0x1.af5f92cbd8bc1p-6, 0x1.0ba01a606dcdep-5, 0x1.3ed119b9a29cdp-5, 0x1.714834298ed14p-5,
			0x1.a30a9d983564cp-5, 0x1.d41d512670665p-5, 0x1.02428c0f65442p-4, 0x1.1a23444eecb67p-4,
			0x1.31b30543f4bddp-4, 0x1.48f3ed39bfc2dp-4, 0x1.5fe8049a0e34bp-4, 0x1.769140a6a9f3p-4,
			0x1.8cf1836c98bdbp-4, 0x1.a30a9d55540cap-4, 0x1.b8de4d1ee8167p-4, 0x1.ce6e4202ca20fp-4,
			0x1.e3bc1accacd3p-4, 0x1.f8c9683b5aafdp-4, 0x1.06cbd68ca9a03p-3, 0x1.11142f19df6c5p-3,
			0x1.1b3e71fa7a913p-3, 0x1.254b4d37a4677p-3, 0x1.2f3b6912cbe9cp-3, 0x1.390f68311581ap-3,
			0x1.42c7e7fffc53dp-3, 0x1.4c65808c78cd1p-3, 0x1.55e8c50751beap-3, 0x1.5f52445dec36cp-3,
			0x1.68a288c3f1195p-3, 0x1.71da17bdf0cadp-3, 0x1.7af973608af6ep-3, 0x1.84011952a250ep-3,
			0x1.8cf1837a7e9f4p-3, 0x1.95cb2891e436ap-3, 0x1.9e8e7b0f86974p-3, 0x1.a73beaa5db121p-3,
			0x1.afd3e39455867p-3, 0x1.b856cf060d985p-3, 0x1.c0c5134de1f9p-3, 0x1.c91f1371bc934p-3,
			0x1.d1652ffcd3ee8p-3, 0x1.d997c6f635e09p-3, 0x1.e1b733ab90edp-3, 0x1.e9c3ceadac7ebp-3,
			0x1.f1bdeec43a29ap-3, 0x1.f9a5e7a5fa392p-3, 0x1.00be05ac02ef5p-2, 0x1.04a054d81a29ep-2,
			0x1.087a0835957c5p-2, 0x1.0c4b4570994e1p-2, 0x1.101431aa1fe1bp-2, 0x1.13d4f08b98da2p-2,
			0x1.178da53edb85cp-2, 0x1.1b3e71e9f9d22p-2, 0x1.1ee777defdeb7p-2, 0x1.2288d7b48e205p-2,
			0x1.2622b0f52e469p-2, 0x1.29b522a4c62dep-2, 0x1.2d404b0e30f4ap-2, 0x1.30c4478f3fbafp-2,
			0x1.34413509f78dfp-2
		};

		/** @brief The powers of ten that are floats, indexed by bits 24 to 27 of their encoding; 0 where none (log10f.c's st). */
		inline constexpr std::array< float, 16 > DecimalPowers{
			0x1.2a05f2p+33F, 0x1.4p+3F, 0x1.9p+6F, 0.0F,
			0x1.f4p+9F, 0.0F, 0x1.388p+13F, 0x1.86ap+16F,
			0.0F, 0x1.e848p+19F, 0.0F, 0x1.312dp+23F,
			0x1.7d784p+26F, 0.0F, 0x1.dcd65p+29F, 0x1p+0F
		};

		/** @brief The fast polynomial of log10(1 + z) (log10f.c's b). */
		inline constexpr std::array< double, 3 > DecimalLogarithmFast{
			0x1.bcb7b15d35067p-2, -0x1.bcbb1cd29cbafp-3, 0x1.2870e2624ce4ep-3
		};

		/** @brief The accurate polynomial of log10(1 + z) (log10f.c's c). */
		inline constexpr std::array< double, 7 > DecimalLogarithmAccurate{
			std::numbers::log10e, -0x1.bcb7b1526e53dp-3, 0x1.287a7636f3fa2p-3, -0x1.bcb7b146a14b3p-4,
			0x1.63c627d5219cbp-4, -0x1.2880736c8762dp-4, 0x1.fc1ecf913961ap-5
		};

		/** @brief The reciprocal of 1 + i / 32 (powf.c's ix). */
		inline constexpr std::array< double, 33 > PowerReciprocal{
			0x1p+0, 0x1.f07c1f07cp-1, 0x1.e1e1e1e1ep-1, 0x1.d41d41d42p-1,
			0x1.c71c71c72p-1, 0x1.bacf914c2p-1, 0x1.af286bca2p-1, 0x1.a41a41a42p-1,
			0x1.99999999ap-1, 0x1.8f9c18f9cp-1, 0x1.861861862p-1, 0x1.7d05f417dp-1,
			0x1.745d1745dp-1, 0x1.6c16c16c1p-1, 0x1.642c8590bp-1, 0x1.5c9882b93p-1,
			0x1.555555555p-1, 0x1.4e5e0a72fp-1, 0x1.47ae147aep-1, 0x1.414141414p-1,
			0x1.3b13b13b1p-1, 0x1.3521cfb2bp-1, 0x1.2f684bda1p-1, 0x1.29e4129e4p-1,
			0x1.249249249p-1, 0x1.1f7047dc1p-1, 0x1.1a7b9611ap-1, 0x1.15b1e5f75p-1,
			0x1.111111111p-1, 0x1.0c9714fbdp-1, 0x1.084210842p-1, 0x1.041041041p-1,
			0x1p-1
		};

		/** @brief -log2(PowerReciprocal[i]) as a double-double, minus 1 from index 14 (powf.c's lix). */
		inline constexpr std::array< DoubleDouble, 33 > PowerLogarithmTable{{
			{.high = 0x0p+0, .low = 0x0p+0},
			{.high = -0x1.6cp-5, .low = 0x1.4b229b87f3f89p-15},
			{.high = -0x1.66p-4, .low = -0x1.fb7d654235799p-15},
			{.high = -0x1.08p-3, .low = -0x1.8b119b2c9c87bp-12},
			{.high = -0x1.5cp-3, .low = -0x1.a39fa6533294dp-19},
			{.high = -0x1.acp-3, .low = -0x1.ebc5b663dd4b8p-12},
			{.high = -0x1.fcp-3, .low = 0x1.f4a37fe0fa46fp-14},
			{.high = -0x1.24p-2, .low = -0x1.01eac33103e6bp-12},
			{.high = -0x1.4ap-2, .low = 0x1.61ed0d15725ep-12},
			{.high = -0x1.6ep-2, .low = -0x1.10e6ceb499ba9p-13},
			{.high = -0x1.92p-2, .low = 0x1.115db8ada837dp-12},
			{.high = -0x1.b4p-2, .low = -0x1.fafdce266d7aep-12},
			{.high = -0x1.d6p-2, .low = -0x1.d4f80cd19906fp-12},
			{.high = -0x1.f8p-2, .low = 0x1.5ea5ccd0a7396p-12},
			{.high = 0x1.e8p-2, .low = -0x1.0500d67fe62ebp-13},
			{.high = 0x1.c8p-2, .low = 0x1.9dc2d41aa4626p-14},
			{.high = 0x1.a8p-2, .low = 0x1.ff2e2ff321344p-11},
			{.high = 0x1.8ap-2, .low = 0x1.130157f4c3a3ep-11},
			{.high = 0x1.6cp-2, .low = 0x1.61ed0cad929ccp-11},
			{.high = 0x1.5p-2, .low = -0x1.2089a632d7949p-11},
			{.high = 0x1.32p-2, .low = 0x1.7fdc6dfb2d21ap-11},
			{.high = 0x1.16p-2, .low = 0x1.380a6c36088f3p-11},
			{.high = 0x1.f6p-3, .low = -0x1.3ab7dc7ba81acp-18},
			{.high = 0x1.cp-3, .low = -0x1.cc2c0061ef1a2p-14},
			{.high = 0x1.8ap-3, .low = 0x1.130157c97bbep-12},
			{.high = 0x1.56p-3, .low = 0x1.ee14ff34c4128p-14},
			{.high = 0x1.22p-3, .low = 0x1.b5b854c4fde69p-12},
			{.high = 0x1.ep-4, .low = 0x1.635d1df7cb0b5p-13},
			{.high = 0x1.7ep-4, .low = -0x1.3f6d2636c101ep-13},
			{.high = 0x1.1cp-4, .low = -0x1.33567f1b193a4p-14},
			{.high = 0x1.78p-5, .low = -0x1.8d66c5313a71dp-14},
			{.high = 0x1.74p-6, .low = 0x1.f7430ee200ep-17},
			{.high = 0x0p+0, .low = 0x0p+0}
		}};

		/** @brief The fast polynomial of log2(1 + z) / z (powf.c's c). */
		inline constexpr std::array< double, 8 > PowerLogarithmFast{
			std::numbers::log2e, -0x1.71547652b82fep-1, 0x1.ec709dc3a2d0bp-2, -0x1.71547652bc4a9p-2,
			0x1.2776c441b72ep-2, -0x1.ec709bdf453ecp-3, 0x1.a6406efd4b877p-3, -0x1.717d824a520f7p-3
		};

		/** @brief The polynomial of (2^(h / 16) - 1) / h (powf.c's ce). */
		inline constexpr std::array< double, 6 > PowerExponentFast{
			0x1.62e42fefa398bp-5, 0x1.ebfbdff84555ap-11, 0x1.c6b08d4ad86d3p-17,
			0x1.3b2ad1b1716a2p-23, 0x1.5d7472718ce9dp-30, 0x1.4a1d7f457ac56p-37
		};

		/** @brief 2^(i / 16), i in [0, 16) (powf.c's tb). */
		inline constexpr std::array< double, 16 > PowerExponentTable{
			0x1p+0, 0x1.0b5586cf9890fp+0, 0x1.172b83c7d517bp+0, 0x1.2387a6e756238p+0,
			0x1.306fe0a31b715p+0, 0x1.3dea64c123422p+0, 0x1.4bfdad5362a27p+0, 0x1.5ab07dd485429p+0,
			std::numbers::sqrt2, 0x1.7a11473eb0187p+0, 0x1.8ace5422aa0dbp+0, 0x1.9c49182a3f09p+0,
			0x1.ae89f995ad3adp+0, 0x1.c199bdd85529cp+0, 0x1.d5818dcfba487p+0, 0x1.ea4afa2a490dap+0
		};

		/** @brief The double-double polynomial of the accurate log2 (powf.c's ch). */
		inline constexpr std::array< DoubleDouble, 13 > PowerLogarithmAccurate{{
			{.high = 0x1.71547652b82fep+1, .low = 0x1.777d0ffda2b89p-55},
			{.high = 0x1.ec709dc3a03fdp-1, .low = 0x1.d27f04ff73b3ap-55},
			{.high = 0x1.2776c50ef9bfep-1, .low = 0x1.e4b514251d0ecp-55},
			{.high = 0x1.a61762a7aded9p-2, .low = 0x1.de632dc7f6998p-57},
			{.high = 0x1.484b13d7c02aep-2, .low = 0x1.a320ec342ddb3p-56},
			{.high = 0x1.0c9a84993fd48p-2, .low = -0x1.e6425ce9a74a4p-57},
			{.high = 0x1.c68f568d8beafp-3, .low = -0x1.03a175487feabp-57},
			{.high = 0x1.89f3b14657dfbp-3, .low = 0x1.f04a3acf0bcf7p-57},
			{.high = 0x1.5b9ad2f2d12ap-3, .low = -0x1.68fdff6815a6fp-58},
			{.high = 0x1.3702165b88acbp-3, .low = 0x1.45b052ace6c8ep-60},
			{.high = 0x1.1998f60f2f005p-3, .low = -0x1.79a94f62fb524p-57},
			{.high = 0x1.f9bc428e30809p-4, .low = -0x1.51f063387e47p-59},
			{.high = 0x1.1ac0ab871296ap-3, .low = 0x1.2ba6a2e1a625bp-57}
		}};

		/** @brief The double-double polynomial of the accurate 2^h (as_powf_accurate2()'s ce). */
		inline constexpr std::array< DoubleDouble, 18 > PowerExponentAccurate{{
			{.high = 0x1p+0, .low = 0x1.f7d70599926c4p-98},
			{.high = std::numbers::ln2, .low = 0x1.abc9e3b39856bp-56},
			{.high = 0x1.ebfbdff82c58fp-3, .low = -0x1.5e43a540c283dp-57},
			{.high = 0x1.c6b08d704a0cp-5, .low = -0x1.d3316277451e6p-59},
			{.high = 0x1.3b2ab6fba4e77p-7, .low = 0x1.4e66003ba7f85p-62},
			{.high = 0x1.5d87fe78a6731p-10, .low = 0x1.07183d46a9697p-66},
			{.high = 0x1.430912f86c787p-13, .low = 0x1.bc81afca4c93p-67},
			{.high = 0x1.ffcbfc588b0c7p-17, .low = -0x1.e63f6f0116f4cp-71},
			{.high = 0x1.62c0223a5c826p-20, .low = -0x1.30542d98ea4a5p-74},
			{.high = 0x1.b5253d395e7c6p-24, .low = -0x1.9285a132ce05ep-80},
			{.high = 0x1.e4cf5158b7b01p-28, .low = -0x1.9ac1facae1b88p-83},
			{.high = 0x1.e8cac7351a7a8p-32, .low = -0x1.4fb82adebd76bp-91},
			{.high = 0x1.c3bd65182746dp-36, .low = 0x1.84ad0689d30ep-91},
			{.high = 0x1.8161931d765c3p-40, .low = -0x1.254c6535279cep-95},
			{.high = 0x1.314943a26c9e2p-44, .low = -0x1.f4f2fdc14fb82p-98},
			{.high = 0x1.c36e53b459602p-49, .low = 0x1.f0d06a5a63c41p-103},
			{.high = 0x1.397637b3876a4p-53, .low = -0x1.5632c551ae458p-107},
			{.high = 0x1.98fbfefdddb51p-58, .low = -0x1.fd134923d52b4p-115}
		}};

		/** @brief The numerator of the rational approximation of tanh(z) / z in z^2 (tanhf.c's cn). */
		inline constexpr std::array< double, 8 > HyperbolicTangentNumerator{
			0x1p+0, 0x1.30877b8b72d33p-3, 0x1.694aa09ae9e5ep-8, 0x1.4101377abb729p-14,
			0x1.e0392b1db0018p-22, 0x1.2533756e546f7p-30, 0x1.d62e5abe6ae8ap-41, 0x1.b06be534182dep-54
		};

		/** @brief The denominator of that approximation (tanhf.c's cd). */
		inline constexpr std::array< double, 8 > HyperbolicTangentDenominator{
			0x1p+0, 0x1.ed99131b0ebeap-2, 0x1.0d27ed6c95a69p-5, 0x1.7cbdaca0e9fccp-11,
			0x1.b4e60b892578ep-18, 0x1.a6f707c5c71abp-26, 0x1.35a8b6e2cd94cp-35, 0x1.ca8230677aa01p-47
		};

		/** @brief e^x and 2^x of an infinity, indexed by the sign bit: +∞ then +0. */
		inline constexpr std::array< float, 2 > ExponentOfInfinity{std::numeric_limits< float >::infinity(), 0.0F};

		/**
		 * @brief 2^x when x is a NaN, x < -149 or x >= 128 (exp2f.c's as_special()).
		 * @param x The argument.
		 * @return float
		 */
		[[nodiscard]]
		inline
		float
		binaryExponentSpecial (float x) noexcept
		{
			const auto bits = std::bit_cast< uint32_t >(x);
			const uint32_t ux = bits << 1U;

			if ( ux >= (0xFFU << 24U) )
			{
				if ( ux > (0xFFU << 24U) )
				{
					/* A NaN propagates. */
					return x + x;
				}

				return tableAt(ExponentOfInfinity, bits >> 31U);
			}

			if ( bits >= 0xC3150000U )
			{
				/* x < -149: +0 or the smallest subnormal, rounded from a double. */
				const auto z = static_cast< double >(x);
				double y = 0x1p-149 + ((z + 149) * 0x1p-150);

				y = std::fmax(y, 0x1p-151);

				return static_cast< float >(y);
			}

			/* x >= 128: the overflow (the original multiplies 2^127 by itself to raise the flag). */
			return std::numeric_limits< float >::infinity();
		}

		/**
		 * @brief The three logarithms of a zero, a negative number, an infinity or a NaN (as_special() of logf.c, log2f.c
		 * and log10f.c, which differ only by the sign bit of the NaN they build).
		 * @param x The argument.
		 * @return float
		 */
		[[nodiscard]]
		inline
		float
		logarithmSpecial (float x) noexcept
		{
			const auto bits = std::bit_cast< uint32_t >(x);
			const uint32_t ax = bits << 1U;

			if ( ax == 0U )
			{
				/* ±0: -∞ (the original divides by zero to raise the flag). */
				return -std::numeric_limits< float >::infinity();
			}

			if ( bits == 0x7F800000U )
			{
				return x;
			}

			if ( ax > 0xFF000000U )
			{
				/* A NaN propagates. */
				return x + x;
			}

			/* x < 0 or -∞: the original's 0.0f / 0.0f, its sign bit chosen explicitly. */
			return std::numeric_limits< float >::quiet_NaN();
		}

		/**
		 * @brief Normalizes the bits of a positive subnormal float: the leading one moved to the implicit bit, the
		 * exponent field lowered by the same shift (it wraps below zero, read back through a signed arithmetic shift).
		 * @param bits The bits, in [1, 2^23).
		 * @return uint32_t
		 */
		[[nodiscard]]
		constexpr
		uint32_t
		normalizeSubnormal (uint32_t bits) noexcept
		{
			const auto shift = static_cast< uint32_t >(std::countl_zero(bits)) - 8U;

			bits <<= shift;
			bits -= shift << 23U;

			return bits;
		}

		/**
		 * @brief The exponent of a float's bits through a signed arithmetic shift (a normalized subnormal's field is
		 * below zero), minus the bias. The original's ((int32_t) ux >> 23) - bias.
		 * @param bits The bits.
		 * @param bias The bias to subtract.
		 * @return int32_t
		 */
		[[nodiscard]]
		constexpr
		int32_t
		signedExponent (uint32_t bits, int32_t bias) noexcept
		{
			return (static_cast< int32_t >(bits) >> 23) - bias;
		}

		/**
		 * @brief Whether a float is an integer (powf.c's isint()); ±0 is, an infinity is, a NaN is.
		 * @param y The float.
		 * @return bool
		 */
		[[nodiscard]]
		constexpr
		bool
		isIntegerFloat (float y) noexcept
		{
			const auto bits = std::bit_cast< uint32_t >(y);
			const int32_t exponent = static_cast< int32_t >((bits >> 23U) & 0xFFU) - 127;
			const int32_t shift = exponent + 9;

			if ( exponent >= 0 )
			{
				if ( shift >= 32 )
				{
					return true;
				}

				return (bits << static_cast< uint32_t >(shift)) == 0U;
			}

			return (bits << 1U) == 0U;
		}

		/**
		 * @brief Whether a float is an odd integer (powf.c's isodd()).
		 * @param y The float.
		 * @return bool
		 */
		[[nodiscard]]
		constexpr
		bool
		isOddFloat (float y) noexcept
		{
			const auto bits = std::bit_cast< uint32_t >(y);
			const int32_t exponent = static_cast< int32_t >((bits >> 23U) & 0xFFU) - 127;
			const int32_t shift = exponent + 9;
			uint32_t odd = 0U;

			if ( exponent >= 0 )
			{
				if ( shift < 32 && (bits << static_cast< uint32_t >(shift)) == 0U )
				{
					odd = (bits >> static_cast< uint32_t >(32 - shift)) & 1U;
				}

				if ( shift == 32 )
				{
					odd = bits & 1U;
				}
			}

			return odd != 0U;
		}

		/**
		 * @brief The binary exponential of an integer x, 1 <= |x| < 2^9, built as a power of two (CORE-MATH's
		 * cr_exp2f()); nothing for any other x, or when the result is neither normal nor an exact subnormal.
		 * @param bits The bits of x.
		 * @return std::optional< float >
		 */
		[[nodiscard]]
		constexpr
		std::optional< float >
		binaryExponentOfInteger (uint32_t bits) noexcept
		{
			if ( (bits & 0xFFFFU) != 0U )
			{
				return std::nullopt;
			}

			/* x may be an integer: 2^k <= |x| < 2^(k + 1). */
			const int32_t k = static_cast< int32_t >((bits >> 23U) & 0xFFU) - 127;

			if ( k < 0 || k >= 9 || (bits << static_cast< uint32_t >(9 + k)) != 0U )
			{
				return std::nullopt;
			}

			/* x an integer, 1 <= |x| < 2^9: the result is a power of two, built. */
			const int32_t mask = (bits >> 31U) != 0U ? -1 : 0;
			auto m = static_cast< int32_t >(((bits & 0x7FFFFFU) | (1U << 23U)) >> static_cast< uint32_t >(23 - k));

			m = (m ^ mask) - mask + 127;

			if ( m > 0 && m < 255 )
			{
				return std::bit_cast< float >(static_cast< uint32_t >(m) << 23U);
			}

			if ( m <= 0 && m > -23 )
			{
				/* An exact subnormal. */
				return std::bit_cast< float >(1U << static_cast< uint32_t >(22 + m));
			}

			return std::nullopt;
		}

		/**
		 * @brief The binary exponential of the three inputs cr_exp2f()'s accurate polynomial misses, nothing for any
		 * other input.
		 * @param bits The bits of x.
		 * @return std::optional< float >
		 */
		[[nodiscard]]
		constexpr
		std::optional< float >
		binaryExponentHardCase (uint32_t bits) noexcept
		{
			if ( (bits << 1U) > 0x79E7526EU )
			{
				return std::nullopt;
			}

			if ( bits == 0x3B429D37U )
			{
				return 0x1.00870ap+0F - 0x1p-25F;
			}

			if ( bits == 0xBCF3A937U )
			{
				return 0x1.f58d62p-1F - 0x1p-26F;
			}

			if ( bits == 0xB8D3D026U )
			{
				return 0x1.fff6d2p-1F + 0x1p-26F;
			}

			return std::nullopt;
		}

		/**
		 * @brief Whether a float is a signaling NaN (powf.c's is_signalingf()).
		 * @param x The float.
		 * @return bool
		 */
		[[nodiscard]]
		constexpr
		bool
		isSignalingFloat (float x) noexcept
		{
			/* The quiet bit toggled, so that it is set for a signaling NaN. */
			const uint32_t bits = std::bit_cast< uint32_t >(x) ^ 0x00400000U;

			return (bits & 0x7FFFFFFFU) > 0x7FC00000U;
		}

		/** @brief For 1 <= y <= 15, the largest odd m such that m^y fits in 24 bits (powf.c's is_exact()'s table). */
		inline constexpr std::array< uint32_t, 16 > PowerLargestOddBase{0U, 0xFFFFFFU, 4095U, 255U, 63U, 27U, 15U, 9U, 7U, 5U, 5U, 3U, 3U, 3U, 3U, 3U};

		/** @brief A finite non-zero float's magnitude as m · 2^e with m odd. */
		struct OddMantissa final
		{
			uint32_t odd{0U};
			int32_t exponent{0};
		};

		/**
		 * @brief Splits a finite non-zero float's magnitude into m · 2^e with m odd (powf.c's is_exact()).
		 * @param bits The float's bits.
		 * @return OddMantissa
		 */
		[[nodiscard]]
		constexpr
		OddMantissa
		splitOddMantissa (uint32_t bits) noexcept
		{
			uint32_t m = bits & 0x7FFFFFU;
			int32_t e = static_cast< int32_t >((bits << 1U) >> 24U) - 0x96;

			if ( e >= -149 )
			{
				m |= 0x800000U;
			}
			else
			{
				++e;
			}

			const auto trailing = std::countr_zero(m);

			m >>= static_cast< uint32_t >(trailing);
			e += trailing;

			return {.odd = m, .exponent = e};
		}

		/**
		 * @brief isPowerExact() for an integer y >= 0.
		 * @param y The exponent, an integer >= 0.
		 * @param base |x| as m · 2^e, m odd.
		 * @return bool
		 */
		[[nodiscard]]
		inline
		bool
		isIntegerPowerExact (float y, OddMantissa base) noexcept
		{
			const uint32_t m = base.odd;
			const int32_t e = base.exponent;

			if ( y == 0 || y == 1 )
			{
				return true;
			}

			if ( m == 1U )
			{
				return -149 <= y * static_cast< float >(e) && y * static_cast< float >(e) < 128;
			}

			/* Now for y < 0 or 15 < y it cannot be exact. */
			if ( y < 0 || 15 < y )
			{
				return false;
			}

			const auto yInteger = static_cast< int32_t >(y);

			if ( m > tableAt(PowerLargestOddBase, static_cast< std::size_t >(yInteger)) )
			{
				return false;
			}

			const auto width = 32 - std::countl_zero(m);
			const int32_t ez = (e * yInteger) + width;

			if ( ez <= -149 || 128 < ez )
			{
				return false;
			}

			return e * yInteger >= -149;
		}

		/**
		 * @brief isPowerExact() for a y < 0 that is not an integer >= 0: exact only if x = 2^e, and, for
		 * y = -n · 2^f with f < 0, 2^-f divides e.
		 * @param base |x| as m · 2^e, m odd.
		 * @param exponent |y| as n · 2^f, n odd.
		 * @return bool
		 */
		[[nodiscard]]
		inline
		bool
		isNegativePowerExact (OddMantissa base, OddMantissa exponent) noexcept
		{
			const int32_t e = base.exponent;
			const uint32_t n = exponent.odd;
			const int32_t f = exponent.exponent;

			if ( base.odd != 1U )
			{
				return false;
			}

			uint32_t power = 0U;

			if ( f >= 0 )
			{
				if ( f >= 32 )
				{
					/* The original's undefined shift: unreachable (see isPowerExact()'s note). */
					return false;
				}

				power = e >= 0 ? 0U - (static_cast< uint32_t >(e) << static_cast< uint32_t >(f)) : static_cast< uint32_t >(-e) << static_cast< uint32_t >(f);
			}
			else
			{
				/* Now e != 0. */
				if ( -f > std::countr_zero(static_cast< uint32_t >(e)) )
				{
					return false;
				}

				power = static_cast< uint32_t >((-e) >> (-f));
			}

			const auto ez = static_cast< int32_t >(power * n);

			return -149 <= ez && ez < 128;
		}

		/**
		 * @brief isPowerExact() for a y > 0 that is not an integer, y = n · 2^f with f < 0: x must be an exact
		 * 2^-f-th power.
		 * @param base |x| as m · 2^e, m odd.
		 * @param exponent y as n · 2^f, n odd, f < 0.
		 * @return bool
		 */
		[[nodiscard]]
		inline
		bool
		isFractionalPowerExact (OddMantissa base, OddMantissa exponent) noexcept
		{
			uint32_t m = base.odd;
			int32_t e = base.exponent;
			const uint32_t n = exponent.odd;

			for ( int32_t f = exponent.exponent; f != 0; ++f )
			{
				/* Extracts a square from m · 2^e. */
				if ( (e & 1) != 0 )
				{
					return false;
				}

				e = e / 2;

				const auto dm = static_cast< float >(m);
				const float s = std::round(std::sqrt(dm));

				if ( s * s != dm )
				{
					return false;
				}

				m = static_cast< uint32_t >(s);
			}

			/* Now |x^y| = (m · 2^e)^n with m, n odd; for 15 < n it cannot be exact unless m = 1. */
			if ( m > 1U )
			{
				if ( 15U < n )
				{
					return false;
				}

				if ( m > tableAt(PowerLargestOddBase, n) )
				{
					return false;
				}
			}

			uint32_t mn = m;

			for ( uint32_t count = n; count > 1U; --count )
			{
				mn = mn * m;
			}

			const auto width = 32 - std::countl_zero(mn);
			const int64_t en = static_cast< int64_t >(e) * static_cast< int64_t >(n);

			return -149 <= en && en + width <= 128;
		}

		/**
		 * @brief Whether x^y is exact and representable as a float (powf.c's is_exact()), x finite and not zero.
		 * @note The original shifts e << f with f up to 104 when y < 0 is an integer, an undefined shift for f >= 32;
		 * the port answers false there: |y| >= 2^32 with |x| = 2^e, e != 0, makes |x^y| overflow or underflow, which
		 * pow() returns before reaching this test. The original's e * n is computed on 64 bits (it can overflow 32 bits
		 * only for the same unreachable arguments). It also computes m^y in its integer branch and never reads it:
		 * the port leaves that product out. The original's single body is split along its three branches (an integer
		 * y >= 0, a y < 0, a non-integer y > 0); every operation is the original's, in its order.
		 * @param x The base.
		 * @param y The exponent.
		 * @return bool
		 */
		[[nodiscard]]
		inline
		bool
		isPowerExact (float x, float y) noexcept
		{
			const auto v = std::bit_cast< uint32_t >(x);
			const auto w = std::bit_cast< uint32_t >(y);

			if ( (v << 1U) != 0x7F000000U && (w << 16U) != 0U )
			{
				return false;
			}

			if ( (v << 1U) == 0x7F000000U )
			{
				/* |x| = 1. */
				return true;
			}

			/* |x| = m · 2^e with m odd. */
			const OddMantissa base = splitOddMantissa(v);

			if ( y >= 0 && isIntegerFloat(y) )
			{
				return isIntegerPowerExact(y, base);
			}

			/* |y| = n · 2^f with n odd. */
			const OddMantissa exponent = splitOddMantissa(w);

			if ( y < 0 )
			{
				return isNegativePowerExact(base, exponent);
			}

			return isFractionalPowerExact(base, exponent);
		}

		/**
		 * @brief x^y for |x| = 1 (CORE-MATH's cr_powf()).
		 * @param x The base, ±1.
		 * @param y The exponent.
		 * @return float
		 */
		[[nodiscard]]
		inline
		float
		powerOfUnitBase (float x, float y) noexcept
		{
			const auto tx = std::bit_cast< uint64_t >(static_cast< double >(x));
			const auto ty = std::bit_cast< uint64_t >(static_cast< double >(y));

			if ( (tx >> 63U) != 0U )
			{
				/* x = -1. */
				if ( (ty << 1U) > (uint64_t{0x7FF} << 53U) )
				{
					/* A NaN y propagates. */
					return y + y;
				}

				if ( isIntegerFloat(y) )
				{
					return isOddFloat(y) ? x : -x;
				}

				/* (-1)^y for a non-integer y: the original's (x - x) / (x - x). */
				return std::numeric_limits< float >::quiet_NaN();
			}

			/* 1^y = 1, except for a signaling NaN y. */
			return isSignalingFloat(y) ? x + y : x;
		}

		/**
		 * @brief x^y for y = ±∞ or a NaN, |x| != 1 (CORE-MATH's cr_powf()).
		 * @param x The base.
		 * @param y The exponent, ±∞ or a NaN.
		 * @return float
		 */
		[[nodiscard]]
		inline
		float
		powerOfNonFiniteExponent (float x, float y) noexcept
		{
			const auto tx = std::bit_cast< uint64_t >(static_cast< double >(x));
			const auto ty = std::bit_cast< uint64_t >(static_cast< double >(y));

			if ( (tx << 1U) > (uint64_t{0x7FF} << 53U) )
			{
				return x + y;
			}

			if ( (ty << 1U) == (uint64_t{0x7FF} << 53U) )
			{
				if ( ((tx << 1U) < (uint64_t{0x3FF} << 53U)) != ((ty >> 63U) != 0U) )
				{
					return 0.0F;
				}

				return std::numeric_limits< float >::infinity();
			}

			return x + y;
		}

		/**
		 * @brief x^y for x = ±∞, a NaN or x <= 0, y finite, not zero and not 1 (CORE-MATH's cr_powf()); nothing for a
		 * x <= 0 the general path (or the zero case) handles.
		 * @param x The base.
		 * @param y The exponent.
		 * @return std::optional< float >
		 */
		[[nodiscard]]
		inline
		std::optional< float >
		powerOfNonFiniteOrNegativeBase (float x, float y) noexcept
		{
			const auto xd = static_cast< double >(x);
			const auto tx = std::bit_cast< uint64_t >(xd);
			const auto ty = std::bit_cast< uint64_t >(static_cast< double >(y));

			if ( (tx << 1U) == (uint64_t{0x7FF} << 53U) )
			{
				/* x = ±∞. */
				const float base = isOddFloat(y) ? x : std::fabs(x);

				if ( (ty >> 63U) != 0U )
				{
					return 1.0F / base;
				}

				return base;
			}

			if ( (tx << 1U) > (uint64_t{0x7FF} << 53U) )
			{
				/* A NaN x propagates. */
				return x + x;
			}

			/* x <= 0. */
			if ( !isIntegerFloat(y) && xd != 0 )
			{
				/* A negative x with a non-integer y: the original's (x - x) / (x - x). */
				return std::numeric_limits< float >::quiet_NaN();
			}

			return std::nullopt;
		}

		/**
		 * @brief x^y for x = ±0, y finite and not zero (CORE-MATH's cr_powf(): the original divides by a signed zero
		 * or multiplies by zero to get the result's sign).
		 * @param x The base, ±0.
		 * @param y The exponent.
		 * @return float
		 */
		[[nodiscard]]
		inline
		float
		powerOfZeroBase (float x, float y) noexcept
		{
			const auto ty = std::bit_cast< uint64_t >(static_cast< double >(y));

			if ( (ty >> 63U) != 0U )
			{
				return isOddFloat(y) ? std::copysign(std::numeric_limits< float >::infinity(), x) : std::numeric_limits< float >::infinity();
			}

			return isOddFloat(y) ? std::copysign(0.0F, x) : 0.0F;
		}

		/**
		 * @brief The special values of x^y (CORE-MATH's cr_powf(), its tests before the general path), nothing when
		 * the general path applies: x finite, not zero, |x| != 1, and y finite, not zero and not 1.
		 * @note The order of the tests is the original's: each one assumes the cases before it were handled.
		 * @param x The base.
		 * @param y The exponent.
		 * @return std::optional< float >
		 */
		[[nodiscard]]
		inline
		std::optional< float >
		powerSpecial (float x, float y) noexcept
		{
			const auto tx = std::bit_cast< uint64_t >(static_cast< double >(x));
			const auto ty = std::bit_cast< uint64_t >(static_cast< double >(y));

			if ( (tx << 1U) == (uint64_t{0x3FF} << 53U) )
			{
				/* |x| = 1. */
				return powerOfUnitBase(x, y);
			}

			if ( (ty << 1U) == 0U )
			{
				/* x^0 = 1, except for a signaling NaN x. */
				return isSignalingFloat(x) ? x + y : 1.0F;
			}

			if ( ty == (uint64_t{0x3FF} << 52U) )
			{
				/* x^1 = x, except for a signaling NaN x. */
				return isSignalingFloat(x) ? x + y : x;
			}

			if ( (ty << 1U) >= (uint64_t{0x7FF} << 53U) )
			{
				/* y = ±∞ or a NaN (|x| = 1 was handled above). */
				return powerOfNonFiniteExponent(x, y);
			}

			if ( tx >= (uint64_t{0x7FF} << 52U) )
			{
				/* x is an infinity, a NaN or negative. */
				if ( const auto result = powerOfNonFiniteOrNegativeBase(x, y); result.has_value() )
				{
					return result;
				}
			}

			if ( (tx << 1U) == 0U )
			{
				return powerOfZeroBase(x, y);
			}

			return std::nullopt;
		}

		/**
		 * @brief The product of two double-double numbers (powf.c's muldd()).
		 * @param x The first factor.
		 * @param c The second factor.
		 * @return DoubleDouble
		 */
		[[nodiscard]]
		inline
		DoubleDouble
		multiplyDoubleDouble (DoubleDouble x, DoubleDouble c) noexcept
		{
			const double ahlh = c.high * x.low;
			const double alhh = c.low * x.high;
			const double ahhh = c.high * x.high;
			double ahhl = std::fma(c.high, x.high, -ahhh);

			ahhl += alhh + ahlh;

			const double high = ahhh + ahhl;

			return {.high = high, .low = (ahhh - high) + ahhl};
		}

		/**
		 * @brief The product of a double-double number and a double (powf.c's mulddd()).
		 * @param x The double-double factor.
		 * @param c The double factor.
		 * @return DoubleDouble
		 */
		[[nodiscard]]
		inline
		DoubleDouble
		multiplyDoubleDouble (DoubleDouble x, double c) noexcept
		{
			const double ahlh = c * x.low;
			const double ahhh = c * x.high;
			double ahhl = std::fma(c, x.high, -ahhh);

			ahhl += ahlh;

			const double high = ahhh + ahhl;

			return {.high = high, .low = (ahhh - high) + ahhl};
		}

		/**
		 * @brief A polynomial with double-double coefficients at a double-double point, Horner's scheme (powf.c's polydd()).
		 * @tparam count_t The number of coefficients.
		 * @param x The point.
		 * @param coefficients The coefficients, the constant term first.
		 * @return DoubleDouble
		 */
		template< std::size_t count_t >
		[[nodiscard]]
		DoubleDouble
		polynomialDoubleDouble (DoubleDouble x, const std::array< DoubleDouble, count_t > & coefficients) noexcept
		{
			std::size_t index = count_t - 1;
			double ch = tableAt(coefficients, index).high;
			double cl = tableAt(coefficients, index).low;

			while ( index-- > 0 )
			{
				const DoubleDouble product = multiplyDoubleDouble(x, DoubleDouble{.high = ch, .low = cl});
				const DoubleDouble coefficient = tableAt(coefficients, index);

				ch = product.high;
				cl = product.low;

				const double th = ch + coefficient.high;
				const double tl = (coefficient.high - th) + ch;

				ch = th;
				cl += tl + coefficient.low;
			}

			return {.high = ch, .low = cl};
		}

		/**
		 * @brief x^y when the fast path of pow() cannot decide the rounding (powf.c's as_powf_accurate2()).
		 * @param x0 The base, finite, not zero, |x0| != 1.
		 * @param y0 The exponent, finite, neither 0 nor 1.
		 * @param exact Whether x^y is exact (isPowerExact()).
		 * @return float
		 */
		[[nodiscard]]
		inline
		float
		powerAccurate (float x0, float y0, bool exact) noexcept
		{
			static constexpr std::array< double, 2 > Offset{1.0, 2.0};

			const auto y = static_cast< double >(y0);
			auto bits = std::bit_cast< uint64_t >(static_cast< double >(x0));
			int32_t e = static_cast< int32_t >((bits >> 52U) & 0x7FFU) - 0x3FF;
			const bool negative = (bits >> 63U) != 0U;

			bits &= ~uint64_t{0} >> 12U;

			const std::size_t k = bits > 0x6A09E667F3BCDULL ? 1U : 0U;

			e += static_cast< int32_t >(k);
			bits |= uint64_t{0x3FF} << 52U;

			const auto x = std::bit_cast< double >(bits);
			const double xm = x - tableAt(Offset, k);
			const double xp = x + tableAt(Offset, k);
			const double zh = xm / xp;
			const double zl = std::fma(zh, -xp, xm) / xp;
			const DoubleDouble zz{.high = zh, .low = zl};
			DoubleDouble z2 = multiplyDoubleDouble(zz, zz);

			z2 = polynomialDoubleDouble(z2, PowerLogarithmAccurate);

			DoubleDouble logarithm = multiplyDoubleDouble(zz, z2);

			logarithm = multiplyDoubleDouble(logarithm, y);

			const double ey = e * y;
			double eh = ey + logarithm.high;
			const double el = ((ey - eh) + logarithm.high) + logarithm.low;
			double shifted = 0.0;
			const double ee = roundEven(eh, shifted);

			eh -= ee;

			const DoubleDouble exponential = polynomialDoubleDouble(DoubleDouble{.high = eh, .low = el}, PowerExponentAccurate);
			const auto scale = std::bit_cast< double >((uint64_t{0x3FF} + static_cast< uint64_t >(static_cast< int64_t >(ee))) << 52U);
			auto high = std::bit_cast< uint64_t >(exponential.high);

			if ( (!exact && (high & 0xFFFFFFFU) == 0U) || (exact && ((high + 1U) & 0xFFFFFFFU) <= 2U) )
			{
				if ( std::fabs(exponential.low) > 0x1p-91 )
				{
					if ( exponential.low < 0 )
					{
						--high;
					}
					else
					{
						++high;
					}
				}
			}

			double result = std::bit_cast< double >(high) * scale;

			if ( negative && isOddFloat(y0) )
			{
				result = -result;
			}

			return static_cast< float >(result);
		}
	}

	/**
	 * @brief The correctly rounded natural exponential of a float, e^x (CORE-MATH's cr_expf()).
	 * @param x The exponent. Above 0x1.62e42ep+6 the result is +∞, below about -103.97 it is +0; a NaN propagates.
	 * @return float
	 */
	[[nodiscard]]
	inline
	float
	exp (float x) noexcept
	{
		using namespace Detail;

		constexpr double InverseLn2{std::numbers::log2e};
		constexpr double Big{0x1.8p46};

		const auto bits = std::bit_cast< uint32_t >(x);
		const auto z = static_cast< double >(x);
		const double a = InverseLn2 * z;
		const auto u = std::bit_cast< uint64_t >(a + Big);
		const uint32_t ux = bits << 1U;

		if ( ux > 0x8562E42EU || ux < 0x6F93813EU )
		{
			/* |x| > 0x1.62e42ep+6, a NaN, or |x| < 0x1.93813ep-16. */
			if ( ux < 0x6F93813EU )
			{
				return static_cast< float >(1.0 + (z * (1.0 + (z * 0.5))));
			}

			if ( ux >= (0xFFU << 24U) )
			{
				if ( ux > (0xFFU << 24U) )
				{
					/* A NaN propagates. */
					return x + x;
				}

				return tableAt(ExponentOfInfinity, bits >> 31U);
			}

			if ( bits > 0xC2CE8EC0U )
			{
				/* x < -0x1.9d1d8p+6: +0 or the smallest subnormal, rounded from a double. */
				double y = 0x1p-149 + ((z + 0x1.9d1d9fccf477p+6) * 0x1.71547652b82edp-150);

				y = std::fmax(y, 0x1p-151);

				return static_cast< float >(y);
			}

			if ( (bits >> 31U) == 0U && bits > 0x42B17217U )
			{
				/* x > 0x1.62e42ep+6: the overflow (the original multiplies 2^127 by itself to raise the flag). */
				return std::numeric_limits< float >::infinity();
			}
		}

		const double ia = Big - std::bit_cast< double >(u);
		double h = a + ia;
		const auto sv = std::bit_cast< double >(tableAt(ExponentTable, u & 0x3FU) + ((u >> 6U) << 52U));
		double h2 = h * h;
		double r = ((ExponentFast[0] + (h * ExponentFast[1])) + (h2 * (ExponentFast[2] + (h * ExponentFast[3])))) * sv;
		auto ub = static_cast< float >(r);
		const auto lb = static_cast< float >(r - (r * 1.45e-10));

		if ( ub != lb )
		{
			constexpr double InverseLn2High{0x1.7154765p+0};
			constexpr double InverseLn2Low{0x1.5c17f0bbbe88p-31};

			h = ((InverseLn2High * z) + ia) + (InverseLn2Low * z);

			const double s = sv;

			h2 = h * h;

			const double w = s * h;
			const auto & c = ExponentAccurate;

			r = s + (w * ((c[0] + (h * c[1])) + (h2 * ((c[2] + (h * c[3])) + (h2 * (c[4] + (h * c[5])))))));
			ub = static_cast< float >(r);
		}

		return ub;
	}

	/**
	 * @brief The correctly rounded binary exponential of a float, 2^x (CORE-MATH's cr_exp2f()); exact for an integer x.
	 * @param x The exponent. From 128 the result is +∞, below -150 it is +0; a NaN propagates.
	 * @return float
	 */
	[[nodiscard]]
	inline
	float
	exp2 (float x) noexcept
	{
		using namespace Detail;

		const auto bits = std::bit_cast< uint32_t >(x);

		if ( const auto power = binaryExponentOfInteger(bits); power.has_value() )
		{
			return *power;
		}

		const uint32_t ux = bits << 1U;

		if ( ux >= 0x86000000U || ux < 0x65000000U )
		{
			/* |x| >= 128, a NaN, or |x| < 2^-26. */
			if ( ux < 0x65000000U )
			{
				return 1.0F + x;
			}

			if ( bits < 0xC3000000U || bits >= 0xC3150000U )
			{
				/* x < -149 or 128 <= x. */
				return binaryExponentSpecial(x);
			}
		}

		constexpr double Offset{0x1.8p46};

		const auto xd = static_cast< double >(x);
		const double h = xd - ((xd + Offset) - Offset);
		const double h2 = h * h;
		const auto u = std::bit_cast< uint32_t >(x + 0x1.8p17F);
		auto scaleBits = tableAt(ExponentTable, u & 0x3FU);

		scaleBits += static_cast< uint64_t >(u >> 6U) << 52U;

		const auto sv = std::bit_cast< double >(scaleBits);
		const auto & b = ExponentFast;
		double r = sv * ((b[0] + (h * b[1])) + (h2 * (b[2] + (h * b[3]))));
		constexpr double Epsilon{0x1.3d8p-33};
		auto ub = static_cast< float >(r);
		const auto lb = static_cast< float >(r - (r * Epsilon));

		if ( ub != lb )
		{
			if ( const auto hardCase = binaryExponentHardCase(bits); hardCase.has_value() )
			{
				return *hardCase;
			}

			const auto & c = ExponentAccurate;

			r = sv + ((sv * h) * ((c[0] + (h * c[1])) + (h2 * ((c[2] + (h * c[3])) + (h2 * (c[4] + (h * c[5])))))));
			ub = static_cast< float >(r);
		}

		return ub;
	}

	/**
	 * @brief The correctly rounded natural logarithm of a float (CORE-MATH's cr_logf()).
	 * @param x The argument. ±0 gives -∞, +∞ gives +∞, a negative number (or -∞) gives a NaN; a NaN propagates.
	 * @return float
	 */
	[[nodiscard]]
	inline
	float
	log (float x) noexcept
	{
		using namespace Detail;

		auto ux = std::bit_cast< uint32_t >(x);

		if ( ux < (1U << 23U) || ux >= 0x7F800000U )
		{
			if ( ux == 0U || ux >= 0x7F800000U )
			{
				/* ±0, a negative number, an infinity or a NaN. */
				return logarithmSpecial(x);
			}

			ux = normalizeSubnormal(ux);
		}

		if ( ux == (127U << 23U) )
		{
			return 0.0F;
		}

		const uint32_t m = ux & ((1U << 23U) - 1U);
		const uint32_t j = (m + (1U << 16U)) >> 17U;
		const auto e = static_cast< double >(signedExponent(ux, 127));
		const auto tz = std::bit_cast< double >((static_cast< uint64_t >(m) | (uint64_t{1023} << 23U)) << 29U);
		const double z = (tz * tableAt(LogarithmReciprocal, j)) - 1;
		const double z2 = z * z;
		const auto & b = NaturalLogarithmFast;
		double r = (((e * std::numbers::ln2) + tableAt(NaturalLogarithmTable, j)) + (z * b[0])) + (z2 * (b[1] + (z * b[2])));
		auto ub = static_cast< float >(r);
		const auto lb = static_cast< float >(r + 0x1.f06p-33);

		if ( ub != lb )
		{
			const auto & c = NaturalLogarithmAccurate;
			double f = z2 * ((c[0] + (z * c[1])) + (z2 * ((c[2] + (z * c[3])) + (z2 * ((c[4] + (z * c[5])) + (z2 * c[6]))))));

			if ( std::fabs(x - 1.0F) < 0x1p-10F )
			{
				return static_cast< float >(z + f);
			}

			f -= 0x1.0ca86c3898dp-49 * e;
			f += z;
			f += tableAt(NaturalLogarithmTable, j) - NaturalLogarithmTable[0];

			const double el = e * 0x1.62e42fefa3ap-1;

			r = el + f;
			ub = static_cast< float >(r);

			if ( (std::bit_cast< uint64_t >(r) & ((1U << 28U) - 1U)) == 0U )
			{
				const double dr = (el - r) + f;

				r += dr * 64.0;
				ub = static_cast< float >(r);
			}
		}

		return ub;
	}

	/**
	 * @brief The correctly rounded binary logarithm of a float (CORE-MATH's cr_log2f()); exact for a power of two.
	 * @param x The argument. ±0 gives -∞, +∞ gives +∞, a negative number (or -∞) gives a NaN; a NaN propagates.
	 * @return float
	 */
	[[nodiscard]]
	inline
	float
	log2 (float x) noexcept
	{
		using namespace Detail;

		auto ux = std::bit_cast< uint32_t >(x);

		if ( ux >= 0x7F800000U )
		{
			/* -0, a negative number, an infinity or a NaN. */
			return logarithmSpecial(x);
		}

		if ( ux < (1U << 23U) )
		{
			if ( ux == 0U )
			{
				return logarithmSpecial(x);
			}

			ux = normalizeSubnormal(ux);
		}

		const int32_t e = signedExponent(ux, 0x7F);
		const uint32_t m = ux & (~0U >> 9U);

		if ( m == 0U )
		{
			return static_cast< float >(e);
		}

		const uint32_t j = (m + (1U << 16U)) >> 17U;
		const auto xd = std::bit_cast< double >((static_cast< uint64_t >(m) << 29U) | (uint64_t{0x3FF} << 52U));
		const double z = (xd * tableAt(LogarithmReciprocal, j)) - 1.0;
		const double z2 = z * z;
		const double el = e - tableAt(BinaryLogarithmTable, j);
		const auto & b = BinaryLogarithmFast;
		const double f = (el + (z * b[0])) + (z2 * (b[1] + (z * b[2])));
		const auto lb = static_cast< float >(f);
		const auto ub = static_cast< float >(f + 0x1.661p-32);

		if ( lb == ub )
		{
			return lb;
		}

		const auto & c = BinaryLogarithmAccurate;
		double c0 = c[0] + (z * c[1]);
		const double c2 = c[2] + (z * c[3]);
		const double c4 = c[4] + (z * c[5]);

		c0 += z2 * (c2 + (z2 * c4));

		return static_cast< float >(el + (z * c0));
	}

	/**
	 * @brief The correctly rounded decimal logarithm of a float (CORE-MATH's cr_log10f()); exact for a power of ten.
	 * @param x The argument. ±0 gives -∞, +∞ gives +∞, a negative number (or -∞) gives a NaN; a NaN propagates.
	 * @return float
	 */
	[[nodiscard]]
	inline
	float
	log10 (float x) noexcept
	{
		using namespace Detail;

		/* log10(2), in one double and as a high part (its last 13 bits zero) plus a low part. */
		constexpr double Log10Of2{0x1.34413509f79ffp-2};
		constexpr double Log10Of2High{0x1.34413509f7ap-2};
		constexpr double Log10Of2Low{-0x1.0cee0ed4ca7e9p-54};

		auto ux = std::bit_cast< uint32_t >(x);

		if ( ux >= 0x7F800000U )
		{
			/* -0, a negative number, an infinity or a NaN. */
			return logarithmSpecial(x);
		}

		if ( ux == std::bit_cast< uint32_t >(tableAt(DecimalPowers, (ux >> 24U) & 0xFU)) )
		{
			/* x = 10^n: n from the exponent. */
			auto power = static_cast< uint32_t >(signedExponent(ux, 126));

			power = (power * 0x4D104D4U) >> 28U;

			return static_cast< float >(power);
		}

		if ( ux < 0x00800000U )
		{
			if ( ux == 0U )
			{
				return logarithmSpecial(x);
			}

			ux = normalizeSubnormal(ux);
		}

		const auto e = static_cast< double >(signedExponent(ux, 127));
		const auto m = static_cast< int64_t >(ux & ((1U << 23U) - 1U));
		const auto j = static_cast< std::size_t >((m + (1 << 16)) >> 17);
		const auto tz = std::bit_cast< double >(static_cast< uint64_t >(m << 29) | (uint64_t{0x3FF} << 52U));
		const double z = (tz * tableAt(LogarithmReciprocal, j)) - 1;
		const double z2 = z * z;
		const auto & b = DecimalLogarithmFast;
		double r = (((e * Log10Of2) + tableAt(DecimalLogarithmTable, j)) + (z * b[0])) + (z2 * (b[1] + (z * b[2])));
		auto ub = static_cast< float >(r);
		const auto lb = static_cast< float >(r + 0x1.af23fp-34);

		if ( ub != lb )
		{
			const auto & c = DecimalLogarithmAccurate;
			double f = z * ((c[0] + (z * c[1])) + (z2 * ((c[2] + (z * c[3])) + (z2 * ((c[4] + (z * c[5])) + (z2 * c[6]))))));

			f += Log10Of2Low * e;
			f += tableAt(DecimalLogarithmTable, j) - DecimalLogarithmTable[0];

			const double el = e * Log10Of2High;

			r = el + f;
			ub = static_cast< float >(r);

			if ( (std::bit_cast< uint64_t >(r) & ((1U << 28U) - 1U)) == 0U )
			{
				const double dr = (el - r) + f;

				r += dr * 32;
				ub = static_cast< float >(r);
			}
		}

		return ub;
	}

	/**
	 * @brief The correctly rounded power of two floats, x^y (CORE-MATH's cr_powf()).
	 * @note The special values follow IEEE 754 / C's pow(): x^±0 = 1 and 1^y = 1 (even for a quiet NaN), (-1)^±∞ = 1, a
	 * negative x with a non-integer finite y gives a NaN, ±0 with y < 0 gives ±∞ (the sign kept for an odd integer y).
	 * The original keeps the inexact flag of an exact result; the port raises no flag.
	 * @param x The base.
	 * @param y The exponent.
	 * @return float
	 */
	[[nodiscard]]
	inline
	float
	pow (float x, float y) noexcept
	{
		using namespace Detail;

		if ( const auto special = powerSpecial(x, y); special.has_value() )
		{
			return *special;
		}

		/* Now x is finite and not zero, y is finite, not zero and not 1, and |x| != 1. */
		const auto tx = std::bit_cast< uint64_t >(static_cast< double >(x));
		auto yd = static_cast< double >(y);
		/* The original sets it where it handles a negative or non-finite x: past the specials, x < 0. */
		const bool negative = (tx >> 63U) != 0U;

		const uint64_t m = tx & (~uint64_t{0} >> 12U);
		int32_t e = static_cast< int32_t >((tx >> 52U) & 0x7FFU) - 0x3FF;
		const auto j = static_cast< std::size_t >((m + (uint64_t{1} << 46U)) >> 47U);
		const int32_t k = j > 13U ? 1 : 0;

		e += k;

		const auto mantissa = std::bit_cast< double >(m | (uint64_t{0x3FF} << 52U));
		double z = std::fma(mantissa, tableAt(PowerReciprocal, j), -1.0);
		const auto & c = PowerLogarithmFast;
		const double z2 = z * z;
		const double z4 = z2 * z2;
		const double c6 = c[6] + (z * c[7]);
		double c4 = c[4] + (z * c[5]);
		double c2 = c[2] + (z * c[3]);
		double c0 = c[0] + (z * c[1]);

		c0 += z2 * c2;
		c4 += z2 * c6;
		c0 += z4 * c4;

		const DoubleDouble logarithm = tableAt(PowerLogarithmTable, j);
		const double l = (z * c0) - logarithm.low;

		yd *= 16;

		const double zt = (e - logarithm.high) * yd;

		z = (l * yd) + zt;

		if ( z > 2048 )
		{
			/* The overflow (the original multiplies 2^127 by itself to raise the flag). */
			return isOddFloat(y) ? std::copysign(std::numeric_limits< float >::infinity(), x) : std::numeric_limits< float >::infinity();
		}

		if ( z < -2400 )
		{
			/* The underflow (the original multiplies 2^-126 by itself to raise the flag). */
			return isOddFloat(y) ? std::copysign(0.0F, x) : 0.0F;
		}

		if ( std::fabs(z) < 0x1p-26 )
		{
			return static_cast< float >(1.0 + z);
		}

		const double ia = std::floor(z);
		const double h = std::fma(l, yd, zt - ia);
		const auto il = static_cast< int64_t >(ia);
		const int64_t exponentIndex = il & 0xF;
		int64_t el = il - exponentIndex;

		el >>= 4;

		double s = tableAt(PowerExponentTable, static_cast< std::size_t >(exponentIndex));

		s *= std::bit_cast< double >((static_cast< uint64_t >(el) + uint64_t{0x3FF}) << 52U);

		const double h2 = h * h;
		const auto & ce = PowerExponentFast;

		c0 = ce[0] + (h * ce[1]);
		c2 = ce[2] + (h * ce[3]);
		c4 = ce[4] + (h * ce[5]);
		c0 += h2 * (c2 + (h2 * c4));

		const double w = s * h;
		double result = s + (w * c0);
		constexpr uint64_t Offset{468};

		if ( ((std::bit_cast< uint64_t >(result) + Offset) & 0xFFFFFFFU) <= 2 * Offset )
		{
			return powerAccurate(x, y, isPowerExact(x, y));
		}

		if ( negative && isOddFloat(y) )
		{
			result = -result;
		}

		return static_cast< float >(result);
	}

	/**
	 * @brief The correctly rounded hyperbolic tangent of a float (CORE-MATH's cr_tanhf()).
	 * @param x The argument. ±∞ gives ±1; a NaN propagates.
	 * @return float
	 */
	[[nodiscard]]
	inline
	float
	tanh (float x) noexcept
	{
		using namespace Detail;

		static constexpr std::array< float, 2 > Saturated{1.0F, -1.0F};

		const auto z = static_cast< double >(x);
		const auto ux = std::bit_cast< uint32_t >(x);
		const uint32_t e = (ux >> 23U) & 0xFFU;

		if ( e == 0xFFU )
		{
			if ( (ux << 9U) != 0U )
			{
				/* A NaN propagates. */
				return x + x;
			}

			return tableAt(Saturated, ux >> 31U);
		}

		if ( e < 115U )
		{
			/* |x| < 2^-13. */
			if ( e < 102U )
			{
				/* |x| < 2^-26. */
				if ( (ux << 1U) == 0U )
				{
					return x;
				}

				return std::fma(-x, std::fabs(x), x);
			}

			const float x2 = x * x;

			return std::fma(x, -0x1.555556p-2F * x2, x);
		}

		if ( (ux << 1U) > (0x41102CB3U << 1U) )
		{
			/* |x| > 0x1.205966p+3: ±1 rounded from just below. */
			return std::copysign(1.0F, x) - std::copysign(0x1p-25F, x);
		}

		const double z2 = z * z;
		const double z4 = z2 * z2;
		const double z8 = z4 * z4;
		const auto & cn = HyperbolicTangentNumerator;
		const auto & cd = HyperbolicTangentDenominator;
		double n0 = cn[0] + (z2 * cn[1]);
		const double n2 = cn[2] + (z2 * cn[3]);
		double n4 = cn[4] + (z2 * cn[5]);
		const double n6 = cn[6] + (z2 * cn[7]);

		n0 += z4 * n2;
		n4 += z4 * n6;
		n0 += z8 * n4;

		double d0 = cd[0] + (z2 * cd[1]);
		const double d2 = cd[2] + (z2 * cd[3]);
		double d4 = cd[4] + (z2 * cd[5]);
		const double d6 = cd[6] + (z2 * cd[7]);

		d0 += z4 * d2;
		d4 += z4 * d6;
		d0 += z8 * d4;

		const double r = (z * n0) / d0;

		return static_cast< float >(r);
	}
}
