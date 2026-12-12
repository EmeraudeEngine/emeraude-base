/*
 * src/Testing/test_NetworkSecureRandom.cpp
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

#include <gtest/gtest.h>

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cstdint>
#include <set>
#include <span>
#include <string>

/* Local inclusions. */
#include "DiagnosticsCapture.hpp"
#include "Logging/Severity.hpp"
#include "Network/SecureRandom.hpp"

using namespace EmEn::Base::Network;

TEST(NetworkSecureRandom, HexTokenShape)
{
	const auto token = secureRandomHex();

	ASSERT_EQ(token.size(), 64U);
	EXPECT_TRUE(std::ranges::all_of(token, [] (char character) {
		return ( character >= '0' && character <= '9' ) || ( character >= 'a' && character <= 'f' );
	})) << token;

	EXPECT_EQ(secureRandomHex(1).size(), 2U);
	EXPECT_EQ(secureRandomHex(MaxSecureRandomBytes).size(), MaxSecureRandomBytes * 2);
}

TEST(NetworkSecureRandom, TokensDiffer)
{
	/* 256 bits each: a repeat among 64 means a broken generator, not bad luck. */
	std::set< std::string > tokens;

	for ( int index = 0; index < 64; ++index )
	{
		tokens.insert(secureRandomHex());
	}

	EXPECT_EQ(tokens.size(), 64U);
}

TEST(NetworkSecureRandom, FillsTheWholeBuffer)
{
	/* A 4 KiB buffer left at zero anywhere in its last 32 bytes would be a 2^-256 event: the fill reached the end. */
	std::array< uint8_t, 4096 > bytes{};

	ASSERT_TRUE(fillSecureRandom(bytes));
	EXPECT_FALSE(std::ranges::all_of(std::span{bytes}.last(32), [] (uint8_t byte) { return byte == 0; }));
	EXPECT_TRUE(fillSecureRandom(std::span< uint8_t >{}));
}

TEST(NetworkSecureRandom, RefusesAnOutOfRangeCount)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	EXPECT_TRUE(secureRandomHex(0).empty());
	EXPECT_TRUE(secureRandomHex(MaxSecureRandomBytes + 1).empty());

	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "SecureRandom"), 2U);
	EXPECT_EQ(captured.countWithoutDebug(), 2U);
}
