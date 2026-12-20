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
 * @brief Correctly rounded single-precision sine, cosine, tangent, two-argument arc tangent, arc cosine, arc sine and
 * arc tangent: the float nearest to the exact mathematical value, for every float input — hence the SAME bits on every
 * platform and compiler.
 * @note The C libraries' sinf / cosf / tanf / atan2f are not correctly rounded and differ from each other (glibc 2.41,
 * Apple's libm and the MSVC UCRT give three different results on millions of inputs, small angles included: emeraude-
 * engine run `2026-12-17-multi-libm-float-trig-cross-os-drift`). A computation that must give the same bits on Linux,
 * macOS and Windows (the engine's physics) calls these instead, through the dispatching wrappers of Math/Base.hpp
 * (`Math::sine()`, `cosine()`, `tangent()`, `arcTangent2()`, `arcCosine()`, `arcSine()`, `arcTangent()`) under
 * EMERAUDE_PORTABLE_FLOATING_POINT (docs/integration.md, source-tree doc 32).
 *
 * Ported from the CORE-MATH project, https://core-math.gitlabpages.inria.fr/ (INRIA), commit bc3d0280 (2026-12-17):
 * src/binary32/sin/sinf.c, cos/cosf.c and tan/tanf.c (Copyright (c) 2022-2025 Alexei Sibidanov) and
 * atan2/atan2f.c (Copyright (c) 2022-2025 Alexei Sibidanov and Paul Zimmermann); the same commit's acos/acosf.c and
 * asin/asinf.c (Copyright (c) 2023 Alexei Sibidanov) and atan/atanf.c (Copyright (c) 2022-2025 Alexei Sibidanov), ported
 * 2026-12-20. MIT license, reproduced here as it requires (compatible with the LGPLv3 of this file):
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
 * and the floating-point exceptions are not raised, and the NaN returned for an infinite argument (an argument outside [-1, 1] for the arc cosine and the arc sine) is
 * std::numeric_limits< float >::quiet_NaN() (the original's 0.0f / 0.0f is 0xFFC00000 on x86-64 and 0x7FC00000 on
 * arm64). The rounding mode is assumed to be the default one (to nearest, ties to even), as everywhere in the cascade.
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
			const double id = roundEven(idh, shifted);

			/* The original reads the bits of 0x1.8p52 + id, which is shifted exactly. */
			return {.fraction = (idh - id) + idl, .quotient = static_cast< int >(static_cast< uint32_t >(std::bit_cast< uint64_t >(shifted)))};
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
			const double id = roundEven(idh, shifted);

			/* The original reads the bits of 0x1.8p52 + id, which is shifted exactly. */
			return {.fraction = idh - id, .quotient = static_cast< int >(static_cast< uint32_t >(std::bit_cast< uint64_t >(shifted)))};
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
			const double id = roundEven(idh, shifted);

			return {.fraction = (idh - id) + idl, .quotient = static_cast< int >(static_cast< int64_t >(id))};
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
}
