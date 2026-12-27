/*
 * src/SourceMacroMeter.hpp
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
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace EmEn::Base
{
	/**
	 * @brief Counts the words the macros of a source text (GLSL) make, before a compiler expands them.
	 *
	 * Twenty macros that each name the previous one twice make a million copies of the first: the compiler takes all the
	 * memory, or never ends. This class expands the macros the way glslang does (the arguments first, no macro inside its own
	 * expansion, '##') without keeping the text, and stops at a limit. Where glslang leaves the C standard, glslang is followed.
	 *
	 * The conditions (`#if`) are not evaluated: a line of an inactive branch is counted, and a macro defined several times
	 * counts for the sum of its definitions.
	 *
	 * @note It guards against a mistake, not against malice: the macros and the calls of the text around the files are not seen.
	 * @note Not thread-safe: one object, one text, one thread.
	 */
	class SourceMacroMeter final
	{
		public:

			/**
			 * @brief The words the macros may make in one text.
			 * @note Measured on glslang 16.6 (2026-12-27): 9.4 million words take 3.2 GiB and 4.3 s, about 340 bytes and half a
			 * microsecond a word. This limit costs about 100 MiB and a tenth of a second.
			 */
			static constexpr size_t MaxExpandedWords{size_t{256} * 1024};
			/** @brief The nesting of the calls written as arguments of other calls: F(F(F(x))) is 3. glslang stops at 200. */
			static constexpr size_t MaxNesting{128};

			/** @brief Where a line comes from: given to addLine(), given back by a refusal. */
			struct Origin
			{
				size_t line{0};
				uint32_t file{0};
			};

			/** @brief Why a text is refused, and where. */
			struct Refusal
			{
				std::string macro; ///< The macro written in the text whose expansion reaches the limit.
				Origin origin;
				bool isTooDeep{false}; ///< True for MaxNesting, false for MaxExpandedWords.
			};

			/** @brief Constructs a meter without any line. */
			SourceMacroMeter () noexcept;

			/**
			 * @brief Adds a line of code: the macro it defines, or the words it uses.
			 * @param code The whole line, without its comments, the continued lines joined.
			 * @param origin Where the line comes from.
			 */
			void addLine (std::string_view code, const Origin & origin) noexcept;

			/**
			 * @brief Expands the macros of the lines added so far.
			 * @return std::optional< Refusal > Nothing when the text stays under the limits.
			 */
			[[nodiscard]]
			std::optional< Refusal > measure () noexcept;

			/**
			 * @brief Returns the number of words the macros made in the last measure(), what was read to get them included.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			expandedWords () const noexcept
			{
				return m_expandedWords;
			}

		private:

			class Expansion;

			/** @brief A word, a number or a sign. */
			struct Token
			{
				uint32_t atom{0}; ///< Index in m_texts.
				bool isIdentifier{false};
				bool isFinal{false}; ///< Comes from an argument already expanded: not expanded again.

				[[nodiscard]]
				bool operator== (const Token & other) const noexcept = default;
			};

			struct Definition
			{
				std::vector< uint32_t > parameters; ///< Atoms.
				std::vector< Token > body;
				bool isFunction{false};

				[[nodiscard]]
				bool operator== (const Definition & other) const noexcept = default;
			};

			/** @brief The first token of a line. */
			struct Line
			{
				size_t firstToken{0};
				Origin origin;
			};

			/* The atoms of the signs the expansion looks at, in the order the constructor adds them. */
			static constexpr uint32_t OpenAtom{0};
			static constexpr uint32_t CloseAtom{1};
			static constexpr uint32_t CommaAtom{2};
			static constexpr uint32_t PasteAtom{3};

			/** @brief Returns the atom of a text, added at its first use. */
			[[nodiscard]]
			uint32_t atomOf (std::string_view text) noexcept;

			/** @brief Cuts a text into tokens. In the body of a macro, "##" is one token and '#' alone is dropped. */
			void tokenize (std::string_view text, bool isBody, std::vector< Token > & tokens) noexcept;

			/** @brief Reads what follows "#define". A malformed definition is dropped: the compiler refuses it. */
			void addDefinition (std::string_view text) noexcept;

			std::map< std::string, uint32_t, std::less<> > m_atoms;
			std::vector< std::string > m_texts; ///< By atom.
			std::vector< std::vector< Definition > > m_definitions; ///< By atom; shorter than m_texts.
			std::vector< Token > m_tokens; ///< The code, outside the definitions.
			std::vector< Line > m_lines; ///< Sorted by firstToken.
			size_t m_expandedWords{0};
	};
}
