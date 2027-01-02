/*
 * src/Testing/test_String.cpp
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

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* STL inclusions. */
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/* Local inclusions. */
#include "Randomizer.hpp"
#include "String.hpp"

using namespace EmEn::Base;

TEST(String, numericLabel)
{
	ASSERT_EQ(String::numericLabel(std::string("toto"), 3), "toto3");
}

TEST(String, incrementalLabel)
{
	int identifier = 4;

	ASSERT_EQ(String::incrementalLabel(std::string("toto"), identifier), "toto4");
	ASSERT_EQ(identifier, 5);

	ASSERT_EQ(String::incrementalLabel(std::string("toto"), identifier), "toto5");
	ASSERT_EQ(identifier, 6);
}

TEST(String, trim)
{
	{
		const std::string source{"\t\nDummySTR \t   "};

		ASSERT_EQ(String::trim(source, String::WhiteCharsList, String::Side::Right), "\t\nDummySTR");
		ASSERT_EQ(String::trim(source, String::WhiteCharsList, String::Side::Left), "DummySTR \t   ");
		ASSERT_EQ(String::trim(source, String::WhiteCharsList, String::Side::Both), "DummySTR");
	}

	{
		const std::string source(" \f\n\r\t\vtoto \f\n\r\t\v");

		EXPECT_EQ(String::trim(source), std::string("toto"));
		EXPECT_EQ(String::trim(source, String::WhiteCharsList, String::Side::Left), std::string("toto \f\n\r\t\v"));
		EXPECT_EQ(String::trim(source, String::WhiteCharsList, String::Side::Right), std::string(" \f\n\r\t\vtoto"));
	}
}

TEST(String, pad)
{
	const std::string source{"DummySTR!"};

	ASSERT_EQ(String::pad(source, 16, '-', String::Side::Right), "DummySTR!-------");
	ASSERT_EQ(String::pad(source, 16, '-', String::Side::Left), "-------DummySTR!");
	ASSERT_EQ(String::pad(source, 16, '-', String::Side::Both), "---DummySTR!----");
}

TEST(String, explode)
{
	{
		const auto source = String::explode("aaaa---bb--cccc----ffffrrrr------", "--");

		ASSERT_EQ(source.size(), 7);

		ASSERT_EQ(source[0], std::string("aaaa"));
		ASSERT_EQ(source[1], std::string("-bb"));
		ASSERT_EQ(source[2], std::string("cccc"));
		ASSERT_EQ(source[3], std::string(""));
		ASSERT_EQ(source[4], std::string("ffffrrrr"));
		ASSERT_EQ(source[5], std::string(""));
		ASSERT_EQ(source[6], std::string(""));
	}

	{
		const auto source = String::explode("aaaa---bb--cccc----ffffrrrr------", "--", false);

		ASSERT_EQ(source.size(), 4);

		ASSERT_EQ(source[0], std::string("aaaa"));
		ASSERT_EQ(source[1], std::string("-bb"));
		ASSERT_EQ(source[2], std::string("cccc"));
		ASSERT_EQ(source[3], std::string("ffffrrrr"));
	}

	{
		const auto source = String::explode("Hello marvelous world !", ' ');

		ASSERT_EQ(source.size(), 4);

		ASSERT_EQ(source[0], std::string("Hello"));
		ASSERT_EQ(source[1], std::string("marvelous"));
		ASSERT_EQ(source[2], std::string("world"));
		ASSERT_EQ(source[3], std::string("!"));
	}
}

TEST(String, implode)
{
	const std::vector< std::string > words{"Hello", "bad", "world", "!"};

	ASSERT_EQ(String::implode(words), "Hellobadworld!");
	ASSERT_EQ(String::implode(words, ' '), "Hello bad world !");
	ASSERT_EQ(String::implode(words, 99.3F), "Hello99.3bad99.3world99.3!");
	ASSERT_EQ(String::implode(words, "---"), "Hello---bad---world---!");
}

TEST(String, caseChange)
{
	ASSERT_EQ(String::toUpper("DummySTR!"), "DUMMYSTR!");

	ASSERT_EQ(String::toLower("DummySTR!"), "dummystr!");

	ASSERT_EQ(String::ucfirst("titanic resurection !"), "Titanic resurection !");
	ASSERT_EQ(String::ucfirst("TEST"), "TEST");
	ASSERT_EQ(String::ucfirst(" wilson"), " wilson");
}

TEST(String, replace)
{
	const std::string source{"This is a huge test sentence, with a lot of tests to test if the test is correct !"};

	ASSERT_EQ(String::replace("test", "change", source), "This is a huge change sentence, with a lot of changes to change if the change is correct !");
	ASSERT_EQ(String::replace("lol", "XPtdr,", "lollollollol", 3), "XPtdr,XPtdr,XPtdr,lol");
}

TEST(String, removeChars)
{
	ASSERT_EQ(String::removeChars("Hellow world !", 'w'), "Hello orld !");
	ASSERT_EQ(String::removeChars("Abracadabra :)", "abc"), "Ardr :)");
}

TEST(String, removeFileExtension)
{
	ASSERT_EQ(String::removeFileExtension("sample.text"), "sample");
	ASSERT_EQ(String::removeFileExtension("/mydisk/tmp/test.mp3"), "/mydisk/tmp/test");
	ASSERT_EQ(String::removeFileExtension("/mydisk//tmp/my-file.INVALID"), "/mydisk//tmp/my-file");
}

TEST(String, extractFilename)
{
	ASSERT_EQ(String::extractFilename("sample.text"), "sample.text");
	ASSERT_EQ(String::extractFilename("/mydisk/tmp/test.mp3"), "test.mp3");
	ASSERT_EQ(String::extractFilename("/mydisk//tmp/my-file.INVALID"), "my-file.INVALID");
}

TEST(String, extractNumbers)
{
	ASSERT_EQ(String::extractNumbers(" 1: Hello 3 tims for 4 friend inside a 0.5 house ! 3"), "1 3 4 0.5 3");
}

TEST(String, extractTags)
{
	{
		const auto list = String::extractTags("This is a balized {NICE} string for {DYNAMIC} replacement !");

		ASSERT_EQ(list.size(), 2);
		ASSERT_EQ(list.at(0), "{NICE}");
		ASSERT_EQ(list.at(1), "{DYNAMIC}");
	}

	{
		const auto list = String::extractTags("My name is [NAME] and I live in [CITY]. I'm [YEARS]", {'[', ']'}, true);

		ASSERT_EQ(list.size(), 3);
		ASSERT_EQ(list.at(0), "NAME");
		ASSERT_EQ(list.at(1), "CITY");
		ASSERT_EQ(list.at(2), "YEARS");
	}
}

TEST(String, leftOrRight)
{
	const std::string source{"Check who is at the left or the right in the this string !"};

	ASSERT_EQ(String::left(source, "left or"), "Check who is at the ");

	ASSERT_EQ(String::right(source, "right in"), " the this string !");
}

#if __cplusplus < 202002L /* C++20 feature */
TEST(String, startsOrEndsWith)
{
	const std::string source{"Is the a number 365 in this sentence ?"};

	ASSERT_EQ(String::startsWith(source, "Is"), true);
	ASSERT_EQ(String::startsWith(source, "number 365"), false);

	ASSERT_EQ(String::endsWith(source, "sentence ?"), true);
	ASSERT_EQ(String::endsWith(source, "lol"), false);
}
#endif

#if __cplusplus < 202302L /* C++23 feature */
TEST(String, contains)
{
	const std::string source{"Is the a number 365 in this sentence ?"};

	ASSERT_EQ(String::contains(source, "365"), true);
	ASSERT_EQ(String::contains(source, "arzepuhf"), false);
}
#endif

TEST(String, unicodeToUTF8)
{
	ASSERT_EQ(String::unicodeToUTF8(1136), "Ѱ");
}

namespace
{
	using FloatParser = std::optional< float > (*)(std::string_view) noexcept;
	using FloatWriter = std::string (*)(float) noexcept;

	/* Both paths, on every platform: the charconv one (where it exists) and the portable one (the one macOS uses). */
	constexpr std::array< FloatParser, 2 > FloatParsers{&String::parseFloat, &String::parseFloatPortable};
	constexpr std::array< FloatWriter, 2 > FloatWriters{&String::floatToShortestString, &String::floatToShortestStringPortable};

	struct FloatText final
	{
		std::string_view text;
		float value{0.0F};
	};
}

TEST(String, parseFloatAccepts)
{
	constexpr std::array< FloatText, 11 > accepted{{
		{.text = "16.5", .value = 16.5F}, {.text = "23.99", .value = 23.99F}, {.text = "-0.25", .value = -0.25F}, {.text = "0", .value = 0.0F}, {.text = "0.0", .value = 0.0F}, {.text = "42", .value = 42.0F}, {.text = ".5", .value = 0.5F},
		{.text = "5.", .value = 5.0F}, {.text = "1e-3", .value = 1e-3F}, {.text = "1E+3", .value = 1000.0F}, {.text = "3.4028235e38", .value = std::numeric_limits< float >::max()}
	}};

	for ( const auto parse : FloatParsers )
	{
		for ( const auto & item : accepted )
		{
			ASSERT_EQ(parse(item.text), std::optional< float >{item.value}) << item.text;
		}
	}
}

TEST(String, parseFloatRefuses)
{
	/* Not exactly one finite float: empty, a sign alone, a leading '+', a space, a comma, a suffix, a hexadecimal
	 * form, an unfinished exponent, a word, a non-finite name, an overflow, an underflow, a NUL inside the text. */
	constexpr std::array< std::string_view, 21 > refused{
		"", "-", ".", "+1.5", " 1.5", "1.5 ", "1,5", "1.5x", "0x1p3", "1e", "1e+", "noon", "inf", "-inf", "nan", "1e39",
		"-1e39", "1e-60", std::string_view{"\0", 1}, std::string_view{"1\0", 2}, std::string_view{"1e\0", 3}
	};

	for ( const auto parse : FloatParsers )
	{
		for ( const auto text : refused )
		{
			ASSERT_FALSE(parse(text).has_value()) << text;
		}
	}
}

TEST(String, floatToShortestString)
{
	/* The everyday values and the non-finite ones: the same text on both paths. */
	const std::array< FloatText, 9 > expected{{
		{.text = "16.5", .value = 16.5F}, {.text = "23.99", .value = 23.99F}, {.text = "-0.25", .value = -0.25F}, {.text = "0", .value = 0.0F}, {.text = "42", .value = 42.0F}, {.text = "0.1", .value = 0.1F},
		{.text = "nan", .value = std::numeric_limits< float >::quiet_NaN()}, {.text = "inf", .value = std::numeric_limits< float >::infinity()},
		{.text = "-inf", .value = -std::numeric_limits< float >::infinity()}
	}};

	for ( const auto write : FloatWriters )
	{
		for ( const auto & item : expected )
		{
			ASSERT_EQ(write(item.value), item.text);
		}
	}
}

TEST(String, floatTextRoundTrip)
{
	/* Whatever the notation each path chooses, its text reads back as the SAME float, by both parsers. */
	const std::array< float, 12 > values{
		16.5F, 23.99F, -0.25F, 1.0F / 3.0F, 1.2345678F, 1e-7F, 123456.789F, 16777216.0F, 1e9F, 6.02214076e23F,
		std::numeric_limits< float >::max(), std::numeric_limits< float >::min()
	};

	for ( const auto write : FloatWriters )
	{
		for ( const auto value : values )
		{
			const auto text = write(value);

			/* One assertion: short, and read back as the same float by both parsers. */
			const bool roundTrips = text.size() <= 16 && String::parseFloat(text) == std::optional< float >{value} && String::parseFloatPortable(text) == std::optional< float >{value};

			ASSERT_TRUE(roundTrips) << text;
		}
	}
}

TEST(String, toNumber)
{
	/* Check 8-bit integers. The signedness of a plain char is the ABI's: signed on x86-64 (Linux, macOS, Windows) and on
	 * Apple arm64, UNSIGNED on Linux arm64 (AAPCS64), where "-128" is out of range and 255 is the maximum. Both bounds
	 * are written from the type itself. */
	ASSERT_EQ(String::toNumber< char >(std::to_string(static_cast< int >(std::numeric_limits< char >::lowest()))), std::numeric_limits< char >::lowest());
	ASSERT_EQ(String::toNumber< char >(std::to_string(static_cast< int >(std::numeric_limits< char >::max()))), std::numeric_limits< char >::max());
	ASSERT_EQ(String::toNumber< unsigned char >("0"), std::numeric_limits< unsigned char >::lowest());
	ASSERT_EQ(String::toNumber< unsigned char >("255"), std::numeric_limits< unsigned char >::max());
	ASSERT_EQ(String::toNumber< int8_t >("-128"), std::numeric_limits< int8_t >::lowest());
	ASSERT_EQ(String::toNumber< int8_t >("127"), std::numeric_limits< int8_t >::max());
	ASSERT_EQ(String::toNumber< uint8_t >("0"), std::numeric_limits< uint8_t >::lowest());
	ASSERT_EQ(String::toNumber< uint8_t >("255"), std::numeric_limits< uint8_t >::max());

	/* Check 16-bit integers. */
	ASSERT_EQ(String::toNumber< short int >("-32768"), std::numeric_limits< short int >::lowest());
	ASSERT_EQ(String::toNumber< short int >("32767"), std::numeric_limits< short int >::max());
	ASSERT_EQ(String::toNumber< unsigned short int >("0"), std::numeric_limits< unsigned short int >::lowest());
	ASSERT_EQ(String::toNumber< unsigned short int >("65535"), std::numeric_limits< unsigned short int >::max());
	ASSERT_EQ(String::toNumber< int16_t >("-32768"), std::numeric_limits< int16_t >::lowest());
	ASSERT_EQ(String::toNumber< int16_t >("32767"), std::numeric_limits< int16_t >::max());
	ASSERT_EQ(String::toNumber< uint16_t >("0"), std::numeric_limits< uint16_t >::lowest());
	ASSERT_EQ(String::toNumber< uint16_t >("65535"), std::numeric_limits< uint16_t >::max());

	/* Check 32-bit integers. */
	ASSERT_EQ(String::toNumber< int >("-2147483648"), std::numeric_limits< int >::lowest());
	ASSERT_EQ(String::toNumber< int >("2147483647"), std::numeric_limits< int >::max());
	ASSERT_EQ(String::toNumber< unsigned int >("0"), std::numeric_limits< unsigned int >::lowest());
	ASSERT_EQ(String::toNumber< unsigned int >("4294967295"), std::numeric_limits< unsigned int >::max());
	ASSERT_EQ(String::toNumber< int32_t >("-2147483648"), std::numeric_limits< int32_t >::lowest());
	ASSERT_EQ(String::toNumber< int32_t >("2147483647"), std::numeric_limits< int32_t >::max());
	ASSERT_EQ(String::toNumber< uint32_t >("0"), std::numeric_limits< uint32_t >::lowest());
	ASSERT_EQ(String::toNumber< uint32_t >("4294967295"), std::numeric_limits< uint32_t >::max());

	/* Check 64-bit integers. */
	ASSERT_EQ(String::toNumber< long long >("-9223372036854775808"), std::numeric_limits< long long >::lowest());
	ASSERT_EQ(String::toNumber< long long >("9223372036854775807"), std::numeric_limits< long long >::max());
	ASSERT_EQ(String::toNumber< unsigned long long >("0"), std::numeric_limits< unsigned long long >::lowest());
	ASSERT_EQ(String::toNumber< unsigned long long >("18446744073709551615"), std::numeric_limits< unsigned long long >::max());
	ASSERT_EQ(String::toNumber< int64_t >("-9223372036854775808"), std::numeric_limits< int64_t >::lowest());
	ASSERT_EQ(String::toNumber< int64_t >("9223372036854775807"), std::numeric_limits< int64_t >::max());
	ASSERT_EQ(String::toNumber< uint64_t >("0"), std::numeric_limits< uint64_t >::lowest());
	ASSERT_EQ(String::toNumber< uint64_t >("18446744073709551615"), std::numeric_limits< uint64_t >::max());

	/* Check floating point numbers. */
	ASSERT_EQ(String::toNumber< float >("754.125"), 754.125F);
	ASSERT_EQ(String::toNumber< float >("-1847.057"), -1847.057F);
	ASSERT_EQ(String::toNumber< double >("755465465844.1564674968725"), 755465465844.1564674968725);
	ASSERT_EQ(String::toNumber< double >("-6546478.564185678746"), -6546478.564185678746);
	ASSERT_EQ(String::toNumber< long double >("7554654696849861895844.156467498916987678968725"), 7554654696849861895844.156467498916987678968725L);
	ASSERT_EQ(String::toNumber< long double >("-42.56418561798676658688764578127878746"), -42.56418561798676658688764578127878746L);
}

TEST(String, concatenateKeepsOrderAndMixesTypes)
{
	const std::string path{"Core.SceneManagerService"};
	const std::string_view name{"LineLight"};

	const auto result = String::concatenate(path, ".", name);

	ASSERT_EQ(result, "Core.SceneManagerService.LineLight");
	ASSERT_EQ(String::concatenate(), "");
	ASSERT_EQ(String::concatenate("", "", ""), "");
	ASSERT_EQ(String::concatenate("a"), "a");

	const char * cString = "tail";
	ASSERT_EQ(String::concatenate(std::string{"head-"}, cString), "head-tail");
}

TEST(String, encodeBase64MatchesRFC4648Vectors)
{
	/* RFC 4648 § 10 test vectors. */
	ASSERT_EQ(String::encodeBase64(std::string_view{""}), "");
	ASSERT_EQ(String::encodeBase64(std::string_view{"f"}), "Zg==");
	ASSERT_EQ(String::encodeBase64(std::string_view{"fo"}), "Zm8=");
	ASSERT_EQ(String::encodeBase64(std::string_view{"foo"}), "Zm9v");
	ASSERT_EQ(String::encodeBase64(std::string_view{"foob"}), "Zm9vYg==");
	ASSERT_EQ(String::encodeBase64(std::string_view{"fooba"}), "Zm9vYmE=");
	ASSERT_EQ(String::encodeBase64(std::string_view{"foobar"}), "Zm9vYmFy");
}

TEST(String, encodeBase64OverloadsAgreeOnBinaryBytes)
{
	/* 0x00 and 0xFF included: the buffer is binary, never a C string. */
	const std::vector< uint8_t > unsignedBytes{0x00, 0xFF, 0x10, 0x80, 0x7F};
	const std::vector< std::byte > rawBytes{std::byte{0x00}, std::byte{0xFF}, std::byte{0x10}, std::byte{0x80}, std::byte{0x7F}};
	const std::string asString{reinterpret_cast< const char * >(unsignedBytes.data()), unsignedBytes.size()};

	const auto expected = String::encodeBase64(std::span< const uint8_t >{unsignedBytes});

	ASSERT_EQ(expected, "AP8QgH8=");
	ASSERT_EQ(String::encodeBase64(std::span< const std::byte >{rawBytes}), expected);
	ASSERT_EQ(String::encodeBase64(asString), expected);
	ASSERT_EQ(String::decodeBase64(expected), asString);
}

TEST(String, concat)
{
	ASSERT_EQ(String::concat("Year ", 2023), "Year 2023");
	ASSERT_EQ(String::concat("Result : ", 93.5F), "Result : 93.500000");
	ASSERT_EQ(String::concat("Hello", " world !"), "Hello world !");
}

TEST(String, to_string)
{
	ASSERT_EQ(String::to_string(127), "127");
	ASSERT_EQ(String::to_string(-985.25), "-985.250000");
	ASSERT_EQ(String::to_string(true), "true");
	ASSERT_EQ(String::to_string(false), "false");
}

TEST(String, floatVectorSerialization)
{
	Randomizer< int32_t > randomizer{0};

	const auto sourceData = randomizer.vector(20, -32000, 64000);

	const auto serialized = String::serializeVector(sourceData);

	ASSERT_EQ(serialized.empty(), false);

	const auto recoveredData = String::deserializeVector< int >(serialized);

	ASSERT_EQ(sourceData.size(), recoveredData.size());

	for ( size_t index = 0; index < sourceData.size(); ++index )
	{
		ASSERT_EQ(sourceData.at(index), recoveredData.at(index));
	}
}

TEST(String, doubleVectorSerialization)
{
	Randomizer< float > randomizer{0};

	const auto sourceData = randomizer.vector(20, -32000.0F, 64000.0F);

	const auto serialized = String::serializeVector(sourceData);

	ASSERT_EQ(serialized.empty(), false);

	const auto recoveredData = String::deserializeVector< float >(serialized);

	ASSERT_EQ(sourceData.size(), recoveredData.size());

	for ( size_t index = 0; index < sourceData.size(); ++index )
	{
		ASSERT_EQ(sourceData.at(index), recoveredData.at(index));
	}
}

TEST(String, trimEdgeCases)
{
	/* Empty string */
	ASSERT_EQ(String::trim(""), "");

	/* Only whitespace */
	ASSERT_EQ(String::trim("   \t\n  "), "");

	/* No whitespace */
	ASSERT_EQ(String::trim("NoSpaces"), "NoSpaces");

	/* Whitespace in middle only */
	ASSERT_EQ(String::trim("Hello World"), "Hello World");
}

TEST(String, padEdgeCases)
{
	/* Target length smaller than source */
	ASSERT_EQ(String::pad("LongString", 5, '-', String::Side::Right), "LongString");

	/* Target length equal to source */
	ASSERT_EQ(String::pad("Exact", 5, '-', String::Side::Left), "Exact");

	/* Empty string - Should fill entirely with padding */
	ASSERT_EQ(String::pad("", 5, '*', String::Side::Both), "*****");

	/* Single character padding on both sides */
	ASSERT_EQ(String::pad("X", 5, '-', String::Side::Both), "--X--");

	/* Odd padding distribution */
	ASSERT_EQ(String::pad("AB", 7, '*', String::Side::Both), "**AB***");
}

TEST(String, explodeEdgeCases)
{
	/* Delimiter not found */
	const auto result1 = String::explode("NoDelimiterHere", "XXX");
	ASSERT_EQ(result1.size(), 1);
	ASSERT_EQ(result1[0], "NoDelimiterHere");

	/* Empty string */
	const auto result2 = String::explode("", ",");
	ASSERT_EQ(result2.size(), 1);
	ASSERT_EQ(result2[0], "");

	/* Three dashes with -- delimiter */
	const auto result3 = String::explode("---", "--");
	ASSERT_EQ(result3.size(), 2);
	ASSERT_EQ(result3[0], "");
	ASSERT_EQ(result3[1], "-");

	/* Delimiter at start and end - final empty segment not included when delimiter is at end */
	const auto result4 = String::explode("--content--", "--");
	ASSERT_EQ(result4.size(), 2);
	ASSERT_EQ(result4[0], "");
	ASSERT_EQ(result4[1], "content");
}

TEST(String, implodeEdgeCases)
{
	/* Empty vector */
	const std::vector< std::string > empty;
	ASSERT_EQ(String::implode(empty), "");
	ASSERT_EQ(String::implode(empty, ' '), "");

	/* Single element */
	const std::vector< std::string > single{"Alone"};
	ASSERT_EQ(String::implode(single, ','), "Alone");

	/* Empty strings in vector - default behavior (keep empty) */
	const std::vector< std::string > withEmpty{"", "middle", ""};
	ASSERT_EQ(String::implode(withEmpty, '|'), "|middle|");

	/* Empty strings in vector - with ignoreEmpty = true */
	ASSERT_EQ(String::implode(withEmpty, '|', true), "middle");

	/* All empty strings - default behavior */
	const std::vector< std::string > allEmpty{"", "", ""};
	ASSERT_EQ(String::implode(allEmpty, '-'), "--");

	/* All empty strings - with ignoreEmpty = true */
	ASSERT_EQ(String::implode(allEmpty, '-', true), "");

	/* Mixed content with ignoreEmpty = true */
	const std::vector< std::string > mixed{"first", "", "second", "", "", "third"};
	ASSERT_EQ(String::implode(mixed, ' ', false), "first  second   third");
	ASSERT_EQ(String::implode(mixed, ' ', true), "first second third");
}

TEST(String, replaceEdgeCases)
{
	/* Pattern not found */
	ASSERT_EQ(String::replace("notfound", "new", "test string"), "test string");

	/* Count = 0 (replace all) */
	ASSERT_EQ(String::replace("a", "X", "aaa", 0), "XXX");

	/* Replace with empty string */
	ASSERT_EQ(String::replace("bad", "", "bad bad bad"), "  ");

	/* Empty source string */
	ASSERT_EQ(String::replace("any", "thing", ""), "");
}

TEST(String, removeCharsEdgeCases)
{
	/* Character not in string */
	ASSERT_EQ(String::removeChars("Hello", 'z'), "Hello");

	/* Empty string */
	ASSERT_EQ(String::removeChars("", 'a'), "");

	/* All characters removed */
	ASSERT_EQ(String::removeChars("aaaa", 'a'), "");

	/* Multiple character set removal */
	ASSERT_EQ(String::removeChars("Test123", "Test"), "123");
}

TEST(String, fileOperationsEdgeCases)
{
	/* Empty path */
	ASSERT_EQ(String::removeFileExtension(""), "");
	ASSERT_EQ(String::extractFilename(""), "");

	/* No extension */
	ASSERT_EQ(String::removeFileExtension("file_without_ext"), "file_without_ext");

	/* Multiple dots */
	ASSERT_EQ(String::removeFileExtension("archive.tar.gz"), "archive.tar");
	ASSERT_EQ(String::extractFilename("/path/to/archive.tar.gz"), "archive.tar.gz");

	/* Dot at start (hidden file) */
	ASSERT_EQ(String::extractFilename("/home/.hidden"), ".hidden");

	/* Only filename, no path */
	ASSERT_EQ(String::extractFilename("justfile.txt"), "justfile.txt");
}

TEST(String, extractNumbersEdgeCases)
{
	/* No numbers */
	ASSERT_EQ(String::extractNumbers("No digits here!"), "");

	/* Only numbers */
	ASSERT_EQ(String::extractNumbers("123 456 789"), "123 456 789");

	/* Negative numbers */
	ASSERT_EQ(String::extractNumbers("Temperature is -15.5 degrees"), "15.5");
}

TEST(String, extractTagsEdgeCases)
{
	/* No tags */
	const auto empty = String::extractTags("No tags in this string");
	ASSERT_EQ(empty.size(), 0);

	/* Nested tags */
	const auto nested = String::extractTags("Text {OUTER{INNER}} end");
	ASSERT_TRUE(nested.size() > 0);

	/* Unclosed tag */
	const auto unclosed = String::extractTags("Start {UNCLOSED string");
	ASSERT_EQ(unclosed.size(), 0);

	/* Adjacent tags */
	const auto adjacent = String::extractTags("{TAG1}{TAG2}{TAG3}");
	ASSERT_EQ(adjacent.size(), 3);
}

TEST(String, leftRightEdgeCases)
{
	const std::string source{"Sample text for testing"};

	/* Pattern not found */
	ASSERT_EQ(String::left(source, "NOTFOUND"), source);
	ASSERT_EQ(String::right(source, "NOTFOUND"), "");

	/* Pattern at start */
	ASSERT_EQ(String::left(source, "Sample"), "");

	/* Pattern at end */
	ASSERT_EQ(String::right(source, "testing"), "");

	/* Empty pattern */
	ASSERT_EQ(String::left(source, ""), source);
}

TEST(String, toNumberInvalid)
{
	/* Invalid integer string should return 0 or throw depending on implementation */
	ASSERT_EQ(String::toNumber< int >("not_a_number"), 0);
	ASSERT_EQ(String::toNumber< int >(""), 0);

	/* Overflow values */
	ASSERT_EQ(String::toNumber< int8_t >("999"), 0); // Would overflow int8_t

	/* Mixed content */
	ASSERT_EQ(String::toNumber< int >("123abc"), 123); // May parse partial
}

TEST(String, concatMultipleTypes)
{
	/* More than 2 arguments via chaining */
	const auto result1 = String::concat(String::concat("Count: ", 42), " items");
	ASSERT_EQ(result1, "Count: 42 items");

	/* Boolean values */
	ASSERT_EQ(String::concat("Result: ", true), "Result: 1");
	ASSERT_EQ(String::concat("Failed: ", false), "Failed: 0");

	/* Mixed precision floats */
	ASSERT_EQ(String::concat("Pi: ", 3.14159F).substr(0, 9), "Pi: 3.141");
}

TEST(String, vectorSerializationEdgeCases)
{
	/* Empty vector */
	const std::vector< int > emptyVec;
	const auto serializedEmpty = String::serializeVector(emptyVec);
	const auto recoveredEmpty = String::deserializeVector< int >(serializedEmpty);
	ASSERT_EQ(recoveredEmpty.size(), 0);

	/* Single element */
	const std::vector< int > singleVec{42};
	const auto serializedSingle = String::serializeVector(singleVec);
	const auto recoveredSingle = String::deserializeVector< int >(serializedSingle);
	ASSERT_EQ(recoveredSingle.size(), 1);
	ASSERT_EQ(recoveredSingle[0], 42);

	/* Negative and zero values */
	const std::vector< int > mixedVec{-100, 0, 100};
	const auto serializedMixed = String::serializeVector(mixedVec);
	const auto recoveredMixed = String::deserializeVector< int >(serializedMixed);
	ASSERT_EQ(recoveredMixed.size(), 3);
	ASSERT_EQ(recoveredMixed[0], -100);
	ASSERT_EQ(recoveredMixed[1], 0);
	ASSERT_EQ(recoveredMixed[2], 100);
}

TEST(String, ucfirstEdgeCases)
{
	/* Already uppercase */
	ASSERT_EQ(String::ucfirst("ALLCAPS"), "ALLCAPS");

	/* Single character */
	ASSERT_EQ(String::ucfirst("a"), "A");
	ASSERT_EQ(String::ucfirst("Z"), "Z");

	/* Empty string */
	ASSERT_EQ(String::ucfirst(""), "");

	/* Special characters at start */
	ASSERT_EQ(String::ucfirst("123test"), "123test");
	ASSERT_EQ(String::ucfirst("!hello"), "!hello");
}

/* toUpper() / toLower() / ucfirst() hand every byte to std::toupper() / std::tolower(), whose argument must be
 * representable as an unsigned char: a UTF-8 byte (>= 0x80) passed as a negative char is undefined behaviour (the MSVC
 * Debug CRT asserts on it). The bytes of a multi-byte sequence come back unchanged, only the ASCII letters move. */
TEST(String, caseConversionKeepsNonASCIIBytes)
{
	/* "été Ünïcode" in UTF-8: é = C3 A9, Ü = C3 9C, ï = C3 AF. */
	const std::string mixed{"\xC3\xA9t\xC3\xA9 \xC3\x9Cn\xC3\xAF" "code"};

	ASSERT_EQ(String::toUpper(mixed), std::string{"\xC3\xA9T\xC3\xA9 \xC3\x9CN\xC3\xAF" "CODE"});
	ASSERT_EQ(String::toLower(mixed), std::string{"\xC3\xA9t\xC3\xA9 \xC3\x9Cn\xC3\xAF" "code"});

	/* A first byte >= 0x80 is kept by ucfirst(). */
	ASSERT_EQ(String::ucfirst(mixed), mixed);

	/* Every byte value, one at a time: only 'a'-'z' / 'A'-'Z' change. */
	for ( int value = 0; value < 256; ++value )
	{
		const std::string single(1, static_cast< char >(value));
		const auto upper = String::toUpper(single);
		const auto lower = String::toLower(single);

		ASSERT_EQ(upper.size(), 1U);
		ASSERT_EQ(lower.size(), 1U);

		if ( value >= 'a' && value <= 'z' )
		{
			ASSERT_EQ(static_cast< unsigned char >(upper[0]), value - 'a' + 'A');
		}
		else
		{
			ASSERT_EQ(static_cast< unsigned char >(upper[0]), value);
		}

		if ( value >= 'A' && value <= 'Z' )
		{
			ASSERT_EQ(static_cast< unsigned char >(lower[0]), value - 'A' + 'a');
		}
		else
		{
			ASSERT_EQ(static_cast< unsigned char >(lower[0]), value);
		}
	}
}

TEST(String, unicodeToUTF8Range)
{
	/* ASCII range */
	ASSERT_EQ(String::unicodeToUTF8(65), "A");
	ASSERT_EQ(String::unicodeToUTF8(97), "a");

	/* Latin extended */
	ASSERT_EQ(String::unicodeToUTF8(233), "é");

	/* Emoji range (if supported) */
	ASSERT_EQ(String::unicodeToUTF8(128512).empty(), false); // 😀
}

/* 2026-10-01 (engine triad 15): the UTF-8 <-> UTF-16 conversions behind IO::u8path() / IO::toU8String() on Windows. MSVC's
 * char8_t path conversion THROWS on invalid UTF-8 or a lone surrogate (an abort with exceptions off); these never throw
 * and replace every invalid sequence with U+FFFD. */
TEST(String, utf8ToUTF16)
{
	ASSERT_EQ(String::utf8ToUTF16("abc"), u"abc");
	ASSERT_EQ(String::utf8ToUTF16("J\xC3\xA9r\xC3\xB4me"), u"J\u00E9r\u00F4me");
	ASSERT_EQ(String::utf8ToUTF16("\xE6\xBC\xA2"), u"\u6F22");
	ASSERT_EQ(String::utf8ToUTF16("\xF0\x9F\x98\x80"), u"\U0001F600");
	ASSERT_EQ(String::utf8ToUTF16(""), u"");
	/* Invalid: a Latin-1 byte, a truncated sequence, an overlong form, a CESU-8 surrogate, a code point past U+10FFFF. */
	ASSERT_EQ(String::utf8ToUTF16("J\xE9r"), u"J\uFFFDr");
	ASSERT_EQ(String::utf8ToUTF16("a\xF0\x9F"), u"a\uFFFD");
	ASSERT_EQ(String::utf8ToUTF16("\xC0\xAF"), u"\uFFFD\uFFFD");
	ASSERT_EQ(String::utf8ToUTF16("\xED\xA0\x80"), u"\uFFFD\uFFFD\uFFFD");
	ASSERT_EQ(String::utf8ToUTF16("\xF4\x90\x80\x80"), u"\uFFFD\uFFFD\uFFFD\uFFFD");
	ASSERT_EQ(String::utf8ToUTF16(std::string_view{"a\0b", 3}), std::u16string(u"a\0b", 3));
}

/* 2027-01-02: the one decoder, a character at a time: where it stops matters as much as what it gives. */
namespace
{
	/** @brief A character of a text, and where the next one starts. */
	struct DecodedCharacter
	{
		char32_t character;
		size_t next;
	};

	/** @brief Returns whether a text decodes to these characters, all of them and nothing after. */
	[[nodiscard]]
	bool
	decodesTo (std::string_view text, std::initializer_list< DecodedCharacter > expected)
	{
		size_t offset = 0;

		for ( const auto & [character, next] : expected )
		{
			if ( offset >= text.size() || String::decodeUTF8(text, offset) != character || offset != next )
			{
				return false;
			}
		}

		return offset == text.size();
	}
}

/* The first and the last character of each length. */
TEST(String, decodeUTF8EveryLength)
{
	using namespace std::string_view_literals;

	EXPECT_TRUE(decodesTo("\0\x7F"sv, {{.character = 0x00, .next = 1}, {.character = 0x7F, .next = 2}}));
	EXPECT_TRUE(decodesTo("\xC2\x80\xDF\xBF", {{.character = 0x80, .next = 2}, {.character = 0x7FF, .next = 4}}));
	EXPECT_TRUE(decodesTo("\xE0\xA0\x80\xEF\xBF\xBF", {{.character = 0x800, .next = 3}, {.character = 0xFFFF, .next = 6}}));
	EXPECT_TRUE(decodesTo("\xF0\x90\x80\x80\xF4\x8F\xBF\xBF", {{.character = 0x10000, .next = 4}, {.character = 0x10FFFF, .next = 8}}));
}

/* A damaged sequence gives one U+FFFD, and the character after it is read whole. */
TEST(String, decodeUTF8DamagedSequence)
{
	EXPECT_TRUE(decodesTo("\xC3(", {{.character = 0xFFFD, .next = 1}, {.character = U'(', .next = 2}}));
	EXPECT_TRUE(decodesTo("\xE2\x82" "a", {{.character = 0xFFFD, .next = 2}, {.character = U'a', .next = 3}}));
	EXPECT_TRUE(decodesTo("\xE2\x82\xC3\xA9", {{.character = 0xFFFD, .next = 2}, {.character = 0xE9, .next = 4}}));
	EXPECT_TRUE(decodesTo("\xF0\x9F\x98", {{.character = 0xFFFD, .next = 3}}));
	EXPECT_TRUE(decodesTo("\x80\xFF", {{.character = 0xFFFD, .next = 1}, {.character = 0xFFFD, .next = 2}}));
}

TEST(String, utf16ToUTF8)
{
	ASSERT_EQ(String::utf16ToUTF8(u"abc"), "abc");
	ASSERT_EQ(String::utf16ToUTF8(u"J\u00E9r\u00F4me"), "J\xC3\xA9r\xC3\xB4me");
	ASSERT_EQ(String::utf16ToUTF8(u"\U0001F600"), "\xF0\x9F\x98\x80");
	/* A lone surrogate (NTFS allows one in a file name), high or low. */
	ASSERT_EQ(String::utf16ToUTF8(std::u16string{u'a', static_cast< char16_t >(0xDC00), u'b'}), "a\xEF\xBF\xBD" "b");
	ASSERT_EQ(String::utf16ToUTF8(std::u16string{static_cast< char16_t >(0xD83D)}), "\xEF\xBF\xBD");

	/* A round trip of valid text is exact. */
	const std::string text{"Abc \xC3\xA9\xE6\xBC\xA2\xF0\x9F\x98\x80 \xE2\x82\xAC"};
	ASSERT_EQ(String::utf16ToUTF8(String::utf8ToUTF16(text)), text);
}

/* 2026-10-12 (rule C): the strict check a trust boundary runs before a third-party API that THROWS on invalid UTF-8
 * (fastgltf's u8path() of a percent-decoded glTF uri on MSVC, an abort). */
TEST(String, isValidUTF8)
{
	ASSERT_TRUE(String::isValidUTF8(""));
	ASSERT_TRUE(String::isValidUTF8("plain.bin"));
	ASSERT_TRUE(String::isValidUTF8("J\xC3\xA9r\xC3\xB4me \xCE\xA9 \xE6\x97\xA5 \xF0\x9F\x98\x80"));
	/* A genuine U+FFFD is valid UTF-8. */
	ASSERT_TRUE(String::isValidUTF8("\xEF\xBF\xBD"));
	ASSERT_TRUE(String::isValidUTF8(std::string_view{"a\0b", 3}));
	/* Invalid: a Latin-1 byte, a lone continuation byte, a truncated sequence, an overlong form, a CESU-8 surrogate,
	 * a code point past U+10FFFF, F5-FF. */
	ASSERT_FALSE(String::isValidUTF8("\xFF.bin"));
	ASSERT_FALSE(String::isValidUTF8("J\xE9r"));
	ASSERT_FALSE(String::isValidUTF8("\x80"));
	ASSERT_FALSE(String::isValidUTF8("a\xF0\x9F"));
	ASSERT_FALSE(String::isValidUTF8("\xC0\xAF"));
	ASSERT_FALSE(String::isValidUTF8("\xED\xA0\x80"));
	ASSERT_FALSE(String::isValidUTF8("\xF4\x90\x80\x80"));
	ASSERT_FALSE(String::isValidUTF8("\xF5\x80\x80\x80"));
}
