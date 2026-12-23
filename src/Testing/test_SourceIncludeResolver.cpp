/*
 * src/Testing/test_SourceIncludeResolver.cpp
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
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "SourceIncludeResolver.hpp"

namespace
{
	using namespace EmEn::Base;

	/** @brief A shader store in memory. */
	using Store = std::map< std::string, std::string >;

	[[nodiscard]]
	SourceIncludeResolver::Reader
	readerOf (const Store & store)
	{
		return [&store] (const std::string & path) -> std::optional< std::string > {
			const auto it = store.find(path);

			return it == store.cend() ? std::nullopt : std::optional{it->second};
		};
	}

	/** @brief Resolves a file that must be accepted; an empty result after a failure. */
	[[nodiscard]]
	SourceIncludeResolver::Result
	resolved (const Store & store, const std::string & root = "main.glsl")
	{
		std::string error;

		auto result = SourceIncludeResolver::resolve(root, readerOf(store), error);

		EXPECT_TRUE(result.has_value()) << error;
		EXPECT_TRUE(error.empty()) << error;

		return std::move(result).value_or(SourceIncludeResolver::Result{});
	}

	/** @brief Expects a refusal whose reason holds a text. */
	void
	expectRefusal (const Store & store, std::string_view reason, const std::string & root = "main.glsl")
	{
		std::string error;

		EXPECT_FALSE(SourceIncludeResolver::resolve(root, readerOf(store), error).has_value());
		EXPECT_NE(error.find(reason), std::string::npos) << error;
	}

	[[nodiscard]]
	size_t
	countOf (std::string_view text, std::string_view pattern)
	{
		size_t count = 0;

		for ( auto position = text.find(pattern); position != std::string_view::npos; position = text.find(pattern, position + pattern.size()) )
		{
			++count;
		}

		return count;
	}

	/** @brief Returns the 1-based line of a text that holds a pattern, 0 when none does. */
	[[nodiscard]]
	size_t
	lineOf (std::string_view text, std::string_view pattern)
	{
		const auto position = text.find(pattern);

		return position == std::string_view::npos ? 0 : countOf(text.substr(0, position), "\n") + 1;
	}
}

TEST(SourceIncludeResolver, IncludesAreEmittedInPlace)
{
	const Store store{
		{"main.glsl", "float a;\n#include \"Common/Noise.glsl\"\nfloat b;\n"},
		{"Common/Noise.glsl", "float noise;"}
	};

	const auto result = resolved(store);

	ASSERT_EQ(result.files.size(), 2U);
	EXPECT_EQ(result.files[0].path, "main.glsl");
	EXPECT_EQ(result.files[1].path, "Common/Noise.glsl");
	EXPECT_NE(result.files[0].number, 0U);
	EXPECT_NE(result.files[0].number, result.files[1].number);
	EXPECT_EQ(result.code.find("#include"), std::string::npos);
	EXPECT_LT(result.code.find("float a;"), result.code.find("float noise;"));
	EXPECT_LT(result.code.find("float noise;"), result.code.find("float b;"));
}

TEST(SourceIncludeResolver, SameInputGivesTheSameText)
{
	const Store store{{"main.glsl", "#include \"a.glsl\"\n"}, {"a.glsl", "int a;\n"}};

	EXPECT_FALSE(resolved(store).code.empty());
	EXPECT_EQ(resolved(store).code, resolved(store, "./main.glsl").code);
}

TEST(SourceIncludeResolver, RepeatedFileIsGuardedNotDropped)
{
	/* The first include may be in a branch the preprocessor removes: the second one must still be there. */
	const Store store{
		{"main.glsl", "#if 0\n#include \"a.glsl\"\n#endif\n#include \"a.glsl\"\n"},
		{"a.glsl", "int a;\n"}
	};

	const auto result = resolved(store);

	ASSERT_EQ(result.files.size(), 2U);
	EXPECT_EQ(countOf(result.code, "int a;"), 2U);
	EXPECT_EQ(countOf(result.code, "#ifndef EMEN_FILE_" + std::to_string(result.files[1].number) + "\n"), 2U);
}

TEST(SourceIncludeResolver, OnlyRealDirectivesAreIncludes)
{
	const Store store{{"main.glsl",
		"// #include \"no1.glsl\"\n"
		"/* text\n#include \"no2.glsl\"\n*/\n"
		"// continued \\\n#include \"no3.glsl\"\n"
		"#define X \\\n#include \"no4.glsl\"\n"
		"#included\n"
		"int a; // /* not a block\n"
		"  #  include \"yes.glsl\" // why\n"
	}, {"yes.glsl", "int yes;\n"}};

	const auto result = resolved(store);

	EXPECT_EQ(result.files.size(), 2U);
	EXPECT_EQ(countOf(result.code, "no"), 5U);
}

TEST(SourceIncludeResolver, PathsStayInTheRoot)
{
	for ( const auto * path : {"../secret.glsl", "/etc/passwd", "a/../../secret.glsl", "", ".", "a/", "a\\b.glsl"} )
	{
		expectRefusal({{"main.glsl", "\n#include \"" + std::string{path} + "\"\n"}}, "main.glsl:2: the path");
		expectRefusal({}, "is refused", path);
	}

	expectRefusal({{"main.glsl", "#include \"" + std::string(SourceIncludeResolver::MaxPathLength + 1, 'a') + "\"\n"}}, "is refused");

	const Store store{{"main.glsl", "#include \"a/../b.glsl\"\n"}, {"b.glsl", "int b;\n"}};
	std::string error;

	EXPECT_TRUE(SourceIncludeResolver::resolve("main.glsl", readerOf(store), error).has_value()) << error;
}

TEST(SourceIncludeResolver, HostileInputsAreRefused)
{
	expectRefusal({}, "unable to read 'main.glsl'");
	expectRefusal({{"main.glsl", "int a;\n#include \"gone.glsl\"\n"}}, "unable to read 'gone.glsl' (included from main.glsl:2)");
	expectRefusal({{"main.glsl", "#include \"main.glsl\"\n"}}, "includes itself");
	expectRefusal({{"main.glsl", "#include \"a.glsl\"\n"}, {"a.glsl", "\n#include \"main.glsl\"\n"}}, "'main.glsl' includes itself (included from a.glsl:2)");
	expectRefusal({{"main.glsl", "#include <a.glsl>\n"}}, "malformed include");
	expectRefusal({{"main.glsl", "#include \"a.glsl\n"}}, "malformed include");
	expectRefusal({{"main.glsl", "#include\n"}}, "malformed include");
	expectRefusal({{"main.glsl", "#include \"a.glsl\" int b;\n"}}, "malformed include");
	expectRefusal({{"main.glsl", "int a; /* open\n"}}, "ends inside a /* comment");
	expectRefusal({{"main.glsl", std::string{"int\0a;", 6}}}, "NUL");
	expectRefusal({{"main.glsl", std::string(SourceIncludeResolver::MaxFileSize + 1, ' ')}}, "larger than");

	std::string error;

	EXPECT_FALSE(SourceIncludeResolver::resolve("main.glsl", {}, error).has_value());
	EXPECT_FALSE(error.empty());
}

TEST(SourceIncludeResolver, LimitsHold)
{
	/* A chain one level too deep. */
	{
		Store store;

		for ( size_t level = 0; level <= SourceIncludeResolver::MaxDepth; ++level )
		{
			store.emplace(level == 0 ? "main.glsl" : std::to_string(level) + ".glsl", "#include \"" + std::to_string(level + 1) + ".glsl\"\n");
		}

		expectRefusal(store, "nested too deep");
	}

	/* Each file includes the next one twice: 2^30 emissions without a limit. */
	{
		Store store;

		for ( size_t level = 0; level < 30; ++level )
		{
			const auto directive = "#include \"" + std::to_string(level + 1) + ".glsl\"\n";

			store.emplace(level == 0 ? "main.glsl" : std::to_string(level) + ".glsl", directive + directive);
		}

		store.emplace("30.glsl", "int a;\n");

		expectRefusal(store, "too many includes");
	}

	/* Large files repeated. */
	{
		std::string directives;

		for ( size_t index = 0; index < 8; ++index )
		{
			directives += "#include \"big.glsl\"\n";
		}

		expectRefusal({{"main.glsl", directives}, {"big.glsl", std::string(SourceIncludeResolver::MaxFileSize, ' ')}}, "the assembled source is larger");
	}
}

TEST(SourceIncludeResolver, EditorArtefactsAreRemoved)
{
	const Store store{{"main.glsl", "\xEF\xBB\xBF#include \"a.glsl\"\r\nint b;\r\n"}, {"a.glsl", "int a; \\"}};

	const auto result = resolved(store);

	EXPECT_EQ(result.code.find('\r'), std::string::npos);
	EXPECT_EQ(result.code.find('\xEF'), std::string::npos);
	/* The final backslash continues on an empty line, not on the directive. */
	EXPECT_NE(result.code.find("int a; \\\n\n#endif\n"), std::string::npos);
}

TEST(SourceIncludeResolver, MessagesNameTheFileAndItsLine)
{
	const Store store{
		{"main.glsl", "int a;\n#include \"Common/Noise.glsl\"\nint errorInMain;\n"},
		{"Common/Noise.glsl", "\n\nint errorInNoise;\n"}
	};

	const auto result = resolved(store);

	ASSERT_EQ(result.files.size(), 2U);

	const auto code = SourceIncludeResolver::restoreGeneratedLines("generated 1\ngenerated 2\n" + result.code + "generated after\n");
	const auto mainNumber = std::to_string(result.files[0].number);
	const auto noiseNumber = std::to_string(result.files[1].number);

	{
		const auto message = SourceIncludeResolver::Translator{code}.translate("ERROR: " + mainNumber + ":3: 'x' : undeclared identifier");

		EXPECT_EQ(message.text, "ERROR: main.glsl:3: 'x' : undeclared identifier");
		EXPECT_EQ(message.line, lineOf(code, "errorInMain"));
	}

	{
		const auto message = SourceIncludeResolver::Translator{code}.translate("ERROR: " + noiseNumber + ":3: bad");

		EXPECT_EQ(message.text, "ERROR: Common/Noise.glsl:3: bad");
		EXPECT_EQ(message.line, lineOf(code, "errorInNoise"));
	}

	/* The generated text keeps its own numbers, before and after. */
	EXPECT_EQ(SourceIncludeResolver::Translator{code}.translate("ERROR: 0:2: bad").line, 2U);

	const auto after = lineOf(code, "generated after");
	const auto message = SourceIncludeResolver::Translator{code}.translate("ERROR: 0:" + std::to_string(after) + ": bad");

	EXPECT_EQ(message.line, after);
	EXPECT_EQ(message.text, "ERROR: 0:" + std::to_string(after) + ": bad");
}

TEST(SourceIncludeResolver, UnknownMessagesAreKept)
{
	for ( const auto * text : {"", "ERROR: 1 compilation errors.  No code generated.", "ERROR: 5:9: elsewhere", "ERROR: 99999999999999999999:1: x", "ERROR: 0:x: y", ": "} )
	{
		const auto message = SourceIncludeResolver::Translator{"int a;\n"}.translate(text);

		EXPECT_EQ(message.text, text);
		EXPECT_EQ(message.line, 0U);
	}
}

TEST(SourceIncludeResolver, RestoringKeepsAPlainText)
{
	for ( const auto * text : {"", "int a;", "int a;\n", "\n\n", "a\nb"} )
	{
		EXPECT_EQ(SourceIncludeResolver::restoreGeneratedLines(text), text);
	}
}
