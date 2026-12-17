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
 * was also compared with the original on every float (sine, cosine, tangent) and on 17 × 10^9 atan2 pairs: source-tree
 * doc 32. A NaN result is compared as "is a NaN" (its payload is not part of the contract). */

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

TEST(MathCorrectlyRounded, SweepsAreGolden)
{
	EXPECT_EQ(sweepHash([] (float value) { return CorrectlyRounded::sin(value); }), 0x837090BBFB8FFDB5ULL);
	EXPECT_EQ(sweepHash([] (float value) { return CorrectlyRounded::cos(value); }), 0x2CC866133035B3E2ULL);
	EXPECT_EQ(sweepHash([] (float value) { return CorrectlyRounded::tan(value); }), 0x451EBACFBF38F57AULL);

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
}

TEST(MathCorrectlyRounded, DispatchFollowsTheOption)
{
	constexpr float Angle{0.7853982F};

#ifdef EMERAUDE_PORTABLE_FLOATING_POINT
	EXPECT_EQ(std::bit_cast< uint32_t >(sine(Angle)), std::bit_cast< uint32_t >(CorrectlyRounded::sin(Angle)));
	EXPECT_EQ(std::bit_cast< uint32_t >(cosine(Angle)), std::bit_cast< uint32_t >(CorrectlyRounded::cos(Angle)));
	EXPECT_EQ(std::bit_cast< uint32_t >(tangent(Angle)), std::bit_cast< uint32_t >(CorrectlyRounded::tan(Angle)));
	EXPECT_EQ(std::bit_cast< uint32_t >(arcTangent2(Angle, 2.0F)), std::bit_cast< uint32_t >(CorrectlyRounded::atan2(Angle, 2.0F)));
#else
	EXPECT_EQ(std::bit_cast< uint32_t >(sine(Angle)), std::bit_cast< uint32_t >(std::sin(Angle)));
	EXPECT_EQ(std::bit_cast< uint32_t >(cosine(Angle)), std::bit_cast< uint32_t >(std::cos(Angle)));
	EXPECT_EQ(std::bit_cast< uint32_t >(tangent(Angle)), std::bit_cast< uint32_t >(std::tan(Angle)));
	EXPECT_EQ(std::bit_cast< uint32_t >(arcTangent2(Angle, 2.0F)), std::bit_cast< uint32_t >(std::atan2(Angle, 2.0F)));
#endif

	/* A double always goes to the standard library. */
	EXPECT_EQ(sine(0.5), std::sin(0.5));
	EXPECT_EQ(arcTangent2(0.5, 2.0), std::atan2(0.5, 2.0));
}
