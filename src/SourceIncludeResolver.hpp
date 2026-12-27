/*
 * src/SourceIncludeResolver.hpp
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
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace EmEn::Base
{
	/**
	 * @brief Assembles a source file (GLSL) and the files it includes into ONE text, which still says where each line
	 * comes from.
	 *
	 * Only `#include "path"` at the beginning of a line is an include. A path is always relative to the same root, whatever
	 * the including file, and never leaves it (IO::confinedPath()). Each file is emitted with an include guard, not
	 * dropped at its second occurrence: the first one may sit in a branch the preprocessor removes.
	 *
	 * Each file has a number, derived from its path, that `#line` directives give to the compiler as the source string
	 * number. The text carries its own table of files as comments (`// EMEN_SOURCE_FILE <number> <path>`), so an error
	 * message can be translated from the text alone: Translator.
	 *
	 * The result may be embedded in a larger, generated text. Its last line marks where the generated text resumes:
	 * restoreGeneratedLines(), called on the whole text, gives those lines their real numbers back. The macros the files
	 * define end with them (`#undef`): the generated text that follows is not rewritten by a `#define N 4`.
	 *
	 * @note A trust boundary: the files are data. Every limit below is a refusal, never an abort.
	 * @note Stateless. The functions may be called from any thread.
	 */
	class SourceIncludeResolver final
	{
		public:

			/** @brief The size of one file, in bytes. */
			static constexpr size_t MaxFileSize{size_t{1024} * 1024};
			/** @brief The size of the assembled text, in bytes. */
			static constexpr size_t MaxTotalSize{size_t{4} * 1024 * 1024};
			/** @brief The nesting of the includes, the root file being at 1. */
			static constexpr size_t MaxDepth{32};
			/** @brief The number of emitted files, repetitions included. */
			static constexpr size_t MaxEmittedFiles{1024};
			/** @brief The length of an include path, in bytes. */
			static constexpr size_t MaxPathLength{512};

			/** @brief A word the files may not use, outside the comments. */
			struct RefusedWord
			{
				std::string_view word; ///< A whole identifier.
				std::string_view reason; ///< Ends the message of the refusal: "main.glsl:3: 'word' is refused: reason".
			};

			/** @brief A file that takes part in the assembled text. */
			struct File
			{
				std::string path; ///< Relative to the root, normalized, '/' separated, UTF-8.
				uint32_t number{0}; ///< The source string number of its `#line` directives, never 0.
			};

			/** @brief An assembled text. */
			struct Result
			{
				std::string code;
				std::vector< File > files; ///< Each file once, the root first, then in order of appearance.
			};

			/**
			 * @brief Gives the content of a file, or nothing when it does not exist or cannot be read.
			 * @note Called once per file and per resolution, with a normalized path inside the root.
			 */
			using Reader = std::function< std::optional< std::string > (const std::string & path) >;

			/** @brief Deleted: there is only static functions. */
			SourceIncludeResolver () = delete;

			/**
			 * @brief Assembles a file and everything it includes.
			 * @param rootPath The path of the file, relative to the root.
			 * @param reader Gives the content of the files.
			 * @param error Receives the reason of a refusal: the file, the line, what is wrong.
			 * @param refusedWords The words the files may not use. Default none.
			 * @note The refused words guard against a mistake, not against malice: the preprocessor is not run, two halves pasted
			 * by a macro are not seen.
			 * @return std::optional< Result > Nothing on a refusal: a file missing or too large, a path out of the root, a cycle, a
			 * malformed directive, a comment left open, a NUL byte, a refused word, a limit reached, macros that make more words than
			 * SourceMacroMeter::MaxExpandedWords.
			 */
			[[nodiscard]]
			static std::optional< Result > resolve (const std::string & rootPath, const Reader & reader, std::string & error, std::span< const RefusedWord > refusedWords = {}) noexcept;

			/**
			 * @brief Gives the generated lines that follow an embedded text their real numbers back.
			 * @param code The whole text, as handed to the compiler.
			 * @return std::string The same text, with the same number of lines.
			 */
			[[nodiscard]]
			static std::string restoreGeneratedLines (std::string_view code) noexcept;

			/** @brief A compiler message whose position was translated. */
			struct Message
			{
				std::string text; ///< The message; "file:line" replaces "number:line" for a line of a file.
				size_t line{0}; ///< The 1-based line in the whole text, 0 when the message has no known position.
			};

			/** @brief Translates the positions of the messages glslang gives for one text. */
			class Translator final
			{
				public:

					/**
					 * @brief Constructs a translator.
					 * @param code The text handed to the compiler, after restoreGeneratedLines(). It must outlive the translator.
					 */
					explicit
					Translator (std::string_view code) noexcept
						: m_code{code}
					{

					}

					/**
					 * @brief Translates one line of the compiler's log ("ERROR: <number>:<line>: …").
					 * @param message The line.
					 * @return Message
					 */
					[[nodiscard]]
					Message translate (std::string_view message) const noexcept;

				private:

					std::string_view m_code;
			};
	};
}
