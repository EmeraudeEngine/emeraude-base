/*
 * src/SourceMacroMeter.cpp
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

#include "SourceMacroMeter.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "SourceText.hpp"

namespace EmEn::Base
{
	using SourceText::isDigit;
	using SourceText::isWordCharacter;
	using SourceText::skipBlanks;
	using SourceText::takeWord;

	/**
	 * @brief One expansion of the text of a meter.
	 * @note The algorithm is the one of glslang (MachineIndependent/preprocessor/Pp.cpp, MacroExpand() and PrescanMacroArg(),
	 * BSD licence, https://github.com/KhronosGroup/glslang): read, not copied. What it calls a busy macro is held here by the
	 * stream that reads its body.
	 */
	class SourceMacroMeter::Expansion final
	{
		public:

			explicit
			Expansion (SourceMacroMeter & meter) noexcept
				: m_meter{meter},
				m_openExpansions(meter.m_definitions.size(), 0)
			{

			}

			Expansion (const Expansion & copy) noexcept = delete;
			Expansion (Expansion && copy) noexcept = delete;
			Expansion & operator= (const Expansion & copy) noexcept = delete;
			Expansion & operator= (Expansion && copy) noexcept = delete;

			~Expansion () = default;

			/** @brief Expands the whole text. False when a limit is reached. */
			[[nodiscard]]
			bool
			run () noexcept
			{
				return this->expand(m_meter.m_tokens, nullptr, 0);
			}

			[[nodiscard]]
			size_t
			words () const noexcept
			{
				return m_words;
			}

			/** @brief Returns the last macro of the text whose expansion began, as an index in the tokens of the meter. */
			[[nodiscard]]
			size_t
			position () const noexcept
			{
				return m_position;
			}

			[[nodiscard]]
			bool
			isTooDeep () const noexcept
			{
				return m_isTooDeep;
			}

		private:

			using Tokens = std::vector< Token >;

			/** @brief Something being read: the text, an argument, or the body of a macro. */
			struct Stream
			{
				Tokens body; ///< Owned by the stream of a macro, empty for the first one.
				size_t position{0};
				uint32_t macro{0}; ///< The atom of the macro, meaningless for the first stream.
			};

			/** @brief The arguments of a call, by parameter. */
			struct Call
			{
				std::vector< Tokens > written;
				std::vector< Tokens > expanded;
			};

			/** @brief What an expansion reads: the source, and over it the bodies of the macros met, the last one first. */
			struct Input
			{
				std::span< const Token > source;
				size_t position{0};
				std::vector< Stream > streams;
			};

			/** @brief Returns the next token without taking it, nullptr at the end. A body read to its end is closed. */
			[[nodiscard]]
			const Token *
			peek (Input & input) noexcept
			{
				while ( !input.streams.empty() )
				{
					const auto & stream = input.streams.back();

					if ( stream.position < stream.body.size() )
					{
						return &stream.body[stream.position];
					}

					--m_openExpansions[stream.macro];

					input.streams.pop_back();
				}

				return input.position < input.source.size() ? &input.source[input.position] : nullptr;
			}

			/** @brief Takes the next token, nothing at the end or when the limit is reached. */
			[[nodiscard]]
			std::optional< Token >
			take (Input & input, size_t nesting) noexcept
			{
				const auto * next = m_isRefused ? nullptr : this->peek(input);

				if ( next == nullptr )
				{
					return std::nullopt;
				}

				const auto token = *next;

				if ( !input.streams.empty() )
				{
					++input.streams.back().position;
				}
				else
				{
					++input.position;
				}

				/* NOTE: The words written in the text are bounded by its size. */
				if ( nesting > 0 || !input.streams.empty() )
				{
					++m_words;
				}

				if ( m_words > MaxExpandedWords )
				{
					m_isRefused = true;

					return std::nullopt;
				}

				return token;
			}

			/**
			 * @brief Expands a source.
			 * @param source The tokens, alive during the call.
			 * @param output Receives the result, when it is needed.
			 * @param nesting 0 for the text, then one more for an argument of an argument…: the depth of the recursion.
			 * @return bool False when a limit is reached.
			 */
			[[nodiscard]]
			bool
			expand (std::span< const Token > source, Tokens * output, size_t nesting) noexcept
			{
				if ( nesting > MaxNesting )
				{
					m_isRefused = true;
					m_isTooDeep = true;

					return false;
				}

				Input input{.source = source, .position = 0, .streams = {}};

				while ( const auto token = this->take(input, nesting) )
				{
					if ( token->isIdentifier && !token->isFinal && token->atom < m_meter.m_definitions.size() && !m_meter.m_definitions[token->atom].empty() )
					{
						if ( nesting == 0 && input.streams.empty() )
						{
							m_position = input.position - 1;
						}

						if ( this->begin(*token, input, nesting) )
						{
							continue;
						}
					}

					if ( output != nullptr )
					{
						output->emplace_back(*token);
					}
				}

				return !m_isRefused;
			}

			/** @brief Reads the bodies of a macro next. False when its name stays as it is: inside its own body, or a function without its call. */
			[[nodiscard]]
			bool
			begin (const Token & name, Input & input, size_t nesting) noexcept
			{
				if ( m_openExpansions[name.atom] > 0 )
				{
					return false;
				}

				const auto & definitions = m_meter.m_definitions[name.atom];

				Call call;
				auto isCall = false;

				if ( std::ranges::any_of(definitions, &Definition::isFunction) )
				{
					const auto * next = this->peek(input);

					isCall = next != nullptr && next->atom == OpenAtom;
				}

				if ( isCall )
				{
					call.written = this->takeArguments(input, nesting);

					for ( const auto & argument : call.written )
					{
						auto & expanded = call.expanded.emplace_back();

						if ( !this->expand(argument, &expanded, nesting + 1) )
						{
							return false;
						}

						this->finalize(expanded);
					}
				}

				auto isExpanded = false;

				for ( const auto & definition : definitions )
				{
					if ( m_isRefused || ( definition.isFunction && !isCall ) )
					{
						continue;
					}

					input.streams.emplace_back(Stream{.body = this->substitute(definition, call), .position = 0, .macro = name.atom});

					++m_openExpansions[name.atom];

					isExpanded = true;
				}

				return isExpanded;
			}

			/** @brief Marks an argument as expanded. Its last word may still be a function whose call follows, as for glslang. */
			void
			finalize (Tokens & argument) const noexcept
			{
				for ( auto & token : argument )
				{
					token.isFinal = true;
				}

				if ( !argument.empty() && argument.back().isIdentifier )
				{
					const auto atom = argument.back().atom;

					argument.back().isFinal = atom >= m_meter.m_definitions.size() || std::ranges::none_of(m_meter.m_definitions[atom], &Definition::isFunction);
				}
			}

			/** @brief Takes the arguments of a call, from its '(' to its ')'. A call left open takes what is left: the compiler refuses it. */
			[[nodiscard]]
			std::vector< Tokens >
			takeArguments (Input & input, size_t nesting) noexcept
			{
				std::vector< Tokens > arguments(1);
				size_t depth = 0;

				while ( const auto token = this->take(input, nesting) )
				{
					if ( token->atom == OpenAtom && ++depth == 1 )
					{
						continue;
					}

					if ( token->atom == CloseAtom && --depth == 0 )
					{
						break;
					}

					if ( token->atom == CommaAtom && depth == 1 )
					{
						arguments.emplace_back();

						continue;
					}

					/* NOTE: A word taken as an argument may be expanded again: the C standard says no, glslang does it. */
					arguments.back().emplace_back(Token{.atom = token->atom, .isIdentifier = token->isIdentifier, .isFinal = false});
				}

				return arguments;
			}

			/** @brief Returns the body of a macro, its parameters replaced and its "##" applied. */
			[[nodiscard]]
			Tokens
			substitute (const Definition & definition, const Call & call) noexcept
			{
				Tokens result;
				auto isPasting = false;

				for ( size_t index = 0; index < definition.body.size(); ++index )
				{
					const auto & token = definition.body[index];

					if ( token.atom == PasteAtom )
					{
						isPasting = true;

						continue;
					}

					std::span< const Token > piece{&token, 1};

					if ( const auto parameterIt = std::ranges::find(definition.parameters, token.atom); token.isIdentifier && parameterIt != definition.parameters.cend() )
					{
						/* NOTE: Beside a "##", the argument is taken as it is written. */
						const auto isBesidePaste = isPasting || ( index + 1 < definition.body.size() && definition.body[index + 1].atom == PasteAtom );
						const auto & values = isBesidePaste ? call.written : call.expanded;
						const auto parameter = static_cast< size_t >(std::ranges::distance(definition.parameters.cbegin(), parameterIt));

						/* NOTE: A call with too few arguments is refused by the compiler. */
						piece = parameter < values.size() ? std::span< const Token >{values[parameter]} : std::span< const Token >{};
					}

					if ( isPasting && !piece.empty() && !result.empty() && this->paste(result.back(), piece.front()) )
					{
						piece = piece.subspan(1);
					}

					isPasting = false;

					/* NOTE: Checked before the copy: a long argument used many times. */
					if ( m_words + result.size() + piece.size() > MaxExpandedWords )
					{
						m_isRefused = true;

						return {};
					}

					result.insert(result.cend(), piece.begin(), piece.end());
				}

				return result;
			}

			/** @brief Glues a token to another one. False when the result is no macro name: the two are kept. */
			[[nodiscard]]
			bool
			paste (Token & left, const Token & right) noexcept
			{
				/* NOTE: The copy: the texts move when one is added. */
				const auto text = m_meter.m_texts[left.atom] + m_meter.m_texts[right.atom];

				if ( !left.isIdentifier || text.size() > MaxPastedLength )
				{
					return false;
				}

				left.atom = m_meter.atomOf(text);
				left.isFinal = false;

				return true;
			}

			/** @brief The length of a glued name, in bytes: "A ## A" doubles it at each level too. */
			static constexpr size_t MaxPastedLength{256};

			SourceMacroMeter & m_meter;
			std::vector< uint32_t > m_openExpansions; ///< By atom, the bodies of the macro being read.
			size_t m_words{0};
			size_t m_position{0};
			bool m_isRefused{false};
			bool m_isTooDeep{false};
	};

	SourceMacroMeter::SourceMacroMeter () noexcept
	{
		for ( const std::string_view sign : {"(", ")", ",", "##"} )
		{
			static_cast< void >(this->atomOf(sign));
		}
	}

	uint32_t
	SourceMacroMeter::atomOf (std::string_view text) noexcept
	{
		if ( const auto atomIt = m_atoms.find(text); atomIt != m_atoms.cend() )
		{
			return atomIt->second;
		}

		/* NOTE: One entry a word of a text of a few MiB at most: far from the range of the type. */
		const auto atom = static_cast< uint32_t >(m_texts.size());

		m_texts.emplace_back(text);
		m_atoms.emplace(std::string{text}, atom);

		return atom;
	}

	void
	SourceMacroMeter::tokenize (std::string_view text, bool isBody, std::vector< Token > & tokens) noexcept
	{
		for ( text = skipBlanks(text); !text.empty(); text = skipBlanks(text) )
		{
			if ( isWordCharacter(text.front()) )
			{
				const auto isNumber = isDigit(text.front());
				/* NOTE: A number with a point is three tokens here, one for the compiler. */
				tokens.emplace_back(Token{.atom = this->atomOf(takeWord(text)), .isIdentifier = !isNumber, .isFinal = false});

				continue;
			}

			if ( isBody && text.front() == '#' )
			{
				if ( text.starts_with("##") )
				{
					tokens.emplace_back(Token{.atom = PasteAtom, .isIdentifier = false, .isFinal = false});

					text.remove_prefix(1);
				}

				text.remove_prefix(1);

				continue;
			}

			tokens.emplace_back(Token{.atom = this->atomOf(text.substr(0, 1)), .isIdentifier = false, .isFinal = false});

			text.remove_prefix(1);
		}
	}

	void
	SourceMacroMeter::addDefinition (std::string_view text) noexcept
	{
		text = skipBlanks(text);

		const auto name = takeWord(text);

		if ( name.empty() || isDigit(name.front()) )
		{
			return;
		}

		Definition definition;

		/* NOTE: "F(x)" has parameters, "F (x)" has none and a body in parentheses. */
		if ( text.starts_with('(') )
		{
			definition.isFunction = true;

			for ( auto separator = '('; text.starts_with(separator); separator = ',' )
			{
				text = skipBlanks(text.substr(1));

				if ( const auto parameter = takeWord(text); !parameter.empty() )
				{
					definition.parameters.emplace_back(this->atomOf(parameter));
				}

				text = skipBlanks(text);
			}

			if ( !text.starts_with(')') )
			{
				return;
			}

			text.remove_prefix(1);
		}

		this->tokenize(text, true, definition.body);

		const auto atom = this->atomOf(name);

		if ( m_definitions.size() <= atom )
		{
			m_definitions.resize(size_t{atom} + 1);
		}

		if ( auto & definitions = m_definitions[atom]; std::ranges::find(definitions, definition) == definitions.cend() )
		{
			definitions.emplace_back(std::move(definition));
		}
	}

	void
	SourceMacroMeter::addLine (std::string_view code, const Origin & origin) noexcept
	{
		auto text = skipBlanks(code);

		if ( text.empty() )
		{
			return;
		}

		if ( text.starts_with('#') )
		{
			text = skipBlanks(text.substr(1));

			const auto directive = takeWord(text);

			if ( directive == "define" )
			{
				this->addDefinition(text);

				return;
			}

			/* NOTE: The macros of a condition are expanded, those of the other directives are not. */
			if ( directive != "if" && directive != "elif" )
			{
				return;
			}
		}

		const auto firstToken = m_tokens.size();

		this->tokenize(text, false, m_tokens);

		if ( m_tokens.size() > firstToken )
		{
			m_lines.emplace_back(Line{.firstToken = firstToken, .origin = origin});
		}
	}

	std::optional< SourceMacroMeter::Refusal >
	SourceMacroMeter::measure () noexcept
	{
		m_expandedWords = 0;

		if ( m_definitions.empty() || m_tokens.empty() )
		{
			return std::nullopt;
		}

		Expansion expansion{*this};

		const auto isAccepted = expansion.run();

		m_expandedWords = expansion.words();

		if ( isAccepted )
		{
			return std::nullopt;
		}

		/* The last line that begins at the macro or before it: the first line begins at 0. */
		const auto position = expansion.position();
		const auto & line = *std::prev(std::ranges::upper_bound(m_lines, position, {}, &Line::firstToken));

		return Refusal{.macro = m_texts[m_tokens[position].atom], .origin = line.origin, .isTooDeep = expansion.isTooDeep()};
	}
}
