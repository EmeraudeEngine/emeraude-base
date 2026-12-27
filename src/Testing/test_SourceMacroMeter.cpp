/*
 * src/Testing/test_SourceMacroMeter.cpp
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
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "SourceIncludeResolver.hpp"
#include "SourceMacroMeter.hpp"

namespace
{
	using namespace EmEn::Base;

	/** @brief What a text gives: the words its macros make, or its refusal. */
	struct Measure
	{
		std::optional< SourceMacroMeter::Refusal > refusal;
		size_t words{0};
	};

	/** @brief Measures a text without comments nor continued lines. */
	[[nodiscard]]
	Measure
	measured (std::string_view text)
	{
		SourceMacroMeter meter;

		for ( size_t line = 1; !text.empty(); ++line )
		{
			const auto end = text.find('\n');

			meter.addLine(text.substr(0, end), {.line = line, .file = 7});

			text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
		}

		Measure result;
		result.refusal = meter.measure();
		result.words = meter.expandedWords();

		return result;
	}

	/** @brief Macros that each name the previous one twice: the last one, A<levels>, makes 2^levels copies of "x". */
	[[nodiscard]]
	std::string
	doublingMacros (size_t levels)
	{
		std::string text{"#define A0 x\n"};

		for ( size_t level = 1; level <= levels; ++level )
		{
			const auto previous = std::to_string(level - 1);

			text.append("#define A").append(std::to_string(level)).append(" A").append(previous).append(" A").append(previous).append("\n");
		}

		return text;
	}

	/** @brief F(F(F(x))) */
	[[nodiscard]]
	std::string
	nestedCalls (size_t levels)
	{
		std::string text;

		for ( size_t level = 0; level < levels; ++level )
		{
			text += "F(";
		}

		return text + "x" + std::string(levels, ')') + "\n";
	}

	/** @brief Expects a refusal at a line, on a macro. */
	void
	expectRefusal (const std::string & text, size_t line, std::string_view macro, bool isTooDeep = false)
	{
		const auto result = measured(text);

		ASSERT_TRUE(result.refusal.has_value()) << result.words;

		const auto refusal = result.refusal.value_or(SourceMacroMeter::Refusal{});

		EXPECT_EQ(refusal.macro, macro);
		EXPECT_EQ(refusal.origin.line, line);
		EXPECT_EQ(refusal.origin.file, 7U);
		EXPECT_EQ(refusal.isTooDeep, isTooDeep);
		EXPECT_LE(result.words, SourceMacroMeter::MaxExpandedWords + 1);
	}
}

TEST(SourceMacroMeter, CountsWhatTheMacrosMake)
{
	/* The words read in the bodies and in the arguments, not those written in the text. */
	const std::vector< std::pair< std::string, size_t > > cases{
		{"", 0},
		{"int a = 4;\n", 0},
		{"#define N 4\n", 0},
		{"#define N 4\nint a = N;\n", 1},
		{"#define N 4\nint a = N + N;\n", 2},
		{"#define N (1 + 2)\nint a = N;\n", 5},
		/* A1: "A0 A0", then "x" twice. */
		{doublingMacros(1) + "A1\n", 4},
		{doublingMacros(3) + "A3\n", 2 + 4 + 8 + 8},
		/* The argument, then the body with it. */
		{"#define F(a) a a\nF(x)\n", 1 + 2},
		{"#define F(a) a a\nF((x, y))\n", 5 + 10},
		{"#define F(a, b) a\nF(x, y)\n", 2 + 1},
		{"#define F() x\nF()\n", 1},
		/* The name alone is not a call; "F (a)" is a macro without parameter. */
		{"#define F(a) a a\nF;\n", 0},
		{"#define F (a)\nF\n", 3},
		/* A call that spans two lines, and one that begins in a body and ends in the text. */
		{"#define F(a) a\nF\n(\nx\n)\n", 1 + 1},
		{"#define F(a) a\n#define G F\nG(x)\n", 1 + 1 + 1},
		/* Expanded in a condition, not in the other directives. */
		{"#define N 4\n#if N > 2\n#elif N\n#endif\n", 2},
		{"#define N 4\n#undef N\n#ifdef N\n#pragma N\n#endif\n", 0},
		/* The same definition twice is one; two different ones add up. */
		{"#define N 4\n#define N 4\nN\n", 1},
		{"#if X\n#define N 4\n#else\n#define N -4\n#endif\nN\n", 1 + 2}
	};

	for ( const auto & [text, words] : cases )
	{
		const auto result = measured(text);

		EXPECT_FALSE(result.refusal.has_value()) << text;
		EXPECT_EQ(result.words, words) << text;
	}
}

TEST(SourceMacroMeter, MacroInsideItsOwnExpansionStaysAsItIs)
{
	EXPECT_EQ(measured("#define A A A\nA\n").words, 2U);
	EXPECT_EQ(measured("#define A B B\n#define B A A\nA\n").words, 2U + 4U);
	/* The usual way to add an argument to a function. */
	EXPECT_EQ(measured("#define read(a, b) read(a, b, 0)\nread(s, uv)\n").words, 2U + 8U);
	EXPECT_FALSE(measured("#define read(a) read(a, 0)\nread(read(read(read(uv))))\n").refusal.has_value());
	/* A macro met inside itself, then taken as the argument of another one: glslang expands it again there. */
	EXPECT_TRUE(measured("#define F(a) G( F( a a ) F( a a ) )\n#define G(a) F( a ) F( a )\nF( x )\n").words > 40U);
}

TEST(SourceMacroMeter, GluedNamesAreMacrosToo)
{
	const auto macros = doublingMacros(3);

	/* CALL(3): the argument, "A3", then what A3 makes. */
	EXPECT_EQ(measured(macros + "#define CALL(n) A##n\nCALL(3)\n").words, 1U + 1U + 22U);
	expectRefusal(doublingMacros(30) + "#define CALL(n) A##n\n\nCALL(30)\n", 34, "CALL");
	/* A name that doubles its length at each level. */
	EXPECT_TRUE(measured("#define D(a) D2(a##a)\n#define D2(a) D3(a##a)\n#define D3(a) a##a\nD(" + std::string(200, 'w') + ")\n").words > 0);
}

TEST(SourceMacroMeter, DoublingMacrosAreRefused)
{
	/* The last level under the limit: 2^17 copies, twice as many words read in all. */
	EXPECT_FALSE(measured(doublingMacros(15) + "A15\n").refusal.has_value());

	expectRefusal(doublingMacros(18) + "int a;\nA18\n", 21, "A18");
	expectRefusal(doublingMacros(30) + "int a;\nA30\n", 33, "A30");
	/* Never used: nothing to expand. */
	EXPECT_EQ(measured(doublingMacros(30) + "int a;\n").words, 0U);
	/* The first use is small, the second one is not. */
	expectRefusal(doublingMacros(30) + "A3 A30\n", 32, "A30");
	/* In a condition. */
	expectRefusal(doublingMacros(30) + "#if A30\n#endif\n", 32, "A30");
	/* Many uses of a macro that is small. */
	std::string text{doublingMacros(10)};

	for ( size_t index = 0; index < 1000; ++index )
	{
		text += "A10\n";
	}

	EXPECT_TRUE(measured(text).refusal.has_value());
}

TEST(SourceMacroMeter, NestedCallsAreRefused)
{
	const std::string square{"#define F(a) ((a)*(a))\n"};

	EXPECT_FALSE(measured(square + nestedCalls(8)).refusal.has_value());
	expectRefusal(square + nestedCalls(40), 2, "F");
	/* They make one word, but the compiler goes down once a level. */
	EXPECT_FALSE(measured("#define F(a) a\n" + nestedCalls(SourceMacroMeter::MaxNesting)).refusal.has_value());
	expectRefusal("#define F(a) a\n" + nestedCalls(SourceMacroMeter::MaxNesting + 1), 2, "F", true);
	EXPECT_TRUE(measured("#define F(a) a\n" + nestedCalls(100000)).refusal.has_value());
}

TEST(SourceMacroMeter, LongArgumentUsedManyTimesIsRefused)
{
	std::string body;
	std::string argument;

	for ( size_t index = 0; index < 1000; ++index )
	{
		body += " a";
		argument += " x";
	}

	expectRefusal("#define F(a)" + body + "\nF(" + argument + ")\n", 2, "F");
}

TEST(SourceMacroMeter, MalformedTextsAreLeftToTheCompiler)
{
	for ( const auto * text : {"#define\nx\n", "#define 4 5\n4\n", "#define F(a\nF(x)\n", "#define F(a) a\nF(x\n", "#define F(a) a\nF(\n", "#define F(a, b) a b\nF(x)\n", "#define F(a) a\nF(x, y, z)\n",
		"#define F(a) ## a ##\nF(x)\n", "#define F(a) #a\nF(x)\n", "#define F(,) a\nF(x)\n", "#\n", "#if\n", ")))\n", "#define F(a) a\nF)\n"} )
	{
		EXPECT_FALSE(measured(text).refusal.has_value()) << text;
	}
}

TEST(SourceMacroMeter, ResolverNamesTheFileAndItsLine)
{
	const auto refusalOf = [] (const std::string & text) {
		std::string error;

		const auto result = SourceIncludeResolver::resolve("main.glsl", [&text] (const std::string & path) -> std::optional< std::string > {
			return path == "main.glsl" ? "#include \"Common/Macros.glsl\"\n#include \"Common/Macros.glsl\"\n" : text;
		}, error);

		EXPECT_EQ(result.has_value(), error.empty());

		return error;
	};

	EXPECT_EQ(refusalOf(doublingMacros(10) + "A10\n"), "");
	EXPECT_EQ(refusalOf(doublingMacros(30) + "/* two\nlines */ int a = \\\n0; A30\n"), "Common/Macros.glsl:33: the macros make more than 262144 words at 'A30', the compiler would take all the memory");
	EXPECT_EQ(refusalOf("#define F(a) a\n" + nestedCalls(200)), "Common/Macros.glsl:2: the calls of the macro 'F' are nested deeper than 128");
	EXPECT_EQ(refusalOf("// " + doublingMacros(30) + "/*\nA30\n*/ // A30\n"), "");
}
