/*
 * src/Testing/test_Unicode.cpp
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

/* STL inclusions. */
#include <cstdint>
#include <initializer_list>
#include <string>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "Unicode.hpp"

using namespace EmEn::Base;

TEST(Unicode, controls)
{
	for ( const char32_t codePoint : {U'\0', U'\t', U'\n', U'\x1F', U'\x7F', char32_t{0x80}, char32_t{0x9F}} )
	{
		EXPECT_TRUE(Unicode::isControl(codePoint)) << static_cast< uint32_t >(codePoint);
	}

	for ( const char32_t codePoint : {U' ', U'~', char32_t{0xA0}, char32_t{0x20AC}} )
	{
		EXPECT_FALSE(Unicode::isControl(codePoint)) << static_cast< uint32_t >(codePoint);
	}
}

TEST(Unicode, spaces)
{
	/* The space, the no-break ones a French text puts before its high punctuation, the ideographic one. */
	for ( const char32_t codePoint : {U' ', char32_t{0xA0}, char32_t{0x2009}, char32_t{0x202F}, char32_t{0x3000}} )
	{
		EXPECT_TRUE(Unicode::isSpace(codePoint)) << static_cast< uint32_t >(codePoint);
	}

	EXPECT_FALSE(Unicode::isSpace(U'\t'));
	EXPECT_FALSE(Unicode::isSpace(0x200B));
}

TEST(Unicode, invisibleCharacters)
{
	/* The first and the last character of a range of the table, and their neighbours outside it. */
	for ( const uint32_t codePoint : {0xADU, 0x200BU, 0x200FU, 0xFE00U, 0xFE0FU, 0xFEFFU, 0xE0FFFU} )
	{
		EXPECT_TRUE(Unicode::isDefaultIgnorable(codePoint)) << codePoint;
	}

	for ( const uint32_t codePoint : {0x00U, 0x41U, 0xACU, 0xAEU, 0x200AU, 0x2010U, 0xFDFFU, 0xFE10U, 0xE1000U, 0x10FFFFU} )
	{
		EXPECT_FALSE(Unicode::isDefaultIgnorable(codePoint)) << codePoint;
	}
}

TEST(Unicode, combiningMarks)
{
	/* The acute accent, a Thai vowel and a Thai tone, a Devanagari vowel sign, the last range of the table. */
	for ( const uint32_t codePoint : {0x0300U, 0x0301U, 0x036FU, 0x0E31U, 0x0E48U, 0x0941U, 0x1E94AU} )
	{
		EXPECT_TRUE(Unicode::isCombiningMark(codePoint)) << codePoint;
	}

	/* A letter, the spacing acute accent, a spacing Devanagari vowel sign (Mc), a variation selector (ignorable). */
	for ( const uint32_t codePoint : {0x41U, 0xB4U, 0xE9U, 0x02FFU, 0x0370U, 0x093EU, 0xFE0FU, 0x10FFFFU} )
	{
		EXPECT_FALSE(Unicode::isCombiningMark(codePoint)) << codePoint;
	}
}

TEST(Unicode, aLetterAndItsMarkAreOneCharacter)
{
	/* é, Å, two steps of Vietnamese (ệ), a Greek letter, the first and the last mark of the table (À, U+11938). */
	EXPECT_EQ(Unicode::compose(U'e', 0x0301), 0x00E9U);
	EXPECT_EQ(Unicode::compose(U'A', 0x030A), 0x00C5U);
	EXPECT_EQ(Unicode::compose(Unicode::compose(U'e', 0x0323), 0x0302), 0x1EC7U);
	EXPECT_EQ(Unicode::compose(0x03B1, 0x0301), 0x03ACU);
	EXPECT_EQ(Unicode::compose(U'A', 0x0300), 0x00C0U);
	EXPECT_EQ(Unicode::compose(0x11935, 0x11930), 0x11938U);

	/* No such letter, two letters, a mark alone, nothing. */
	EXPECT_EQ(Unicode::compose(U'q', 0x0301), 0U);
	EXPECT_EQ(Unicode::compose(U'f', U'i'), 0U);
	EXPECT_EQ(Unicode::compose(0x0301, U'e'), 0U);
	EXPECT_EQ(Unicode::compose(0, 0), 0U);
	EXPECT_EQ(Unicode::compose(0x10FFFF, 0x10FFFF), 0U);

	/* U+0958 decomposes, and NFC never composes it back: the composition exclusions are left out of the table. */
	EXPECT_EQ(Unicode::compose(0x0915, 0x093C), 0U);
}

TEST(Unicode, thePartsOfAKoreanSyllableAreOneCharacter)
{
	/* The first syllable, the last one, and one of each step. */
	EXPECT_EQ(Unicode::compose(0x1100, 0x1161), 0xAC00U);
	EXPECT_EQ(Unicode::compose(0x1112, 0x1175), 0xD788U);
	EXPECT_EQ(Unicode::compose(0xD788, 0x11C2), 0xD7A3U);
	EXPECT_EQ(Unicode::compose(0xAC00, 0x11A8), 0xAC01U);

	/* Past each end, and a syllable that has its final consonant already. */
	EXPECT_EQ(Unicode::compose(0x1113, 0x1161), 0U);
	EXPECT_EQ(Unicode::compose(0x1100, 0x1176), 0U);
	EXPECT_EQ(Unicode::compose(0xAC00, 0x11A7), 0U);
	EXPECT_EQ(Unicode::compose(0xAC00, 0x11C3), 0U);
	EXPECT_EQ(Unicode::compose(0xAC01, 0x11A8), 0U);
	EXPECT_EQ(Unicode::compose(0xD7A4, 0x11A8), 0U);
}
