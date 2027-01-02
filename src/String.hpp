/*
 * src/String.hpp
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

/* Project configuration. */
#include "emeraude_platform.hpp"

/* STL inclusions. */
#include <array>
#include <cerrno> // IWYU pragma: keep (errno, ERANGE: the macOS toNumber() path)
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <type_traits>
#include <vector>

/* Local inclusions. */
#include "BaseUtility.hpp"

#if IS_WINDOWS
#undef min
#undef max
#endif

namespace EmEn::Base::String
{
	static constexpr auto Empty = "";
	static constexpr auto WhiteCharsList = " \f\n\r\t\v";

	/** @brief Enumerates how to operate on a string. */
	enum class Side : uint8_t
	{
		Right,
		Left,
		Both
	};

	/**
	 * @brief Returns an incremental label.
	 * @tparam integer_t The type of integral number. Default uint32_t.
	 * @param label The base label.
	 * @param count A reference to a counter. This will be used next to the label then incremented.
	 * @return std::string
	 */
	template< typename integer_t = uint32_t >
	[[nodiscard]]
	std::string
	numericLabel (const std::string & label, integer_t count) noexcept requires(std::is_integral_v< integer_t >)
	{
		return label + std::to_string(count);
	}

	/**
	 * @brief Returns an incremental label.
	 * @tparam integer_t The type of integral number. Default uint32_t.
	 * @param label The base label.
	 * @param count A reference to a counter. This will be used next to the label then incremented.
	 * @return std::string
	 */
	template< typename integer_t = uint32_t >
	[[nodiscard]]
	std::string
	incrementalLabel (const std::string & label, integer_t & count) noexcept requires (std::is_integral_v< integer_t >)
	{
		return label + std::to_string(count++);
	}

	/**
	 * @brief Returns a string cleaned from white char at the beginning and/or the end.
	 * @param source A reference to the input string.
	 * @param list A list of characters to remove. Default the regular white characters.
	 * @param trimType From where removing chars off the string. Default Side::Both.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string trim (const std::string & source, const char * list = WhiteCharsList, Side trimType = Side::Both) noexcept;

	/**
	 * @brief Adds a padding to a string to meet the desired size.
	 * @TODO Allow the pad parameter to be a string instead of only a char.
	 * @param source A reference to the input string.
	 * @param size The final size of the string, if the input string is greater or equals in size, the function will return the string.
	 * @param pad The char to pad with.
	 * @param padType Where to add chars to the string. Default Side::Right.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string pad (const std::string & source, size_t size, char pad = ' ', Side padType = Side::Right) noexcept;

	/**
	 * @brief Splits a string into multiple others using a separator.
	 * @param source A reference to the input string.
	 * @param separator A character to use as a separator.
	 * @param keepEmpty Keep empty part after splitting. Default true.
	 * @param limit Limits the number of split. Default MAXIMUM.
	 * @return std::vector< std::string >
	 */
	[[nodiscard]]
	std::vector< std::string > explode (const std::string & source, char separator, bool keepEmpty = true, unsigned int limit = std::numeric_limits< unsigned int >::max()) noexcept;

	/**
	 * @brief Splits a string into multiple others using a separator.
	 * @param source A reference to the input string.
	 * @param separator A reference to a string to use as a separator.
	 * @param keepEmpty Keep empty part after splitting. Default true.
	 * @param limit Limits the number of split. Default MAXIMUM.
	 * @return std::vector< std::string >
	 */
	[[nodiscard]]
	std::vector< std::string > explode (const std::string & source, const std::string & separator, bool keepEmpty = true, unsigned int limit = std::numeric_limits< unsigned int >::max()) noexcept;

	/**
	 * @brief Joins a list of string to a single string.
	 * @param list A reference to a vector of string.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string implode (const std::vector< std::string > & list) noexcept;

	/**
	 * @brief Joins a list of string to a single string using a delimiter between parts.
	 * @tparam delimiter_t The type of value to insert as delimiter.
	 * @param list A reference to a vector of string.
	 * @param delimiter A reference to a value to insert between each part.
	 * @param ignoreEmpty If true, empty strings in the list are skipped (default: false).
	 * @return std::string
	 */
	template< typename delimiter_t >
	[[nodiscard]]
	std::string
	implode (const std::vector< std::string > & list, const delimiter_t & delimiter, bool ignoreEmpty = false) noexcept
	{
		if ( list.empty() )
		{
			return {};
		}

		std::stringstream output;
		bool isFirst = true;

		for ( const auto & item : list )
		{
			if ( ignoreEmpty && item.empty() )
			{
				continue;
			}

			if ( !isFirst )
			{
				output << delimiter;
			}

			output << item;
			isFirst = false;
		}

		return output.str();
	}

	/**
	 * @brief Returns the string in upper case.
	 * @note Byte-wise, in the C locale: only the ASCII letters change; a byte >= 0x80 (a UTF-8 sequence) is kept as is.
	 * @param source A reference to the input string.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string toUpper (const std::string & source) noexcept;

	/**
	 * @brief Returns the string in lower case.
	 * @note Byte-wise, in the C locale: only the ASCII letters change; a byte >= 0x80 (a UTF-8 sequence) is kept as is.
	 * @param source A reference to the input string.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string toLower (const std::string & source) noexcept;

	/**
	 * @brief Returns the string with the first char in upper case.
	 * @param source A reference to the input string.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string ucfirst (const std::string & source) noexcept;

	/**
	 * @brief Replaces a character by another one inside a string.
	 * @param search A character.
	 * @param replace A character.
	 * @param input A reference to the target string.
	 * @param limit The limit of search occurrence (0 = replace all, default).
	 * @return std::string
	 */
	[[nodiscard]]
	std::string replace (char search, char replace, const std::string & input, size_t limit = 0) noexcept;

	/**
	 * @brief Replaces a piece of string by another one inside a string.
	 * @param search A reference to a string to seek the part to replace.
	 * @param replace A reference to a string to set the replacing part.
	 * @param input A reference to the target string.
	 * @param limit The limit of search occurrence (0 = replace all, default).
	 * @return std::string
	 */
	[[nodiscard]]
	std::string replace (const std::string & search, const std::string & replace, const std::string & input, size_t limit = 0) noexcept;

	/**
	 * @brief Removes every occurrence of a character in a string and returns it.
	 * @param source A reference to the input string.
	 * @param character The character to remove.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string removeChars (const std::string & source, char character) noexcept;

	/**
	 * @brief Removes every occurrence from the character list in a string and returns it.
	 * @param source A reference to the input string.
	 * @param characters The character to remove.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string removeChars (const std::string & source, const std::string & characters) noexcept;

	/**
	 * @brief Removes the file extension in string representing a filepath.
	 * @param input A reference to a string.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string removeFileExtension (const std::string & input) noexcept;

	/**
	 * @brief Extracts the filename from a filepath.
	 * @param input A reference to a string.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string extractFilename (const std::string & input) noexcept;

	/**
	 * @brief Returns a string with only numbers present in the input string.
	 * @param input A reference to a string.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string extractNumbers (const std::string & input) noexcept;

	/**
	 * @brief Extracts a list of tag from a string.
	 * @param input A reference to a string.
	 * @param delimiters A reference to an array of two chars to set the tag delimiter. Default '{', '}'.
	 * @param removeDelimiters Do not include the delimiters with the extracted tags. Default false.
	 * @return std::vector< std::string >
	 */
	[[nodiscard]]
	std::vector< std::string > extractTags (const std::string & input, const std::array< char, 2 > & delimiters = {'{', '}'}, bool removeDelimiters = false) noexcept;

	/**
	 * @brief Returns the left part of match in source string.
	 * @param source A reference to the string.
	 * @param match A reference to a string for the matching part.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string left (const std::string & source, const std::string & match) noexcept;

	/**
	 * @brief Returns the right part of match in source string.
	 * @param source A reference to the string.
	 * @param match A reference to a string for the matching part.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string right (const std::string & source, const std::string & match) noexcept;

#if __cplusplus < 202002L /* C++20 feature */
	/**
	 * @brief Returns whether the string starts with a piece of another string.
	 * @param source A reference to the string.
	 * @param piece A reference to a string for the matching part.
	 * @return bool
	 */
	[[nodiscard]]
	inline
	bool
	startsWith (const std::string & source, const std::string & piece) noexcept
	{
		return source.rfind(piece, 0) == 0;
	}

	/**
	 * @brief Returns whether the string ends with a piece of another string.
	 * @param source A reference to the string.
	 * @param piece A reference to a string for the matching part.
	 * @return bool
	 */
	[[nodiscard]]
	inline
	bool
	endsWith (const std::string & source, const std::string & piece) noexcept
	{
		return source.find(piece, 0) == source.size() - piece.size();
	}
#endif

#if __cplusplus < 202302L /* C++23 feature */
	/**
	 * @brief Returns whether a piece of string is part of the source string.
	 * @param source A reference to the string.
	 * @param piece A reference to a string for the matching part.
	 * @return bool
	 */
	[[nodiscard]]
	inline
	bool
	contains (const std::string & source, const std::string & piece) noexcept
	{
		return source.find(piece) != std::string::npos;
	}
#endif

	/**
	 * @brief Returns a multibyte character stored in a string from Unicode code.
	 * @param unicode The code of the character in the Unicode (BE).
	 * @return std::string
	 */
	[[nodiscard]]
	std::string unicodeToUTF8 (unsigned int unicode) noexcept;

	/**
	 * @brief Decodes one character of a UTF-8 text, never failing: an invalid sequence gives U+FFFD.
	 * @note Strict decoding (RFC 3629): an overlong form, an encoded surrogate (CESU-8), a code point past U+10FFFF, a
	 * stray continuation byte and a truncated sequence are invalid; each maximal invalid subpart gives one U+FFFD, and the
	 * next call resumes right after it. The one decoder of the cascade: utf8ToUTF16() is built on it.
	 * @pre offset < utf8.size().
	 * @param utf8 The UTF-8 bytes (an embedded NUL is a character).
	 * @param offset The offset of the character's first byte, moved to the next character (always forward).
	 * @return char32_t
	 */
	[[nodiscard]]
	char32_t decodeUTF8 (std::string_view utf8, size_t & offset) noexcept;

	/**
	 * @brief Converts UTF-8 to UTF-16, never failing: every invalid sequence becomes U+FFFD.
	 * @note Strict decoding: the rules of decodeUTF8(), one U+FFFD for each maximal invalid subpart.
	 * Behind IO::u8path() on Windows, where MSVC's char8_t path conversion throws on invalid UTF-8 (an abort).
	 * @param utf8 The UTF-8 bytes (an embedded NUL is kept).
	 * @return std::u16string
	 */
	[[nodiscard]]
	std::u16string utf8ToUTF16 (std::string_view utf8) noexcept;

	/**
	 * @brief Converts UTF-16 to UTF-8, never failing: a lone surrogate becomes U+FFFD.
	 * @note Behind IO::toU8String() on Windows, where MSVC's path::u8string() throws on a lone surrogate (NTFS allows
	 * one in a file name).
	 * @param utf16 The UTF-16 code units.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string utf16ToUTF8 (std::u16string_view utf16) noexcept;

	/**
	 * @brief Checks that bytes are strict UTF-8 (RFC 3629, the rules of utf8ToUTF16()).
	 * @note For a trust boundary that must refuse what a third-party API would THROW on (MSVC's char8_t path
	 * conversion, an abort with exceptions off). A genuine U+FFFD in the input is valid. Cold path: it allocates.
	 * @param utf8 The bytes to check (an embedded NUL is valid).
	 * @return bool
	 */
	[[nodiscard]]
	bool isValidUTF8 (std::string_view utf8) noexcept;

	/**
	 * @brief Encodes a byte buffer to a standard Base64 string (RFC 4648 alphabet, '=' padding).
	 * @param data The bytes to encode (read in place: no copy).
	 * @return std::string
	 */
	[[nodiscard]]
	std::string encodeBase64 (std::span< const std::byte > data) noexcept;

	/**
	 * @brief Encodes a byte buffer held in a string (may hold arbitrary binary data) to a standard Base64 string.
	 * @param data The bytes to encode (read in place: no copy).
	 * @return std::string
	 */
	[[nodiscard]]
	inline
	std::string
	encodeBase64 (std::string_view data) noexcept
	{
		return encodeBase64(std::as_bytes(std::span< const char >{data.data(), data.size()}));
	}

	/**
	 * @brief Encodes an unsigned byte buffer (an image file, a blob) to a standard Base64 string.
	 * @param data The bytes to encode (read in place: no copy).
	 * @return std::string
	 */
	[[nodiscard]]
	inline
	std::string
	encodeBase64 (std::span< const uint8_t > data) noexcept
	{
		return encodeBase64(std::as_bytes(data));
	}

	/**
	 * @brief Decodes a standard Base64 string back to its raw bytes.
	 * @note Whitespace and other non-alphabet characters are skipped; decoding stops at the first '=' padding.
	 * The returned string is a raw byte container (may hold arbitrary binary data).
	 * @param encoded A reference to the Base64-encoded string.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string decodeBase64 (const std::string & encoded) noexcept;

	/**
	 * @brief Parses a WHOLE text as one finite float, strictly and whatever the process locale.
	 * @note The checked counterpart of toNumber< float >(), which answers 0 on a text that is no number. Accepted:
	 * an optional '-', digits with an optional '.' fraction, an optional exponent ("-0.25", "16.5", "1e-3",
	 * ".5"). Refused: an empty text, a leading '+', any space, a hexadecimal form, "inf" / "nan", anything
	 * after the number, a value that overflows or underflows a float.
	 * @note std::from_chars() where the platform ships its float overload; parseFloatPortable() elsewhere (macOS:
	 * that overload needs a deployment target of 26.0). Both give the same answer on every text.
	 * @param text The text.
	 * @return std::optional< float > Nothing when the text is not exactly one finite float.
	 */
	[[nodiscard]]
	std::optional< float > parseFloat (std::string_view text) noexcept;

	/**
	 * @brief Returns the SHORTEST decimal text that parseFloat() reads back as the same float, whatever the process
	 * locale ("16.5", "23.99", "-0.25", "1e-07").
	 * @note std::to_chars() where the platform ships its float overload; floatToShortestStringPortable() elsewhere
	 * (macOS: that overload needs a deployment target of 13.3). ⚠️ Both round-trip; the two may choose a different
	 * notation for the same value (fixed against scientific) on very large or very small numbers.
	 * @param value The value.
	 * @return std::string "nan", "inf" or "-inf" for a value that is not finite.
	 */
	[[nodiscard]]
	std::string floatToShortestString (float value) noexcept;

	/**
	 * @brief The portable path of parseFloat(): the classic-locale stream extraction behind the same strict syntax.
	 * @note Compiled and TESTED on every platform, used by parseFloat() where float std::from_chars() is missing.
	 * @param text The text.
	 * @return std::optional< float >
	 */
	[[nodiscard]]
	std::optional< float > parseFloatPortable (std::string_view text) noexcept;

	/**
	 * @brief The portable path of floatToShortestString(): the classic-locale stream insertion at a growing
	 * precision (1 to 9 significant digits), the first text that reads back as the same float.
	 * @note Compiled and TESTED on every platform, used by floatToShortestString() where float std::to_chars() is
	 * missing.
	 * @param value The value.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string floatToShortestStringPortable (float value) noexcept;

	/**
	 * @brief Converts a string into a number.
	 * @tparam number_t The type of number.
	 * @warning This function is intended to be used within a number based template.
	 * If you know exactly the type of number you need, consider using the STL functions directly.
	 * @param stringValue A reference to a string.
	 * @return number_t
	 */
	template< typename number_t >
	[[nodiscard]]
	number_t
	toNumber (const std::string & stringValue) noexcept requires (std::is_arithmetic_v< number_t >)
	{
#if defined(__APPLE__) && defined(__MACH__)
		/* macOS fallback: use C API which doesn't throw exceptions */

		if ( stringValue.empty() )
		{
			return 0;
		}

		const char * str = stringValue.c_str();
		char* endptr = nullptr;
		errno = 0;

		if constexpr ( std::is_same_v< number_t, float > )
		{
			const float result = std::strtof(str, &endptr);
			if ( endptr == str || errno == ERANGE )
			{
				return 0;
			}
			return result;
		}
		else if constexpr ( std::is_same_v< number_t, double > )
		{
			const double result = std::strtod(str, &endptr);
			if ( endptr == str || errno == ERANGE )
			{
				return 0;
			}
			return result;
		}
		else if constexpr ( std::is_same_v< number_t, long double > )
		{
			const long double result = std::strtold(str, &endptr);
			if ( endptr == str || errno == ERANGE )
			{
				return 0;
			}
			return result;
		}
		else if constexpr ( std::is_integral_v< number_t > )
		{
			if constexpr ( std::is_unsigned_v< number_t > )
			{
				const unsigned long long result = std::strtoull(str, &endptr, 10);
				if ( endptr == str || errno == ERANGE )
				{
					return 0;
				}

				if ( result > std::numeric_limits< number_t >::max() )
				{
					return 0;
				}

				return static_cast< number_t >(result);
			}
			else
			{
				const long long result = std::strtoll(str, &endptr, 10);
				if ( endptr == str || errno == ERANGE )
				{
					return 0;
				}

				if ( result < std::numeric_limits< number_t >::min() || result > std::numeric_limits< number_t >::max() )
				{
					return 0;
				}

				return static_cast< number_t >(result);
			}
		}
		else
		{
			return 0;
		}
#else
		/* Modern platforms: use std::from_chars (no exceptions, faster) */

		if ( stringValue.empty() )
		{
			return 0;
		}

		const char * start = stringValue.data();
		const char * end = start + stringValue.size();
		number_t result{};

		/* NOTE: One call for every arithmetic type (the requires clause): std::from_chars has the integral and the
		 * floating-point overloads (the latter requires C++17 and good library support). No type dispatch followed
		 * by a fallback 'return', which is unreachable code for MSVC C4702. */
		auto [ptr, ec] = std::from_chars(start, end, result);

		if ( ec == std::errc::invalid_argument || ec == std::errc::result_out_of_range )
		{
			return 0;
		}

		return result;
#endif
	}

	/**
 	 * @brief Converts a floating point number into a boolean.
	 * @tparam number_t The type of floating point number. Default float.
	 * @param value The value to converts.
	 * @return bool
	 */
	template< typename number_t = float >
	[[nodiscard]]
	bool
	toBool (number_t value) noexcept requires (std::is_floating_point_v< number_t >)
	{
		return !Utility::isZero(value);
	}

	/**
	 * @brief Converts an integer into a boolean.
	 * @tparam integer_t The type of integral number. Default int.
	 * @param value The value to converts.
	 * @return bool
	 */
	template< typename integer_t = int >
	[[nodiscard]]
	bool
	toBool (integer_t value) noexcept requires (std::is_integral_v< integer_t >)
	{
		return value != 0;
	}

	/**
	 * @brief Converts a string into a boolean.
	 * @param value A reference to a string.
	 * @return bool
	 */
	[[nodiscard]]
	bool toBool (std::string value) noexcept;

	/**
	 * @brief Concatenates any number of string-like parts with ONE allocation: the exact total size is reserved, then
	 * every part is appended (a chain of operator+ allocates a temporary per step).
	 * @pre A `const char *` part is not null (as for std::string_view).
	 * @tparam parts_t The part types, each convertible to std::string_view (std::string, literals, C-strings, views).
	 * @param parts The parts, in order.
	 * @return std::string
	 */
	template< typename... parts_t >
	requires ( std::is_convertible_v< const parts_t &, std::string_view > && ... )
	[[nodiscard]]
	std::string
	concatenate (const parts_t & ... parts) noexcept
	{
		const std::array< std::string_view, sizeof...(parts_t) > views{std::string_view{parts}...};

		size_t totalSize = 0;

		for ( const auto view : views )
		{
			totalSize += view.size();
		}

		std::string result;
		result.reserve(totalSize);

		for ( const auto view : views )
		{
			result.append(view);
		}

		return result;
	}

	/**
	 * @brief Concatenates two C-strings.
	 * @pre Neither pointer is null.
	 * @param strA A C-String
	 * @param strB A C-String
	 * @return std::string
	 */
	[[nodiscard]]
	inline
	std::string
	concat (const char * strA, const char * strB) noexcept
	{
		return concatenate(strA, strB);
	}

	/**
	 * @brief Concatenates something to a string.
	 * @tparam data_t The type of data.
	 * @param str A C-String
	 * @param append A value to appends
	 * @return std::string
	 */
	template< typename data_t >
	[[nodiscard]]
	std::string
	concat (const char * str, data_t append) noexcept
	{
		return concatenate(str, std::to_string(append));
	}

	/**
	 * @brief Concatenates a C-string to a string.
	 * @param str A reference to a string.
	 * @param append A C-string to append
	 * @return std::string
	 */
	[[nodiscard]]
	inline
	std::string
	concat (const std::string & str, const char * append) noexcept
	{
		return concatenate(str, append);
	}

	/**
	 * @brief Concatenates something to a string.
	 * @tparam data_t The type of data.
	 * @param str A reference to a string.
	 * @param append A value to appends
	 * @return std::string
	 */
	template< typename data_t >
	[[nodiscard]]
	std::string
	concat (const std::string & str, data_t append) noexcept
	{
		return concatenate(str, std::to_string(append));
	}

	/**
	 * @brief Appends something to a string.
	 * @tparam data_t The type of data.
	 * @param str A C-String
	 * @param append A value to appends
	 * @return std::string
	 */
	template< typename data_t >
	[[nodiscard]]
	std::string
	append (const char * str, data_t append) noexcept
	{
		return std::string(str) + std::to_string(append);
	}

	/**
	 * @brief Appends something to a string.
	 * @tparam data_t The type of data.
	 * @param str A reference to a string.
	 * @param append A value to appends
	 * @return std::string
	 */
	template< typename data_t >
	[[nodiscard]]
	std::string &
	append (std::string & str, data_t append) noexcept
	{
		//return str += std::to_string(append);
		return str.append(std::to_string(append));
	}

	/**
	 * @brief Converts a type to a string.
	 * @tparam data_t The type of data.
	 * @param value The value to convert.
	 * @return std::string
	 */
	template< typename data_t >
	[[nodiscard]]
	std::string
	to_string (data_t value) noexcept
	{
		return std::to_string(value);
	}

	/**
	 * @brief Converts a pointer to a string.
	 * @param value A pointer.
	 * @return std::string
	 */
	template<>
	[[maybe_unused]]
	[[nodiscard]]
	inline
	std::string
	to_string< void * > (void * value) noexcept
	{
		return '@' + std::to_string(reinterpret_cast< std::intptr_t >(value));
	}

	/**
	 * @brief Converts a const pointer to a string.
	 * @param value A pointer.
	 * @return std::string
	 */
	template<>
	[[maybe_unused]]
	[[nodiscard]]
	inline
	std::string
	to_string< const void * > (const void * value) noexcept
	{
		return '@' + std::to_string(reinterpret_cast< std::intptr_t >(value));
	}

	/**
	 * @brief Converts a boolean to a string.
	 * @param value A boolean.
	 * @return std::string
	 */
	template<>
	[[maybe_unused]]
	[[nodiscard]]
	inline
	std::string
	to_string (bool value) noexcept
	{
		return value ? "true" : "false";
	}

	/**
	 * @brief Converts a thread id to a string.
	 * @param value A thread id.
	 * @return std::string
	 */
	template<>
	[[maybe_unused]]
	[[nodiscard]]
	inline
	std::string
	to_string< std::thread::id > (std::thread::id value) noexcept
	{
		std::stringstream output;

		output << value;

		return output.str();
	}

	/**
	 * @brief Serializes a vector to a string.
	 * @tparam data_t The type of data in the vector.
	 * @param source A reference to a vector.
	 * @return std::string
	 */
	template< typename data_t >
	[[nodiscard]]
	std::string
	serializeVector (const std::vector< data_t > & source)
	{
		return {reinterpret_cast< const char * >(source.data()), source.size() * sizeof(data_t)};
	}

	/**
	 * @brief Deserializes a string to a vector.
	 * @tparam data_t The type of data in the vector.
	 * @param source A reference to a string
	 * @return std::vector< data_t >
	 */
	template< typename data_t >
	[[nodiscard]]
	std::vector< data_t >
	deserializeVector (const std::string & source)
	{
		std::vector< data_t > recoveredData;
		recoveredData.resize(source.size() / sizeof(data_t));

		if ( !recoveredData.empty() )
		{
			/* Skip when empty: memcpy with a null pointer is UB even at size 0. Copy only
			 * whole elements (capacity), guarding a non-multiple source size from overflow. */
			std::memcpy(recoveredData.data(), source.data(), recoveredData.size() * sizeof(data_t));
		}

		return recoveredData;
	}
}
