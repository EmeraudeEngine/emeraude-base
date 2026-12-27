/*
 * src/SourceText.hpp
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
#include <cstddef>
#include <ranges>
#include <string_view>

/**
 * @brief The words of a source text (GLSL), as a preprocessor cuts them.
 * @note Shared by the tools that read a source before its compiler: SourceIncludeResolver, SourceMacroMeter.
 */
namespace EmEn::Base::SourceText
{
	/** @brief The characters that separate two words without being code. */
	inline constexpr std::string_view Blanks{" \t"};

	/** @brief Removes the leading blanks. */
	[[nodiscard]]
	inline
	std::string_view
	skipBlanks (std::string_view text) noexcept
	{
		const auto first = text.find_first_not_of(Blanks);

		return first == std::string_view::npos ? std::string_view{} : text.substr(first);
	}

	/** @brief Returns whether a character is a decimal digit, whatever the locale. */
	[[nodiscard]]
	constexpr
	bool
	isDigit (char character) noexcept
	{
		return character >= '0' && character <= '9';
	}

	/** @brief Returns whether a character belongs to an identifier or to a number, whatever the locale. */
	[[nodiscard]]
	constexpr
	bool
	isWordCharacter (char character) noexcept
	{
		return ( character >= 'a' && character <= 'z' ) || ( character >= 'A' && character <= 'Z' ) || isDigit(character) || character == '_';
	}

	/** @brief Takes the identifier or the number at the beginning of a text and moves past it. Empty when there is none. */
	[[nodiscard]]
	inline
	std::string_view
	takeWord (std::string_view & text) noexcept
	{
		const auto word = text.substr(0, static_cast< size_t >(std::ranges::distance(text | std::views::take_while(isWordCharacter))));

		text.remove_prefix(word.size());

		return word;
	}
}
