/*
 * src/Testing/test_PixelFactoryTextPixmap.cpp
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
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "Constants.hpp"
#include "DiagnosticsCapture.hpp"
#include "Logging/Severity.hpp"
#include "Math/Space2D/AARectangle.hpp"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/FileIO.hpp"
#include "PixelFactory/Font.hpp"
#include "PixelFactory/Glyph.hpp"
#include "PixelFactory/GlyphCache.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "PixelFactory/Processor.hpp"
#include "PixelFactory/TextProcessor.hpp"
#include "PixelFactory/Types.hpp"
#include "Randomizer.hpp"
#include "Thread.hpp"
#include "Time/Elapsed/PrintScopeRealTime.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::PixelFactory;
using namespace EmEn::Base::Time::Elapsed;

/* 2026-10-08: both blocks below were commented out: the TrueType font rendered no glyph, and TextProcessor's pixmap
 * constructor read a Pixmap::area() that does not exist (that template constructor was never instantiated). */
TEST(PixelFactoryTextProcessor, write)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	Pixmap< uint8_t > image{1024, 1024, ChannelMode::RGB};

	{
		PrintScopeRealTime stat{"Processor::fill(pattern)"};

		Pixmap< uint8_t > pattern;

		ASSERT_TRUE(FileIO::read(SmallPatternRBG_2, pattern));

		ASSERT_TRUE(image.fill(Processor< uint8_t >::toRGB(pattern)));
	}

	Font< uint8_t > fixedFont;

	EXPECT_TRUE(fixedFont.readFile(TrueTypeFont, 48, true));

	{
		PrintScopeRealTime stat{"TextProcessor::write(fixedFont)"};

		TextProcessor< uint8_t > textProcessor{image};
		textProcessor.setFont(fixedFont, 48);
		textProcessor.setFontColor(DarkRed);
		textProcessor.setDrawMode(DrawPixelMode::Normal);
		textProcessor.setRectangle({32, 32, 1024 - 64, 512 - 64});
		textProcessor.setLineSpace(8);

		EXPECT_TRUE(textProcessor.write(LoremIpsum));
	}

	Font< uint8_t > trueTypeFont;

	EXPECT_TRUE(trueTypeFont.readFile(TrueTypeFont, 32, false));

	{
		PrintScopeRealTime stat{"TextProcessor::write(trueTypeFont)"};

		TextProcessor< uint8_t > textProcessor{image};
		textProcessor.setFont(trueTypeFont, 32);
		textProcessor.setFontColor(Green);
		textProcessor.setDrawMode(DrawPixelMode::Normal);
		textProcessor.setRectangle({64, 64 + 512, 1024 - 128, 512 - 128});
		textProcessor.setLineSpace(4);

		EXPECT_TRUE(textProcessor.write(LoremIpsum));
	}

	ASSERT_TRUE(FileIO::write(image, AssetsDirectory / "tmp_textPixmap.png", true));

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	/* NOTE: A PrintScopeRealTime timer logs when it is destroyed, before or after this snapshot: it is captured, not counted. */
	EXPECT_EQ(captured.countWithoutDebug() - captured.count(EmEn::Base::Severity::Info, "Time::Elapsed::PrintScopeRealTime"), 0U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

/* The pixmap font (the coverage pass, 2026-10-17). */
namespace
{
	[[nodiscard]]
	Pixmap< uint8_t >
	loadCharsMap ()
	{
		Pixmap< uint8_t > charsMap;
		static_cast< void >(FileIO::read(FixedFont, charsMap));

		return charsMap;
	}
}

TEST(PixelFactoryFont, proportionalGlyphsKeepTheirAspectAtEverySize)
{
	/* The engine's FontResource parses the default font at 16, 24 and 32 px, proportional. Below the 32-px cell every
	 * glyph used to take the CELL's width: 'i' and '.' came out 16 x 16, as wide as 'W'. */
	const auto charsMap = loadCharsMap();
	ASSERT_TRUE(charsMap.isValid());

	Font< uint8_t > font;
	ASSERT_TRUE(font.parsePixmap(charsMap, 32U, false));
	ASSERT_TRUE(font.parsePixmap(charsMap, 24U, false));
	ASSERT_TRUE(font.parsePixmap(charsMap, 16U, false));

	const auto * reference = font.glyphs(32U);
	ASSERT_NE(reference, nullptr);

	for ( const uint32_t size : {24U, 16U} )
	{
		const auto * glyphs = font.glyphs(size);
		ASSERT_NE(glyphs, nullptr);

		for ( const char character : {'i', 'l', '.', 'm', 'W', 'A', '1'} )
		{
			const auto code = static_cast< uint8_t >(character);
			const auto expected = static_cast< double >(reference->glyph(code).width()) * static_cast< double >(size) / 32.0;

			EXPECT_EQ(glyphs->glyph(code).height(), size) << character;
			EXPECT_NEAR(static_cast< double >(glyphs->glyph(code).width()), expected, 1.0) << character << " at " << size << " px";
		}

		EXPECT_LT(glyphs->glyph(static_cast< uint8_t >('.')).width(), glyphs->glyph(static_cast< uint8_t >('W')).width()) << size;
	}
}

TEST(PixelFactoryFont, fixedWidthGlyphsKeepTheCellWidth)
{
	const auto charsMap = loadCharsMap();
	ASSERT_TRUE(charsMap.isValid());

	Font< uint8_t > font;
	ASSERT_TRUE(font.parsePixmap(charsMap, 16U, true));

	const auto * glyphs = font.glyphs(16U);
	ASSERT_NE(glyphs, nullptr);
	EXPECT_TRUE(glyphs->isFixedWidth());

	for ( const char character : {'i', '.', 'W'} )
	{
		EXPECT_EQ(glyphs->glyph(static_cast< uint8_t >(character)).width(), 16U) << character;
	}
}

TEST(PixelFactoryFont, refusalsAndClosestSize)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	Font< uint8_t > font;

	/* No size loaded yet. */
	EXPECT_EQ(font.glyphs(16U), nullptr);

	/* An empty map, a colour map, dimensions that are not a multiple of 16. */
	EXPECT_FALSE(font.parsePixmap(Pixmap< uint8_t >{}, 16U, false));
	EXPECT_FALSE(font.parsePixmap(Pixmap< uint8_t >{32U, 32U, ChannelMode::RGB}, 16U, false));
	EXPECT_FALSE(font.parsePixmap(Pixmap< uint8_t >{100U, 100U, ChannelMode::Grayscale}, 16U, false));

	/* The closest loaded size, the smaller one on a tie. */
	const auto charsMap = loadCharsMap();
	ASSERT_TRUE(font.parsePixmap(charsMap, 16U, false));
	ASSERT_TRUE(font.parsePixmap(charsMap, 32U, false));
	EXPECT_EQ(font.glyphs(20U)->height(), 16U);
	EXPECT_EQ(font.glyphs(30U)->height(), 32U);
	EXPECT_EQ(font.glyphs(24U)->height(), 16U);
	EXPECT_EQ(font.glyphs(8U)->height(), 16U);
	EXPECT_EQ(font.glyphs(100U)->height(), 32U);

	/* The file type comes from the extension. */
	Font< uint8_t > fromFile;
	EXPECT_TRUE(fromFile.readFile(FixedFont, 16U, false));
	EXPECT_FALSE(fromFile.readFile(std::filesystem::path{"font.xyz"}, 16U, false));

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "PixelFactory::Font"), 5U);
	EXPECT_EQ(captured.countWithoutDebug(), 5U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

/* The text layout in pixels (2026-10-18). */
namespace
{
	/** @brief Writes a text with a font size on a black 256 x 128 grayscale pixmap, the area starting at a column. */
	[[nodiscard]]
	Pixmap< uint8_t >
	writeText (const Font< uint8_t > & font, uint32_t size, const std::string & text, int32_t left, int32_t areaWidth)
	{
		Pixmap< uint8_t > target{256U, 128U, ChannelMode::Grayscale};
		static_cast< void >(target.fill(Black));

		TextProcessor< uint8_t > processor{target};
		processor.setFont(font, size);
		processor.setFontColor(White);
		processor.setRectangle({left, 0, areaWidth, 128});
		static_cast< void >(processor.write(text));

		return target;
	}

	/** @brief Returns whether a band of rows holds ink at or after a column. */
	[[nodiscard]]
	bool
	hasInk (const Pixmap< uint8_t > & target, uint32_t firstRow, uint32_t lastRow, uint32_t fromColumn)
	{
		for ( uint32_t row = firstRow; row <= lastRow; ++row )
		{
			for ( uint32_t column = fromColumn; column < target.width(); ++column )
			{
				if ( target.pixelElement(column, row, Channel::Red) > 0 )
				{
					return true;
				}
			}
		}

		return false;
	}
}

TEST(PixelFactoryTextProcessor, proportionalFontAdvancesByEachGlyph)
{
	/* "il" equals 'i' at the area's left plus 'l' one glyph width and one letter spacing further: the pen used to move
	 * by the widest glyph's cell, a proportional font came out letter-spaced like a monospaced one. */
	const auto charsMap = loadCharsMap();
	ASSERT_TRUE(charsMap.isValid());

	Font< uint8_t > font;
	ASSERT_TRUE(font.parsePixmap(charsMap, 32U, false));

	const auto * glyphs = font.glyphs(32U);
	ASSERT_NE(glyphs, nullptr);
	EXPECT_EQ(glyphs->letterSpacing(), 2U);

	const auto widthI = static_cast< int32_t >(glyphs->glyph(static_cast< uint8_t >('i')).width());
	const auto spacing = static_cast< int32_t >(glyphs->letterSpacing());
	ASSERT_LT(widthI + spacing, static_cast< int32_t >(glyphs->widestChar()));

	const auto both = writeText(font, 32U, "il", 0, 256);
	auto expected = writeText(font, 32U, "i", 0, 256);
	{
		TextProcessor< uint8_t > processor{expected};
		processor.setFont(font, 32U);
		processor.setFontColor(White);
		processor.setRectangle({widthI + spacing, 0, 256 - (widthI + spacing), 128});
		ASSERT_TRUE(processor.write("l"));
	}

	EXPECT_TRUE(both.data() == expected.data());
}

TEST(PixelFactoryTextProcessor, fixedWidthFontKeepsItsGrid)
{
	const auto charsMap = loadCharsMap();
	ASSERT_TRUE(charsMap.isValid());

	Font< uint8_t > font;
	ASSERT_TRUE(font.parsePixmap(charsMap, 32U, true));
	EXPECT_EQ(font.glyphs(32U)->letterSpacing(), 0U);

	const auto both = writeText(font, 32U, "il", 0, 256);
	auto expected = writeText(font, 32U, "i", 0, 256);
	{
		TextProcessor< uint8_t > processor{expected};
		processor.setFont(font, 32U);
		processor.setFontColor(White);
		processor.setRectangle({32, 0, 256 - 32, 128});
		ASSERT_TRUE(processor.write("l"));
	}

	EXPECT_TRUE(both.data() == expected.data());
}

TEST(PixelFactoryTextProcessor, wordsWrapByTheirPixelWidth)
{
	const auto charsMap = loadCharsMap();
	ASSERT_TRUE(charsMap.isValid());

	Font< uint8_t > font;
	ASSERT_TRUE(font.parsePixmap(charsMap, 32U, false));

	const auto * glyphs = font.glyphs(32U);
	const auto widthM = glyphs->glyph(static_cast< uint8_t >('m')).width();
	const auto spacing = glyphs->letterSpacing();
	const auto wordWidth = (3U * widthM) + (2U * spacing);

	/* The area holds one "mmm" but not "mmm mmm": the second word, the LAST of the text, goes whole to the second row
	 * (the last word used to be cut where the row ended). */
	const auto areaWidth = static_cast< int32_t >(wordWidth + 8U);
	const auto target = writeText(font, 32U, "mmm mmm", 0, areaWidth);

	EXPECT_TRUE(hasInk(target, 0U, 31U, 0U));
	EXPECT_FALSE(hasInk(target, 0U, 31U, wordWidth)) << "the first row holds more than its word";
	EXPECT_TRUE(hasInk(target, 32U, 63U, 0U)) << "the second word did not wrap";
	EXPECT_FALSE(hasInk(target, 32U, 63U, wordWidth));
	EXPECT_FALSE(hasInk(target, 64U, 127U, 0U));

	/* A word wider than a whole row is cut where the row ends instead. */
	const auto narrow = writeText(font, 32U, "mmm", 0, static_cast< int32_t >(widthM + spacing + widthM));

	EXPECT_TRUE(hasInk(narrow, 0U, 31U, 0U));
	EXPECT_TRUE(hasInk(narrow, 32U, 63U, 0U)) << "the third 'm' did not go to the second row";
	EXPECT_FALSE(hasInk(narrow, 64U, 127U, 0U));
}

/* The text is UTF-8 (2027-01-02, caution-points § PixelFactory): one character, one cell, whatever its byte count. */
namespace
{
	/** @brief Draws cells of a font one after another on the first row, by their codes: what a text must come out as. */
	[[nodiscard]]
	Pixmap< uint8_t >
	drawCells (const ASCIIGlyphArray< uint8_t > & glyphs, const std::vector< uint8_t > & codes)
	{
		Pixmap< uint8_t > target{256U, 128U, ChannelMode::Grayscale};
		static_cast< void >(target.fill(Black));

		uint32_t pen = 0;

		for ( const auto code : codes )
		{
			const auto & glyph = glyphs.glyph(code);

			for ( uint32_t row = 0; row < glyph.height(); ++row )
			{
				for ( uint32_t column = 0; column < glyph.width() && pen + column < target.width(); ++column )
				{
					target.data()[(static_cast< size_t >(row) * target.width()) + pen + column] = glyph.pixelElement(column, row, Channel::Red);
				}
			}

			pen += (glyphs.isFixedWidth() ? glyphs.widestChar() : glyph.width()) + glyphs.letterSpacing();
		}

		return target;
	}
}

TEST(PixelFactoryTextProcessor, anAccentedLetterIsOneCharacter)
{
	const auto charsMap = loadCharsMap();
	ASSERT_TRUE(charsMap.isValid());

	for ( const bool fixedWidth : {false, true} )
	{
		Font< uint8_t > font;
		ASSERT_TRUE(font.parsePixmap(charsMap, 32U, fixedWidth));

		const auto * glyphs = font.glyphs(32U);
		ASSERT_NE(glyphs, nullptr);

		/* "é" (C3 A9) is the cell E9, and the next letter follows it directly: it used to be drawn as the cells C3 and A9. */
		const auto written = writeText(font, 32U, "\xC3\xA9" "a", 0, 256);
		const auto expected = drawCells(*glyphs, {0xE9U, static_cast< uint8_t >('a')});

		EXPECT_TRUE(written.data() == expected.data()) << "fixed width: " << fixedWidth;
	}
}

TEST(PixelFactoryTextProcessor, accentedWordsWrapByTheirCharacters)
{
	const auto charsMap = loadCharsMap();
	ASSERT_TRUE(charsMap.isValid());

	Font< uint8_t > font;
	ASSERT_TRUE(font.parsePixmap(charsMap, 32U, false));

	const auto * glyphs = font.glyphs(32U);
	ASSERT_NE(glyphs, nullptr);

	/* An area as wide as "ééé" holds it on one row: the word used to be measured with six characters. */
	const auto wordWidth = (3U * glyphs->glyph(0xE9U).width()) + (2U * glyphs->letterSpacing());
	const auto target = writeText(font, 32U, "\xC3\xA9\xC3\xA9\xC3\xA9 \xC3\xA9\xC3\xA9\xC3\xA9", 0, static_cast< int32_t >(wordWidth));

	EXPECT_TRUE(hasInk(target, 0U, 31U, 0U));
	EXPECT_TRUE(hasInk(target, 32U, 63U, 0U)) << "the second word did not go to the second row";
	EXPECT_FALSE(hasInk(target, 64U, 127U, 0U)) << "a word was cut";
}

/* What the tests of the characters beyond the cells share. */
namespace
{
	/** @brief Returns a character of a font, a blank of no width when it has none. */
	[[nodiscard]]
	Glyph< uint8_t >
	glyphOf (const Font< uint8_t > & font, char32_t codePoint, uint32_t size)
	{
		return font.findGlyph(codePoint, size).value_or(Glyph< uint8_t >{});
	}

	/** @brief Returns a black picture of the size writeText() gives. */
	[[nodiscard]]
	Pixmap< uint8_t >
	blackPicture ()
	{
		Pixmap< uint8_t > target{256U, 128U, ChannelMode::Grayscale};
		static_cast< void >(target.fill(Black));

		return target;
	}

	/** @brief Draws a text in white over the whole of a picture, with fallback fonts. */
	[[nodiscard]]
	Pixmap< uint8_t >
	writeWithFallback (const Font< uint8_t > & font, const std::vector< const Font< uint8_t > * > & fallbackFonts, const std::string & text, uint32_t size = 32U)
	{
		auto target = blackPicture();

		TextProcessor< uint8_t > processor{target};
		processor.setFont(font, size);
		processor.setFallbackFonts(fallbackFonts);
		processor.setFontColor(White);
		static_cast< void >(processor.write(text));

		return target;
	}

	/** @brief Copies a glyph on the first row of a picture, its pen at a column, on the baseline of the font: what a text
	 * must come out as. */
	void
	stamp (Pixmap< uint8_t > & target, const ASCIIGlyphArray< uint8_t > & font, const Glyph< uint8_t > & glyph, uint32_t penX)
	{
		const auto * pixels = glyph.pixmap();

		if ( pixels == nullptr )
		{
			return;
		}

		for ( uint32_t row = 0; row < pixels->height(); ++row )
		{
			const auto targetRow = static_cast< int64_t >(font.baseline()) - glyph.top() + row;

			for ( uint32_t column = 0; targetRow >= 0 && column < pixels->width(); ++column )
			{
				const auto targetColumn = static_cast< size_t >(static_cast< int64_t >(penX) + glyph.left() + column);

				target.data()[(static_cast< size_t >(targetRow) * target.width()) + targetColumn] = pixels->pixelElement(column, row, Channel::Red);
			}
		}
	}

	/** @brief What changed between two pictures. */
	struct InkChange
	{
		uint32_t lost{0};
		uint32_t added{0};
		/** @brief The last column with more ink. */
		uint32_t lastColumn{0};
	};

	/** @brief Compares the ink of two pictures of one size. */
	[[nodiscard]]
	InkChange
	compareInk (const Pixmap< uint8_t > & before, const Pixmap< uint8_t > & after)
	{
		InkChange change;

		for ( size_t index = 0; index < before.data().size(); ++index )
		{
			if ( before.data()[index] > after.data()[index] )
			{
				++change.lost;
			}
			else if ( before.data()[index] < after.data()[index] )
			{
				++change.added;
				change.lastColumn = std::max(change.lastColumn, static_cast< uint32_t >(index % before.width()));
			}
		}

		return change;
	}

	/** @brief Returns the cells whose character is not found back in them. */
	[[nodiscard]]
	std::vector< uint32_t >
	cellsWithoutCharacter ()
	{
		using Cells = ASCIIGlyphArray< uint8_t >;

		std::vector< uint32_t > cells;

		for ( uint32_t cell = 0; cell < ASCIICount; ++cell )
		{
			if ( Cells::cellOf(Cells::characterOf(static_cast< uint8_t >(cell))) != static_cast< uint8_t >(cell) )
			{
				cells.push_back(cell);
			}
		}

		return cells;
	}

	/** @brief Renders the printable ASCII characters of a font at a size. @return size_t The bytes of their pixels. */
	size_t
	renderCharacters (const Font< uint8_t > & font, uint32_t size)
	{
		size_t bytes = 0;

		for ( char32_t codePoint = U'!'; codePoint <= U'~'; ++codePoint )
		{
			if ( const auto glyph = glyphOf(font, codePoint, size); glyph.pixmap() != nullptr )
			{
				bytes += glyph.pixmap()->bytes< size_t >();
			}
		}

		return bytes;
	}

	/** @brief Draws and measures an ideograph at thirty-two sizes. @return uint32_t The wrong results. */
	[[nodiscard]]
	uint32_t
	countWrongDrawings (const Font< uint8_t > & font, const std::string & text, const Pixmap< uint8_t > & expected)
	{
		uint32_t wrong = 0;

		for ( uint32_t size = 16U; size < 48U; ++size )
		{
			if ( glyphOf(font, 0x65E5, size).advance() != size || writeText(font, 24U, text, 0, 256).data() != expected.data() )
			{
				++wrong;
			}
		}

		return wrong;
	}

	/** @brief Returns up to two hundred random bytes, half of them those of multi-byte sequences. */
	[[nodiscard]]
	std::string
	randomBytes (Randomizer< int32_t > & randomizer)
	{
		std::string text(static_cast< size_t >(randomizer.value(0, 200)), '\0');

		for ( auto & character : text )
		{
			const auto high = randomizer.value(0, 1) * 128;

			character = static_cast< char >(static_cast< uint8_t >(high + randomizer.value(0, 127)));
		}

		return text;
	}
}

/* The cells 80 to 9F are those of Windows-1252: the punctuation a French or an English text needs beside Latin-1. */
TEST(PixelFactoryFont, everyCellKnowsItsCharacter)
{
	using Cells = ASCIIGlyphArray< uint8_t >;

	/* Windows-1252 leaves these five undefined. */
	EXPECT_EQ(cellsWithoutCharacter(), (std::vector< uint32_t >{0x81U, 0x8DU, 0x8FU, 0x90U, 0x9DU}));
	EXPECT_EQ(Cells::cellOf(0x20AC), 0x80U);
	EXPECT_EQ(Cells::cellOf(0x0153), 0x9CU);
	/* A C1 control code has no cell: it never shows the character of its number. */
	EXPECT_EQ(Cells::cellOf(0x80), std::nullopt);
	EXPECT_EQ(Cells::cellOf(0x65E5), std::nullopt);
}

TEST(PixelFactoryTextProcessor, aCharsMapIsReadAsWindows1252)
{
	const auto charsMap = loadCharsMap();
	ASSERT_TRUE(charsMap.isValid());

	Font< uint8_t > font;
	ASSERT_TRUE(font.parsePixmap(charsMap, 32U, false));

	/* "œ€" in UTF-8. */
	EXPECT_TRUE(writeText(font, 32U, "\xC5\x93\xE2\x82\xAC", 0, 256).data() == drawCells(*font.glyphs(32U), {0x9CU, 0x80U}).data());
}

/* Owner decision, 2027-01-02: an empty box for a character no font has, one for each damaged sequence, and the text goes on. */
TEST(PixelFactoryTextProcessor, aMissingOrDamagedCharacterIsOneBox)
{
	Font< uint8_t > font;
	ASSERT_TRUE(font.readFile(TrueTypeFont, 32U, false));

	const auto * glyphs = font.glyphs(32U);
	ASSERT_NE(glyphs, nullptr);

	const auto & box = glyphs->missingGlyph();
	ASSERT_NE(box.pixmap(), nullptr);
	EXPECT_EQ(box.top(), static_cast< int32_t >(box.pixmap()->height())) << "the box does not stand on the baseline";

	/* 'A', the box, 'A'. */
	const auto letter = glyphOf(font, U'A', 32U);
	auto expected = blackPicture();
	stamp(expected, *glyphs, letter, 0U);
	stamp(expected, *glyphs, box, letter.advance());
	stamp(expected, *glyphs, letter, letter.advance() + box.advance());

	/* An ideograph the font lacks, a cut sequence (two bytes of three), a stray byte, U+FFFD itself, a mark no font has. */
	for ( const std::string & text : {std::string{"A\xE6\x97\xA5" "A"}, std::string{"A\xE2\x82" "A"}, std::string{"A\xFF" "A"}, std::string{"A\xEF\xBF\xBD" "A"}, std::string{"A\xCC\x96" "A"}} )
	{
		EXPECT_TRUE(writeText(font, 32U, text, 0, 256).data() == expected.data()) << text;
	}
}

TEST(PixelFactoryTextProcessor, aFallbackFontGivesTheMissingCharacter)
{
	Font< uint8_t > font;
	ASSERT_TRUE(font.readFile(TrueTypeFont, 32U, false));

	Font< uint8_t > unicodeFont;
	ASSERT_TRUE(unicodeFont.readFile(UnicodeFont, 16U, false));

	/* The fallback font is asked at the size of the text, whatever the size it was read at. */
	const auto ideograph = glyphOf(unicodeFont, 0x65E5, 32U);
	ASSERT_NE(ideograph.pixmap(), nullptr);
	EXPECT_EQ(ideograph.advance(), 32U);

	/* Its pixels, on the baseline of the text's font. */
	auto expected = blackPicture();
	stamp(expected, *font.glyphs(32U), ideograph, 0U);

	EXPECT_TRUE(writeWithFallback(font, {&font, &unicodeFont}, "\xE6\x97\xA5").data() == expected.data());
}

TEST(PixelFactoryTextProcessor, aFixedWidthFontGivesAnIdeographTwoCells)
{
	Font< uint8_t > font;
	ASSERT_TRUE(font.readFile(TrueTypeFont, 32U, true));

	Font< uint8_t > unicodeFont;
	ASSERT_TRUE(unicodeFont.readFile(UnicodeFont, 32U, false));

	const auto * glyphs = font.glyphs(32U);
	const auto cell = glyphs->widestChar();
	const auto ideograph = glyphOf(unicodeFont, 0x65E5, 32U);
	const auto onGrid = ideograph.onGrid(cell);

	EXPECT_EQ(onGrid.advance(), 2U * cell);
	EXPECT_EQ(onGrid.left(), ideograph.left() + static_cast< int32_t >(((2U * cell) - 32U) / 2U)) << "not centred";

	/* The letter after it is still on the grid. */
	const auto letter = glyphs->find(U'A').value_or(Glyph< uint8_t >{});
	auto expected = blackPicture();
	stamp(expected, *glyphs, letter, 0U);
	stamp(expected, *glyphs, onGrid, cell);
	stamp(expected, *glyphs, letter, 3U * cell);

	EXPECT_TRUE(writeWithFallback(font, {&unicodeFont}, "A\xE6\x97\xA5" "A").data() == expected.data());
}

TEST(PixelFactoryTextProcessor, aCombiningMarkIsDrawnOverItsLetter)
{
	Font< uint8_t > font;
	ASSERT_TRUE(font.readFile(UnicodeFont, 16U, false));

	/* "Ae", then "A" + U+0301 + "e" (the font has no Á): the same letters at the same places, and the accent over the first one. */
	const auto change = compareInk(writeText(font, 16U, "Ae", 0, 256), writeText(font, 16U, "A\xCC\x81" "e", 0, 256));

	EXPECT_EQ(change.lost, 0U);
	EXPECT_GT(change.added, 0U);
	EXPECT_LT(change.lastColumn, 8U) << "the accent is not over its letter";

	/* It takes no place in the width of a word either: "AA" accented fits the area of "AA". */
	const auto target = writeText(font, 16U, "e A\xCC\x81" "A\xCC\x81", 0, 32);

	EXPECT_TRUE(hasInk(target, 0U, 15U, 16U));
	EXPECT_FALSE(hasInk(target, 16U, 127U, 0U));
}

/* macOS gives its file names decomposed (2027-01-02: the accent floated three rows above a small letter). */
TEST(PixelFactoryTextProcessor, aDecomposedTextIsDrawnAsTheComposedOne)
{
	Font< uint8_t > unicodeFont;
	ASSERT_TRUE(unicodeFont.readFile(UnicodeFont, 16U, false));

	EXPECT_TRUE(writeText(unicodeFont, 16U, "e\xCC\x81" "A", 0, 256).data() == writeText(unicodeFont, 16U, "\xC3\xA9" "A", 0, 256).data());

	/* The width of a word is that of its composed form too: it wraps at the same place. */
	EXPECT_TRUE(writeText(unicodeFont, 16U, "A e\xCC\x81" "e\xCC\x81", 0, 32).data() == writeText(unicodeFont, 16U, "A \xC3\xA9\xC3\xA9", 0, 32).data());

	/* A font without the mark but with the letter gives the letter, and no fallback font is asked. */
	Font< uint8_t > font;
	ASSERT_TRUE(font.readFile(TrueTypeFont, 32U, false));

	EXPECT_TRUE(writeWithFallback(font, {&unicodeFont}, "e\xCC\x81").data() == writeWithFallback(font, {}, "\xC3\xA9").data());
}

/* 2027-01-02: what rises above the line lost its first rows on the first line of a text, and covered the line above elsewhere. */
TEST(PixelFactoryTextProcessor, aFallbackCharacterStaysInsideItsLine)
{
	constexpr uint32_t Size{36U};

	Font< uint8_t > font;
	ASSERT_TRUE(font.readFile(TrueTypeFont, Size, false));

	Font< uint8_t > unicodeFont;
	ASSERT_TRUE(unicodeFont.readFile(UnicodeFont, Size, false));

	const auto * glyphs = font.glyphs(Size);
	ASSERT_NE(glyphs, nullptr);

	const auto baseline = static_cast< int32_t >(glyphs->baseline());
	const auto ideograph = glyphOf(unicodeFont, 0x65E5, Size);
	const auto thai = glyphOf(unicodeFont, 0x0E01, Size);
	const auto letter = glyphOf(font, U'A', Size);

	/* The ideograph rises above the line of the font, the Thai letter does not. */
	const auto over = ideograph.top() - baseline;
	ASSERT_GT(over, 0);
	ASSERT_LT(thai.top(), baseline);

	/* Side by side, they are lowered by as much: they keep one baseline. A letter of the font ends the run: it stays on
	 * the baseline of the line, and so does the Thai letter after it. */
	auto expected = blackPicture();
	stamp(expected, *glyphs, thai.lowered(over), 0U);
	stamp(expected, *glyphs, ideograph.lowered(over), thai.advance());
	stamp(expected, *glyphs, letter, thai.advance() + ideograph.advance());
	stamp(expected, *glyphs, thai, thai.advance() + ideograph.advance() + letter.advance());

	EXPECT_TRUE(writeWithFallback(font, {&unicodeFont}, "\xE0\xB8\x81\xE6\x97\xA5" "A\xE0\xB8\x81", Size).data() == expected.data());
}

TEST(PixelFactoryTextProcessor, aFallbackCharacterTooLowIsRaised)
{
	Font< uint8_t > font;
	ASSERT_TRUE(font.readFile(UnicodeFont, 32U, false));

	Font< uint8_t > otherFont;
	ASSERT_TRUE(otherFont.readFile(TrueTypeFont, 32U, false));

	const auto * glyphs = font.glyphs(32U);
	ASSERT_NE(glyphs, nullptr);

	/* The cedilla of Ç goes below the line, and there is room above it. */
	const auto letter = glyphOf(otherFont, 0x00C7, 32U);
	ASSERT_NE(letter.pixmap(), nullptr);

	const auto below = static_cast< int32_t >(glyphs->height()) - static_cast< int32_t >(glyphs->baseline());
	const auto under = static_cast< int32_t >(letter.pixmap()->height()) - letter.top() - below;
	ASSERT_GT(under, 0);
	ASSERT_LE(letter.top() + under, static_cast< int32_t >(glyphs->baseline()));

	auto expected = blackPicture();
	stamp(expected, *glyphs, letter.lowered(-under), 0U);

	EXPECT_TRUE(writeWithFallback(font, {&otherFont}, "\xC3\x87").data() == expected.data());
}

TEST(PixelFactoryTextProcessor, invisibleCharactersLeaveNoTrace)
{
	Font< uint8_t > font;
	ASSERT_TRUE(font.readFile(UnicodeFont, 16U, false));

	/* A byte order mark, a zero-width space, a variation selector, a soft hyphen, a Windows end of line. */
	EXPECT_TRUE(writeText(font, 16U, "\xEF\xBB\xBF" "A\xE2\x80\x8B\xEF\xB8\x8F\xC2\xAD" "A\r\nA", 0, 256).data() == writeText(font, 16U, "AA\nA", 0, 256).data());

	/* A narrow no-break space the font lacks is its space, never a box. */
	EXPECT_TRUE(writeText(font, 16U, "A\xE2\x80\xAF" "A", 0, 256).data() == writeText(font, 16U, "A A", 0, 256).data());
}

TEST(PixelFactoryFont, aCharacterIsRenderedOnce)
{
	Font< uint8_t > font;
	ASSERT_TRUE(font.readFile(UnicodeFont, 16U, false));

	const auto first = glyphOf(font, 0x65E5, 24U);

	EXPECT_NE(first.pixmap(), nullptr);
	EXPECT_EQ(first.pixmap(), glyphOf(font, 0x65E5, 24U).pixmap());

	/* The space has a width and no pixel; a character out of the font, nothing. */
	EXPECT_EQ(glyphOf(font, U' ', 16U).pixmap(), nullptr);
	EXPECT_EQ(glyphOf(font, U' ', 16U).advance(), 8U);
	EXPECT_FALSE(font.findGlyph(U'B', 16U).has_value());
}

TEST(PixelFactoryFont, theKeptCharactersAreBounded)
{
	Font< uint8_t > font;
	ASSERT_TRUE(font.readFile(TrueTypeFont, 16U, false));

	const auto before = font.bytes< size_t >();
	const auto first = glyphOf(font, U'A', 256U);
	ASSERT_NE(first.pixmap(), nullptr);

	const auto firstPixels = first.pixmap()->data();

	/* The characters of the font at a hundred large sizes: several times the bound. */
	size_t rendered = 0;

	for ( uint32_t size = 157U; size <= 256U; ++size )
	{
		rendered += renderCharacters(font, size);

		ASSERT_LE(font.bytes< size_t >(), before + GlyphCache< uint8_t >::MaxBytes) << size;
	}

	EXPECT_GT(rendered, 3U * GlyphCache< uint8_t >::MaxBytes);
	/* The cache started again empty meanwhile: a glyph already given keeps its pixels. */
	EXPECT_TRUE(first.pixmap()->data() == firstPixels);
}

/* Two writers share a font (the engine's notifier runs on a timer thread): run under ThreadSanitizer. */
TEST(PixelFactoryFont, severalThreadsShareAFont)
{
	/* NOTE: The thread is declared last: it is joined before the count it writes goes. */
	struct Worker
	{
		std::atomic_uint32_t wrong{0};
		Thread thread;
	};

	Font< uint8_t > font;
	ASSERT_TRUE(font.readFile(UnicodeFont, 16U, false));

	/* "A日é". */
	const std::string text{"A\xE6\x97\xA5\xC3\xA9"};
	const auto expected = writeText(font, 24U, text, 0, 256);

	std::array< Worker, 4 > workers;

	for ( auto & worker : workers )
	{
		ASSERT_TRUE(worker.thread.start([&font, &text, &expected, &worker] {
			worker.wrong = countWrongDrawings(font, text, expected);
		}));
	}

	for ( auto & worker : workers )
	{
		worker.thread.join();

		EXPECT_EQ(worker.wrong.load(), 0U);
	}
}

/* Hostile text: random bytes in areas of every width, none of them a crash or an endless row. */
TEST(PixelFactoryTextProcessor, anyBytesAreAText)
{
	Font< uint8_t > font;
	ASSERT_TRUE(font.readFile(TrueTypeFont, 16U, false));

	Font< uint8_t > unicodeFont;
	ASSERT_TRUE(unicodeFont.readFile(UnicodeFont, 16U, false));

	Pixmap< uint8_t > target{64U, 64U, ChannelMode::Grayscale};

	TextProcessor< uint8_t > processor{target};
	processor.setFallbackFonts({&unicodeFont});

	Randomizer< int32_t > randomizer{20270102};

	for ( int32_t round = 0; round < 500; ++round )
	{
		processor.setFont(round % 2 == 0 ? font : unicodeFont, 16U);
		processor.setRectangle({randomizer.value(-32, 32), randomizer.value(-32, 32), randomizer.value(1, 80), 64});

		EXPECT_TRUE(processor.write(randomBytes(randomizer)));
	}
}
