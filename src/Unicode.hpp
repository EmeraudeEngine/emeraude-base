/*
 * src/Unicode.hpp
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

/**
 * @brief The few properties of a Unicode character a text layout without a shaping library needs.
 * @note The tables are generated from the Unicode Character Database (Unicode.cpp names the version).
 */
namespace EmEn::Base::Unicode
{
	/** @brief The character shown for a malformed sequence (String::decodeUTF8()). */
	inline constexpr char32_t ReplacementCharacter{0xFFFD};

	/**
	 * @brief Returns whether a character is a control code: C0, DEL, C1 (general category Cc).
	 * @param codePoint The character.
	 * @return bool
	 */
	[[nodiscard]]
	constexpr
	bool
	isControl (char32_t codePoint) noexcept
	{
		return codePoint < 0x20 || (codePoint >= 0x7F && codePoint < 0xA0);
	}

	/**
	 * @brief Returns whether a character is a blank of some width (general category Zs): the space, the no-break space,
	 * the typographic spaces, the ideographic space.
	 * @param codePoint The character.
	 * @return bool
	 */
	[[nodiscard]]
	constexpr
	bool
	isSpace (char32_t codePoint) noexcept
	{
		return codePoint == 0x20 || codePoint == 0xA0 || codePoint == 0x1680 || (codePoint >= 0x2000 && codePoint <= 0x200A) || codePoint == 0x202F || codePoint == 0x205F || codePoint == 0x3000;
	}

	/**
	 * @brief Returns whether a character is invisible when nothing interprets it (the Default_Ignorable_Code_Point
	 * property): the soft hyphen, the joiners, the direction marks, the variation selectors, the byte order mark.
	 * @param codePoint The character.
	 * @return bool
	 */
	[[nodiscard]]
	bool isDefaultIgnorable (char32_t codePoint) noexcept;

	/**
	 * @brief Returns whether a character is drawn over the one before it and takes no place of its own (general
	 * categories Mn and Me): a combining accent, a vowel sign, a tone mark.
	 * @param codePoint The character.
	 * @return bool
	 */
	[[nodiscard]]
	bool isCombiningMark (char32_t codePoint) noexcept;

	/**
	 * @brief Returns the one character two consecutive ones stand for: a letter and its accent (e then U+0301: é), the
	 * parts of a Korean syllable. The composition of the normalization form NFC, one step of it.
	 * @note A text comes decomposed from some file systems and programs, macOS above all. A letter with two marks takes two
	 * steps: compose(compose(letter, first), second).
	 * @param first The character, or what a first step gave.
	 * @param second The character after it.
	 * @return char32_t 0 when nothing stands for the two.
	 */
	[[nodiscard]]
	char32_t compose (char32_t first, char32_t second) noexcept;
}
