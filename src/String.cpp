/*
 * src/String.cpp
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

#include "String.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <locale>
#include <memory>
#include <optional>
#include <sstream>
#include <string_view>
#include <system_error>

namespace EmEn::Base::String
{
	namespace
	{
		/**
		 * @brief Returns whether a text has the strict syntax parseFloat() accepts: [-] digits [. digits] [e [+-] digits],
		 * at least one digit in the mantissa, nothing else.
		 * @note The ONE syntax of both parsing paths: neither std::from_chars() (which takes "inf") nor a stream
		 * (which takes a leading '+', spaces, a hexadecimal form) is trusted with it.
		 * @param text The text.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		hasFloatSyntax (std::string_view text) noexcept
		{
			const auto isDigit = [] (char character) {
				return character >= '0' && character <= '9';
			};

			/* NOTE: One bounded read: past the end, a NUL, which no rule below accepts (a NUL inside the text stops the
			 * syntax as well, the final check then refuses it). */
			const auto characterAt = [text] (size_t position) noexcept {
				return position < text.size() ? text[position] : '\0';
			};

			size_t index = 0;

			if ( characterAt(index) == '-' )
			{
				++index;
			}

			size_t mantissaDigits = 0;

			for ( ; isDigit(characterAt(index)); ++index )
			{
				++mantissaDigits;
			}

			if ( characterAt(index) == '.' )
			{
				for ( ++index; isDigit(characterAt(index)); ++index )
				{
					++mantissaDigits;
				}
			}

			if ( mantissaDigits == 0 )
			{
				return false;
			}

			if ( characterAt(index) == 'e' || characterAt(index) == 'E' )
			{
				++index;

				if ( characterAt(index) == '+' || characterAt(index) == '-' )
				{
					++index;
				}

				size_t exponentDigits = 0;

				for ( ; isDigit(characterAt(index)); ++index )
				{
					++exponentDigits;
				}

				if ( exponentDigits == 0 )
				{
					return false;
				}
			}

			return index == text.size();
		}

		/**
		 * @brief Returns the text of a value that is not finite.
		 * @param value The value (a NaN or an infinity).
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		nonFiniteText (float value) noexcept
		{
			if ( std::isnan(value) )
			{
				return "nan";
			}

			return value < 0.0F ? "-inf" : "inf";
		}
	}

	std::optional< float >
	parseFloatPortable (std::string_view text) noexcept
	{
		if ( !hasFloatSyntax(text) )
		{
			return std::nullopt;
		}

		/* NOTE: The classic locale, whatever the process one: the decimal separator is a point. A stream throws
		 * nothing unless asked to; an overflow or an underflow sets its fail bit. */
		std::istringstream stream{std::string{text}};
		stream.imbue(std::locale::classic());

		float value = 0.0F;
		stream >> value;

		if ( stream.fail() || !std::isfinite(value) )
		{
			return std::nullopt;
		}

		/* An underflow some libraries flush to zero without failing: a text with a non-zero digit is no zero. */
		if ( value == 0.0F )
		{
			const auto mantissaEnd = text.find_first_of("eE");

			if ( text.substr(0, mantissaEnd).find_first_of("123456789") != std::string_view::npos )
			{
				return std::nullopt;
			}
		}

		return value;
	}

	std::optional< float >
	parseFloat (std::string_view text) noexcept
	{
#if defined(__APPLE__) && defined(__MACH__)
		return parseFloatPortable(text);
#else
		if ( !hasFloatSyntax(text) )
		{
			return std::nullopt;
		}

		const auto * const first = std::to_address(text.cbegin());
		const auto * const last = std::to_address(text.cend());
		float value = 0.0F;

		if ( const auto [end, code] = std::from_chars(first, last, value); code != std::errc{} || end != last || !std::isfinite(value) )
		{
			return std::nullopt;
		}

		return value;
#endif
	}

	std::string
	floatToShortestStringPortable (float value) noexcept
	{
		if ( !std::isfinite(value) )
		{
			return nonFiniteText(value);
		}

		/* NOTE: 9 significant digits always identify a float (max_digits10): the loop ends on its last turn at worst. */
		constexpr int MaxPrecision{std::numeric_limits< float >::max_digits10};

		std::string text;

		for ( int precision = 1; precision <= MaxPrecision; ++precision )
		{
			std::ostringstream stream;
			stream.imbue(std::locale::classic());
			stream.precision(precision);
			stream << value;

			text = stream.str();

			if ( const auto readBack = parseFloatPortable(text); readBack.has_value() && *readBack == value )
			{
				break;
			}
		}

		return text;
	}

	std::string
	floatToShortestString (float value) noexcept
	{
#if defined(__APPLE__) && defined(__MACH__)
		return floatToShortestStringPortable(value);
#else
		if ( !std::isfinite(value) )
		{
			return nonFiniteText(value);
		}

		std::array< char, 32 > buffer{};
		auto * const first = std::to_address(buffer.begin());

		if ( const auto [end, code] = std::to_chars(first, std::to_address(buffer.end()), value); code == std::errc{} )
		{
			return std::string{first, static_cast< size_t >(std::distance(first, end))};
		}

		return floatToShortestStringPortable(value);
#endif
	}

	std::string
	trim (const std::string & source, const char * list, Side trimType) noexcept
	{
		switch ( trimType )
		{
			case Side::Right:
			{
				const auto end = source.find_last_not_of(list);

				if ( end == std::string::npos )
				{
					return {};
				}

				return {source, 0, end + 1};
			}

			case Side::Left:
			{
				const auto start = source.find_first_not_of(list);

				if ( start == std::string::npos )
				{
					return {};
				}

				return {source, start, source.size() - start};
			}

			case Side::Both:
			{
				const auto start = source.find_first_not_of(list);
				const auto end = source.find_last_not_of(list);

				if ( start == std::string::npos || end == std::string::npos )
				{
					return {};
				}

				return {source, start, end - start + 1};
			}
		}

		return source;
	}

	std::string
	pad (const std::string & source, size_t size, char pad, Side padType) noexcept
	{
		if ( source.size() >= size )
		{
			return source;
		}

		switch ( padType )
		{
			case Side::Right:
				return source + std::string(size - source.size(), pad);

			case Side::Left:
				return std::string(size-source.size(), pad) + source;

			case Side::Both:
			{
				const auto count = size - source.size();

				std::string copy{source};

				for ( size_t i = 0; i < count; i++ )
				{
					copy.insert((i % 2) != 0 ? copy.begin() : copy.end(), pad);
				}

				return copy;
			}
		}

		/* NOTE: An out-of-range value (a cast integer). */
		return source;
	}

	std::vector< std::string >
	explode (const std::string & source, char separator, bool keepEmpty, unsigned int limit) noexcept
	{
		std::vector< std::string > list{};

		/* Special case: empty string should return a vector with one empty string */
		if ( source.empty() )
		{
			return {""};
		}

		size_t startOffset = 0;
		size_t endOffset = 0;

		while ( (endOffset = source.find(separator, startOffset)) != std::string::npos )
		{
			const std::string chunk{source, startOffset, endOffset - startOffset};

			if ( keepEmpty || !chunk.empty() )
			{
				list.emplace_back(chunk);
			}

			startOffset = endOffset + 1;

			if ( list.size() >= limit )
			{
				break;
			}
		}

		/* Adds the end of the string if exists. */
		if ( startOffset != source.size() )
		{
			const std::string chunk{source, startOffset, source.size() - startOffset};

			if ( keepEmpty || !chunk.empty() )
			{
				list.emplace_back(chunk);
			}
		}

		return list;
	}

	std::vector< std::string >
	explode (const std::string & source, const std::string & separator, bool keepEmpty, unsigned int limit) noexcept
	{
		std::vector< std::string > list{};

		/* Special case: empty string should return a vector with one empty string */
		if ( source.empty() )
		{
			return {""};
		}

		size_t startOffset = 0;
		size_t endOffset = 0;

		while ( (endOffset = source.find(separator, startOffset)) != std::string::npos )
		{
			const std::string chunk{source, startOffset, endOffset - startOffset};

			if ( keepEmpty || !chunk.empty() )
			{
				list.emplace_back(chunk);
			}

			startOffset = endOffset + separator.size();

			if ( list.size() >= limit )
			{
				break;
			}
		}

		/* Adds the end of the string if exists. */
		if ( startOffset != source.size() )
		{
			const std::string chunk{source, startOffset, source.size() - startOffset};

			if ( keepEmpty || !chunk.empty() )
			{
				list.emplace_back(chunk);
			}
		}

		return list;
	}

	std::string
	implode (const std::vector< std::string > & list) noexcept
	{
		std::string output{};

		for ( const auto & chunk : list )
		{
			output.append(chunk);
		}

		return output;
	}

	std::string
	toUpper (const std::string & source) noexcept
	{
		std::string output{};

		const auto length = source.size();

		output.resize(length);

		for ( size_t i = 0; i < length; ++i )
		{
			output[i] = static_cast< char >(std::toupper(static_cast< unsigned char >(source[i])));
		}

		return output;
	}

	std::string
	toLower (const std::string & source) noexcept
	{
		std::string output{};

		const auto length = source.size();

		output.resize(length);

		for ( size_t i = 0; i < length; ++i )
		{
			output[i] = static_cast< char >(std::tolower(static_cast< unsigned char >(source[i])));
		}

		return output;
	}

	std::string
	ucfirst (const std::string & source) noexcept
	{
		std::string output{source};

		output[0] = static_cast< char >(std::toupper(static_cast< unsigned char >(output[0])));

		return output;
	}

	std::string
	replace (char search, char replace, const std::string & input, size_t limit) noexcept
	{
		std::string output{input};

		/* limit = 0 means replace all */
		if ( limit == 0 )
		{
			for ( auto & character : output )
			{
				if ( character == search )
				{
					character = replace;
				}
			}

			return output;
		}

		/* Replace up to limit occurrences */
		for ( auto & character : output )
		{
			if ( character != search )
			{
				continue;
			}

			character = replace;

			limit--;

			if ( limit == 0 )
			{
				break;
			}
		}

		return output;
	}

	std::string
	replace (const std::string & search, const std::string & replace, const std::string & input, size_t limit) noexcept
	{
		std::string output{input};

		size_t pos = 0;

		/* limit = 0 means replace all */
		if ( limit == 0 )
		{
			while ( ( pos = output.find(search, pos) ) != std::string::npos )
			{
				output.replace(pos, search.length(), replace);

				pos += replace.length();
			}

			return output;
		}

		/* Replace up to limit occurrences */
		while ( limit > 0 && ( pos = output.find(search, pos) ) != std::string::npos )
		{
			limit--;

			output.replace(pos, search.length(), replace);

			pos += replace.length();
		}

		return output;
	}

	std::string
	removeChars (const std::string & source, char character) noexcept
	{
		std::string output{};
		output.reserve(source.size());

		for ( auto inputCharacter : source )
		{
			if ( inputCharacter == character )
			{
				continue;
			}

			output += inputCharacter;
		}

		return output;
	}

	std::string
	removeChars (const std::string & source, const std::string & characters) noexcept
	{
		std::string output{};
		output.reserve(source.size());

		for ( auto input : source )
		{
#if __cplusplus >= 202002L /* C++20 feature */
			if ( std::ranges::any_of(characters, [input] (auto chr) {return input == chr;}) )
			{
				continue;
			}
#else
			if ( std::any_of(characters.cbegin(), characters.cend(), [input] (auto chr) {return input == chr;}) )
			{
				continue;
			}
#endif

			output += input;
		}

		return output;
	}

	std::string
	removeFileExtension (const std::string & input) noexcept
	{
		const auto position = input.find_last_of('.');

		if ( position != std::string::npos )
		{
			return input.substr(0, position);
		}

		return input;
	}

	std::string
	extractFilename (const std::string & input) noexcept
	{
		const auto position = input.find_last_of('/');

		if ( position != std::string::npos )
		{
			return input.substr(position + 1);
		}

		return input;
	}

	std::string
	extractNumbers (const std::string & input) noexcept
	{
		std::string output;
		output.reserve(input.size());

		bool needSpace = false;

		for ( const auto chr : input )
		{
			switch ( chr )
			{
				case '0' :
				case '1' :
				case '2' :
				case '3' :
				case '4' :
				case '5' :
				case '6' :
				case '7' :
				case '8' :
				case '9' :
				case '.' :
					output += chr;

					needSpace = true;
					break;

				default :
					if ( needSpace )
					{
						output += ' ';

						needSpace = false;
					}
					break;
			}
		}

		/* No digit at all: the output stays empty (back() on it is undefined: libc++'s ASan caught it on macOS). */
		if ( !output.empty() && output.back() == ' ' )
		{
			output.pop_back();
		}

		return output;
	}

	bool
	toBool (std::string value) noexcept
	{
		value = toLower(value);

		if ( value == "false" )
		{
			return false;
		}

		if ( value == "off" )
		{
			return false;
		}

		if ( value == "none" )
		{
			return false;
		}

		if ( value == "0" )
		{
			return false;
		}

		return true;
	}

	std::string
	left (const std::string & source, const std::string & match) noexcept
	{
		/* Empty match means everything is "to the left" */
		if ( match.empty() )
		{
			return source;
		}

		const auto pos = source.find(match);

		if ( pos == std::string::npos )
		{
			return source;
		}

		return source.substr(0, pos);
	}

	std::string
	right (const std::string & source, const std::string & match) noexcept
	{
		const auto pos = source.find(match);

		if ( pos == std::string::npos )
		{
			return {};
		}

		return source.substr(pos + match.size());
	}

	namespace
	{
		/* Appends a Unicode scalar value (no surrogate, at most U+10FFFF) as UTF-8. */
		void
		appendUTF8 (std::string & output, char32_t codePoint) noexcept
		{
			if ( codePoint <= 0x7F )
			{
				output += static_cast< char >(codePoint);
			}
			else if ( codePoint <= 0x7FF )
			{
				output += static_cast< char >(0xC0 | (codePoint >> 6));
				output += static_cast< char >(0x80 | (codePoint & 0x3F));
			}
			else if ( codePoint <= 0xFFFF )
			{
				output += static_cast< char >(0xE0 | (codePoint >> 12));
				output += static_cast< char >(0x80 | ((codePoint >> 6) & 0x3F));
				output += static_cast< char >(0x80 | (codePoint & 0x3F));
			}
			else
			{
				output += static_cast< char >(0xF0 | (codePoint >> 18));
				output += static_cast< char >(0x80 | ((codePoint >> 12) & 0x3F));
				output += static_cast< char >(0x80 | ((codePoint >> 6) & 0x3F));
				output += static_cast< char >(0x80 | (codePoint & 0x3F));
			}
		}

		/* Appends a Unicode scalar value as UTF-16 (a surrogate pair past U+FFFF). */
		void
		appendUTF16 (std::u16string & output, char32_t codePoint) noexcept
		{
			if ( codePoint <= 0xFFFF )
			{
				output += static_cast< char16_t >(codePoint);
			}
			else
			{
				const auto offset = codePoint - 0x10000;

				output += static_cast< char16_t >(0xD800 + (offset >> 10));
				output += static_cast< char16_t >(0xDC00 + (offset & 0x3FF));
			}
		}

		constexpr char32_t ReplacementCharacter{0xFFFD};
	}

	std::u16string
	utf8ToUTF16 (std::string_view utf8) noexcept
	{
		std::u16string output;
		output.reserve(utf8.size());

		size_t index = 0;

		while ( index < utf8.size() )
		{
			const auto lead = static_cast< unsigned char >(utf8[index]);

			if ( lead <= 0x7F )
			{
				output += static_cast< char16_t >(lead);
				++index;

				continue;
			}

			/* The sequence length and the valid range of the FIRST continuation byte (RFC 3629, table 3-7 of the
			 * Unicode standard): it excludes the overlong forms, the surrogates and the code points past U+10FFFF. */
			size_t length = 0;
			unsigned char firstLow = 0x80;
			unsigned char firstHigh = 0xBF;
			char32_t codePoint = 0;

			if ( lead >= 0xC2 && lead <= 0xDF )
			{
				length = 2;
				codePoint = lead & 0x1F;
			}
			else if ( lead >= 0xE0 && lead <= 0xEF )
			{
				length = 3;
				codePoint = lead & 0x0F;
				firstLow = lead == 0xE0 ? 0xA0 : 0x80;
				firstHigh = lead == 0xED ? 0x9F : 0xBF;
			}
			else if ( lead >= 0xF0 && lead <= 0xF4 )
			{
				length = 4;
				codePoint = lead & 0x07;
				firstLow = lead == 0xF0 ? 0x90 : 0x80;
				firstHigh = lead == 0xF4 ? 0x8F : 0xBF;
			}
			else
			{
				/* A stray continuation byte, C0, C1, or F5-FF. */
				output += static_cast< char16_t >(ReplacementCharacter);
				++index;

				continue;
			}

			/* Consumes the maximal valid subpart; an invalid or a missing byte ends it with one U+FFFD. */
			size_t consumed = 1;
			bool valid = true;

			for ( ; consumed < length; ++consumed )
			{
				if ( index + consumed >= utf8.size() )
				{
					valid = false;

					break;
				}

				const auto byte = static_cast< unsigned char >(utf8[index + consumed]);
				const auto low = consumed == 1 ? firstLow : static_cast< unsigned char >(0x80);
				const auto high = consumed == 1 ? firstHigh : static_cast< unsigned char >(0xBF);

				if ( byte < low || byte > high )
				{
					valid = false;

					break;
				}

				codePoint = (codePoint << 6) | (byte & 0x3F);
			}

			if ( valid )
			{
				appendUTF16(output, codePoint);
			}
			else
			{
				output += static_cast< char16_t >(ReplacementCharacter);
			}

			index += consumed;
		}

		return output;
	}

	std::string
	utf16ToUTF8 (std::u16string_view utf16) noexcept
	{
		std::string output;
		output.reserve(utf16.size());

		for ( size_t index = 0; index < utf16.size(); ++index )
		{
			const char32_t unit = utf16[index];

			if ( unit >= 0xD800 && unit <= 0xDBFF && index + 1 < utf16.size() && utf16[index + 1] >= 0xDC00 && utf16[index + 1] <= 0xDFFF )
			{
				appendUTF8(output, 0x10000 + ((unit - 0xD800) << 10) + (utf16[index + 1] - 0xDC00));
				++index;
			}
			else if ( unit >= 0xD800 && unit <= 0xDFFF )
			{
				/* A lone surrogate. */
				appendUTF8(output, ReplacementCharacter);
			}
			else
			{
				appendUTF8(output, unit);
			}
		}

		return output;
	}

	bool
	isValidUTF8 (std::string_view utf8) noexcept
	{
		/* NOTE: The strict decoder replaces every invalid subpart with U+FFFD, so only strict UTF-8 survives the round
		 * trip byte for byte (a genuine U+FFFD round-trips too). One decoder, one set of rules. */
		return utf16ToUTF8(utf8ToUTF16(utf8)) == utf8;
	}

	std::string
	unicodeToUTF8 (unsigned int unicode) noexcept
	{
		std::string utf8{};

		if ( unicode <= 0x7f )
		{
			utf8.append(1, static_cast< char >(unicode));
		}
		else if ( unicode <= 0x7ff )
		{
			utf8.append(1, static_cast< char >(0xc0 | ((unicode >> 6) & 0x1f)));
			utf8.append(1, static_cast< char >(0x80 | (unicode & 0x3f)));
		}
		else if ( unicode <= 0xffff )
		{
			utf8.append(1, static_cast< char >(0xe0 | ((unicode >> 12) & 0x0f)));
			utf8.append(1, static_cast< char >(0x80 | ((unicode >> 6) & 0x3f)));
			utf8.append(1, static_cast< char >(0x80 | (unicode & 0x3f)));
		}
		else
		{
			utf8.append(1, static_cast< char >(0xf0 | ((unicode >> 18) & 0x07)));
			utf8.append(1, static_cast< char >(0x80 | ((unicode >> 12) & 0x3f)));
			utf8.append(1, static_cast< char >(0x80 | ((unicode >> 6) & 0x3f)));
			utf8.append(1, static_cast< char >(0x80 | (unicode & 0x3f)));
		}

		return utf8;
	}

	std::string
	encodeBase64 (std::span< const std::byte > data) noexcept
	{
		static constexpr std::string_view alphabet{"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"};

		std::string output;
		output.reserve(((data.size() + 2) / 3) * 4);

		const auto size = data.size();
		size_t i = 0;

		/* Encode the bulk of the input, three bytes at a time into four characters. */
		while ( i + 2 < size )
		{
			const auto b0 = std::to_integer< size_t >(data[i]);
			const auto b1 = std::to_integer< size_t >(data[i + 1]);
			const auto b2 = std::to_integer< size_t >(data[i + 2]);

			output += alphabet[b0 >> 2];
			output += alphabet[((b0 & 0x03) << 4) | (b1 >> 4)];
			output += alphabet[((b1 & 0x0f) << 2) | (b2 >> 6)];
			output += alphabet[b2 & 0x3f];

			i += 3;
		}

		/* Handle the 1 or 2 trailing bytes with '=' padding. */
		if ( const auto remaining = size - i; remaining == 1 )
		{
			const auto b0 = std::to_integer< size_t >(data[i]);

			output += alphabet[b0 >> 2];
			output += alphabet[(b0 & 0x03) << 4];
			output += '=';
			output += '=';
		}
		else if ( remaining == 2 )
		{
			const auto b0 = std::to_integer< size_t >(data[i]);
			const auto b1 = std::to_integer< size_t >(data[i + 1]);

			output += alphabet[b0 >> 2];
			output += alphabet[((b0 & 0x03) << 4) | (b1 >> 4)];
			output += alphabet[(b1 & 0x0f) << 2];
			output += '=';
		}

		return output;
	}

	std::string
	decodeBase64 (const std::string & encoded) noexcept
	{
		/* Reverse lookup table: character -> 6-bit value, 0xFF marks a non-alphabet character.
		 * Built once on first use (thread-safe local static initialization). */
		static const auto lookup = [] {
			std::array< uint8_t, 256 > table{};
			table.fill(0xFF);

			constexpr std::string_view alphabet{"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"};

			for ( size_t index = 0; index < alphabet.size(); ++index )
			{
				table[static_cast< unsigned char >(alphabet[index])] = static_cast< uint8_t >(index);
			}

			return table;
		}();

		std::string output;
		output.reserve((encoded.size() / 4) * 3);

		uint32_t buffer = 0;
		int32_t bits = 0;

		for ( const char character : encoded )
		{
			/* Padding marks the end of the meaningful data. */
			if ( character == '=' )
			{
				break;
			}

			const auto value = lookup[static_cast< unsigned char >(character)];

			/* Skip whitespace / line breaks / any invalid character (tolerant decoding). */
			if ( value == 0xFF )
			{
				continue;
			}

			buffer = (buffer << 6) | value;
			bits += 6;

			if ( bits >= 8 )
			{
				bits -= 8;
				output += static_cast< char >((buffer >> bits) & 0xFF);
			}
		}

		return output;
	}

	std::vector< std::string >
	extractTags (const std::string & input, const std::array< char, 2 > & delimiters, bool removeDelimiters) noexcept
	{
		std::vector< std::string > list;

		size_t lastOffset = 0;

		while ( true )
		{
			const auto startPos = input.find_first_of(delimiters[0], lastOffset);

			if ( startPos == std::string::npos )
			{
				break;
			}

			lastOffset = input.find_first_of(delimiters[1], startPos);

			if ( lastOffset == std::string::npos )
			{
				break;
			}

			const auto offset = startPos + 1;

			if ( removeDelimiters )
			{
				list.emplace_back(input.substr(offset, lastOffset - offset));
			}
			else
			{
				list.emplace_back(input.substr(offset - 1, lastOffset - offset + 2));
			}
		}

		return list;
	}
}
