/*
 * src/SourceIncludeResolver.cpp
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

#include "SourceIncludeResolver.hpp"

/* STL inclusions. */
#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Hash/FNV1a.hpp"
#include "IO/IO.hpp"
#include "SourceMacroMeter.hpp"
#include "SourceText.hpp"

namespace EmEn::Base
{
	using SourceText::Blanks;
	using SourceText::isDigit;
	using SourceText::skipBlanks;
	using SourceText::takeWord;

	namespace
	{
		constexpr std::string_view FileMarker{"// EMEN_SOURCE_FILE "};
		constexpr std::string_view ResumeMarker{"// EMEN_RESUME_GENERATED_LINES"};
		constexpr std::string_view LineDirective{"#line "};

		/** @brief Takes the next line of a text, without its end, and moves past it. */
		[[nodiscard]]
		std::string_view
		takeLine (std::string_view & text) noexcept
		{
			const auto end = text.find('\n');
			const auto line = text.substr(0, end);

			text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);

			return line;
		}

		/** @brief Reads an unsigned number at the beginning of a text and moves past it. */
		template< typename number_t >
		[[nodiscard]]
		std::optional< number_t >
		takeNumber (std::string_view & text) noexcept
		{
			number_t value{0};

			const auto [end, error] = std::from_chars(std::to_address(text.cbegin()), std::to_address(text.cend()), value);

			if ( error != std::errc{} )
			{
				return std::nullopt;
			}

			text.remove_prefix(static_cast< size_t >(std::distance(std::to_address(text.cbegin()), end)));

			return value;
		}

		/** @brief The normalized form of a path that stays in the root, or nothing. */
		[[nodiscard]]
		std::optional< std::string >
		normalizePath (std::string_view path) noexcept
		{
			/* NOTE: A backslash separates directories on Windows only: the same file would not be found on the other OS. A
			 * control character would break the comment that carries the path. */
			const auto isRefused = [] (char character) {
				return character == '\\' || static_cast< unsigned char >(character) < 0x20U;
			};

			if ( path.empty() || path.size() > SourceIncludeResolver::MaxPathLength || std::ranges::any_of(path, isRefused) )
			{
				return std::nullopt;
			}

			const auto confined = IO::confinedPath({}, IO::u8path(std::string{path}));

			if ( !confined )
			{
				return std::nullopt;
			}

			auto normalized = IO::toGenericU8String(confined->lexically_normal());

			if ( normalized.empty() || normalized == "." || normalized.back() == '/' )
			{
				return std::nullopt;
			}

			return normalized;
		}

		/** @brief The source string number of a path: the same in every text, never 0 (the generated text). */
		[[nodiscard]]
		uint32_t
		fileNumber (const std::string & path) noexcept
		{
			const auto hash = static_cast< uint64_t >(Hash::FNV1a(path));
			const auto number = static_cast< uint32_t >((hash ^ (hash >> 32U)) & 0x7FFFFFFFU);

			return number == 0 ? 1U : number;
		}

		/**
		 * @brief Gives the code of a text without its comments, line after line, as a preprocessor sees it: a line continued by
		 * a backslash, or by a comment, goes on with the next one.
		 */
		class CodeTracker final
		{
			public:

				/** @brief Returns whether the next line starts outside any comment and is not the end of the previous one. */
				[[nodiscard]]
				bool
				atLineStart () const noexcept
				{
					return !m_isPending;
				}

				/** @brief Returns whether a block comment is open. */
				[[nodiscard]]
				bool
				insideBlock () const noexcept
				{
					return m_state == State::Block || m_state == State::BlockStar;
				}

				/** @brief Returns the line read so far, from its beginning. Whole when atLineStart(). */
				[[nodiscard]]
				std::string_view
				code () const noexcept
				{
					return m_code;
				}

				/** @brief Returns the number of the line where code() begins, 0 when it is blank. */
				[[nodiscard]]
				size_t
				firstLine () const noexcept
				{
					return m_firstLine;
				}

				/** @brief Reads a line. */
				void
				read (std::string_view line, size_t lineNumber) noexcept
				{
					if ( !m_isPending )
					{
						m_code.clear();
						m_firstLine = 0;
					}

					const auto isContinued = line.ends_with('\\');

					if ( isContinued )
					{
						line.remove_suffix(1);
					}

					for ( const auto character : line )
					{
						this->read(character);

						if ( m_firstLine == 0 && !m_code.empty() && Blanks.find(m_code.back()) == std::string_view::npos )
						{
							m_firstLine = lineNumber;
						}
					}

					if ( !isContinued )
					{
						this->endLine();
					}

					m_isPending = isContinued || this->insideBlock();
				}

			private:

				enum class State : uint8_t
				{
					Code,
					Slash, ///< After a '/' of the code: a comment may begin.
					LineComment,
					Block,
					BlockStar ///< After a '*' of a block comment: it may end.
				};

				void
				read (char character) noexcept
				{
					switch ( m_state )
					{
						case State::Code :
							if ( character == '/' )
							{
								m_state = State::Slash;
							}
							else
							{
								m_code += character;
							}
							break;

						case State::Slash :
							if ( character == '/' )
							{
								m_state = State::LineComment;
							}
							else if ( character == '*' )
							{
								/* NOTE: A comment separates two words. */
								m_code += ' ';
								m_state = State::Block;
							}
							else
							{
								m_code += '/';
								m_code += character;
								m_state = State::Code;
							}
							break;

						case State::LineComment :
							break;

						case State::Block :
							if ( character == '*' )
							{
								m_state = State::BlockStar;
							}
							break;

						case State::BlockStar :
							if ( character == '/' )
							{
								m_state = State::Code;
							}
							else if ( character != '*' )
							{
								m_state = State::Block;
							}
							break;
					}
				}

				void
				endLine () noexcept
				{
					if ( m_state == State::Slash )
					{
						m_code += '/';
					}

					m_state = this->insideBlock() ? State::Block : State::Code;
				}

				std::string m_code;
				size_t m_firstLine{0};
				State m_state{State::Code};
				bool m_isPending{false};
		};

		enum class Directive : uint8_t
		{
			None,
			Include,
			Malformed
		};

		/** @brief Reads an include directive. */
		[[nodiscard]]
		Directive
		readInclude (std::string_view line, std::string_view & path) noexcept
		{
			constexpr std::string_view Keyword{"include"};

			auto text = skipBlanks(line);

			if ( !text.starts_with('#') )
			{
				return Directive::None;
			}

			text = skipBlanks(text.substr(1));

			if ( !text.starts_with(Keyword) )
			{
				return Directive::None;
			}

			text.remove_prefix(Keyword.size());

			/* NOTE: "#include_next", "#includes"... another word: the compiler's business. */
			if ( !text.empty() && text.front() != '"' && text.front() != '<' && Blanks.find(text.front()) == std::string_view::npos )
			{
				return Directive::None;
			}

			text = skipBlanks(text);

			if ( !text.starts_with('"') )
			{
				return Directive::Malformed;
			}

			text.remove_prefix(1);

			const auto end = text.find('"');

			if ( end == std::string_view::npos )
			{
				return Directive::Malformed;
			}

			path = text.substr(0, end);

			const auto rest = skipBlanks(text.substr(end + 1));

			return rest.empty() || rest.starts_with("//") ? Directive::Include : Directive::Malformed;
		}

		/** @brief One resolution: its files, its text, its limits. */
		class Assembly final
		{
			public:

				/**
				 * @brief Emits a file and what it includes.
				 * @note One step a line or an end of file; the limits bound the number of steps.
				 * @param rootPath The normalized path of the file.
				 * @param reader Gives the content of the files.
				 * @param refusedWords The words the files may not use, alive during the call.
				 * @return bool False on a refusal, see error().
				 */
				[[nodiscard]]
				bool
				run (const std::string & rootPath, const SourceIncludeResolver::Reader & reader, std::span< const SourceIncludeResolver::RefusedWord > refusedWords) noexcept
				{
					m_refusedWords = refusedWords;

					this->enter(rootPath, {}, reader);

					while ( m_error.empty() && !m_openFiles.empty() )
					{
						if ( m_openFiles.back().remaining.empty() )
						{
							this->leave();
						}
						else
						{
							this->emitLine(reader);
						}

						if ( m_code.size() > SourceIncludeResolver::MaxTotalSize )
						{
							this->refuse("the assembled source is larger than " + std::to_string(SourceIncludeResolver::MaxTotalSize) + " bytes");
						}
					}

					if ( m_error.empty() )
					{
						this->measureMacros();
					}

					return m_error.empty();
				}

				/** @brief Returns the reason of the refusal, empty when there is none. */
				[[nodiscard]]
				const std::string &
				error () const noexcept
				{
					return m_error;
				}

				/** @brief Gives the assembled text away. */
				[[nodiscard]]
				SourceIncludeResolver::Result
				finish () noexcept
				{
					m_code += ResumeMarker;
					m_code += '\n';

					return {.code = std::move(m_code), .files = std::move(m_files)};
				}

			private:

				struct Content
				{
					std::string text;
					uint32_t number{0};
				};

				/** @brief A file being emitted. */
				struct OpenFile
				{
					std::string path;
					std::string_view remaining; ///< What is left to emit, in a text of m_contents.
					size_t lineNumber{0}; ///< The last line taken.
					uint32_t number{0};
					bool isRepeated{false}; ///< Its guard drops it: the macros of its lines are expanded once.
					CodeTracker tracker;
				};

				void
				refuse (std::string reason) noexcept
				{
					/* NOTE: The first reason is the cause. */
					if ( m_error.empty() )
					{
						m_error = std::move(reason);
					}
				}

				/** @brief Opens a file and emits what precedes its first line. */
				void
				enter (const std::string & path, const std::string & includedFrom, const SourceIncludeResolver::Reader & reader) noexcept
				{
					if ( std::ranges::find(m_openFiles, path, &OpenFile::path) != m_openFiles.cend() )
					{
						this->refuse("'" + path + "' includes itself (" + includedFrom + ")");

						return;
					}

					if ( m_openFiles.size() >= SourceIncludeResolver::MaxDepth )
					{
						this->refuse("the includes are nested too deep (" + includedFrom + ")");

						return;
					}

					if ( ++m_emittedFiles > SourceIncludeResolver::MaxEmittedFiles )
					{
						this->refuse("too many includes (" + includedFrom + ")");

						return;
					}

					const auto isRepeated = m_contents.contains(path);
					const auto * file = this->open(path, includedFrom, reader);

					if ( file == nullptr )
					{
						return;
					}

					const auto guard = "EMEN_FILE_" + std::to_string(file->number);

					m_code += FileMarker;
					m_code += std::to_string(file->number);
					m_code += ' ';
					m_code += path;
					m_code += "\n#ifndef ";
					m_code += guard;
					m_code += "\n#define ";
					m_code += guard;
					m_code += '\n';

					this->emitLineDirective(1, file->number);

					m_openFiles.emplace_back(OpenFile{.path = path, .remaining = file->text, .lineNumber = 0, .number = file->number, .isRepeated = isRepeated, .tracker = {}});
				}

				/** @brief Closes the current file and goes back to the one that includes it. */
				void
				leave () noexcept
				{
					const auto & file = m_openFiles.back();

					if ( file.tracker.insideBlock() )
					{
						this->refuse("'" + file.path + "' ends inside a /* comment");

						return;
					}

					/* The last line ends with a backslash. */
					if ( !file.tracker.atLineStart() )
					{
						this->inspect(file);
					}

					/* NOTE: The empty line: a content that ends with a backslash would swallow the directive. */
					m_code += "\n#endif\n";

					m_openFiles.pop_back();

					if ( !m_openFiles.empty() )
					{
						this->emitLineDirective(m_openFiles.back().lineNumber + 1, m_openFiles.back().number);

						return;
					}

					/* NOTE: A name that is not defined (an inactive branch) may be undefined too. */
					for ( const auto & macro : m_macros )
					{
						m_code += "#undef ";
						m_code += macro;
						m_code += '\n';
					}
				}

				/** @brief Refuses a text whose macros make more words than a compiler can take. */
				void
				measureMacros () noexcept
				{
					const auto refusal = m_macroMeter.measure();

					if ( !refusal )
					{
						return;
					}

					const auto fileIt = std::ranges::find(m_files, refusal->origin.file, &SourceIncludeResolver::File::number);
					const auto position = (fileIt != m_files.cend() ? fileIt->path : std::string{}) + ":" + std::to_string(refusal->origin.line);

					if ( refusal->isTooDeep )
					{
						this->refuse(position + ": the calls of the macro '" + refusal->macro + "' are nested deeper than " + std::to_string(SourceMacroMeter::MaxNesting));
					}
					else
					{
						this->refuse(position + ": the macros make more than " + std::to_string(SourceMacroMeter::MaxExpandedWords) + " words at '" + refusal->macro + "', the compiler would take all the memory");
					}
				}

				/** @brief Reads a whole line of code: the macro it defines, the words it uses. */
				void
				inspect (const OpenFile & file) noexcept
				{
					if ( !file.isRepeated )
					{
						m_macroMeter.addLine(file.tracker.code(), {.line = file.tracker.firstLine(), .file = file.number});
					}

					auto text = skipBlanks(file.tracker.code());

					if ( text.starts_with('#') )
					{
						auto directive = skipBlanks(text.substr(1));

						if ( takeWord(directive) == "define" )
						{
							directive = skipBlanks(directive);

							/* NOTE: The compiler refuses the other names in a definition: it would refuse them here again. */
							if ( const auto name = takeWord(directive); !name.empty() && !isDigit(name.front()) && !name.starts_with("GL_") )
							{
								m_macros.emplace(name);
							}
						}
					}

					while ( !m_refusedWords.empty() && !text.empty() )
					{
						auto word = takeWord(text);

						if ( word.empty() )
						{
							text.remove_prefix(1);

							continue;
						}

						/* NOTE: "1layout" is a number, then a word. */
						word.remove_prefix(static_cast< size_t >(std::ranges::distance(word | std::views::take_while(isDigit))));

						if ( const auto refusedIt = std::ranges::find(m_refusedWords, word, &SourceIncludeResolver::RefusedWord::word); refusedIt != m_refusedWords.end() )
						{
							this->refuse(file.path + ":" + std::to_string(file.tracker.firstLine()) + ": '" + std::string{word} + "' is refused: " + std::string{refusedIt->reason});

							return;
						}
					}
				}

				/** @brief Emits the next line of the current file, or opens the file it includes. */
				void
				emitLine (const SourceIncludeResolver::Reader & reader) noexcept
				{
					auto & file = m_openFiles.back();

					const auto line = takeLine(file.remaining);
					std::string_view includePath;

					++file.lineNumber;

					const auto directive = file.tracker.atLineStart() ? readInclude(line, includePath) : Directive::None;

					file.tracker.read(line, file.lineNumber);

					if ( directive == Directive::None )
					{
						m_code += line;
						m_code += '\n';

						if ( file.tracker.atLineStart() )
						{
							this->inspect(file);
						}

						return;
					}

					const auto position = file.path + ":" + std::to_string(file.lineNumber);

					if ( directive == Directive::Malformed )
					{
						this->refuse(position + ": malformed include, #include \"path\" is expected");

						return;
					}

					const auto normalized = normalizePath(includePath);

					if ( !normalized )
					{
						this->refuse(position + ": the path '" + std::string{includePath} + "' is refused (empty, absolute, out of the root, or written with a backslash)");

						return;
					}

					/* NOTE: 'file' is not used after this: the list of the open files grows. */
					this->enter(*normalized, "included from " + position, reader);
				}

				void
				emitLineDirective (size_t line, uint32_t number) noexcept
				{
					m_code += LineDirective;
					m_code += std::to_string(line) + " " + std::to_string(number) + "\n";
				}

				/** @brief Returns the content of a file, read at its first use. */
				[[nodiscard]]
				const Content *
				open (const std::string & path, const std::string & includedFrom, const SourceIncludeResolver::Reader & reader) noexcept
				{
					if ( const auto contentIt = m_contents.find(path); contentIt != m_contents.cend() )
					{
						return &contentIt->second;
					}

					auto text = reader(path);

					if ( !text )
					{
						this->refuse("unable to read '" + path + "'" + (includedFrom.empty() ? std::string{} : " (" + includedFrom + ")"));

						return nullptr;
					}

					if ( text->size() > SourceIncludeResolver::MaxFileSize )
					{
						this->refuse("'" + path + "' is larger than " + std::to_string(SourceIncludeResolver::MaxFileSize) + " bytes");

						return nullptr;
					}

					if ( text->find('\0') != std::string::npos )
					{
						this->refuse("'" + path + "' is not a text file (it holds a NUL byte)");

						return nullptr;
					}

					/* The byte-order mark some editors write, and the Windows ends of line. */
					if ( text->starts_with("\xEF\xBB\xBF") )
					{
						text->erase(0, 3);
					}

					std::erase(*text, '\r');

					const auto number = fileNumber(path);

					if ( const auto fileIt = std::ranges::find(m_files, number, &SourceIncludeResolver::File::number); fileIt != m_files.cend() )
					{
						this->refuse("'" + path + "' and '" + fileIt->path + "' get the same number: rename one of them");

						return nullptr;
					}

					m_files.emplace_back(SourceIncludeResolver::File{.path = path, .number = number});

					return &m_contents.emplace(path, Content{.text = std::move(*text), .number = number}).first->second;
				}

				std::string m_error;
				std::string m_code;
				std::vector< SourceIncludeResolver::File > m_files;
				std::map< std::string, Content > m_contents; ///< NOTE: A map: its elements do not move when it grows.
				std::vector< OpenFile > m_openFiles;
				std::set< std::string, std::less<> > m_macros; ///< NOTE: Sorted: the same input gives the same text.
				std::span< const SourceIncludeResolver::RefusedWord > m_refusedWords;
				SourceMacroMeter m_macroMeter;
				size_t m_emittedFiles{0};
		};
	}

	std::optional< SourceIncludeResolver::Result >
	SourceIncludeResolver::resolve (const std::string & rootPath, const Reader & reader, std::string & error, std::span< const RefusedWord > refusedWords) noexcept
	{
		error.clear();

		if ( reader == nullptr )
		{
			error = "no reader was given";

			return std::nullopt;
		}

		const auto normalized = normalizePath(rootPath);

		if ( !normalized )
		{
			error = "the path '" + rootPath + "' is refused";

			return std::nullopt;
		}

		Assembly assembly;

		if ( !assembly.run(*normalized, reader, refusedWords) )
		{
			error = assembly.error();

			return std::nullopt;
		}

		return assembly.finish();
	}

	std::string
	SourceIncludeResolver::restoreGeneratedLines (std::string_view code) noexcept
	{
		std::string output;
		output.reserve(code.size());

		for ( size_t lineNumber = 1; !code.empty(); ++lineNumber )
		{
			const auto isEnded = code.find('\n') != std::string_view::npos;
			const auto line = takeLine(code);

			if ( line == ResumeMarker )
			{
				output += LineDirective;
				output += std::to_string(lineNumber + 1) + " 0";
			}
			else
			{
				output += line;
			}

			if ( isEnded )
			{
				output += '\n';
			}
		}

		return output;
	}

	SourceIncludeResolver::Message
	SourceIncludeResolver::Translator::translate (std::string_view message) const noexcept
	{
		auto code = m_code;
		Message result{.text = std::string{message}, .line = 0};

		/* "ERROR: 12:34: text" */
		const auto separator = message.find(": ");

		if ( separator == std::string_view::npos )
		{
			return result;
		}

		auto text = message.substr(separator + 2);

		const auto number = takeNumber< uint32_t >(text);

		if ( !number || !text.starts_with(':') )
		{
			return result;
		}

		text.remove_prefix(1);

		const auto line = takeNumber< size_t >(text);

		if ( !line || !text.starts_with(':') )
		{
			return result;
		}

		/* Follow the numbering of the text down to that line. */
		uint32_t currentNumber = 0;
		size_t currentLine = 1;
		std::string_view path;
		/* NOTE: The lines emitted between a file marker and its "#line" (the include guard) are numbered after the line of the
		 * include: they carry the numbers of the including file's next lines. */
		auto insideHeader = false;

		for ( size_t physicalLine = 1; !code.empty(); ++physicalLine )
		{
			auto content = takeLine(code);

			if ( !insideHeader && currentNumber == *number && currentLine == *line && result.line == 0 && !content.starts_with(FileMarker) )
			{
				result.line = physicalLine;
			}

			++currentLine;

			if ( content.starts_with(LineDirective) )
			{
				insideHeader = false;

				content.remove_prefix(LineDirective.size());

				if ( const auto newLine = takeNumber< size_t >(content) )
				{
					currentLine = *newLine;

					content = skipBlanks(content);

					if ( const auto newNumber = takeNumber< uint32_t >(content) )
					{
						currentNumber = *newNumber;
					}
				}
			}
			else if ( content.starts_with(FileMarker) )
			{
				insideHeader = true;

				content.remove_prefix(FileMarker.size());

				if ( takeNumber< uint32_t >(content) == number )
				{
					path = skipBlanks(content);
				}
			}
		}

		if ( !path.empty() )
		{
			result.text = std::string{message.substr(0, separator + 2)} + std::string{path} + ":" + std::to_string(*line) + std::string{text};
		}

		return result;
	}
}
