/*
 * src/Testing/test_MathCorrectlyRounded.cpp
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

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* STL inclusions. */
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ios>
#include <string>

/* Local inclusions. */
#include "Math/Base.hpp"
#include "Math/CorrectlyRounded.hpp"

using namespace EmEn::Base::Math;

/* ⚠️ The GOLDEN values below were computed on Linux on 2026-12-17 by the ORIGINAL CORE-MATH C code (commit bc3d0280,
 * compiled by GCC 14), not by the port: they are the correctly rounded results and must be the same on every platform
 * and every compiler. A failure on one OS is a portability defect of the port, never a value to re-record. The port
 * was also compared with the original on every float (sine, cosine, tangent, and since 2026-12-20 arc cosine, arc sine,
 * arc tangent, exponentials, logarithms, hyperbolic tangent), on 17 × 10^9 atan2 pairs and on the pow families of doc 32
 * (the exponential, logarithm, power and hyperbolic tangent goldens computed on Linux arm64 on 2026-12-20). A NaN result is compared as "is a NaN" (its payload is not part of the contract). */

namespace
{
	/** @brief One input and its correctly rounded result, as bits. */
	struct UnaryGolden final
	{
		uint32_t input{0};
		uint32_t expected{0};
	};

	/** @brief One (y, x) pair and its correctly rounded atan2, as bits. */
	struct BinaryGolden final
	{
		uint32_t y{0};
		uint32_t x{0};
		uint32_t expected{0};
	};

	/** @brief One (base, exponent) pair and its correctly rounded power, as bits. */
	struct BaseExponentGolden final
	{
		uint32_t base{0};
		uint32_t exponent{0};
		uint32_t expected{0};
	};

	/** @brief The bits of a result, every NaN folded into one value. */
	[[nodiscard]]
	uint32_t
	resultBits (float value) noexcept
	{
		return std::isnan(value) ? 0x7FC00000U : std::bit_cast< uint32_t >(value);
	}

	/** @brief One FNV-1a step over the four bytes of a value. */
	[[nodiscard]]
	uint64_t
	hashStep (uint64_t hash, uint32_t value) noexcept
	{
		for ( unsigned byte = 0; byte < 4; ++byte )
		{
			hash ^= (value >> (8U * byte)) & 0xFFU;
			hash *= 0x100000001B3ULL;
		}

		return hash;
	}

	/** @brief The hash of a function over every 4093rd float (1 049 349 inputs, every exponent). */
	template< typename function_t >
	[[nodiscard]]
	uint64_t
	sweepHash (function_t function) noexcept
	{
		uint64_t hash = 0xCBF29CE484222325ULL;

		for ( uint64_t bits = 0; bits < (uint64_t{1} << 32U); bits += 4093U )
		{
			hash = hashStep(hash, resultBits(function(std::bit_cast< float >(static_cast< uint32_t >(bits)))));
		}

		return hash;
	}

	/* Hard cases of each function's polynomial, the boundaries of its paths (2^-25, 2^-12, 2^26, 2^28...), subnormals,
	 * the largest float, infinities, NaN, both signs, and pseudo-random bits. */
	constexpr std::array< UnaryGolden, 104 > SineGolden{{
		{.input = 0x00000000U, .expected = 0x00000000U}, {.input = 0x00000001U, .expected = 0x00000001U}, {.input = 0x007FFFFFU, .expected = 0x007FFFFFU},
		{.input = 0x00800000U, .expected = 0x00800000U}, {.input = 0x0C000000U, .expected = 0x0C000000U}, {.input = 0x32FFFFFFU, .expected = 0x32FFFFFFU},
		{.input = 0x33000000U, .expected = 0x33000000U}, {.input = 0x337FFFFFU, .expected = 0x337FFFFFU}, {.input = 0x33800000U, .expected = 0x33800000U},
		{.input = 0x38FFFFFFU, .expected = 0x38FFFFFFU}, {.input = 0x39000000U, .expected = 0x39000000U}, {.input = 0x397FFFFFU, .expected = 0x397FFFFFU},
		{.input = 0x39800000U, .expected = 0x39800000U}, {.input = 0x3A000000U, .expected = 0x39FFFFFFU}, {.input = 0x3C8EFA35U, .expected = 0x3C8EF859U},
		{.input = 0x3F000000U, .expected = 0x3EF57744U}, {.input = 0x3F490FDBU, .expected = 0x3F3504F3U}, {.input = 0x3F800000U, .expected = 0x3F576AA4U},
		{.input = 0x3FC90FDBU, .expected = 0x3F800000U}, {.input = 0x40000000U, .expected = 0x3F68C7B7U}, {.input = 0x40490FDBU, .expected = 0xB3BBBD2EU},
		{.input = 0x40C90FDBU, .expected = 0x343BBD2EU}, {.input = 0x41200000U, .expected = 0xBF0B44F8U}, {.input = 0x42C80000U, .expected = 0xBF01A12EU},
		{.input = 0x447A0000U, .expected = 0x3F53AE61U}, {.input = 0x4CBEBC20U, .expected = 0x3F6E7FE5U}, {.input = 0x4CFFFFFFU, .expected = 0xBF072942U},
		{.input = 0x4D000000U, .expected = 0xBF436E65U}, {.input = 0x4D7FFFFFU, .expected = 0x3F6592FFU}, {.input = 0x4D800000U, .expected = 0xBF7C777CU},
		{.input = 0x4F000000U, .expected = 0xBF78A7C9U}, {.input = 0x5A000000U, .expected = 0xBF595336U}, {.input = 0x6A000000U, .expected = 0xBF7FD724U},
		{.input = 0x7F7FFFFFU, .expected = 0xBF0599B3U}, {.input = 0x7F800000U, .expected = 0x7FC00000U}, {.input = 0x7FC00000U, .expected = 0x7FC00000U},
		{.input = 0x46199998U, .expected = 0xBEB1FA5DU}, {.input = 0x3F3ADC51U, .expected = 0x3F2AB445U}, {.input = 0x3FA7832AU, .expected = 0x3F7741B6U},
		{.input = 0x4116CBE4U, .expected = 0xB2CCDE2EU}, {.input = 0x80000000U, .expected = 0x80000000U}, {.input = 0x80000001U, .expected = 0x80000001U},
		{.input = 0x807FFFFFU, .expected = 0x807FFFFFU}, {.input = 0x80800000U, .expected = 0x80800000U}, {.input = 0x8C000000U, .expected = 0x8C000000U},
		{.input = 0xB2FFFFFFU, .expected = 0xB2FFFFFFU}, {.input = 0xB3000000U, .expected = 0xB3000000U}, {.input = 0xB37FFFFFU, .expected = 0xB37FFFFFU},
		{.input = 0xB3800000U, .expected = 0xB3800000U}, {.input = 0xB8FFFFFFU, .expected = 0xB8FFFFFFU}, {.input = 0xB9000000U, .expected = 0xB9000000U},
		{.input = 0xB97FFFFFU, .expected = 0xB97FFFFFU}, {.input = 0xB9800000U, .expected = 0xB9800000U}, {.input = 0xBA000000U, .expected = 0xB9FFFFFFU},
		{.input = 0xBC8EFA35U, .expected = 0xBC8EF859U}, {.input = 0xBF000000U, .expected = 0xBEF57744U}, {.input = 0xBF490FDBU, .expected = 0xBF3504F3U},
		{.input = 0xBF800000U, .expected = 0xBF576AA4U}, {.input = 0xBFC90FDBU, .expected = 0xBF800000U}, {.input = 0xC0000000U, .expected = 0xBF68C7B7U},
		{.input = 0xC0490FDBU, .expected = 0x33BBBD2EU}, {.input = 0xC0C90FDBU, .expected = 0xB43BBD2EU}, {.input = 0xC1200000U, .expected = 0x3F0B44F8U},
		{.input = 0xC2C80000U, .expected = 0x3F01A12EU}, {.input = 0xC47A0000U, .expected = 0xBF53AE61U}, {.input = 0xCCBEBC20U, .expected = 0xBF6E7FE5U},
		{.input = 0xCCFFFFFFU, .expected = 0x3F072942U}, {.input = 0xCD000000U, .expected = 0x3F436E65U}, {.input = 0xCD7FFFFFU, .expected = 0xBF6592FFU},
		{.input = 0xCD800000U, .expected = 0x3F7C777CU}, {.input = 0xCF000000U, .expected = 0x3F78A7C9U}, {.input = 0xDA000000U, .expected = 0x3F595336U},
		{.input = 0xEA000000U, .expected = 0x3F7FD724U}, {.input = 0xFF7FFFFFU, .expected = 0x3F0599B3U}, {.input = 0xFF800000U, .expected = 0x7FC00000U},
		{.input = 0xFFC00000U, .expected = 0x7FC00000U}, {.input = 0xC6199998U, .expected = 0x3EB1FA5DU}, {.input = 0xBF3ADC51U, .expected = 0xBF2AB445U},
		{.input = 0xBFA7832AU, .expected = 0xBF7741B6U}, {.input = 0xC116CBE4U, .expected = 0x32CCDE2EU}, {.input = 0x8517B34CU, .expected = 0x8517B34CU},
		{.input = 0xF27F563BU, .expected = 0xBF6BB0AAU}, {.input = 0xB504D65EU, .expected = 0xB504D65EU}, {.input = 0x4A454A25U, .expected = 0x3F4158F8U},
		{.input = 0xDB1B7540U, .expected = 0xBF36003BU}, {.input = 0xC0CB679FU, .expected = 0xBD95CECFU}, {.input = 0x30939072U, .expected = 0x30939072U},
		{.input = 0x9A9CB529U, .expected = 0x9A9CB529U}, {.input = 0x37937C74U, .expected = 0x37937C74U}, {.input = 0xF9D67D43U, .expected = 0x3E00355AU},
		{.input = 0x9DC701C6U, .expected = 0x9DC701C6U}, {.input = 0xB694EE6DU, .expected = 0xB694EE6DU}, {.input = 0x21A37CE8U, .expected = 0x21A37CE8U},
		{.input = 0x4828BB27U, .expected = 0xBF2594FDU}, {.input = 0x67E0FE5AU, .expected = 0xBF6AB3DCU}, {.input = 0xFEFDB9F1U, .expected = 0xBF62875CU},
		{.input = 0x6FF06A9CU, .expected = 0xBF048119U}, {.input = 0x1F5A854BU, .expected = 0x1F5A854BU}, {.input = 0xE9769A2EU, .expected = 0xBF4B9843U},
		{.input = 0x67611BB5U, .expected = 0xBF79A593U}, {.input = 0xE2147990U, .expected = 0xBF5645ECU}, {.input = 0xBEF87FAFU, .expected = 0xBEEEDB58U},
		{.input = 0x6A042942U, .expected = 0xBF067911U}, {.input = 0x4E8757B9U, .expected = 0x3F48B829U}
	}};

	constexpr std::array< UnaryGolden, 106 > CosineGolden{{
		{.input = 0x00000000U, .expected = 0x3F800000U}, {.input = 0x00000001U, .expected = 0x3F800000U}, {.input = 0x007FFFFFU, .expected = 0x3F800000U},
		{.input = 0x00800000U, .expected = 0x3F800000U}, {.input = 0x0C000000U, .expected = 0x3F800000U}, {.input = 0x32FFFFFFU, .expected = 0x3F800000U},
		{.input = 0x33000000U, .expected = 0x3F800000U}, {.input = 0x337FFFFFU, .expected = 0x3F800000U}, {.input = 0x33800000U, .expected = 0x3F800000U},
		{.input = 0x38FFFFFFU, .expected = 0x3F800000U}, {.input = 0x39000000U, .expected = 0x3F800000U}, {.input = 0x397FFFFFU, .expected = 0x3F800000U},
		{.input = 0x39800000U, .expected = 0x3F800000U}, {.input = 0x3A000000U, .expected = 0x3F7FFFFEU}, {.input = 0x3C8EFA35U, .expected = 0x3F7FF605U},
		{.input = 0x3F000000U, .expected = 0x3F60A940U}, {.input = 0x3F490FDBU, .expected = 0x3F3504F3U}, {.input = 0x3F800000U, .expected = 0x3F0A5140U},
		{.input = 0x3FC90FDBU, .expected = 0xB33BBD2EU}, {.input = 0x40000000U, .expected = 0xBED51133U}, {.input = 0x40490FDBU, .expected = 0xBF800000U},
		{.input = 0x40C90FDBU, .expected = 0x3F800000U}, {.input = 0x41200000U, .expected = 0xBF56CD64U}, {.input = 0x42C80000U, .expected = 0x3F5CC0EEU},
		{.input = 0x447A0000U, .expected = 0x3F0FF813U}, {.input = 0x4CBEBC20U, .expected = 0xBEBA0D9CU}, {.input = 0x4CFFFFFFU, .expected = 0xBF59692BU},
		{.input = 0x4D000000U, .expected = 0x3F255B29U}, {.input = 0x4D7FFFFFU, .expected = 0x3EE28DD8U}, {.input = 0x4D800000U, .expected = 0xBE298AEAU},
		{.input = 0x4F000000U, .expected = 0x3E738617U}, {.input = 0x5A000000U, .expected = 0xBF074C8CU}, {.input = 0x6A000000U, .expected = 0xBD109D9CU},
		{.input = 0x7F7FFFFFU, .expected = 0x3F5A5F96U}, {.input = 0x7F800000U, .expected = 0x7FC00000U}, {.input = 0x7FC00000U, .expected = 0x7FC00000U},
		{.input = 0x4096CBE4U, .expected = 0x324CDE2EU}, {.input = 0x5922AA80U, .expected = 0x3F08AEBFU}, {.input = 0x5AA4542CU, .expected = 0x3EFA40A4U},
		{.input = 0x5F18B878U, .expected = 0x3F7F14BBU}, {.input = 0x6115CB11U, .expected = 0x3F78142FU}, {.input = 0x80000000U, .expected = 0x3F800000U},
		{.input = 0x80000001U, .expected = 0x3F800000U}, {.input = 0x807FFFFFU, .expected = 0x3F800000U}, {.input = 0x80800000U, .expected = 0x3F800000U},
		{.input = 0x8C000000U, .expected = 0x3F800000U}, {.input = 0xB2FFFFFFU, .expected = 0x3F800000U}, {.input = 0xB3000000U, .expected = 0x3F800000U},
		{.input = 0xB37FFFFFU, .expected = 0x3F800000U}, {.input = 0xB3800000U, .expected = 0x3F800000U}, {.input = 0xB8FFFFFFU, .expected = 0x3F800000U},
		{.input = 0xB9000000U, .expected = 0x3F800000U}, {.input = 0xB97FFFFFU, .expected = 0x3F800000U}, {.input = 0xB9800000U, .expected = 0x3F800000U},
		{.input = 0xBA000000U, .expected = 0x3F7FFFFEU}, {.input = 0xBC8EFA35U, .expected = 0x3F7FF605U}, {.input = 0xBF000000U, .expected = 0x3F60A940U},
		{.input = 0xBF490FDBU, .expected = 0x3F3504F3U}, {.input = 0xBF800000U, .expected = 0x3F0A5140U}, {.input = 0xBFC90FDBU, .expected = 0xB33BBD2EU},
		{.input = 0xC0000000U, .expected = 0xBED51133U}, {.input = 0xC0490FDBU, .expected = 0xBF800000U}, {.input = 0xC0C90FDBU, .expected = 0x3F800000U},
		{.input = 0xC1200000U, .expected = 0xBF56CD64U}, {.input = 0xC2C80000U, .expected = 0x3F5CC0EEU}, {.input = 0xC47A0000U, .expected = 0x3F0FF813U},
		{.input = 0xCCBEBC20U, .expected = 0xBEBA0D9CU}, {.input = 0xCCFFFFFFU, .expected = 0xBF59692BU}, {.input = 0xCD000000U, .expected = 0x3F255B29U},
		{.input = 0xCD7FFFFFU, .expected = 0x3EE28DD8U}, {.input = 0xCD800000U, .expected = 0xBE298AEAU}, {.input = 0xCF000000U, .expected = 0x3E738617U},
		{.input = 0xDA000000U, .expected = 0xBF074C8CU}, {.input = 0xEA000000U, .expected = 0xBD109D9CU}, {.input = 0xFF7FFFFFU, .expected = 0x3F5A5F96U},
		{.input = 0xFF800000U, .expected = 0x7FC00000U}, {.input = 0xFFC00000U, .expected = 0x7FC00000U}, {.input = 0xC096CBE4U, .expected = 0x324CDE2EU},
		{.input = 0xD922AA80U, .expected = 0x3F08AEBFU}, {.input = 0xDAA4542CU, .expected = 0x3EFA40A4U}, {.input = 0xDF18B878U, .expected = 0x3F7F14BBU},
		{.input = 0xE115CB11U, .expected = 0x3F78142FU}, {.input = 0x8517B34CU, .expected = 0x3F800000U}, {.input = 0xF27F563BU, .expected = 0xBEC7DC9AU},
		{.input = 0xB504D65EU, .expected = 0x3F800000U}, {.input = 0x4A454A25U, .expected = 0xBF27C9ABU}, {.input = 0xDB1B7540U, .expected = 0xBF34084DU},
		{.input = 0xC0CB679FU, .expected = 0x3F7F506FU}, {.input = 0x30939072U, .expected = 0x3F800000U}, {.input = 0x9A9CB529U, .expected = 0x3F800000U},
		{.input = 0x37937C74U, .expected = 0x3F800000U}, {.input = 0xF9D67D43U, .expected = 0x3F7DFC4DU}, {.input = 0x9DC701C6U, .expected = 0x3F800000U},
		{.input = 0xB694EE6DU, .expected = 0x3F800000U}, {.input = 0x21A37CE8U, .expected = 0x3F800000U}, {.input = 0x4828BB27U, .expected = 0x3F433D68U},
		{.input = 0x67E0FE5AU, .expected = 0xBECC7513U}, {.input = 0xFEFDB9F1U, .expected = 0xBEEE805BU}, {.input = 0x6FF06A9CU, .expected = 0xBF5B0A4BU},
		{.input = 0x1F5A854BU, .expected = 0x3F800000U}, {.input = 0xE9769A2EU, .expected = 0x3F1B31A8U}, {.input = 0x67611BB5U, .expected = 0xBE62B715U},
		{.input = 0xE2147990U, .expected = 0x3F0C150BU}, {.input = 0xBEF87FAFU, .expected = 0x3F626F63U}, {.input = 0x6A042942U, .expected = 0x3F59D651U},
		{.input = 0x4E8757B9U, .expected = 0x3F1EE536U}
	}};

	constexpr std::array< UnaryGolden, 112 > TangentGolden{{
		{.input = 0x00000000U, .expected = 0x00000000U}, {.input = 0x00000001U, .expected = 0x00000001U}, {.input = 0x007FFFFFU, .expected = 0x007FFFFFU},
		{.input = 0x00800000U, .expected = 0x00800000U}, {.input = 0x0C000000U, .expected = 0x0C000000U}, {.input = 0x32FFFFFFU, .expected = 0x32FFFFFFU},
		{.input = 0x33000000U, .expected = 0x33000000U}, {.input = 0x337FFFFFU, .expected = 0x337FFFFFU}, {.input = 0x33800000U, .expected = 0x33800000U},
		{.input = 0x38FFFFFFU, .expected = 0x38FFFFFFU}, {.input = 0x39000000U, .expected = 0x39000000U}, {.input = 0x397FFFFFU, .expected = 0x397FFFFFU},
		{.input = 0x39800000U, .expected = 0x39800000U}, {.input = 0x3A000000U, .expected = 0x3A000001U}, {.input = 0x3C8EFA35U, .expected = 0x3C8EFDEDU},
		{.input = 0x3F000000U, .expected = 0x3F0BDA7BU}, {.input = 0x3F490FDBU, .expected = 0x3F800000U}, {.input = 0x3F800000U, .expected = 0x3FC75923U},
		{.input = 0x3FC90FDBU, .expected = 0xCBAE8A4AU}, {.input = 0x40000000U, .expected = 0xC00BD7B1U}, {.input = 0x40490FDBU, .expected = 0x33BBBD2EU},
		{.input = 0x40C90FDBU, .expected = 0x343BBD2EU}, {.input = 0x41200000U, .expected = 0x3F25FAFAU}, {.input = 0x42C80000U, .expected = 0xBF1653A7U},
		{.input = 0x447A0000U, .expected = 0x3FBC3395U}, {.input = 0x4CBEBC20U, .expected = 0xC02414F4U}, {.input = 0x4CFFFFFFU, .expected = 0x3F1F26C9U},
		{.input = 0x4D000000U, .expected = 0xBF9747E1U}, {.input = 0x4D7FFFFFU, .expected = 0x4001B4D2U}, {.input = 0x4D800000U, .expected = 0x40BE9AFCU},
		{.input = 0x4F000000U, .expected = 0xC082B280U}, {.input = 0x5A000000U, .expected = 0x3FCD99D8U}, {.input = 0x6A000000U, .expected = 0x41E2720FU},
		{.input = 0x7F7FFFFFU, .expected = 0xBF1C9ECAU}, {.input = 0x7F800000U, .expected = 0x7FC00000U}, {.input = 0x7FC00000U, .expected = 0x7FC00000U},
		{.input = 0x3F8A1F62U, .expected = 0x3FEEFCFBU}, {.input = 0x4D56D355U, .expected = 0x3E740182U}, {.input = 0x57D7B0EDU, .expected = 0x3EB068E4U},
		{.input = 0x5980445EU, .expected = 0x3FE50F68U}, {.input = 0x63FC86FEU, .expected = 0x3F2CBFCEU}, {.input = 0x6A662711U, .expected = 0xC0799AC2U},
		{.input = 0x6AD36709U, .expected = 0xBF62B097U}, {.input = 0x72B505BBU, .expected = 0xBFF2150FU}, {.input = 0x80000000U, .expected = 0x80000000U},
		{.input = 0x80000001U, .expected = 0x80000001U}, {.input = 0x807FFFFFU, .expected = 0x807FFFFFU}, {.input = 0x80800000U, .expected = 0x80800000U},
		{.input = 0x8C000000U, .expected = 0x8C000000U}, {.input = 0xB2FFFFFFU, .expected = 0xB2FFFFFFU}, {.input = 0xB3000000U, .expected = 0xB3000000U},
		{.input = 0xB37FFFFFU, .expected = 0xB37FFFFFU}, {.input = 0xB3800000U, .expected = 0xB3800000U}, {.input = 0xB8FFFFFFU, .expected = 0xB8FFFFFFU},
		{.input = 0xB9000000U, .expected = 0xB9000000U}, {.input = 0xB97FFFFFU, .expected = 0xB97FFFFFU}, {.input = 0xB9800000U, .expected = 0xB9800000U},
		{.input = 0xBA000000U, .expected = 0xBA000001U}, {.input = 0xBC8EFA35U, .expected = 0xBC8EFDEDU}, {.input = 0xBF000000U, .expected = 0xBF0BDA7BU},
		{.input = 0xBF490FDBU, .expected = 0xBF800000U}, {.input = 0xBF800000U, .expected = 0xBFC75923U}, {.input = 0xBFC90FDBU, .expected = 0x4BAE8A4AU},
		{.input = 0xC0000000U, .expected = 0x400BD7B1U}, {.input = 0xC0490FDBU, .expected = 0xB3BBBD2EU}, {.input = 0xC0C90FDBU, .expected = 0xB43BBD2EU},
		{.input = 0xC1200000U, .expected = 0xBF25FAFAU}, {.input = 0xC2C80000U, .expected = 0x3F1653A7U}, {.input = 0xC47A0000U, .expected = 0xBFBC3395U},
		{.input = 0xCCBEBC20U, .expected = 0x402414F4U}, {.input = 0xCCFFFFFFU, .expected = 0xBF1F26C9U}, {.input = 0xCD000000U, .expected = 0x3F9747E1U},
		{.input = 0xCD7FFFFFU, .expected = 0xC001B4D2U}, {.input = 0xCD800000U, .expected = 0xC0BE9AFCU}, {.input = 0xCF000000U, .expected = 0x4082B280U},
		{.input = 0xDA000000U, .expected = 0xBFCD99D8U}, {.input = 0xEA000000U, .expected = 0xC1E2720FU}, {.input = 0xFF7FFFFFU, .expected = 0x3F1C9ECAU},
		{.input = 0xFF800000U, .expected = 0x7FC00000U}, {.input = 0xFFC00000U, .expected = 0x7FC00000U}, {.input = 0xBF8A1F62U, .expected = 0xBFEEFCFBU},
		{.input = 0xCD56D355U, .expected = 0xBE740182U}, {.input = 0xD7D7B0EDU, .expected = 0xBEB068E4U}, {.input = 0xD980445EU, .expected = 0xBFE50F68U},
		{.input = 0xE3FC86FEU, .expected = 0xBF2CBFCEU}, {.input = 0xEA662711U, .expected = 0x40799AC2U}, {.input = 0xEAD36709U, .expected = 0x3F62B097U},
		{.input = 0xF2B505BBU, .expected = 0x3FF2150FU}, {.input = 0x8517B34CU, .expected = 0x8517B34CU}, {.input = 0xF27F563BU, .expected = 0x4016F22EU},
		{.input = 0xB504D65EU, .expected = 0xB504D65EU}, {.input = 0x4A454A25U, .expected = 0xBF937FAEU}, {.input = 0xDB1B7540U, .expected = 0x3F816649U},
		{.input = 0xC0CB679FU, .expected = 0xBD9635D3U}, {.input = 0x30939072U, .expected = 0x30939072U}, {.input = 0x9A9CB529U, .expected = 0x9A9CB529U},
		{.input = 0x37937C74U, .expected = 0x37937C74U}, {.input = 0xF9D67D43U, .expected = 0x3E0139ABU}, {.input = 0x9DC701C6U, .expected = 0x9DC701C6U},
		{.input = 0xB694EE6DU, .expected = 0xB694EE6DU}, {.input = 0x21A37CE8U, .expected = 0x21A37CE8U}, {.input = 0x4828BB27U, .expected = 0xBF591CC3U},
		{.input = 0x67E0FE5AU, .expected = 0x4012EF5AU}, {.input = 0xFEFDB9F1U, .expected = 0x3FF32621U}, {.input = 0x6FF06A9CU, .expected = 0x3F1ADCC8U},
		{.input = 0x1F5A854BU, .expected = 0x1F5A854BU}, {.input = 0xE9769A2EU, .expected = 0xBFA7EB74U}, {.input = 0x67611BB5U, .expected = 0x408CF265U},
		{.input = 0xE2147990U, .expected = 0xBFC3CABBU}, {.input = 0xBEF87FAFU, .expected = 0xBF070594U}, {.input = 0x6A042942U, .expected = 0xBF1E07FBU},
		{.input = 0x4E8757B9U, .expected = 0x3FA1B11CU}
	}};

	/* Zeros, infinities and NaN in every combination, hard cases of atan2f.wc (CORE-MATH), tiny ratios, random bits. */
	constexpr std::array< BinaryGolden, 124 > ArcTangent2Golden{{
		{.y = 0x00000000U, .x = 0x00000000U, .expected = 0x00000000U}, {.y = 0x00000000U, .x = 0x80000000U, .expected = 0x40490FDBU},
		{.y = 0x00000000U, .x = 0x00000001U, .expected = 0x00000000U}, {.y = 0x00000000U, .x = 0x3F800000U, .expected = 0x00000000U},
		{.y = 0x00000000U, .x = 0xBF800000U, .expected = 0x40490FDBU}, {.y = 0x00000000U, .x = 0x7F7FFFFFU, .expected = 0x00000000U},
		{.y = 0x00000000U, .x = 0x7F800000U, .expected = 0x00000000U}, {.y = 0x00000000U, .x = 0xFF800000U, .expected = 0x40490FDBU},
		{.y = 0x00000000U, .x = 0x7FC00000U, .expected = 0x7FC00000U}, {.y = 0x80000000U, .x = 0x00000000U, .expected = 0x80000000U},
		{.y = 0x80000000U, .x = 0x80000000U, .expected = 0xC0490FDBU}, {.y = 0x80000000U, .x = 0x00000001U, .expected = 0x80000000U},
		{.y = 0x80000000U, .x = 0x3F800000U, .expected = 0x80000000U}, {.y = 0x80000000U, .x = 0xBF800000U, .expected = 0xC0490FDBU},
		{.y = 0x80000000U, .x = 0x7F7FFFFFU, .expected = 0x80000000U}, {.y = 0x80000000U, .x = 0x7F800000U, .expected = 0x80000000U},
		{.y = 0x80000000U, .x = 0xFF800000U, .expected = 0xC0490FDBU}, {.y = 0x80000000U, .x = 0x7FC00000U, .expected = 0x7FC00000U},
		{.y = 0x00000001U, .x = 0x00000000U, .expected = 0x3FC90FDBU}, {.y = 0x00000001U, .x = 0x80000000U, .expected = 0x3FC90FDBU},
		{.y = 0x00000001U, .x = 0x00000001U, .expected = 0x3F490FDBU}, {.y = 0x00000001U, .x = 0x3F800000U, .expected = 0x00000001U},
		{.y = 0x00000001U, .x = 0xBF800000U, .expected = 0x40490FDBU}, {.y = 0x00000001U, .x = 0x7F7FFFFFU, .expected = 0x00000000U},
		{.y = 0x00000001U, .x = 0x7F800000U, .expected = 0x00000000U}, {.y = 0x00000001U, .x = 0xFF800000U, .expected = 0x40490FDBU},
		{.y = 0x00000001U, .x = 0x7FC00000U, .expected = 0x7FC00000U}, {.y = 0x3F800000U, .x = 0x00000000U, .expected = 0x3FC90FDBU},
		{.y = 0x3F800000U, .x = 0x80000000U, .expected = 0x3FC90FDBU}, {.y = 0x3F800000U, .x = 0x00000001U, .expected = 0x3FC90FDBU},
		{.y = 0x3F800000U, .x = 0x3F800000U, .expected = 0x3F490FDBU}, {.y = 0x3F800000U, .x = 0xBF800000U, .expected = 0x4016CBE4U},
		{.y = 0x3F800000U, .x = 0x7F7FFFFFU, .expected = 0x00200000U}, {.y = 0x3F800000U, .x = 0x7F800000U, .expected = 0x00000000U},
		{.y = 0x3F800000U, .x = 0xFF800000U, .expected = 0x40490FDBU}, {.y = 0x3F800000U, .x = 0x7FC00000U, .expected = 0x7FC00000U},
		{.y = 0xBF800000U, .x = 0x00000000U, .expected = 0xBFC90FDBU}, {.y = 0xBF800000U, .x = 0x80000000U, .expected = 0xBFC90FDBU},
		{.y = 0xBF800000U, .x = 0x00000001U, .expected = 0xBFC90FDBU}, {.y = 0xBF800000U, .x = 0x3F800000U, .expected = 0xBF490FDBU},
		{.y = 0xBF800000U, .x = 0xBF800000U, .expected = 0xC016CBE4U}, {.y = 0xBF800000U, .x = 0x7F7FFFFFU, .expected = 0x80200000U},
		{.y = 0xBF800000U, .x = 0x7F800000U, .expected = 0x80000000U}, {.y = 0xBF800000U, .x = 0xFF800000U, .expected = 0xC0490FDBU},
		{.y = 0xBF800000U, .x = 0x7FC00000U, .expected = 0x7FC00000U}, {.y = 0x7F7FFFFFU, .x = 0x00000000U, .expected = 0x3FC90FDBU},
		{.y = 0x7F7FFFFFU, .x = 0x80000000U, .expected = 0x3FC90FDBU}, {.y = 0x7F7FFFFFU, .x = 0x00000001U, .expected = 0x3FC90FDBU},
		{.y = 0x7F7FFFFFU, .x = 0x3F800000U, .expected = 0x3FC90FDBU}, {.y = 0x7F7FFFFFU, .x = 0xBF800000U, .expected = 0x3FC90FDBU},
		{.y = 0x7F7FFFFFU, .x = 0x7F7FFFFFU, .expected = 0x3F490FDBU}, {.y = 0x7F7FFFFFU, .x = 0x7F800000U, .expected = 0x00000000U},
		{.y = 0x7F7FFFFFU, .x = 0xFF800000U, .expected = 0x40490FDBU}, {.y = 0x7F7FFFFFU, .x = 0x7FC00000U, .expected = 0x7FC00000U},
		{.y = 0x7F800000U, .x = 0x00000000U, .expected = 0x3FC90FDBU}, {.y = 0x7F800000U, .x = 0x80000000U, .expected = 0x3FC90FDBU},
		{.y = 0x7F800000U, .x = 0x00000001U, .expected = 0x3FC90FDBU}, {.y = 0x7F800000U, .x = 0x3F800000U, .expected = 0x3FC90FDBU},
		{.y = 0x7F800000U, .x = 0xBF800000U, .expected = 0x3FC90FDBU}, {.y = 0x7F800000U, .x = 0x7F7FFFFFU, .expected = 0x3FC90FDBU},
		{.y = 0x7F800000U, .x = 0x7F800000U, .expected = 0x3F490FDBU}, {.y = 0x7F800000U, .x = 0xFF800000U, .expected = 0x4016CBE4U},
		{.y = 0x7F800000U, .x = 0x7FC00000U, .expected = 0x7FC00000U}, {.y = 0xFF800000U, .x = 0x00000000U, .expected = 0xBFC90FDBU},
		{.y = 0xFF800000U, .x = 0x80000000U, .expected = 0xBFC90FDBU}, {.y = 0xFF800000U, .x = 0x00000001U, .expected = 0xBFC90FDBU},
		{.y = 0xFF800000U, .x = 0x3F800000U, .expected = 0xBFC90FDBU}, {.y = 0xFF800000U, .x = 0xBF800000U, .expected = 0xBFC90FDBU},
		{.y = 0xFF800000U, .x = 0x7F7FFFFFU, .expected = 0xBFC90FDBU}, {.y = 0xFF800000U, .x = 0x7F800000U, .expected = 0xBF490FDBU},
		{.y = 0xFF800000U, .x = 0xFF800000U, .expected = 0xC016CBE4U}, {.y = 0xFF800000U, .x = 0x7FC00000U, .expected = 0x7FC00000U},
		{.y = 0x7FC00000U, .x = 0x00000000U, .expected = 0x7FC00000U}, {.y = 0x7FC00000U, .x = 0x80000000U, .expected = 0x7FC00000U},
		{.y = 0x7FC00000U, .x = 0x00000001U, .expected = 0x7FC00000U}, {.y = 0x7FC00000U, .x = 0x3F800000U, .expected = 0x7FC00000U},
		{.y = 0x7FC00000U, .x = 0xBF800000U, .expected = 0x7FC00000U}, {.y = 0x7FC00000U, .x = 0x7F7FFFFFU, .expected = 0x7FC00000U},
		{.y = 0x7FC00000U, .x = 0x7F800000U, .expected = 0x7FC00000U}, {.y = 0x7FC00000U, .x = 0xFF800000U, .expected = 0x7FC00000U},
		{.y = 0x7FC00000U, .x = 0x7FC00000U, .expected = 0x7FC00000U}, {.y = 0x3EDC3A46U, .x = 0xCB4E7B03U, .expected = 0x40490FDAU},
		{.y = 0xBEDC3A46U, .x = 0xCB4E7B03U, .expected = 0xC0490FDAU}, {.y = 0xCB4E7B03U, .x = 0x3EDC3A46U, .expected = 0xBFC90FDAU},
		{.y = 0x3EEFC278U, .x = 0xCA3D4988U, .expected = 0x40490FDAU}, {.y = 0xBEEFC278U, .x = 0xCA3D4988U, .expected = 0xC0490FDAU},
		{.y = 0xCA3D4988U, .x = 0x3EEFC278U, .expected = 0xBFC90FD9U}, {.y = 0x3ED68600U, .x = 0xC9BD4988U, .expected = 0x40490FDAU},
		{.y = 0xBED68600U, .x = 0xC9BD4988U, .expected = 0xC0490FDAU}, {.y = 0xC9BD4988U, .x = 0x3ED68600U, .expected = 0xBFC90FD8U},
		{.y = 0x400910A8U, .x = 0xCAA7D5FEU, .expected = 0x40490FD9U}, {.y = 0xC00910A8U, .x = 0xCAA7D5FEU, .expected = 0xC0490FD9U},
		{.y = 0xCAA7D5FEU, .x = 0x400910A8U, .expected = 0xBFC90FD7U}, {.y = 0x40535534U, .x = 0xCAC62024U, .expected = 0x40490FD8U},
		{.y = 0xC0535534U, .x = 0xCAC62024U, .expected = 0xC0490FD8U}, {.y = 0xCAC62024U, .x = 0x40535534U, .expected = 0xBFC90FD6U},
		{.y = 0x00000001U, .x = 0x7F7FFFFFU, .expected = 0x00000000U}, {.y = 0x0C000000U, .x = 0x40000000U, .expected = 0x0B800000U},
		{.y = 0x33000001U, .x = 0x3F800000U, .expected = 0x33000001U}, {.y = 0xB3000001U, .x = 0x3F800000U, .expected = 0xB3000001U},
		{.y = 0x3E1EBA3CU, .x = 0xD20E506BU, .expected = 0x40490FDBU}, {.y = 0x75A6AACEU, .x = 0x4C11B3D5U, .expected = 0x3FC90FDBU},
		{.y = 0xB6C8F330U, .x = 0x55386CCFU, .expected = 0xA10B7817U}, {.y = 0xABDDF3E2U, .x = 0x36F261D9U, .expected = 0xB46A6C33U},
		{.y = 0x27EB6164U, .x = 0x8EF4BD73U, .expected = 0x3FC90FDBU}, {.y = 0x82936436U, .x = 0x611E8E1DU, .expected = 0x80000000U},
		{.y = 0x3870B8D8U, .x = 0x10E66657U, .expected = 0x3FC90FDBU}, {.y = 0xE367CFCAU, .x = 0x7038FCA1U, .expected = 0xB2A06669U},
		{.y = 0x4FB4ED8CU, .x = 0x91F0CB7BU, .expected = 0x3FC90FDBU}, {.y = 0x75BF4A9EU, .x = 0xB84EB165U, .expected = 0x3FC90FDBU},
		{.y = 0x45F93380U, .x = 0x1C1B90DFU, .expected = 0x3FC90FDBU}, {.y = 0xCB5528B2U, .x = 0x775AF069U, .expected = 0x93793DCEU},
		{.y = 0x0217FEB4U, .x = 0xC6B69A83U, .expected = 0x40490FDBU}, {.y = 0x2C0FFE06U, .x = 0xA70B3DADU, .expected = 0x3FC92ECCU},
		{.y = 0x38790328U, .x = 0xA0BE0C67U, .expected = 0x3FC90FDBU}, {.y = 0x55159E9AU, .x = 0xA8C35D31U, .expected = 0x3FC90FDBU},
		{.y = 0xBF4534DCU, .x = 0xAF7E4A8BU, .expected = 0xBFC90FDBU}, {.y = 0xBF1F1E6EU, .x = 0x4FE152F5U, .expected = 0xAEB4C813U},
		{.y = 0x2BDAC7D0U, .x = 0x2577F8EFU, .expected = 0x3FC90B52U}, {.y = 0x400CD182U, .x = 0x0E4162F9U, .expected = 0x3FC90FDBU},
		{.y = 0xAD813004U, .x = 0x3583FB93U, .expected = 0xB77A9411U}, {.y = 0x1BBA4BD6U, .x = 0x4702113DU, .expected = 0x143755CEU},
		{.y = 0x595D2178U, .x = 0x26377677U, .expected = 0x3FC90FDBU}, {.y = 0xD812616AU, .x = 0x0B8821C1U, .expected = 0xBFC90FDBU}
	}};

	/* The arc cosine, arc sine and arc tangent (2026-12-20, the same commit's acosf.c / asinf.c / atanf.c, GCC 14 on Linux
	 * arm64): the boundaries of each path (the tiny paths, the fast polynomial's end, 1/2, ±1), the hard cases the
	 * originals catch by hand, the three inputs atanf.c names, subnormals, the largest float, infinities, NaN, both
	 * signs, pseudo-random bits inside [-1, 1] and anywhere. */
	constexpr std::array< UnaryGolden, 84 > ArcCosineGolden{{
		{.input = 0x00000000U, .expected = 0x3FC90FDBU}, {.input = 0x80000000U, .expected = 0x3FC90FDBU}, {.input = 0x00000001U, .expected = 0x3FC90FDBU},
		{.input = 0x80000001U, .expected = 0x3FC90FDBU}, {.input = 0x007FFFFFU, .expected = 0x3FC90FDBU}, {.input = 0x807FFFFFU, .expected = 0x3FC90FDBU},
		{.input = 0x00800000U, .expected = 0x3FC90FDBU}, {.input = 0x80800000U, .expected = 0x3FC90FDBU}, {.input = 0x7F7FFFFFU, .expected = 0x7FC00000U},
		{.input = 0xFF7FFFFFU, .expected = 0x7FC00000U}, {.input = 0x7F800000U, .expected = 0x7FC00000U}, {.input = 0xFF800000U, .expected = 0x7FC00000U},
		{.input = 0x7FC00000U, .expected = 0x7FC00000U}, {.input = 0xFFC00000U, .expected = 0x7FC00000U}, {.input = 0x3F7FFFFFU, .expected = 0x39B504F3U},
		{.input = 0xBF7FFFFFU, .expected = 0x40490A32U}, {.input = 0x3F800000U, .expected = 0x00000000U}, {.input = 0xBF800000U, .expected = 0x40490FDBU},
		{.input = 0x3F800001U, .expected = 0x7FC00000U}, {.input = 0xBF800001U, .expected = 0x7FC00000U}, {.input = 0x40000000U, .expected = 0x7FC00000U},
		{.input = 0xC0000000U, .expected = 0x7FC00000U}, {.input = 0x3F000000U, .expected = 0x3F860A92U}, {.input = 0xBF000000U, .expected = 0x40060A92U},
		{.input = 0x3EFFFFFFU, .expected = 0x3F860A92U}, {.input = 0xBEFFFFFFU, .expected = 0x40060A92U}, {.input = 0x3F000001U, .expected = 0x3F860A91U},
		{.input = 0xBF000001U, .expected = 0x40060A92U}, {.input = 0x1FFFFFFFU, .expected = 0x3FC90FDBU}, {.input = 0x9FFFFFFFU, .expected = 0x3FC90FDBU},
		{.input = 0x20000000U, .expected = 0x3FC90FDBU}, {.input = 0xA0000000U, .expected = 0x3FC90FDBU}, {.input = 0x20000001U, .expected = 0x3FC90FDBU},
		{.input = 0xA0000001U, .expected = 0x3FC90FDBU}, {.input = 0x3F6150EDU, .expected = 0x3EFD4110U}, {.input = 0xBF6150EDU, .expected = 0x402967B9U},
		{.input = 0x3F6150EEU, .expected = 0x3EFD410CU}, {.input = 0xBF6150EEU, .expected = 0x402967B9U}, {.input = 0x3F6150EFU, .expected = 0x3EFD4108U},
		{.input = 0xBF6150EFU, .expected = 0x402967BAU}, {.input = 0x328885A3U, .expected = 0x3FC90FDBU}, {.input = 0xB28885A3U, .expected = 0x3FC90FDBU},
		{.input = 0x39826222U, .expected = 0x3FC907B5U}, {.input = 0xB9826222U, .expected = 0x3FC91801U}, {.input = 0x3F3504F3U, .expected = 0x3F490FDBU},
		{.input = 0xBF3504F3U, .expected = 0x4016CBE4U}, {.input = 0x3F490FDBU, .expected = 0x3F2ADE79U}, {.input = 0xBF490FDBU, .expected = 0x401E583CU},
		{.input = 0x05B91C44U, .expected = 0x3FC90FDBU}, {.input = 0x2E3C7AD3U, .expected = 0x3FC90FDBU}, {.input = 0x960C4216U, .expected = 0x3FC90FDBU},
		{.input = 0xB209127DU, .expected = 0x3FC90FDBU}, {.input = 0xA877B1B8U, .expected = 0x3FC90FDBU}, {.input = 0x2DCA49B7U, .expected = 0x3FC90FDBU},
		{.input = 0x15F29BAAU, .expected = 0x3FC90FDBU}, {.input = 0x8EE09701U, .expected = 0x3FC90FDBU}, {.input = 0x959A046CU, .expected = 0x3FC90FDBU},
		{.input = 0xAB1034DBU, .expected = 0x3FC90FDBU}, {.input = 0x3433E47EU, .expected = 0x3FC90FD9U}, {.input = 0xB769C1C5U, .expected = 0x3FC91050U},
		{.input = 0x9BBF4860U, .expected = 0x3FC90FDBU}, {.input = 0x03DBE03FU, .expected = 0x3FC90FDBU}, {.input = 0xBE197092U, .expected = 0x3FDC507DU},
		{.input = 0x0255D6C9U, .expected = 0x3FC90FDBU}, {.input = 0x14FFF194U, .expected = 0x3FC90FDBU}, {.input = 0x86232FE3U, .expected = 0x3FC90FDBU},
		{.input = 0x19F7D3E6U, .expected = 0x3FC90FDBU}, {.input = 0x88E85A0DU, .expected = 0x3FC90FDBU}, {.input = 0xBCE1B408U, .expected = 0x3FCC96C8U},
		{.input = 0xA8E847C7U, .expected = 0x3FC90FDBU}, {.input = 0x19C2E27AU, .expected = 0x3FC90FDBU}, {.input = 0x127B0F91U, .expected = 0x3FC90FDBU},
		{.input = 0x210B83BCU, .expected = 0x3FC90FDBU}, {.input = 0x315D8BEBU, .expected = 0x3FC90FDBU}, {.input = 0x93E1B04EU, .expected = 0x3FC90FDBU},
		{.input = 0x0A41FB55U, .expected = 0x3FC90FDBU}, {.input = 0x3B3994B0U, .expected = 0x3FC8B310U}, {.input = 0x8B49A04FU, .expected = 0x3FC90FDBU},
		{.input = 0x4FC29162U, .expected = 0x7FC00000U}, {.input = 0x01CF6159U, .expected = 0x3FC90FDBU}, {.input = 0x76715AE4U, .expected = 0x7FC00000U},
		{.input = 0x4AAB68F3U, .expected = 0x7FC00000U}, {.input = 0x92AF19B6U, .expected = 0x3FC90FDBU}, {.input = 0xF657C59DU, .expected = 0x7FC00000U}
	}};

	constexpr std::array< UnaryGolden, 84 > ArcSineGolden{{
		{.input = 0x00000000U, .expected = 0x00000000U}, {.input = 0x80000000U, .expected = 0x80000000U}, {.input = 0x00000001U, .expected = 0x00000001U},
		{.input = 0x80000001U, .expected = 0x80000001U}, {.input = 0x007FFFFFU, .expected = 0x007FFFFFU}, {.input = 0x807FFFFFU, .expected = 0x807FFFFFU},
		{.input = 0x00800000U, .expected = 0x00800000U}, {.input = 0x80800000U, .expected = 0x80800000U}, {.input = 0x7F7FFFFFU, .expected = 0x7FC00000U},
		{.input = 0xFF7FFFFFU, .expected = 0x7FC00000U}, {.input = 0x7F800000U, .expected = 0x7FC00000U}, {.input = 0xFF800000U, .expected = 0x7FC00000U},
		{.input = 0x7FC00000U, .expected = 0x7FC00000U}, {.input = 0xFFC00000U, .expected = 0x7FC00000U}, {.input = 0x3F7FFFFFU, .expected = 0x3FC9048AU},
		{.input = 0xBF7FFFFFU, .expected = 0xBFC9048AU}, {.input = 0x3F800000U, .expected = 0x3FC90FDBU}, {.input = 0xBF800000U, .expected = 0xBFC90FDBU},
		{.input = 0x3F800001U, .expected = 0x7FC00000U}, {.input = 0xBF800001U, .expected = 0x7FC00000U}, {.input = 0x40000000U, .expected = 0x7FC00000U},
		{.input = 0xC0000000U, .expected = 0x7FC00000U}, {.input = 0x3F000000U, .expected = 0x3F060A92U}, {.input = 0xBF000000U, .expected = 0xBF060A92U},
		{.input = 0x3EFFFFFFU, .expected = 0x3F060A91U}, {.input = 0xBEFFFFFFU, .expected = 0xBF060A91U}, {.input = 0x3F000001U, .expected = 0x3F060A93U},
		{.input = 0xBF000001U, .expected = 0xBF060A93U}, {.input = 0x397FFFFFU, .expected = 0x397FFFFFU}, {.input = 0xB97FFFFFU, .expected = 0xB97FFFFFU},
		{.input = 0x39800000U, .expected = 0x39800000U}, {.input = 0xB9800000U, .expected = 0xB9800000U}, {.input = 0x39800001U, .expected = 0x39800001U},
		{.input = 0xB9800001U, .expected = 0xB9800001U}, {.input = 0x3F6147FFU, .expected = 0x3F89B62FU}, {.input = 0xBF6147FFU, .expected = 0xBF89B62FU},
		{.input = 0x3F614800U, .expected = 0x3F89B630U}, {.input = 0xBF614800U, .expected = 0xBF89B630U}, {.input = 0x3F614801U, .expected = 0x3F89B632U},
		{.input = 0xBF614801U, .expected = 0xBF89B632U}, {.input = 0x3F2AB445U, .expected = 0x3F3ADC51U}, {.input = 0xBF2AB445U, .expected = 0xBF3ADC51U},
		{.input = 0x3F083A1AU, .expected = 0x3F0FA5B2U}, {.input = 0xBF083A1AU, .expected = 0xBF0FA5B2U}, {.input = 0x3F3504F3U, .expected = 0x3F490FDAU},
		{.input = 0xBF3504F3U, .expected = 0xBF490FDAU}, {.input = 0x3F490FDBU, .expected = 0x3F67413CU}, {.input = 0xBF490FDBU, .expected = 0xBF67413CU},
		{.input = 0x31758A58U, .expected = 0x31758A58U}, {.input = 0x961E09D7U, .expected = 0x961E09D7U}, {.input = 0x3A601D4AU, .expected = 0x3A601D4CU},
		{.input = 0x33B5EC21U, .expected = 0x33B5EC21U}, {.input = 0xAAFA170CU, .expected = 0xAAFA170CU}, {.input = 0x92FCE6FBU, .expected = 0x92FCE6FBU},
		{.input = 0x9351B01EU, .expected = 0x9351B01EU}, {.input = 0x8F2ED8E5U, .expected = 0x8F2ED8E5U}, {.input = 0xA8983500U, .expected = 0xA8983500U},
		{.input = 0x09C7A45FU, .expected = 0x09C7A45FU}, {.input = 0xAC572632U, .expected = 0xAC572632U}, {.input = 0x8875CFE9U, .expected = 0x8875CFE9U},
		{.input = 0x0E825834U, .expected = 0x0E825834U}, {.input = 0xA0C62603U, .expected = 0xA0C62603U}, {.input = 0x0B6F1386U, .expected = 0x0B6F1386U},
		{.input = 0xABF0552DU, .expected = 0xABF0552DU}, {.input = 0x8BF834A8U, .expected = 0x8BF834A8U}, {.input = 0xAE6C8FE7U, .expected = 0xAE6C8FE7U},
		{.input = 0x10D74C1AU, .expected = 0x10D74C1AU}, {.input = 0x0E3A2CB1U, .expected = 0x0E3A2CB1U}, {.input = 0x397ABE5CU, .expected = 0x397ABE5CU},
		{.input = 0xBF7F460BU, .expected = 0xBFBF6AC8U}, {.input = 0xB660E3EEU, .expected = 0xB660E3EEU}, {.input = 0xAC695A75U, .expected = 0xAC695A75U},
		{.input = 0x25C02950U, .expected = 0x25C02950U}, {.input = 0x8D76EC6FU, .expected = 0x8D76EC6FU}, {.input = 0xB6042F02U, .expected = 0xB6042F02U},
		{.input = 0x16922279U, .expected = 0x16922279U}, {.input = 0xBE67E984U, .expected = 0xBE69F121U}, {.input = 0x22A46713U, .expected = 0x22A46713U},
		{.input = 0x5BB4C156U, .expected = 0x7FC00000U}, {.input = 0xCB0B08BDU, .expected = 0x7FC00000U}, {.input = 0xCBEEB2F8U, .expected = 0x7FC00000U},
		{.input = 0x2D14D9F7U, .expected = 0x2D14D9F7U}, {.input = 0x1E756EEAU, .expected = 0x1E756EEAU}, {.input = 0x6770D141U, .expected = 0x7FC00000U}
	}};

	constexpr std::array< UnaryGolden, 92 > ArcTangentGolden{{
		{.input = 0x00000000U, .expected = 0x00000000U}, {.input = 0x80000000U, .expected = 0x80000000U}, {.input = 0x00000001U, .expected = 0x00000001U},
		{.input = 0x80000001U, .expected = 0x80000001U}, {.input = 0x007FFFFFU, .expected = 0x007FFFFFU}, {.input = 0x807FFFFFU, .expected = 0x807FFFFFU},
		{.input = 0x00800000U, .expected = 0x00800000U}, {.input = 0x80800000U, .expected = 0x80800000U}, {.input = 0x7F7FFFFFU, .expected = 0x3FC90FDBU},
		{.input = 0xFF7FFFFFU, .expected = 0xBFC90FDBU}, {.input = 0x7F800000U, .expected = 0x3FC90FDBU}, {.input = 0xFF800000U, .expected = 0xBFC90FDBU},
		{.input = 0x7FC00000U, .expected = 0x7FC00000U}, {.input = 0xFFC00000U, .expected = 0x7FC00000U}, {.input = 0x3F7FFFFFU, .expected = 0x3F490FDAU},
		{.input = 0xBF7FFFFFU, .expected = 0xBF490FDAU}, {.input = 0x3F800000U, .expected = 0x3F490FDBU}, {.input = 0xBF800000U, .expected = 0xBF490FDBU},
		{.input = 0x3F800001U, .expected = 0x3F490FDCU}, {.input = 0xBF800001U, .expected = 0xBF490FDCU}, {.input = 0x40000000U, .expected = 0x3F8DB70DU},
		{.input = 0xC0000000U, .expected = 0xBF8DB70DU}, {.input = 0x3F000000U, .expected = 0x3EED6338U}, {.input = 0xBF000000U, .expected = 0xBEED6338U},
		{.input = 0x3EFFFFFFU, .expected = 0x3EED6337U}, {.input = 0xBEFFFFFFU, .expected = 0xBEED6337U}, {.input = 0x3F000001U, .expected = 0x3EED633AU},
		{.input = 0xBF000001U, .expected = 0xBEED633AU}, {.input = 0x32FFFFFFU, .expected = 0x32FFFFFFU}, {.input = 0xB2FFFFFFU, .expected = 0xB2FFFFFFU},
		{.input = 0x33000000U, .expected = 0x33000000U}, {.input = 0xB3000000U, .expected = 0xB3000000U}, {.input = 0x33000001U, .expected = 0x33000001U},
		{.input = 0xB3000001U, .expected = 0xB3000001U}, {.input = 0x38FFFFFFU, .expected = 0x38FFFFFFU}, {.input = 0xB8FFFFFFU, .expected = 0xB8FFFFFFU},
		{.input = 0x39000000U, .expected = 0x39000000U}, {.input = 0xB9000000U, .expected = 0xB9000000U}, {.input = 0x39000001U, .expected = 0x39000001U},
		{.input = 0xB9000001U, .expected = 0xB9000001U}, {.input = 0x4C700517U, .expected = 0x3FC90FDAU}, {.input = 0xCC700517U, .expected = 0xBFC90FDAU},
		{.input = 0x4C700518U, .expected = 0x3FC90FDBU}, {.input = 0xCC700518U, .expected = 0xBFC90FDBU}, {.input = 0x4C700519U, .expected = 0x3FC90FDBU},
		{.input = 0xCC700519U, .expected = 0xBFC90FDBU}, {.input = 0x3D8D6B23U, .expected = 0x3D8D31C3U}, {.input = 0xBD8D6B23U, .expected = 0xBD8D31C3U},
		{.input = 0x3FEEFCFBU, .expected = 0x3F8A1F62U}, {.input = 0xBFEEFCFBU, .expected = 0xBF8A1F62U}, {.input = 0x45CC6129U, .expected = 0x3FC90AD8U},
		{.input = 0xC5CC6129U, .expected = 0xBFC90AD8U}, {.input = 0x3FDDB3D7U, .expected = 0x3F860A92U}, {.input = 0xBFDDB3D7U, .expected = 0xBF860A92U},
		{.input = 0x49742400U, .expected = 0x3FC90FD2U}, {.input = 0xC9742400U, .expected = 0xBFC90FD2U}, {.input = 0xDFE279ACU, .expected = 0xBFC90FDBU},
		{.input = 0xB935A91BU, .expected = 0xB935A91BU}, {.input = 0x892C4BBEU, .expected = 0x892C4BBEU}, {.input = 0x3F6A8005U, .expected = 0x3F3DD913U},
		{.input = 0x645671A0U, .expected = 0x3FC90FDBU}, {.input = 0xDEB8787FU, .expected = 0xBFC90FDBU}, {.input = 0xD036ABD2U, .expected = 0xBFC90FDBU},
		{.input = 0x5F2D5909U, .expected = 0x3FC90FDBU}, {.input = 0xD5170ED4U, .expected = 0xBFC90FDBU}, {.input = 0xB1372C23U, .expected = 0xB1372C23U},
		{.input = 0x873D2326U, .expected = 0x873D2326U}, {.input = 0xE540E04DU, .expected = 0xBFC90FDBU}, {.input = 0xA19E0548U, .expected = 0xA19E0548U},
		{.input = 0xEB97E807U, .expected = 0xBFC90FDBU}, {.input = 0x624785BAU, .expected = 0x3FC90FDBU}, {.input = 0xC882D9D1U, .expected = 0xBFC90FBBU},
		{.input = 0xD34648FCU, .expected = 0xBFC90FDBU}, {.input = 0x18B1102BU, .expected = 0x18B1102BU}, {.input = 0x9E10E78EU, .expected = 0x9E10E78EU},
		{.input = 0x9C6B4995U, .expected = 0x9C6B4995U}, {.input = 0x1CC00DF0U, .expected = 0x1CC00DF0U}, {.input = 0x942D488FU, .expected = 0x942D488FU},
		{.input = 0xE39B9CA2U, .expected = 0xBFC90FDBU}, {.input = 0x17907399U, .expected = 0x17907399U}, {.input = 0x46C4C824U, .expected = 0x3FC90E8EU},
		{.input = 0xC7AF7533U, .expected = 0xBFC90F7DU}, {.input = 0xBB0538F6U, .expected = 0xBB0538EAU}, {.input = 0x606ADBDDU, .expected = 0x3FC90FDBU},
		{.input = 0x2E0B2B98U, .expected = 0x2E0B2B98U}, {.input = 0x4836BA17U, .expected = 0x3FC90FAEU}, {.input = 0xE19A908AU, .expected = 0xBFC90FDBU},
		{.input = 0x64594661U, .expected = 0x3FC90FDBU}, {.input = 0xC67B2C4CU, .expected = 0xBFC90DD1U}, {.input = 0xB7C27B3BU, .expected = 0xB7C27B3BU},
		{.input = 0x172BB75EU, .expected = 0x172BB75EU}, {.input = 0xBCE4B725U, .expected = 0xBCE4A7F0U}
	}};

	/* Zeros, subnormals, infinities, NaN, the tiny path (0x1.93813ep-16), the overflow (0x1.62e42ep+6), the underflow to the
	 * smallest subnormal (-0x1.9d1d8p+6), ln 2, 10, random bits. */
	constexpr std::array< UnaryGolden, 96 > ExponentialGolden{{
		{.input = 0x00000000U, .expected = 0x3F800000U}, {.input = 0x80000000U, .expected = 0x3F800000U}, {.input = 0x00000001U, .expected = 0x3F800000U},
		{.input = 0x80000001U, .expected = 0x3F800000U}, {.input = 0x007FFFFFU, .expected = 0x3F800000U}, {.input = 0x807FFFFFU, .expected = 0x3F800000U},
		{.input = 0x00800000U, .expected = 0x3F800000U}, {.input = 0x80800000U, .expected = 0x3F800000U}, {.input = 0x7F7FFFFFU, .expected = 0x7F800000U},
		{.input = 0xFF7FFFFFU, .expected = 0x00000000U}, {.input = 0x7F800000U, .expected = 0x7F800000U}, {.input = 0xFF800000U, .expected = 0x00000000U},
		{.input = 0x7FC00000U, .expected = 0x7FC00000U}, {.input = 0xFFC00000U, .expected = 0x7FC00000U}, {.input = 0x3F7FFFFFU, .expected = 0x402DF854U},
		{.input = 0xBF7FFFFFU, .expected = 0x3EBC5AB2U}, {.input = 0x3F800000U, .expected = 0x402DF854U}, {.input = 0xBF800000U, .expected = 0x3EBC5AB2U},
		{.input = 0x3F800001U, .expected = 0x402DF856U}, {.input = 0xBF800001U, .expected = 0x3EBC5AB0U}, {.input = 0x40000000U, .expected = 0x40EC7326U},
		{.input = 0xC0000000U, .expected = 0x3E0A9555U}, {.input = 0x3F000000U, .expected = 0x3FD3094CU}, {.input = 0xBF000000U, .expected = 0x3F1B4598U},
		{.input = 0x3EFFFFFFU, .expected = 0x3FD3094CU}, {.input = 0xBEFFFFFFU, .expected = 0x3F1B4598U}, {.input = 0x3F000001U, .expected = 0x3FD3094DU},
		{.input = 0xBF000001U, .expected = 0x3F1B4597U}, {.input = 0x37C9C09EU, .expected = 0x3F8000CAU}, {.input = 0xB7C9C09EU, .expected = 0x3F7FFE6DU},
		{.input = 0x37C9C09FU, .expected = 0x3F8000CAU}, {.input = 0xB7C9C09FU, .expected = 0x3F7FFE6CU}, {.input = 0x37C9C0A0U, .expected = 0x3F8000CAU},
		{.input = 0xB7C9C0A0U, .expected = 0x3F7FFE6CU}, {.input = 0x42B17217U, .expected = 0x7F7FFF84U}, {.input = 0xC2B17217U, .expected = 0x0020000FU},
		{.input = 0x42B17218U, .expected = 0x7F800000U}, {.input = 0xC2B17218U, .expected = 0x001FFFFFU}, {.input = 0x42CE8EC0U, .expected = 0x7F800000U},
		{.input = 0xC2CE8EC0U, .expected = 0x00000001U}, {.input = 0x42CE8EC1U, .expected = 0x7F800000U}, {.input = 0xC2CE8EC1U, .expected = 0x00000001U},
		{.input = 0x42AEAC4FU, .expected = 0x7E7FFFB4U}, {.input = 0xC2AEAC4FU, .expected = 0x00800026U}, {.input = 0x42AEAC50U, .expected = 0x7E80001AU},
		{.input = 0xC2AEAC50U, .expected = 0x007FFFE6U}, {.input = 0x3F317218U, .expected = 0x40000000U}, {.input = 0xBF317218U, .expected = 0x3F000000U},
		{.input = 0x41200000U, .expected = 0x46AC14EEU}, {.input = 0xC1200000U, .expected = 0x383E6BCEU}, {.input = 0x40391C44U, .expected = 0x41904901U},
		{.input = 0x3FBC7AD3U, .expected = 0x408B860FU}, {.input = 0xBD0C4216U, .expected = 0x3F7761DBU}, {.input = 0xBC89127DU, .expected = 0x3F7BC08CU},
		{.input = 0xBC77B1B8U, .expected = 0x3F7C28ADU}, {.input = 0x3DCA49B7U, .expected = 0x3F8D49D9U}, {.input = 0x3F729BAAU, .expected = 0x40251A6CU},
		{.input = 0xBCE09701U, .expected = 0x3F7913B0U}, {.input = 0xBE1A046CU, .expected = 0x3F5C4061U}, {.input = 0xBD9034DBU, .expected = 0x3F6E981CU},
		{.input = 0x4133E47EU, .expected = 0x479526ACU}, {.input = 0xBCE9C1C5U, .expected = 0x3F78CC60U}, {.input = 0xBE3F4860U, .expected = 0x3F546153U},
		{.input = 0x41DBE03FU, .expected = 0x534918BBU}, {.input = 0xBF197092U, .expected = 0x3F0C9572U}, {.input = 0x3CD5D6C9U, .expected = 0x3F83629EU},
		{.input = 0x407FF194U, .expected = 0x425A3350U}, {.input = 0xBFA32FE3U, .expected = 0x3E8F1548U}, {.input = 0x3D77D3E6U, .expected = 0x3F87FBD4U},
		{.input = 0xBEE85A0DU, .expected = 0x3F229C9BU}, {.input = 0xC061B408U, .expected = 0x3CF0E15BU}, {.input = 0xC1E847C7U, .expected = 0x2A8A4390U},
		{.input = 0x3F42E27AU, .expected = 0x400905FAU}, {.input = 0x3CFB0F91U, .expected = 0x3F83FBCAU}, {.input = 0x3C0B83BCU, .expected = 0x3F811838U},
		{.input = 0x41DD8BEBU, .expected = 0x5377CC03U}, {.input = 0xBF61B04EU, .expected = 0x3ED407B4U}, {.input = 0x3CC1FB55U, .expected = 0x3F831130U},
		{.input = 0x3C3994B0U, .expected = 0x3F817546U}, {.input = 0xC1C9A04FU, .expected = 0x2D4760A7U}, {.input = 0x3F429162U, .expected = 0x4008DA99U},
		{.input = 0x3CCF6159U, .expected = 0x3F83481CU}, {.input = 0x3C715AE4U, .expected = 0x3F81E648U}, {.input = 0x3FAB68F3U, .expected = 0x40743570U},
		{.input = 0xBF2F19B6U, .expected = 0x3F012D92U}, {.input = 0xC0D7C59DU, .expected = 0x3A9A9138U}, {.input = 0x3C758A58U, .expected = 0x3F81EEC7U},
		{.input = 0xC19E09D7U, .expected = 0x3134FFDBU}, {.input = 0x3F601D4AU, .expected = 0x401998BEU}, {.input = 0x3EB5EC21U, .expected = 0x3FB69BE9U},
		{.input = 0xF47A170CU, .expected = 0x00000000U}, {.input = 0x8BFCE6FBU, .expected = 0x3F800000U}, {.input = 0xAAD1B01EU, .expected = 0x3F800000U},
		{.input = 0xA82ED8E5U, .expected = 0x3F800000U}, {.input = 0x9F983500U, .expected = 0x3F800000U}, {.input = 0x2947A45FU, .expected = 0x3F800000U}
	}};

	/* Integers (exact powers of two, subnormal ones), the tiny path (2^-26), the ends (128, -149, -150), the three inputs
	 * exp2f.c names, 1/12, random bits. */
	constexpr std::array< UnaryGolden, 100 > Exponential2Golden{{
		{.input = 0x00000000U, .expected = 0x3F800000U}, {.input = 0x80000000U, .expected = 0x3F800000U}, {.input = 0x00000001U, .expected = 0x3F800000U},
		{.input = 0x80000001U, .expected = 0x3F800000U}, {.input = 0x007FFFFFU, .expected = 0x3F800000U}, {.input = 0x807FFFFFU, .expected = 0x3F800000U},
		{.input = 0x00800000U, .expected = 0x3F800000U}, {.input = 0x80800000U, .expected = 0x3F800000U}, {.input = 0x7F7FFFFFU, .expected = 0x7F800000U},
		{.input = 0xFF7FFFFFU, .expected = 0x00000000U}, {.input = 0x7F800000U, .expected = 0x7F800000U}, {.input = 0xFF800000U, .expected = 0x00000000U},
		{.input = 0x7FC00000U, .expected = 0x7FC00000U}, {.input = 0xFFC00000U, .expected = 0x7FC00000U}, {.input = 0x3F7FFFFFU, .expected = 0x3FFFFFFFU},
		{.input = 0xBF7FFFFFU, .expected = 0x3F000000U}, {.input = 0x3F800000U, .expected = 0x40000000U}, {.input = 0xBF800000U, .expected = 0x3F000000U},
		{.input = 0x3F800001U, .expected = 0x40000001U}, {.input = 0xBF800001U, .expected = 0x3EFFFFFFU}, {.input = 0x40000000U, .expected = 0x40800000U},
		{.input = 0xC0000000U, .expected = 0x3E800000U}, {.input = 0x3F000000U, .expected = 0x3FB504F3U}, {.input = 0xBF000000U, .expected = 0x3F3504F3U},
		{.input = 0x3EFFFFFFU, .expected = 0x3FB504F3U}, {.input = 0xBEFFFFFFU, .expected = 0x3F3504F3U}, {.input = 0x3F000001U, .expected = 0x3FB504F4U},
		{.input = 0xBF000001U, .expected = 0x3F3504F3U}, {.input = 0x42FE0000U, .expected = 0x7F000000U}, {.input = 0xC2FE0000U, .expected = 0x00400000U},
		{.input = 0x43000000U, .expected = 0x7F800000U}, {.input = 0xC3000000U, .expected = 0x00200000U}, {.input = 0x43150000U, .expected = 0x7F800000U},
		{.input = 0xC3150000U, .expected = 0x00000001U}, {.input = 0x43148000U, .expected = 0x7F800000U}, {.input = 0xC3148000U, .expected = 0x00000001U},
		{.input = 0x43160000U, .expected = 0x7F800000U}, {.input = 0xC3160000U, .expected = 0x00000000U}, {.input = 0x42FC0000U, .expected = 0x7E800000U},
		{.input = 0xC2FC0000U, .expected = 0x00800000U}, {.input = 0x41A00000U, .expected = 0x49800000U}, {.input = 0xC1A00000U, .expected = 0x35800000U},
		{.input = 0x32800000U, .expected = 0x3F800000U}, {.input = 0xB2800000U, .expected = 0x3F800000U}, {.input = 0x327FFFFFU, .expected = 0x3F800000U},
		{.input = 0xB27FFFFFU, .expected = 0x3F800000U}, {.input = 0x3B429D37U, .expected = 0x3F804385U}, {.input = 0xBB429D37U, .expected = 0x3F7F793EU},
		{.input = 0x3CF3A937U, .expected = 0x3F82AA95U}, {.input = 0xBCF3A937U, .expected = 0x3F7AC6B1U}, {.input = 0x38D3D026U, .expected = 0x3F80024BU},
		{.input = 0xB8D3D026U, .expected = 0x3F7FFB69U}, {.input = 0x3DAAAAABU, .expected = 0x3F879C7DU}, {.input = 0xBDAAAAABU, .expected = 0x3F71A1BFU},
		{.input = 0xBF572632U, .expected = 0x3F0EF871U}, {.input = 0xC0F5CFE9U, .expected = 0x3B9F9B1DU}, {.input = 0x3E025834U, .expected = 0x3F8BCE83U},
		{.input = 0xBFC62603U, .expected = 0x3EAF176AU}, {.input = 0x3D6F1386U, .expected = 0x3F8548E7U}, {.input = 0xBCF0552DU, .expected = 0x3F7AD8C5U},
		{.input = 0xBE7834A8U, .expected = 0x3F586883U}, {.input = 0xBDEC8FE7U, .expected = 0x3F6C4D71U}, {.input = 0x3D574C1AU, .expected = 0x3F84BFE0U},
		{.input = 0x40BA2CB1U, .expected = 0x4261A6E7U}, {.input = 0x3C7ABE5CU, .expected = 0x3F815D74U}, {.input = 0xBDFF460BU, .expected = 0x3F6ACF8EU},
		{.input = 0xC160E3EEU, .expected = 0x3876504FU}, {.input = 0xBCE95A75U, .expected = 0x3F7AFEB5U}, {.input = 0x3C402950U, .expected = 0x3F810B7AU},
		{.input = 0xBFF6EC6FU, .expected = 0x3E8672CFU}, {.input = 0xBF042F02U, .expected = 0x3F32FAFBU}, {.input = 0x3C922279U, .expected = 0x3F8197B0U},
		{.input = 0xBE67E984U, .expected = 0x3F5ACEE9U}, {.input = 0x3DA46713U, .expected = 0x3F8752F7U}, {.input = 0x4134C156U, .expected = 0x451D47F4U},
		{.input = 0xC08B08BDU, .expected = 0x3D499392U}, {.input = 0xBC6EB2F8U, .expected = 0x3F7D6D84U}, {.input = 0x3F94D9F7U, .expected = 0x400F4CFAU},
		{.input = 0x3D756EEAU, .expected = 0x3F856DA1U}, {.input = 0x40F0D141U, .expected = 0x433840C0U}, {.input = 0xBE6279ACU, .expected = 0x3F5B9D70U},
		{.input = 0xC1B5A91BU, .expected = 0x341CC2FCU}, {.input = 0xBD2C4BBEU, .expected = 0x3F78A4C4U}, {.input = 0x3EEA8005U, .expected = 0x3FAFD38FU},
		{.input = 0x3C5671A0U, .expected = 0x3F812AA3U}, {.input = 0xC1B8787FU, .expected = 0x33F5C514U}, {.input = 0xC136ABD2U, .expected = 0x39BFBEF1U},
		{.input = 0x3CAD5909U, .expected = 0x3F81E42AU}, {.input = 0xBC170ED4U, .expected = 0x3F7E5E84U}, {.input = 0xC1B72C23U, .expected = 0x340983EEU},
		{.input = 0xBD3D2326U, .expected = 0x3F77EF9DU}, {.input = 0xC0C0E04DU, .expected = 0x3C7B2FF1U}, {.input = 0xBC1E0548U, .expected = 0x3F7E4B56U},
		{.input = 0xBF97E807U, .expected = 0x3EE0EA10U}, {.input = 0x624785BAU, .expected = 0x7F800000U}, {.input = 0xC882D9D1U, .expected = 0x00000000U},
		{.input = 0xD34648FCU, .expected = 0x00000000U}, {.input = 0x18B1102BU, .expected = 0x3F800000U}, {.input = 0x9E10E78EU, .expected = 0x3F800000U},
		{.input = 0x9C6B4995U, .expected = 0x3F800000U}
	}};

	/* Zeros, subnormals, infinities, NaN, negative numbers, the |x - 1| < 2^-10 return, powers of two, e, 10, random bits. */
	constexpr std::array< UnaryGolden, 106 > LogarithmGolden{{
		{.input = 0x00000000U, .expected = 0xFF800000U}, {.input = 0x80000000U, .expected = 0xFF800000U}, {.input = 0x00000001U, .expected = 0xC2CE8ED0U},
		{.input = 0x80000001U, .expected = 0x7FC00000U}, {.input = 0x007FFFFFU, .expected = 0xC2AEAC50U}, {.input = 0x807FFFFFU, .expected = 0x7FC00000U},
		{.input = 0x00800000U, .expected = 0xC2AEAC50U}, {.input = 0x80800000U, .expected = 0x7FC00000U}, {.input = 0x7F7FFFFFU, .expected = 0x42B17218U},
		{.input = 0xFF7FFFFFU, .expected = 0x7FC00000U}, {.input = 0x7F800000U, .expected = 0x7F800000U}, {.input = 0xFF800000U, .expected = 0x7FC00000U},
		{.input = 0x7FC00000U, .expected = 0x7FC00000U}, {.input = 0xFFC00000U, .expected = 0x7FC00000U}, {.input = 0x3F7FFFFFU, .expected = 0xB3800000U},
		{.input = 0xBF7FFFFFU, .expected = 0x7FC00000U}, {.input = 0x3F800000U, .expected = 0x00000000U}, {.input = 0xBF800000U, .expected = 0x7FC00000U},
		{.input = 0x3F800001U, .expected = 0x33FFFFFFU}, {.input = 0xBF800001U, .expected = 0x7FC00000U}, {.input = 0x40000000U, .expected = 0x3F317218U},
		{.input = 0xC0000000U, .expected = 0x7FC00000U}, {.input = 0x3F000000U, .expected = 0xBF317218U}, {.input = 0xBF000000U, .expected = 0x7FC00000U},
		{.input = 0x3EFFFFFFU, .expected = 0xBF317219U}, {.input = 0xBEFFFFFFU, .expected = 0x7FC00000U}, {.input = 0x3F000001U, .expected = 0xBF317216U},
		{.input = 0xBF000001U, .expected = 0x7FC00000U}, {.input = 0x3F7FC000U, .expected = 0xBA801003U}, {.input = 0xBF7FC000U, .expected = 0x7FC00000U},
		{.input = 0x3F803FFFU, .expected = 0x3AFFBC17U}, {.input = 0xBF803FFFU, .expected = 0x7FC00000U}, {.input = 0x3F804000U, .expected = 0x3AFFC015U},
		{.input = 0xBF804000U, .expected = 0x7FC00000U}, {.input = 0x3F7FBFFFU, .expected = 0xBA801203U}, {.input = 0xBF7FBFFFU, .expected = 0x7FC00000U},
		{.input = 0x3F7FFFFEU, .expected = 0xB4000001U}, {.input = 0xBF7FFFFEU, .expected = 0x7FC00000U}, {.input = 0x3F800002U, .expected = 0x347FFFFEU},
		{.input = 0xBF800002U, .expected = 0x7FC00000U}, {.input = 0x40800000U, .expected = 0x3FB17218U}, {.input = 0xC0800000U, .expected = 0x7FC00000U},
		{.input = 0x00400000U, .expected = 0xC2B00F34U}, {.input = 0x80400000U, .expected = 0x7FC00000U}, {.input = 0x00000002U, .expected = 0xC2CD2BECU},
		{.input = 0x80000002U, .expected = 0x7FC00000U}, {.input = 0x402DF854U, .expected = 0x3F7FFFFFU}, {.input = 0xC02DF854U, .expected = 0x7FC00000U},
		{.input = 0x41200000U, .expected = 0x40135D8EU}, {.input = 0xC1200000U, .expected = 0x7FC00000U}, {.input = 0x5F000000U, .expected = 0x422EAC50U},
		{.input = 0xDF000000U, .expected = 0x7FC00000U}, {.input = 0x79C00DF0U, .expected = 0x42A19F24U}, {.input = 0xC02D488FU, .expected = 0x7FC00000U},
		{.input = 0xBA9B9CA2U, .expected = 0x7FC00000U}, {.input = 0x40107399U, .expected = 0x3F50664FU}, {.input = 0x01C4C824U, .expected = 0xC2AB0A56U},
		{.input = 0x932F7533U, .expected = 0x7FC00000U}, {.input = 0xB08538F6U, .expected = 0x7FC00000U}, {.input = 0x256ADBDDU, .expected = 0xC21084F6U},
		{.input = 0x478B2B98U, .expected = 0x4132C8CCU}, {.input = 0x5636BA17U, .expected = 0x41FC6175U}, {.input = 0x989A908AU, .expected = 0x7FC00000U},
		{.input = 0x3E594661U, .expected = 0xBFC67081U}, {.input = 0xE8FB2C4CU, .expected = 0x7FC00000U}, {.input = 0x83427B3BU, .expected = 0x7FC00000U},
		{.input = 0x1BABB75EU, .expected = 0xC246737EU}, {.input = 0x8D64B725U, .expected = 0x7FC00000U}, {.input = 0xC7A1FE40U, .expected = 0x7FC00000U},
		{.input = 0xDA365C9FU, .expected = 0x7FC00000U}, {.input = 0x56A00172U, .expected = 0x42006E8AU}, {.input = 0xB4447229U, .expected = 0x7FC00000U},
		{.input = 0x38E61574U, .expected = 0xC111E1E2U}, {.input = 0x347E4243U, .expected = 0xC17418D5U}, {.input = 0xB6CA02C6U, .expected = 0x7FC00000U},
		{.input = 0xC521FB6DU, .expected = 0x7FC00000U}, {.input = 0x98FB25E8U, .expected = 0x7FC00000U}, {.input = 0x4C725027U, .expected = 0x418FBC2CU},
		{.input = 0xDAFB8F5AU, .expected = 0x7FC00000U}, {.input = 0x601D16F1U, .expected = 0x42350994U}, {.input = 0x0996239CU, .expected = 0xC2956696U},
		{.input = 0x767AEA4BU, .expected = 0x429873C7U}, {.input = 0x95D9BB2EU, .expected = 0x7FC00000U}, {.input = 0xF00FC8B5U, .expected = 0x7FC00000U},
		{.input = 0xC6E14290U, .expected = 0x7FC00000U}, {.input = 0x3074B4AFU, .expected = 0xC1A6B75FU}, {.input = 0x3BF0DA42U, .expected = 0xC09D377BU},
		{.input = 0x961254B9U, .expected = 0x7FC00000U}, {.input = 0xDCAFF6C4U, .expected = 0x7FC00000U}, {.input = 0x25549353U, .expected = 0xC210EB0BU},
		{.input = 0xC8888096U, .expected = 0x7FC00000U}, {.input = 0xAA3F3EFDU, .expected = 0x7FC00000U}, {.input = 0x27F2F438U, .expected = 0xC2028559U},
		{.input = 0x400BAA37U, .expected = 0x3F47C5DDU}, {.input = 0xF6B7822AU, .expected = 0x7FC00000U}, {.input = 0x96374B81U, .expected = 0x7FC00000U},
		{.input = 0xA2EC2EECU, .expected = 0x7FC00000U}, {.input = 0x322B5D5BU, .expected = 0xC19362BCU}, {.input = 0x50B7F2FEU, .expected = 0x41BF6FE4U},
		{.input = 0x65657E45U, .expected = 0x4252478FU}, {.input = 0x12A2DAE0U, .expected = 0xC27891D6U}, {.input = 0x314950BFU, .expected = 0xC19D2FFAU},
		{.input = 0xF17B2712U, .expected = 0x7FC00000U}, {.input = 0x62031B49U, .expected = 0x423F6790U}, {.input = 0x1D976C14U, .expected = 0xC23BDD26U},
		{.input = 0xA0236863U, .expected = 0x7FC00000U}
	}};

	/* Zeros, subnormals, infinities, NaN, negative numbers, powers of two (exact), near 1, √2, random bits. */
	constexpr std::array< UnaryGolden, 102 > Logarithm2Golden{{
		{.input = 0x00000000U, .expected = 0xFF800000U}, {.input = 0x80000000U, .expected = 0xFF800000U}, {.input = 0x00000001U, .expected = 0xC3150000U},
		{.input = 0x80000001U, .expected = 0x7FC00000U}, {.input = 0x007FFFFFU, .expected = 0xC2FC0000U}, {.input = 0x807FFFFFU, .expected = 0x7FC00000U},
		{.input = 0x00800000U, .expected = 0xC2FC0000U}, {.input = 0x80800000U, .expected = 0x7FC00000U}, {.input = 0x7F7FFFFFU, .expected = 0x43000000U},
		{.input = 0xFF7FFFFFU, .expected = 0x7FC00000U}, {.input = 0x7F800000U, .expected = 0x7F800000U}, {.input = 0xFF800000U, .expected = 0x7FC00000U},
		{.input = 0x7FC00000U, .expected = 0x7FC00000U}, {.input = 0xFFC00000U, .expected = 0x7FC00000U}, {.input = 0x3F7FFFFFU, .expected = 0xB3B8AA3CU},
		{.input = 0xBF7FFFFFU, .expected = 0x7FC00000U}, {.input = 0x3F800000U, .expected = 0x00000000U}, {.input = 0xBF800000U, .expected = 0x7FC00000U},
		{.input = 0x3F800001U, .expected = 0x3438AA3AU}, {.input = 0xBF800001U, .expected = 0x7FC00000U}, {.input = 0x40000000U, .expected = 0x3F800000U},
		{.input = 0xC0000000U, .expected = 0x7FC00000U}, {.input = 0x3F000000U, .expected = 0xBF800000U}, {.input = 0xBF000000U, .expected = 0x7FC00000U},
		{.input = 0x3EFFFFFFU, .expected = 0xBF800001U}, {.input = 0xBEFFFFFFU, .expected = 0x7FC00000U}, {.input = 0x3F000001U, .expected = 0xBF7FFFFDU},
		{.input = 0xBF000001U, .expected = 0x7FC00000U}, {.input = 0x3F7FC000U, .expected = 0xBAB8C154U}, {.input = 0xBF7FC000U, .expected = 0x7FC00000U},
		{.input = 0x3F804000U, .expected = 0x3B387C20U}, {.input = 0xBF804000U, .expected = 0x7FC00000U}, {.input = 0x40800000U, .expected = 0x40000000U},
		{.input = 0xC0800000U, .expected = 0x7FC00000U}, {.input = 0x00400000U, .expected = 0xC2FE0000U}, {.input = 0x80400000U, .expected = 0x7FC00000U},
		{.input = 0x00000002U, .expected = 0xC3140000U}, {.input = 0x80000002U, .expected = 0x7FC00000U}, {.input = 0x41200000U, .expected = 0x40549A78U},
		{.input = 0xC1200000U, .expected = 0x7FC00000U}, {.input = 0x3EAAAAABU, .expected = 0xBFCAE00DU}, {.input = 0xBEAAAAABU, .expected = 0x7FC00000U},
		{.input = 0x7E800000U, .expected = 0x42FC0000U}, {.input = 0xFE800000U, .expected = 0x7FC00000U}, {.input = 0x3F3504F3U, .expected = 0xBF000000U},
		{.input = 0xBF3504F3U, .expected = 0x7FC00000U}, {.input = 0x3FB504F3U, .expected = 0x3EFFFFFFU}, {.input = 0xBFB504F3U, .expected = 0x7FC00000U},
		{.input = 0x94FDB266U, .expected = 0x7FC00000U}, {.input = 0x735BA68DU, .expected = 0x42CF8EE2U}, {.input = 0xB7B79688U, .expected = 0x7FC00000U},
		{.input = 0x0503C847U, .expected = 0xC2E9EA7DU}, {.input = 0x23DB68FAU, .expected = 0xC25CE3DBU}, {.input = 0xFC50E411U, .expected = 0x7FC00000U},
		{.input = 0xE1924E3CU, .expected = 0x7FC00000U}, {.input = 0xE664D46BU, .expected = 0x7FC00000U}, {.input = 0x5EA35ECEU, .expected = 0x42796873U},
		{.input = 0x5A1ED7D5U, .expected = 0x42553EEFU}, {.input = 0xC8CBC730U, .expected = 0x7FC00000U}, {.input = 0x375530CFU, .expected = 0xC1821CACU},
		{.input = 0xBFEBE7E2U, .expected = 0x7FC00000U}, {.input = 0x705FC5D9U, .expected = 0x42C39C9EU}, {.input = 0x0AD17564U, .expected = 0xC2D29437U},
		{.input = 0x701BC173U, .expected = 0x42C290F8U}, {.input = 0xD5A69836U, .expected = 0x7FC00000U}, {.input = 0x6250321DU, .expected = 0x428B6752U},
		{.input = 0x7ACE0CD8U, .expected = 0x42ED5FABU}, {.input = 0x931BAA57U, .expected = 0x7FC00000U}, {.input = 0x12B443CAU, .expected = 0xC2B30316U},
		{.input = 0x8852E0A1U, .expected = 0x7FC00000U}, {.input = 0x62DD818CU, .expected = 0x428D9518U}, {.input = 0x6C784F7BU, .expected = 0x42B3E979U},
		{.input = 0xFAB8FE9EU, .expected = 0x7FC00000U}, {.input = 0x7834D565U, .expected = 0x42E2FF3EU}, {.input = 0x25810780U, .expected = 0xC24FF42BU},
		{.input = 0x4E7954DFU, .expected = 0x41EFB204U}, {.input = 0xF0B01CB2U, .expected = 0x7FC00000U}, {.input = 0x50315469U, .expected = 0x4205E194U},
		{.input = 0x20D312B4U, .expected = 0xC2751D15U}, {.input = 0x132E9E83U, .expected = 0xC2B11A97U}, {.input = 0x97C03206U, .expected = 0x7FC00000U},
		{.input = 0x2C35E1ADU, .expected = 0xC219F8FBU}, {.input = 0x9FFB5728U, .expected = 0x7FC00000U}, {.input = 0x9A545067U, .expected = 0x7FC00000U},
		{.input = 0x77CF129AU, .expected = 0x42E16353U}, {.input = 0x0B664131U, .expected = 0xC2D04E4BU}, {.input = 0xF0E2C8DCU, .expected = 0x7FC00000U},
		{.input = 0x0576CE8BU, .expected = 0xC2E81B04U}, {.input = 0x49D5D26EU, .expected = 0x41A5EC11U}, {.input = 0x016076F5U, .expected = 0xC2F8611BU},
		{.input = 0x6BA79BD0U, .expected = 0x42B0C725U}, {.input = 0xFD56BCEFU, .expected = 0x7FC00000U}, {.input = 0x04F4C582U, .expected = 0xC2EA2121U},
		{.input = 0xE440C6F9U, .expected = 0x7FC00000U}, {.input = 0x32D14404U, .expected = 0xC1CA5393U}, {.input = 0x0D0CFF93U, .expected = 0xC2C9B88FU},
		{.input = 0xEEC77FD6U, .expected = 0x7FC00000U}, {.input = 0x9F65B53DU, .expected = 0x7FC00000U}, {.input = 0x20C47578U, .expected = 0xC2758715U},
		{.input = 0xA5EEBA77U, .expected = 0x7FC00000U}, {.input = 0xFD78D56AU, .expected = 0x7FC00000U}, {.input = 0x17F405C1U, .expected = 0xC29E2365U}
	}};

	/* Zeros, subnormals, infinities, NaN, negative numbers, every power of ten that is a float (exact) and neighbours,
	 * random bits. */
	constexpr std::array< UnaryGolden, 112 > Logarithm10Golden{{
		{.input = 0x00000000U, .expected = 0xFF800000U}, {.input = 0x80000000U, .expected = 0xFF800000U}, {.input = 0x00000001U, .expected = 0xC23369F4U},
		{.input = 0x80000001U, .expected = 0x7FC00000U}, {.input = 0x007FFFFFU, .expected = 0xC217B818U}, {.input = 0x807FFFFFU, .expected = 0x7FC00000U},
		{.input = 0x00800000U, .expected = 0xC217B818U}, {.input = 0x80800000U, .expected = 0x7FC00000U}, {.input = 0x7F7FFFFFU, .expected = 0x421A209BU},
		{.input = 0xFF7FFFFFU, .expected = 0x7FC00000U}, {.input = 0x7F800000U, .expected = 0x7F800000U}, {.input = 0xFF800000U, .expected = 0x7FC00000U},
		{.input = 0x7FC00000U, .expected = 0x7FC00000U}, {.input = 0xFFC00000U, .expected = 0x7FC00000U}, {.input = 0x3F7FFFFFU, .expected = 0xB2DE5BD9U},
		{.input = 0xBF7FFFFFU, .expected = 0x7FC00000U}, {.input = 0x3F800000U, .expected = 0x00000000U}, {.input = 0xBF800000U, .expected = 0x7FC00000U},
		{.input = 0x3F800001U, .expected = 0x335E5BD8U}, {.input = 0xBF800001U, .expected = 0x7FC00000U}, {.input = 0x40000000U, .expected = 0x3E9A209BU},
		{.input = 0xC0000000U, .expected = 0x7FC00000U}, {.input = 0x3F000000U, .expected = 0xBE9A209BU}, {.input = 0xBF000000U, .expected = 0x7FC00000U},
		{.input = 0x3EFFFFFFU, .expected = 0xBE9A209BU}, {.input = 0xBEFFFFFFU, .expected = 0x7FC00000U}, {.input = 0x3F000001U, .expected = 0xBE9A2099U},
		{.input = 0xBF000001U, .expected = 0x7FC00000U}, {.input = 0x41200000U, .expected = 0x3F800000U}, {.input = 0xC1200000U, .expected = 0x7FC00000U},
		{.input = 0x42C80000U, .expected = 0x40000000U}, {.input = 0xC2C80000U, .expected = 0x7FC00000U}, {.input = 0x447A0000U, .expected = 0x40400000U},
		{.input = 0xC47A0000U, .expected = 0x7FC00000U}, {.input = 0x461C4000U, .expected = 0x40800000U}, {.input = 0xC61C4000U, .expected = 0x7FC00000U},
		{.input = 0x47C35000U, .expected = 0x40A00000U}, {.input = 0xC7C35000U, .expected = 0x7FC00000U}, {.input = 0x49742400U, .expected = 0x40C00000U},
		{.input = 0xC9742400U, .expected = 0x7FC00000U}, {.input = 0x4B189680U, .expected = 0x40E00000U}, {.input = 0xCB189680U, .expected = 0x7FC00000U},
		{.input = 0x4CBEBC20U, .expected = 0x41000000U}, {.input = 0xCCBEBC20U, .expected = 0x7FC00000U}, {.input = 0x4E6E6B28U, .expected = 0x41100000U},
		{.input = 0xCE6E6B28U, .expected = 0x7FC00000U}, {.input = 0x501502F9U, .expected = 0x41200000U}, {.input = 0xD01502F9U, .expected = 0x7FC00000U},
		{.input = 0x411FFFFFU, .expected = 0x3F7FFFFFU}, {.input = 0xC11FFFFFU, .expected = 0x7FC00000U}, {.input = 0x41200001U, .expected = 0x3F800000U},
		{.input = 0xC1200001U, .expected = 0x7FC00000U}, {.input = 0x3DCCCCCDU, .expected = 0xBF800000U}, {.input = 0xBDCCCCCDU, .expected = 0x7FC00000U},
		{.input = 0x00400000U, .expected = 0xC218EC59U}, {.input = 0x80400000U, .expected = 0x7FC00000U}, {.input = 0x00000002U, .expected = 0xC23235B3U},
		{.input = 0x80000002U, .expected = 0x7FC00000U}, {.input = 0x22F7242CU, .expected = 0xC189645CU}, {.input = 0x1031519BU, .expected = 0xC1E3A683U},
		{.input = 0xA696DA3EU, .expected = 0x7FC00000U}, {.input = 0xF61ABC85U, .expected = 0x7FC00000U}, {.input = 0x0AE48420U, .expected = 0xC1FD4281U},
		{.input = 0xE74E68FFU, .expected = 0x7FC00000U}, {.input = 0x05A6E252U, .expected = 0xC20B3794U}, {.input = 0x74171D89U, .expected = 0x41FD7126U},
		{.input = 0x08C10954U, .expected = 0xC203BD4FU}, {.input = 0xE627E4A3U, .expected = 0x7FC00000U}, {.input = 0xBDF981A6U, .expected = 0x7FC00000U},
		{.input = 0xF778ACCDU, .expected = 0x7FC00000U}, {.input = 0x6AEE67C8U, .expected = 0x41D144FDU}, {.input = 0x356BE887U, .expected = 0xC0C1CB8BU},
		{.input = 0x3CBE8C3AU, .expected = 0xBFD112CCU}, {.input = 0x88252E51U, .expected = 0x7FC00000U}, {.input = 0x4AAF937CU, .expected = 0x40D8513AU},
		{.input = 0xC738D8ABU, .expected = 0x7FC00000U}, {.input = 0xCAD9160EU, .expected = 0x7FC00000U}, {.input = 0xD61CA615U, .expected = 0x7FC00000U},
		{.input = 0x629CC070U, .expected = 0x41A947E4U}, {.input = 0x3201590FU, .expected = 0xC101F8E0U}, {.input = 0xAEF37322U, .expected = 0x7FC00000U},
		{.input = 0x707D5819U, .expected = 0x41EBF8A6U}, {.input = 0xBFD762A4U, .expected = 0x7FC00000U}, {.input = 0xA1304DB3U, .expected = 0x7FC00000U},
		{.input = 0xF4D33776U, .expected = 0x7FC00000U}, {.input = 0x9D47C85DU, .expected = 0x7FC00000U}, {.input = 0xB8FE2E18U, .expected = 0x7FC00000U},
		{.input = 0x9E0CDA97U, .expected = 0x7FC00000U}, {.input = 0xE9ED370AU, .expected = 0x7FC00000U}, {.input = 0x4E62BAE1U, .expected = 0x410FA694U},
		{.input = 0x9DE116CCU, .expected = 0x7FC00000U}, {.input = 0x065E63BBU, .expected = 0xC20983A1U}, {.input = 0xA4B985DEU, .expected = 0x7FC00000U},
		{.input = 0x785F33A5U, .expected = 0x42090811U}, {.input = 0x98F550C0U, .expected = 0x7FC00000U}, {.input = 0x30508D1FU, .expected = 0xC111EB39U},
		{.input = 0xB7C777F2U, .expected = 0x7FC00000U}, {.input = 0x957C76A9U, .expected = 0x7FC00000U}, {.input = 0xE7894FF4U, .expected = 0x7FC00000U},
		{.input = 0x07173AC3U, .expected = 0xC207C69EU}, {.input = 0xCE91A146U, .expected = 0x7FC00000U}, {.input = 0xE46C07EDU, .expected = 0x7FC00000U},
		{.input = 0x90B8C868U, .expected = 0x7FC00000U}, {.input = 0x225290A7U, .expected = 0xC18C5B54U}, {.input = 0x2091D5DAU, .expected = 0xC194DB8FU},
		{.input = 0xD755AB71U, .expected = 0x7FC00000U}, {.input = 0x5FA0AE1CU, .expected = 0x419AEAD9U}, {.input = 0x1832F2CBU, .expected = 0xC1BD1639U},
		{.input = 0x991529AEU, .expected = 0x7FC00000U}, {.input = 0x831B6535U, .expected = 0x7FC00000U}, {.input = 0xB1533510U, .expected = 0x7FC00000U},
		{.input = 0x935D052FU, .expected = 0x7FC00000U}
	}};

	/* Zeros, subnormals, infinities, NaN, the tiny paths (2^-26, 2^-13), the saturation (0x1.205966p+3), random bits. */
	constexpr std::array< UnaryGolden, 90 > HyperbolicTangentGolden{{
		{.input = 0x00000000U, .expected = 0x00000000U}, {.input = 0x80000000U, .expected = 0x80000000U}, {.input = 0x00000001U, .expected = 0x00000001U},
		{.input = 0x80000001U, .expected = 0x80000001U}, {.input = 0x007FFFFFU, .expected = 0x007FFFFFU}, {.input = 0x807FFFFFU, .expected = 0x807FFFFFU},
		{.input = 0x00800000U, .expected = 0x00800000U}, {.input = 0x80800000U, .expected = 0x80800000U}, {.input = 0x7F7FFFFFU, .expected = 0x3F800000U},
		{.input = 0xFF7FFFFFU, .expected = 0xBF800000U}, {.input = 0x7F800000U, .expected = 0x3F800000U}, {.input = 0xFF800000U, .expected = 0xBF800000U},
		{.input = 0x7FC00000U, .expected = 0x7FC00000U}, {.input = 0xFFC00000U, .expected = 0x7FC00000U}, {.input = 0x3F7FFFFFU, .expected = 0x3F42F7D5U},
		{.input = 0xBF7FFFFFU, .expected = 0xBF42F7D5U}, {.input = 0x3F800000U, .expected = 0x3F42F7D6U}, {.input = 0xBF800000U, .expected = 0xBF42F7D6U},
		{.input = 0x3F800001U, .expected = 0x3F42F7D6U}, {.input = 0xBF800001U, .expected = 0xBF42F7D6U}, {.input = 0x40000000U, .expected = 0x3F76CA83U},
		{.input = 0xC0000000U, .expected = 0xBF76CA83U}, {.input = 0x3F000000U, .expected = 0x3EEC9A9FU}, {.input = 0xBF000000U, .expected = 0xBEEC9A9FU},
		{.input = 0x3EFFFFFFU, .expected = 0x3EEC9A9EU}, {.input = 0xBEFFFFFFU, .expected = 0xBEEC9A9EU}, {.input = 0x3F000001U, .expected = 0x3EEC9AA0U},
		{.input = 0xBF000001U, .expected = 0xBEEC9AA0U}, {.input = 0x32800000U, .expected = 0x32800000U}, {.input = 0xB2800000U, .expected = 0xB2800000U},
		{.input = 0x327FFFFFU, .expected = 0x327FFFFFU}, {.input = 0xB27FFFFFU, .expected = 0xB27FFFFFU}, {.input = 0x39800000U, .expected = 0x39800000U},
		{.input = 0xB9800000U, .expected = 0xB9800000U}, {.input = 0x397FFFFFU, .expected = 0x397FFFFFU}, {.input = 0xB97FFFFFU, .expected = 0xB97FFFFFU},
		{.input = 0x41102CB3U, .expected = 0x3F7FFFFFU}, {.input = 0xC1102CB3U, .expected = 0xBF7FFFFFU}, {.input = 0x41102CB4U, .expected = 0x3F800000U},
		{.input = 0xC1102CB4U, .expected = 0xBF800000U}, {.input = 0x40800000U, .expected = 0x3F7FD40CU}, {.input = 0xC0800000U, .expected = 0xBF7FD40CU},
		{.input = 0x3E800000U, .expected = 0x3E7ACBF5U}, {.input = 0xBE800000U, .expected = 0xBE7ACBF5U}, {.input = 0x3E4FF0C2U, .expected = 0x3E4D20EDU},
		{.input = 0x3BDD7939U, .expected = 0x3BDD785CU}, {.input = 0xBD0BD144U, .expected = 0xBD0BC35FU}, {.input = 0x3C8DABD3U, .expected = 0x3C8DA836U},
		{.input = 0xBC31BF16U, .expected = 0xBC31BD4DU}, {.input = 0x3FBE6B7DU, .expected = 0x3F6723F5U}, {.input = 0xBD2336B8U, .expected = 0xBD23209EU},
		{.input = 0x3EFE0AB7U, .expected = 0x3EEB0FB0U}, {.input = 0x407968AAU, .expected = 0x3F7FC9FFU}, {.input = 0x3FE70001U, .expected = 0x3F72818DU},
		{.input = 0x3F43596CU, .expected = 0x3F249467U}, {.input = 0x3C8785DBU, .expected = 0x3C8782B1U}, {.input = 0xBC09017EU, .expected = 0xBC0900ADU},
		{.input = 0x3FCA3AC5U, .expected = 0x3F6B28A9U}, {.input = 0x3D5B6D60U, .expected = 0x3D5B37B3U}, {.input = 0xBE87C13FU, .expected = 0xBE84A91AU},
		{.input = 0xBE79DD92U, .expected = 0xBE750594U}, {.input = 0xBFA95FC9U, .expected = 0xBF5E1A23U}, {.input = 0x3F53E694U, .expected = 0x3F2DE3ECU},
		{.input = 0x3C84A0E3U, .expected = 0x3C849DECU}, {.input = 0xBE7090E6U, .expected = 0xBE6C3C63U}, {.input = 0xBDD7F30DU, .expected = 0xBDD72712U},
		{.input = 0xBD027908U, .expected = 0xBD026DBDU}, {.input = 0x3E9048C7U, .expected = 0x3E8C951AU}, {.input = 0x3E30EF7AU, .expected = 0x3E2F3204U},
		{.input = 0x3DBFB891U, .expected = 0x3DBF29B2U}, {.input = 0x3F5E18BCU, .expected = 0x3F333C09U}, {.input = 0xC0ED1CEBU, .expected = 0xBF7FFFF4U},
		{.input = 0x3E720D4EU, .expected = 0x3E6DA46DU}, {.input = 0xBFA4B455U, .expected = 0xBF5BB7D6U}, {.input = 0x3B72F9B0U, .expected = 0x3B72F967U},
		{.input = 0xBEF1C14FU, .expected = 0xBEE14218U}, {.input = 0x40723E62U, .expected = 0x3F7FBC73U}, {.input = 0x3FA92A59U, .expected = 0x3F5DFFACU},
		{.input = 0x3D168FE4U, .expected = 0x3D167E8AU}, {.input = 0x3CAD19F3U, .expected = 0x3CAD135BU}, {.input = 0x3C4B16B6U, .expected = 0x3C4B140CU},
		{.input = 0x3B919E9DU, .expected = 0x3B919E5EU}, {.input = 0x3F5B8F58U, .expected = 0x3F31EEABU}, {.input = 0x40CA4AD7U, .expected = 0x3F7FFF94U},
		{.input = 0xC6856A4AU, .expected = 0xBF800000U}, {.input = 0xDAC8D521U, .expected = 0xBF800000U}, {.input = 0x2DC5EC0CU, .expected = 0x2DC5EC0CU},
		{.input = 0x78B4B7FBU, .expected = 0x3F800000U}, {.input = 0x566D4D1EU, .expected = 0x3F800000U}, {.input = 0xB4A3D1E5U, .expected = 0xB4A3D1E5U}
	}};

	/* Every pair of fourteen special values (zeros, ±1, ±∞, NaN, ±2, 0.5, ±3, 1/3, the smallest subnormal), the sRGB
	 * exponents 2.4 and 1/2.4, exact and midpoint cases, the first forty hard cases of powf.wc (CORE-MATH), random pairs. */
	constexpr std::array< BaseExponentGolden, 294 > PowerGolden{{
		{.base = 0x00000000U, .exponent = 0x00000000U, .expected = 0x3F800000U}, {.base = 0x00000000U, .exponent = 0x80000000U, .expected = 0x3F800000U},
		{.base = 0x00000000U, .exponent = 0x3F800000U, .expected = 0x00000000U}, {.base = 0x00000000U, .exponent = 0xBF800000U, .expected = 0x7F800000U},
		{.base = 0x00000000U, .exponent = 0x7F800000U, .expected = 0x00000000U}, {.base = 0x00000000U, .exponent = 0xFF800000U, .expected = 0x7F800000U},
		{.base = 0x00000000U, .exponent = 0x7FC00000U, .expected = 0x7FC00000U}, {.base = 0x00000000U, .exponent = 0x40000000U, .expected = 0x00000000U},
		{.base = 0x00000000U, .exponent = 0xC0000000U, .expected = 0x7F800000U}, {.base = 0x00000000U, .exponent = 0x3F000000U, .expected = 0x00000000U},
		{.base = 0x00000000U, .exponent = 0x40400000U, .expected = 0x00000000U}, {.base = 0x00000000U, .exponent = 0xC0400000U, .expected = 0x7F800000U},
		{.base = 0x00000000U, .exponent = 0x3EAAAAABU, .expected = 0x00000000U}, {.base = 0x00000000U, .exponent = 0x00000001U, .expected = 0x00000000U},
		{.base = 0x80000000U, .exponent = 0x00000000U, .expected = 0x3F800000U}, {.base = 0x80000000U, .exponent = 0x80000000U, .expected = 0x3F800000U},
		{.base = 0x80000000U, .exponent = 0x3F800000U, .expected = 0x80000000U}, {.base = 0x80000000U, .exponent = 0xBF800000U, .expected = 0xFF800000U},
		{.base = 0x80000000U, .exponent = 0x7F800000U, .expected = 0x00000000U}, {.base = 0x80000000U, .exponent = 0xFF800000U, .expected = 0x7F800000U},
		{.base = 0x80000000U, .exponent = 0x7FC00000U, .expected = 0x7FC00000U}, {.base = 0x80000000U, .exponent = 0x40000000U, .expected = 0x00000000U},
		{.base = 0x80000000U, .exponent = 0xC0000000U, .expected = 0x7F800000U}, {.base = 0x80000000U, .exponent = 0x3F000000U, .expected = 0x00000000U},
		{.base = 0x80000000U, .exponent = 0x40400000U, .expected = 0x80000000U}, {.base = 0x80000000U, .exponent = 0xC0400000U, .expected = 0xFF800000U},
		{.base = 0x80000000U, .exponent = 0x3EAAAAABU, .expected = 0x00000000U}, {.base = 0x80000000U, .exponent = 0x00000001U, .expected = 0x00000000U},
		{.base = 0x3F800000U, .exponent = 0x00000000U, .expected = 0x3F800000U}, {.base = 0x3F800000U, .exponent = 0x80000000U, .expected = 0x3F800000U},
		{.base = 0x3F800000U, .exponent = 0x3F800000U, .expected = 0x3F800000U}, {.base = 0x3F800000U, .exponent = 0xBF800000U, .expected = 0x3F800000U},
		{.base = 0x3F800000U, .exponent = 0x7F800000U, .expected = 0x3F800000U}, {.base = 0x3F800000U, .exponent = 0xFF800000U, .expected = 0x3F800000U},
		{.base = 0x3F800000U, .exponent = 0x7FC00000U, .expected = 0x3F800000U}, {.base = 0x3F800000U, .exponent = 0x40000000U, .expected = 0x3F800000U},
		{.base = 0x3F800000U, .exponent = 0xC0000000U, .expected = 0x3F800000U}, {.base = 0x3F800000U, .exponent = 0x3F000000U, .expected = 0x3F800000U},
		{.base = 0x3F800000U, .exponent = 0x40400000U, .expected = 0x3F800000U}, {.base = 0x3F800000U, .exponent = 0xC0400000U, .expected = 0x3F800000U},
		{.base = 0x3F800000U, .exponent = 0x3EAAAAABU, .expected = 0x3F800000U}, {.base = 0x3F800000U, .exponent = 0x00000001U, .expected = 0x3F800000U},
		{.base = 0xBF800000U, .exponent = 0x00000000U, .expected = 0x3F800000U}, {.base = 0xBF800000U, .exponent = 0x80000000U, .expected = 0x3F800000U},
		{.base = 0xBF800000U, .exponent = 0x3F800000U, .expected = 0xBF800000U}, {.base = 0xBF800000U, .exponent = 0xBF800000U, .expected = 0xBF800000U},
		{.base = 0xBF800000U, .exponent = 0x7F800000U, .expected = 0x3F800000U}, {.base = 0xBF800000U, .exponent = 0xFF800000U, .expected = 0x3F800000U},
		{.base = 0xBF800000U, .exponent = 0x7FC00000U, .expected = 0x7FC00000U}, {.base = 0xBF800000U, .exponent = 0x40000000U, .expected = 0x3F800000U},
		{.base = 0xBF800000U, .exponent = 0xC0000000U, .expected = 0x3F800000U}, {.base = 0xBF800000U, .exponent = 0x3F000000U, .expected = 0x7FC00000U},
		{.base = 0xBF800000U, .exponent = 0x40400000U, .expected = 0xBF800000U}, {.base = 0xBF800000U, .exponent = 0xC0400000U, .expected = 0xBF800000U},
		{.base = 0xBF800000U, .exponent = 0x3EAAAAABU, .expected = 0x7FC00000U}, {.base = 0xBF800000U, .exponent = 0x00000001U, .expected = 0x7FC00000U},
		{.base = 0x7F800000U, .exponent = 0x00000000U, .expected = 0x3F800000U}, {.base = 0x7F800000U, .exponent = 0x80000000U, .expected = 0x3F800000U},
		{.base = 0x7F800000U, .exponent = 0x3F800000U, .expected = 0x7F800000U}, {.base = 0x7F800000U, .exponent = 0xBF800000U, .expected = 0x00000000U},
		{.base = 0x7F800000U, .exponent = 0x7F800000U, .expected = 0x7F800000U}, {.base = 0x7F800000U, .exponent = 0xFF800000U, .expected = 0x00000000U},
		{.base = 0x7F800000U, .exponent = 0x7FC00000U, .expected = 0x7FC00000U}, {.base = 0x7F800000U, .exponent = 0x40000000U, .expected = 0x7F800000U},
		{.base = 0x7F800000U, .exponent = 0xC0000000U, .expected = 0x00000000U}, {.base = 0x7F800000U, .exponent = 0x3F000000U, .expected = 0x7F800000U},
		{.base = 0x7F800000U, .exponent = 0x40400000U, .expected = 0x7F800000U}, {.base = 0x7F800000U, .exponent = 0xC0400000U, .expected = 0x00000000U},
		{.base = 0x7F800000U, .exponent = 0x3EAAAAABU, .expected = 0x7F800000U}, {.base = 0x7F800000U, .exponent = 0x00000001U, .expected = 0x7F800000U},
		{.base = 0xFF800000U, .exponent = 0x00000000U, .expected = 0x3F800000U}, {.base = 0xFF800000U, .exponent = 0x80000000U, .expected = 0x3F800000U},
		{.base = 0xFF800000U, .exponent = 0x3F800000U, .expected = 0xFF800000U}, {.base = 0xFF800000U, .exponent = 0xBF800000U, .expected = 0x80000000U},
		{.base = 0xFF800000U, .exponent = 0x7F800000U, .expected = 0x7F800000U}, {.base = 0xFF800000U, .exponent = 0xFF800000U, .expected = 0x00000000U},
		{.base = 0xFF800000U, .exponent = 0x7FC00000U, .expected = 0x7FC00000U}, {.base = 0xFF800000U, .exponent = 0x40000000U, .expected = 0x7F800000U},
		{.base = 0xFF800000U, .exponent = 0xC0000000U, .expected = 0x00000000U}, {.base = 0xFF800000U, .exponent = 0x3F000000U, .expected = 0x7F800000U},
		{.base = 0xFF800000U, .exponent = 0x40400000U, .expected = 0xFF800000U}, {.base = 0xFF800000U, .exponent = 0xC0400000U, .expected = 0x80000000U},
		{.base = 0xFF800000U, .exponent = 0x3EAAAAABU, .expected = 0x7F800000U}, {.base = 0xFF800000U, .exponent = 0x00000001U, .expected = 0x7F800000U},
		{.base = 0x7FC00000U, .exponent = 0x00000000U, .expected = 0x3F800000U}, {.base = 0x7FC00000U, .exponent = 0x80000000U, .expected = 0x3F800000U},
		{.base = 0x7FC00000U, .exponent = 0x3F800000U, .expected = 0x7FC00000U}, {.base = 0x7FC00000U, .exponent = 0xBF800000U, .expected = 0x7FC00000U},
		{.base = 0x7FC00000U, .exponent = 0x7F800000U, .expected = 0x7FC00000U}, {.base = 0x7FC00000U, .exponent = 0xFF800000U, .expected = 0x7FC00000U},
		{.base = 0x7FC00000U, .exponent = 0x7FC00000U, .expected = 0x7FC00000U}, {.base = 0x7FC00000U, .exponent = 0x40000000U, .expected = 0x7FC00000U},
		{.base = 0x7FC00000U, .exponent = 0xC0000000U, .expected = 0x7FC00000U}, {.base = 0x7FC00000U, .exponent = 0x3F000000U, .expected = 0x7FC00000U},
		{.base = 0x7FC00000U, .exponent = 0x40400000U, .expected = 0x7FC00000U}, {.base = 0x7FC00000U, .exponent = 0xC0400000U, .expected = 0x7FC00000U},
		{.base = 0x7FC00000U, .exponent = 0x3EAAAAABU, .expected = 0x7FC00000U}, {.base = 0x7FC00000U, .exponent = 0x00000001U, .expected = 0x7FC00000U},
		{.base = 0x40000000U, .exponent = 0x00000000U, .expected = 0x3F800000U}, {.base = 0x40000000U, .exponent = 0x80000000U, .expected = 0x3F800000U},
		{.base = 0x40000000U, .exponent = 0x3F800000U, .expected = 0x40000000U}, {.base = 0x40000000U, .exponent = 0xBF800000U, .expected = 0x3F000000U},
		{.base = 0x40000000U, .exponent = 0x7F800000U, .expected = 0x7F800000U}, {.base = 0x40000000U, .exponent = 0xFF800000U, .expected = 0x00000000U},
		{.base = 0x40000000U, .exponent = 0x7FC00000U, .expected = 0x7FC00000U}, {.base = 0x40000000U, .exponent = 0x40000000U, .expected = 0x40800000U},
		{.base = 0x40000000U, .exponent = 0xC0000000U, .expected = 0x3E800000U}, {.base = 0x40000000U, .exponent = 0x3F000000U, .expected = 0x3FB504F3U},
		{.base = 0x40000000U, .exponent = 0x40400000U, .expected = 0x41000000U}, {.base = 0x40000000U, .exponent = 0xC0400000U, .expected = 0x3E000000U},
		{.base = 0x40000000U, .exponent = 0x3EAAAAABU, .expected = 0x3FA14518U}, {.base = 0x40000000U, .exponent = 0x00000001U, .expected = 0x3F800000U},
		{.base = 0xC0000000U, .exponent = 0x00000000U, .expected = 0x3F800000U}, {.base = 0xC0000000U, .exponent = 0x80000000U, .expected = 0x3F800000U},
		{.base = 0xC0000000U, .exponent = 0x3F800000U, .expected = 0xC0000000U}, {.base = 0xC0000000U, .exponent = 0xBF800000U, .expected = 0xBF000000U},
		{.base = 0xC0000000U, .exponent = 0x7F800000U, .expected = 0x7F800000U}, {.base = 0xC0000000U, .exponent = 0xFF800000U, .expected = 0x00000000U},
		{.base = 0xC0000000U, .exponent = 0x7FC00000U, .expected = 0x7FC00000U}, {.base = 0xC0000000U, .exponent = 0x40000000U, .expected = 0x40800000U},
		{.base = 0xC0000000U, .exponent = 0xC0000000U, .expected = 0x3E800000U}, {.base = 0xC0000000U, .exponent = 0x3F000000U, .expected = 0x7FC00000U},
		{.base = 0xC0000000U, .exponent = 0x40400000U, .expected = 0xC1000000U}, {.base = 0xC0000000U, .exponent = 0xC0400000U, .expected = 0xBE000000U},
		{.base = 0xC0000000U, .exponent = 0x3EAAAAABU, .expected = 0x7FC00000U}, {.base = 0xC0000000U, .exponent = 0x00000001U, .expected = 0x7FC00000U},
		{.base = 0x3F000000U, .exponent = 0x00000000U, .expected = 0x3F800000U}, {.base = 0x3F000000U, .exponent = 0x80000000U, .expected = 0x3F800000U},
		{.base = 0x3F000000U, .exponent = 0x3F800000U, .expected = 0x3F000000U}, {.base = 0x3F000000U, .exponent = 0xBF800000U, .expected = 0x40000000U},
		{.base = 0x3F000000U, .exponent = 0x7F800000U, .expected = 0x00000000U}, {.base = 0x3F000000U, .exponent = 0xFF800000U, .expected = 0x7F800000U},
		{.base = 0x3F000000U, .exponent = 0x7FC00000U, .expected = 0x7FC00000U}, {.base = 0x3F000000U, .exponent = 0x40000000U, .expected = 0x3E800000U},
		{.base = 0x3F000000U, .exponent = 0xC0000000U, .expected = 0x40800000U}, {.base = 0x3F000000U, .exponent = 0x3F000000U, .expected = 0x3F3504F3U},
		{.base = 0x3F000000U, .exponent = 0x40400000U, .expected = 0x3E000000U}, {.base = 0x3F000000U, .exponent = 0xC0400000U, .expected = 0x41000000U},
		{.base = 0x3F000000U, .exponent = 0x3EAAAAABU, .expected = 0x3F4B2FF5U}, {.base = 0x3F000000U, .exponent = 0x00000001U, .expected = 0x3F800000U},
		{.base = 0x40400000U, .exponent = 0x00000000U, .expected = 0x3F800000U}, {.base = 0x40400000U, .exponent = 0x80000000U, .expected = 0x3F800000U},
		{.base = 0x40400000U, .exponent = 0x3F800000U, .expected = 0x40400000U}, {.base = 0x40400000U, .exponent = 0xBF800000U, .expected = 0x3EAAAAABU},
		{.base = 0x40400000U, .exponent = 0x7F800000U, .expected = 0x7F800000U}, {.base = 0x40400000U, .exponent = 0xFF800000U, .expected = 0x00000000U},
		{.base = 0x40400000U, .exponent = 0x7FC00000U, .expected = 0x7FC00000U}, {.base = 0x40400000U, .exponent = 0x40000000U, .expected = 0x41100000U},
		{.base = 0x40400000U, .exponent = 0xC0000000U, .expected = 0x3DE38E39U}, {.base = 0x40400000U, .exponent = 0x3F000000U, .expected = 0x3FDDB3D7U},
		{.base = 0x40400000U, .exponent = 0x40400000U, .expected = 0x41D80000U}, {.base = 0x40400000U, .exponent = 0xC0400000U, .expected = 0x3D17B426U},
		{.base = 0x40400000U, .exponent = 0x3EAAAAABU, .expected = 0x3FB89BA2U}, {.base = 0x40400000U, .exponent = 0x00000001U, .expected = 0x3F800000U},
		{.base = 0xC0400000U, .exponent = 0x00000000U, .expected = 0x3F800000U}, {.base = 0xC0400000U, .exponent = 0x80000000U, .expected = 0x3F800000U},
		{.base = 0xC0400000U, .exponent = 0x3F800000U, .expected = 0xC0400000U}, {.base = 0xC0400000U, .exponent = 0xBF800000U, .expected = 0xBEAAAAABU},
		{.base = 0xC0400000U, .exponent = 0x7F800000U, .expected = 0x7F800000U}, {.base = 0xC0400000U, .exponent = 0xFF800000U, .expected = 0x00000000U},
		{.base = 0xC0400000U, .exponent = 0x7FC00000U, .expected = 0x7FC00000U}, {.base = 0xC0400000U, .exponent = 0x40000000U, .expected = 0x41100000U},
		{.base = 0xC0400000U, .exponent = 0xC0000000U, .expected = 0x3DE38E39U}, {.base = 0xC0400000U, .exponent = 0x3F000000U, .expected = 0x7FC00000U},
		{.base = 0xC0400000U, .exponent = 0x40400000U, .expected = 0xC1D80000U}, {.base = 0xC0400000U, .exponent = 0xC0400000U, .expected = 0xBD17B426U},
		{.base = 0xC0400000U, .exponent = 0x3EAAAAABU, .expected = 0x7FC00000U}, {.base = 0xC0400000U, .exponent = 0x00000001U, .expected = 0x7FC00000U},
		{.base = 0x3EAAAAABU, .exponent = 0x00000000U, .expected = 0x3F800000U}, {.base = 0x3EAAAAABU, .exponent = 0x80000000U, .expected = 0x3F800000U},
		{.base = 0x3EAAAAABU, .exponent = 0x3F800000U, .expected = 0x3EAAAAABU}, {.base = 0x3EAAAAABU, .exponent = 0xBF800000U, .expected = 0x40400000U},
		{.base = 0x3EAAAAABU, .exponent = 0x7F800000U, .expected = 0x00000000U}, {.base = 0x3EAAAAABU, .exponent = 0xFF800000U, .expected = 0x7F800000U},
		{.base = 0x3EAAAAABU, .exponent = 0x7FC00000U, .expected = 0x7FC00000U}, {.base = 0x3EAAAAABU, .exponent = 0x40000000U, .expected = 0x3DE38E3AU},
		{.base = 0x3EAAAAABU, .exponent = 0xC0000000U, .expected = 0x410FFFFFU}, {.base = 0x3EAAAAABU, .exponent = 0x3F000000U, .expected = 0x3F13CD3AU},
		{.base = 0x3EAAAAABU, .exponent = 0x40400000U, .expected = 0x3D17B427U}, {.base = 0x3EAAAAABU, .exponent = 0xC0400000U, .expected = 0x41D7FFFFU},
		{.base = 0x3EAAAAABU, .exponent = 0x3EAAAAABU, .expected = 0x3F318020U}, {.base = 0x3EAAAAABU, .exponent = 0x00000001U, .expected = 0x3F800000U},
		{.base = 0x00000001U, .exponent = 0x00000000U, .expected = 0x3F800000U}, {.base = 0x00000001U, .exponent = 0x80000000U, .expected = 0x3F800000U},
		{.base = 0x00000001U, .exponent = 0x3F800000U, .expected = 0x00000001U}, {.base = 0x00000001U, .exponent = 0xBF800000U, .expected = 0x7F800000U},
		{.base = 0x00000001U, .exponent = 0x7F800000U, .expected = 0x00000000U}, {.base = 0x00000001U, .exponent = 0xFF800000U, .expected = 0x7F800000U},
		{.base = 0x00000001U, .exponent = 0x7FC00000U, .expected = 0x7FC00000U}, {.base = 0x00000001U, .exponent = 0x40000000U, .expected = 0x00000000U},
		{.base = 0x00000001U, .exponent = 0xC0000000U, .expected = 0x7F800000U}, {.base = 0x00000001U, .exponent = 0x3F000000U, .expected = 0x1A3504F3U},
		{.base = 0x00000001U, .exponent = 0x40400000U, .expected = 0x00000000U}, {.base = 0x00000001U, .exponent = 0xC0400000U, .expected = 0x7F800000U},
		{.base = 0x00000001U, .exponent = 0x3EAAAAABU, .expected = 0x26A1450DU}, {.base = 0x00000001U, .exponent = 0x00000001U, .expected = 0x3F800000U},
		{.base = 0x3F000000U, .exponent = 0x4019999AU, .expected = 0x3E4202FFU}, {.base = 0x3F000000U, .exponent = 0x3ED55555U, .expected = 0x3F3FC887U},
		{.base = 0x3E800000U, .exponent = 0x4019999AU, .expected = 0x3D13088BU}, {.base = 0x3E800000U, .exponent = 0x3ED55555U, .expected = 0x3F0FACD6U},
		{.base = 0x3D25AEE6U, .exponent = 0x4019999AU, .expected = 0x39EDC787U}, {.base = 0x3D25AEE6U, .exponent = 0x3ED55555U, .expected = 0x3E8687B2U},
		{.base = 0x3C8C3D9BU, .exponent = 0x4019999AU, .expected = 0x38718ED2U}, {.base = 0x3C8C3D9BU, .exponent = 0x3ED55555U, .expected = 0x3E3C0A65U},
		{.base = 0x3F7FFFFFU, .exponent = 0x4019999AU, .expected = 0x3F7FFFFEU}, {.base = 0x3F7FFFFFU, .exponent = 0x3ED55555U, .expected = 0x3F800000U},
		{.base = 0x3B800000U, .exponent = 0x4019999AU, .expected = 0x35DEDC5FU}, {.base = 0x3B800000U, .exponent = 0x3ED55555U, .expected = 0x3DCB2FF6U},
		{.base = 0x3F6F6F70U, .exponent = 0x4019999AU, .expected = 0x3F5A079BU}, {.base = 0x3F6F6F70U, .exponent = 0x3ED55555U, .expected = 0x3F78F690U},
		{.base = 0x40800000U, .exponent = 0x3F000000U, .expected = 0x40000000U}, {.base = 0x41800000U, .exponent = 0x3F400000U, .expected = 0x41000000U},
		{.base = 0x40000000U, .exponent = 0xC3150000U, .expected = 0x00000001U}, {.base = 0x40000000U, .exponent = 0xC3160000U, .expected = 0x00000000U},
		{.base = 0x40400000U, .exponent = 0x41700000U, .expected = 0x4B5AF26BU}, {.base = 0xC0400000U, .exponent = 0x41700000U, .expected = 0xCB5AF26BU},
		{.base = 0x3E800000U, .exponent = 0xC0200000U, .expected = 0x42000000U}, {.base = 0x41200000U, .exponent = 0x41200000U, .expected = 0x501502F9U},
		{.base = 0x41200000U, .exponent = 0x41300000U, .expected = 0x51BA43B7U}, {.base = 0x41100000U, .exponent = 0x3F000000U, .expected = 0x40400000U},
		{.base = 0x45CD0800U, .exponent = 0x3E800000U, .expected = 0x41100000U}, {.base = 0x40000000U, .exponent = 0x42FE0000U, .expected = 0x7F000000U},
		{.base = 0x40000000U, .exponent = 0x43000000U, .expected = 0x7F800000U}, {.base = 0x1A000000U, .exponent = 0x40000000U, .expected = 0x00000000U},
		{.base = 0x3F882C00U, .exponent = 0x5FD00000U, .expected = 0x7F800000U}, {.base = 0x3F882C00U, .exponent = 0xDFD00000U, .expected = 0x00000000U},
		{.base = 0xBFA00000U, .exponent = 0x49634C90U, .expected = 0xFF800000U}, {.base = 0x80000000U, .exponent = 0xC99B0008U, .expected = 0xFF800000U},
		{.base = 0x803FC1FFU, .exponent = 0xC9283990U, .expected = 0xFF800000U}, {.base = 0xBFA003FEU, .exponent = 0x48FD4B80U, .expected = 0x7F800000U},
		{.base = 0xC021BF00U, .exponent = 0x489DEB00U, .expected = 0x7F800000U}, {.base = 0xBFB19730U, .exponent = 0x48E57D00U, .expected = 0x7F800000U},
		{.base = 0xBFA003FEU, .exponent = 0x488C1900U, .expected = 0x7F800000U}, {.base = 0xC11F43FEU, .exponent = 0x47DC4100U, .expected = 0x7F800000U},
		{.base = 0x80000000U, .exponent = 0xCB000001U, .expected = 0xFF800000U}, {.base = 0x80000001U, .exponent = 0xCB1A4001U, .expected = 0xFF800000U},
		{.base = 0x80000001U, .exponent = 0xCB000001U, .expected = 0xFF800000U}, {.base = 0xCF980000U, .exponent = 0x4B000001U, .expected = 0xFF800000U},
		{.base = 0x3547ED87U, .exponent = 0x0CD18D80U, .expected = 0x3F800000U}, {.base = 0x2386FF07U, .exponent = 0x8A0E4417U, .expected = 0x3F800000U},
		{.base = 0x5639205CU, .exponent = 0x8C5A1110U, .expected = 0x3F800000U}, {.base = 0x35CD0800U, .exponent = 0x3FF00000U, .expected = 0x2D5AF26BU},
		{.base = 0x19CD0800U, .exponent = 0x3FF00000U, .expected = 0x000000DBU}, {.base = 0x293B1960U, .exponent = 0xB42FC98AU, .expected = 0x3F80002AU},
		{.base = 0xC23D63E0U, .exponent = 0x41B80000U, .expected = 0xFF7FFFFFU}, {.base = 0x423D63E0U, .exponent = 0x41B80000U, .expected = 0x7F7FFFFFU},
		{.base = 0x7BD63180U, .exponent = 0x3F800CF1U, .expected = 0x7BDD643BU}, {.base = 0x58AC1F65U, .exponent = 0x3F800DE6U, .expected = 0x58AEB185U},
		{.base = 0x303B3EB9U, .exponent = 0x3F801404U, .expected = 0x3038D8ACU}, {.base = 0x52053A80U, .exponent = 0x3F801566U, .expected = 0x52077B6EU},
		{.base = 0x23EFC19FU, .exponent = 0x3F806572U, .expected = 0x23D505ADU}, {.base = 0x40BBECADU, .exponent = 0x3F806CF3U, .expected = 0x40BD08AEU},
		{.base = 0x2823B52EU, .exponent = 0x3F807703U, .expected = 0x281191D8U}, {.base = 0x22FB17B9U, .exponent = 0x3F808CF0U, .expected = 0x22D3D5ADU},
		{.base = 0x0DD1830AU, .exponent = 0x3F809ED6U, .expected = 0x0D9614F1U}, {.base = 0x69BB55E7U, .exponent = 0x3F80B7A6U, .expected = 0x6A021669U},
		{.base = 0x2A3ED60BU, .exponent = 0x3F81114EU, .expected = 0x2A155439U}, {.base = 0x5C5E3C26U, .exponent = 0x3F8115F3U, .expected = 0x5C9C15B8U},
		{.base = 0x041748BCU, .exponent = 0x3F8118BCU, .expected = 0x03957733U}, {.base = 0x1B5BCAEBU, .exponent = 0x3F811BBEU, .expected = 0x1B0E7B6EU},
		{.base = 0x2DF23F29U, .exponent = 0x3F811BF7U, .expected = 0x2DC43894U}, {.base = 0x668B8B76U, .exponent = 0x3F815505U, .expected = 0x66F52B50U},
		{.base = 0x73231BD4U, .exponent = 0x3F815579U, .expected = 0x73AC0CF1U}, {.base = 0x68826C87U, .exponent = 0x3F815EC8U, .expected = 0x68EFB684U},
		{.base = 0x493EDA00U, .exponent = 0xBCA61332U, .expected = 0x3F426EF9U}, {.base = 0xB748CD34U, .exponent = 0x3DFE5086U, .expected = 0x7FC00000U},
		{.base = 0x457379A8U, .exponent = 0x3E83D91AU, .expected = 0x41068227U}, {.base = 0x370FD35CU, .exponent = 0xBDD7C0EEU, .expected = 0x405AC29DU},
		{.base = 0xC9240E50U, .exponent = 0x3EC25C02U, .expected = 0x7FC00000U}, {.base = 0xBB1F9E84U, .exponent = 0x3F873E56U, .expected = 0x7FC00000U},
		{.base = 0x414F37F8U, .exponent = 0x3DF93BEAU, .expected = 0x3FAED024U}, {.base = 0x4310CEACU, .exponent = 0x40CE68BEU, .expected = 0x569D98B6U},
		{.base = 0xB94796A0U, .exponent = 0xBCB418D2U, .expected = 0x7FC00000U}, {.base = 0xC71003D4U, .exponent = 0x3DA2E026U, .expected = 0x7FC00000U},
		{.base = 0xC133CA48U, .exponent = 0xBEF292BAU, .expected = 0x7FC00000U}, {.base = 0x435DDDFCU, .exponent = 0xBCAE448EU, .expected = 0x3F64355DU},
		{.base = 0x410E72F0U, .exponent = 0xBEA849A2U, .expected = 0x3EF98E79U}, {.base = 0xBF4EFD24U, .exponent = 0xBDCE35F6U, .expected = 0x7FC00000U},
		{.base = 0x49263098U, .exponent = 0xBFBCDD8AU, .expected = 0x312A02E3U}, {.base = 0xC74C014CU, .exponent = 0xC094545EU, .expected = 0x7FC00000U},
		{.base = 0xC91DA340U, .exponent = 0xBE8BEE72U, .expected = 0x7FC00000U}, {.base = 0xB7518A74U, .exponent = 0x40C63FC6U, .expected = 0x7FC00000U},
		{.base = 0x496B6AE8U, .exponent = 0xBEE51C5AU, .expected = 0x3B099CE5U}, {.base = 0x3B70389CU, .exponent = 0xBEDD982EU, .expected = 0x4135499EU},
		{.base = 0xB95A2790U, .exponent = 0xBE8C0742U, .expected = 0x7FC00000U}, {.base = 0xBF4CABC4U, .exponent = 0x3D87FD96U, .expected = 0x7FC00000U},
		{.base = 0x41087938U, .exponent = 0xC0B84F2AU, .expected = 0x3691DA63U}, {.base = 0xC71F83ECU, .exponent = 0x3CA70FFEU, .expected = 0x7FC00000U},
		{.base = 0xC168FFE0U, .exponent = 0xC0959412U, .expected = 0x7FC00000U}, {.base = 0xBB356114U, .exponent = 0x3CD06F66U, .expected = 0x7FC00000U},
		{.base = 0xC1425B88U, .exponent = 0x3FC375FAU, .expected = 0x7FC00000U}, {.base = 0xBB6EE33CU, .exponent = 0xBFCDBBCEU, .expected = 0x7FC00000U},
		{.base = 0xB92F2C30U, .exponent = 0xBCD594E2U, .expected = 0x7FC00000U}, {.base = 0xBB40AA64U, .exponent = 0xBF9C9536U, .expected = 0x7FC00000U}
	}};

	template< std::size_t count_t, typename function_t >
	void
	checkUnary (const std::array< UnaryGolden, count_t > & golden, function_t function)
	{
		for ( const auto & entry : golden )
		{
			const auto input = std::bit_cast< float >(entry.input);

			EXPECT_EQ(resultBits(function(input)), entry.expected) << "input bits 0x" << std::hex << entry.input;
		}
	}
}

TEST(MathCorrectlyRounded, SineIsGolden)
{
	checkUnary(SineGolden, [] (float value) { return CorrectlyRounded::sin(value); });
}

TEST(MathCorrectlyRounded, CosineIsGolden)
{
	checkUnary(CosineGolden, [] (float value) { return CorrectlyRounded::cos(value); });
}

TEST(MathCorrectlyRounded, TangentIsGolden)
{
	checkUnary(TangentGolden, [] (float value) { return CorrectlyRounded::tan(value); });
}

TEST(MathCorrectlyRounded, ArcTangent2IsGolden)
{
	for ( const auto & entry : ArcTangent2Golden )
	{
		const auto y = std::bit_cast< float >(entry.y);
		const auto x = std::bit_cast< float >(entry.x);

		EXPECT_EQ(resultBits(CorrectlyRounded::atan2(y, x)), entry.expected) << "y bits 0x" << std::hex << entry.y << ", x bits 0x" << entry.x;
	}
}

TEST(MathCorrectlyRounded, ArcCosineIsGolden)
{
	checkUnary(ArcCosineGolden, [] (float value) { return CorrectlyRounded::acos(value); });
}

TEST(MathCorrectlyRounded, ArcSineIsGolden)
{
	checkUnary(ArcSineGolden, [] (float value) { return CorrectlyRounded::asin(value); });
}

TEST(MathCorrectlyRounded, ArcTangentIsGolden)
{
	checkUnary(ArcTangentGolden, [] (float value) { return CorrectlyRounded::atan(value); });
}

TEST(MathCorrectlyRounded, ExponentialIsGolden)
{
	checkUnary(ExponentialGolden, [] (float value) { return CorrectlyRounded::exp(value); });
}

TEST(MathCorrectlyRounded, Exponential2IsGolden)
{
	checkUnary(Exponential2Golden, [] (float value) { return CorrectlyRounded::exp2(value); });
}

TEST(MathCorrectlyRounded, LogarithmIsGolden)
{
	checkUnary(LogarithmGolden, [] (float value) { return CorrectlyRounded::log(value); });
}

TEST(MathCorrectlyRounded, Logarithm2IsGolden)
{
	checkUnary(Logarithm2Golden, [] (float value) { return CorrectlyRounded::log2(value); });
}

TEST(MathCorrectlyRounded, Logarithm10IsGolden)
{
	checkUnary(Logarithm10Golden, [] (float value) { return CorrectlyRounded::log10(value); });
}

TEST(MathCorrectlyRounded, HyperbolicTangentIsGolden)
{
	checkUnary(HyperbolicTangentGolden, [] (float value) { return CorrectlyRounded::tanh(value); });
}

TEST(MathCorrectlyRounded, PowerIsGolden)
{
	for ( const auto & entry : PowerGolden )
	{
		const auto base = std::bit_cast< float >(entry.base);
		const auto exponent = std::bit_cast< float >(entry.exponent);

		EXPECT_EQ(resultBits(CorrectlyRounded::pow(base, exponent)), entry.expected) << "base bits 0x" << std::hex << entry.base << ", exponent bits 0x" << entry.exponent;
	}
}

TEST(MathCorrectlyRounded, SweepsAreGolden)
{
	EXPECT_EQ(sweepHash([] (float value) { return CorrectlyRounded::sin(value); }), 0x837090BBFB8FFDB5ULL);
	EXPECT_EQ(sweepHash([] (float value) { return CorrectlyRounded::cos(value); }), 0x2CC866133035B3E2ULL);
	EXPECT_EQ(sweepHash([] (float value) { return CorrectlyRounded::tan(value); }), 0x451EBACFBF38F57AULL);
	EXPECT_EQ(sweepHash([] (float value) { return CorrectlyRounded::acos(value); }), 0xF4D44FA17220853EULL);
	EXPECT_EQ(sweepHash([] (float value) { return CorrectlyRounded::asin(value); }), 0xE23C66C3CBD66B0FULL);
	EXPECT_EQ(sweepHash([] (float value) { return CorrectlyRounded::atan(value); }), 0x72F219B2B2EE8F68ULL);
	EXPECT_EQ(sweepHash([] (float value) { return CorrectlyRounded::exp(value); }), 0xC535C507D55FBED6ULL);
	EXPECT_EQ(sweepHash([] (float value) { return CorrectlyRounded::exp2(value); }), 0xDFB618DCE23D675CULL);
	EXPECT_EQ(sweepHash([] (float value) { return CorrectlyRounded::log(value); }), 0xBBB37A7A151C65B8ULL);
	EXPECT_EQ(sweepHash([] (float value) { return CorrectlyRounded::log2(value); }), 0x2FBB36C79F7CB585ULL);
	EXPECT_EQ(sweepHash([] (float value) { return CorrectlyRounded::log10(value); }), 0x607CEA0DCCD0BDCCULL);
	EXPECT_EQ(sweepHash([] (float value) { return CorrectlyRounded::tanh(value); }), 0xB3B6FFA9D7656D64ULL);

	/* atan2: 2^20 pairs of the LCG of Numerical Recipes (y then x). */
	uint64_t hash = 0xCBF29CE484222325ULL;
	uint32_t state = 1U;

	for ( unsigned index = 0; index < (1U << 20U); ++index )
	{
		state = (state * 1664525U) + 1013904223U;

		const uint32_t y = state;

		state = (state * 1664525U) + 1013904223U;

		hash = hashStep(hash, resultBits(CorrectlyRounded::atan2(std::bit_cast< float >(y), std::bit_cast< float >(state))));
	}

	EXPECT_EQ(hash, 0x2A78E6B3C5C08F0BULL);

	/* pow: 2^20 pairs of the same LCG (base then exponent). */
	hash = 0xCBF29CE484222325ULL;
	state = 1U;

	for ( unsigned index = 0; index < (1U << 20U); ++index )
	{
		state = (state * 1664525U) + 1013904223U;

		const uint32_t base = state;

		state = (state * 1664525U) + 1013904223U;

		hash = hashStep(hash, resultBits(CorrectlyRounded::pow(std::bit_cast< float >(base), std::bit_cast< float >(state))));
	}

	EXPECT_EQ(hash, 0x54DDBE9512F98E43ULL);
}

TEST(MathCorrectlyRounded, DispatchFollowsTheOption)
{
	constexpr float Angle{0.7853982F};
	constexpr float Ratio{0.6F};

#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
	EXPECT_EQ(std::bit_cast< uint32_t >(sine(Angle)), std::bit_cast< uint32_t >(CorrectlyRounded::sin(Angle)));
	EXPECT_EQ(std::bit_cast< uint32_t >(cosine(Angle)), std::bit_cast< uint32_t >(CorrectlyRounded::cos(Angle)));
	EXPECT_EQ(std::bit_cast< uint32_t >(tangent(Angle)), std::bit_cast< uint32_t >(CorrectlyRounded::tan(Angle)));
	EXPECT_EQ(std::bit_cast< uint32_t >(arcTangent2(Angle, 2.0F)), std::bit_cast< uint32_t >(CorrectlyRounded::atan2(Angle, 2.0F)));
	EXPECT_EQ(std::bit_cast< uint32_t >(arcCosine(Ratio)), std::bit_cast< uint32_t >(CorrectlyRounded::acos(Ratio)));
	EXPECT_EQ(std::bit_cast< uint32_t >(arcSine(Ratio)), std::bit_cast< uint32_t >(CorrectlyRounded::asin(Ratio)));
	EXPECT_EQ(std::bit_cast< uint32_t >(arcTangent(Angle)), std::bit_cast< uint32_t >(CorrectlyRounded::atan(Angle)));
	EXPECT_EQ(std::bit_cast< uint32_t >(exponential(Ratio)), std::bit_cast< uint32_t >(CorrectlyRounded::exp(Ratio)));
	EXPECT_EQ(std::bit_cast< uint32_t >(exponential2(Ratio)), std::bit_cast< uint32_t >(CorrectlyRounded::exp2(Ratio)));
	EXPECT_EQ(std::bit_cast< uint32_t >(logarithm(Ratio)), std::bit_cast< uint32_t >(CorrectlyRounded::log(Ratio)));
	EXPECT_EQ(std::bit_cast< uint32_t >(logarithm2(Ratio)), std::bit_cast< uint32_t >(CorrectlyRounded::log2(Ratio)));
	EXPECT_EQ(std::bit_cast< uint32_t >(logarithm10(Ratio)), std::bit_cast< uint32_t >(CorrectlyRounded::log10(Ratio)));
	EXPECT_EQ(std::bit_cast< uint32_t >(power(Ratio, 2.4F)), std::bit_cast< uint32_t >(CorrectlyRounded::pow(Ratio, 2.4F)));
	EXPECT_EQ(std::bit_cast< uint32_t >(hyperbolicTangent(Ratio)), std::bit_cast< uint32_t >(CorrectlyRounded::tanh(Ratio)));
#else
	EXPECT_EQ(std::bit_cast< uint32_t >(sine(Angle)), std::bit_cast< uint32_t >(std::sin(Angle)));
	EXPECT_EQ(std::bit_cast< uint32_t >(cosine(Angle)), std::bit_cast< uint32_t >(std::cos(Angle)));
	EXPECT_EQ(std::bit_cast< uint32_t >(tangent(Angle)), std::bit_cast< uint32_t >(std::tan(Angle)));
	EXPECT_EQ(std::bit_cast< uint32_t >(arcTangent2(Angle, 2.0F)), std::bit_cast< uint32_t >(std::atan2(Angle, 2.0F)));
	EXPECT_EQ(std::bit_cast< uint32_t >(arcCosine(Ratio)), std::bit_cast< uint32_t >(std::acos(Ratio)));
	EXPECT_EQ(std::bit_cast< uint32_t >(arcSine(Ratio)), std::bit_cast< uint32_t >(std::asin(Ratio)));
	EXPECT_EQ(std::bit_cast< uint32_t >(arcTangent(Angle)), std::bit_cast< uint32_t >(std::atan(Angle)));
	EXPECT_EQ(std::bit_cast< uint32_t >(exponential(Ratio)), std::bit_cast< uint32_t >(std::exp(Ratio)));
	EXPECT_EQ(std::bit_cast< uint32_t >(exponential2(Ratio)), std::bit_cast< uint32_t >(std::exp2(Ratio)));
	EXPECT_EQ(std::bit_cast< uint32_t >(logarithm(Ratio)), std::bit_cast< uint32_t >(std::log(Ratio)));
	EXPECT_EQ(std::bit_cast< uint32_t >(logarithm2(Ratio)), std::bit_cast< uint32_t >(std::log2(Ratio)));
	EXPECT_EQ(std::bit_cast< uint32_t >(logarithm10(Ratio)), std::bit_cast< uint32_t >(std::log10(Ratio)));
	EXPECT_EQ(std::bit_cast< uint32_t >(power(Ratio, 2.4F)), std::bit_cast< uint32_t >(std::pow(Ratio, 2.4F)));
	EXPECT_EQ(std::bit_cast< uint32_t >(hyperbolicTangent(Ratio)), std::bit_cast< uint32_t >(std::tanh(Ratio)));
#endif

	/* A double always goes to the standard library. */
	EXPECT_EQ(sine(0.5), std::sin(0.5));
	EXPECT_EQ(arcTangent2(0.5, 2.0), std::atan2(0.5, 2.0));
	EXPECT_EQ(arcCosine(0.5), std::acos(0.5));
	EXPECT_EQ(arcSine(0.5), std::asin(0.5));
	EXPECT_EQ(arcTangent(0.5), std::atan(0.5));
	EXPECT_EQ(exponential(0.5), std::exp(0.5));
	EXPECT_EQ(logarithm(0.5), std::log(0.5));
	EXPECT_EQ(power(0.5, 2.4), std::pow(0.5, 2.4));
	EXPECT_EQ(hyperbolicTangent(0.5), std::tanh(0.5));
}
