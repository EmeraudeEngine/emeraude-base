/*
 * src/PixelFactory/Font.cpp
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

#include "Font.hpp"

/* STL inclusions. */
#include <algorithm>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <sstream>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "IO/IO.hpp"
#include "Logging/Logging.hpp"
#include "PixelFactory/GlyphCache.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "PixelFactory/TrueTypeFace.hpp"
#include "PixelFactory/Types.hpp"
#include "Unicode.hpp"

namespace EmEn::Base::PixelFactory
{
	namespace
	{
		/** @brief The place of a character inside its cell. */
		struct CellPlace final
		{
			/** @brief The column of its first pixel. */
			uint32_t column{0};
			/** @brief The row of its first pixel (negative: above the cell). */
			int64_t top{0};
		};

		/**
		 * @brief Copies pixels into a cell.
		 * @pre The pixels fit the width of the cell; the rows outside it are clipped.
		 * @tparam precision_t The pixmap element type.
		 * @param cell A writable reference to the cell.
		 * @param character A reference to the rendered character.
		 * @param place Its place inside the cell.
		 */
		template< typename precision_t >
		void
		copyToCell (Pixmap< precision_t > & cell, const TrueTypeFace::RenderedCharacter & character, const CellPlace & place) noexcept
		{
			for ( uint32_t row = 0; row < character.height; ++row )
			{
				const auto cellRow = place.top + static_cast< int64_t >(row);

				if ( cellRow < 0 || std::cmp_greater_equal(cellRow, cell.height()) )
				{
					continue;
				}

				const auto source = character.coverage.begin() + static_cast< std::ptrdiff_t >(static_cast< size_t >(row) * character.width);
				const auto target = cell.data().begin() + static_cast< std::ptrdiff_t >((static_cast< size_t >(cellRow) * cell.width()) + place.column);

				std::transform(source, source + static_cast< std::ptrdiff_t >(character.width), target, coverageToElement< precision_t >);
			}
		}

		/**
		 * @brief Returns a cell padded to a width, its glyph centred.
		 * @pre The cell is not wider.
		 * @tparam precision_t The pixmap element type.
		 * @param cell A reference to the cell.
		 * @param width The width.
		 * @return Pixmap< precision_t >
		 */
		template< typename precision_t >
		[[nodiscard]]
		Pixmap< precision_t >
		padCell (const Pixmap< precision_t > & cell, uint32_t width) noexcept
		{
			Pixmap< precision_t > padded{width, cell.height(), ChannelMode::Grayscale};
			const auto offset = (width - cell.width()) / 2U;

			for ( uint32_t row = 0; row < cell.height(); ++row )
			{
				const auto source = cell.data().begin() + static_cast< std::ptrdiff_t >(static_cast< size_t >(row) * cell.width());

				std::copy(source, source + static_cast< std::ptrdiff_t >(cell.width()), padded.data().begin() + static_cast< std::ptrdiff_t >((static_cast< size_t >(row) * width) + offset));
			}

			return padded;
		}

		/**
		 * @brief Gives every cell the width of the grid of a fixed-width font.
		 * @note A character wider than the grid loses its cell: Font::findGlyph() renders it, and it is drawn on two cells.
		 * @tparam precision_t The pixmap element type.
		 * @param cells A writable reference to the cells.
		 * @param absentCells A writable reference to the cells without their character.
		 * @param width The width of the grid.
		 */
		template< typename precision_t >
		void
		fitToGrid (std::vector< Pixmap< precision_t > > & cells, std::bitset< ASCIICount > & absentCells, uint32_t width) noexcept
		{
			for ( size_t index = 0; index < cells.size(); ++index )
			{
				auto & cell = cells[index];

				if ( cell.width() > width )
				{
					absentCells.set(index);
					cell = Pixmap< precision_t >{width, cell.height(), ChannelMode::Grayscale};
				}
				else if ( cell.width() < width )
				{
					cell = padCell(cell, width);
				}
			}
		}

		/**
		 * @brief Returns the width of an empty cell (a control code, an absent character): that of the space.
		 * @param face A reference to the open font.
		 * @param fontSize The size.
		 * @return uint32_t A quarter of the size for a font without a space; at least one column.
		 */
		[[nodiscard]]
		uint32_t
		emptyCellWidth (const TrueTypeFace & face, uint32_t fontSize) noexcept
		{
			const auto spaceIndex = face.glyphIndex(U' ');
			const auto space = spaceIndex != 0 ? face.render(spaceIndex, fontSize) : std::nullopt;

			return std::clamp(space.has_value() ? space->advance : fontSize / 4U, 1U, fontSize * TrueTypeFace::MaxWidthFactor);
		}

		/**
		 * @brief Reads the pair adjustments of the characters that have a cell, rounded to whole pixels.
		 * @tparam precision_t The pixmap element type.
		 * @param face A reference to the open font.
		 * @param glyphIndices The index of the character of each cell (0: none).
		 * @param fontSize The size.
		 * @return ASCIIGlyphArray< precision_t >::KerningTable
		 */
		template< typename precision_t >
		[[nodiscard]]
		typename ASCIIGlyphArray< precision_t >::KerningTable
		readKerning (const TrueTypeFace & face, const std::vector< uint32_t > & glyphIndices, uint32_t fontSize) noexcept
		{
			static_assert(TrueTypeFace::MaxSize * TrueTypeFace::MaxWidthFactor <= static_cast< uint32_t >(std::numeric_limits< int16_t >::max()), "a clamped pair adjustment must fit the table's int16_t");

			typename ASCIIGlyphArray< precision_t >::KerningTable kerning;

			if ( !face.hasKerning() )
			{
				return kerning;
			}

			for ( size_t left = 0; left < glyphIndices.size(); ++left )
			{
				for ( size_t right = 0; right < glyphIndices.size(); ++right )
				{
					if ( const auto pixels = face.kerning(glyphIndices[left], glyphIndices[right], fontSize); pixels != 0 )
					{
						static_cast< void >(kerning.tryEmplace(static_cast< uint16_t >((left << 8U) | right), static_cast< int16_t >(pixels)));
					}
				}
			}

			return kerning;
		}
	}

	template< typename precision_t >
	requires (std::is_arithmetic_v< precision_t >)
	bool
	Font< precision_t >::readTrueTypeFile (const std::filesystem::path & filepath, uint32_t fontSize, bool fixedWidth)
	{
		const auto refuse = [&filepath, fontSize] (const char * reason) {
			Logging::error("PixelFactory::Font", (std::stringstream{} << "Font::readTrueTypeFile(), the font file " << IO::toU8String(filepath) << " at the size " << fontSize << ' ' << reason << " !").str());

			return false;
		};

		/* NOTE: A trust boundary (a file, a size from data): checked in every build. */
		if ( fontSize == 0 || fontSize > TrueTypeFace::MaxSize )
		{
			return refuse("is refused: the size is out of [1, 256]");
		}

		static_assert(TrueTypeFace::MaxSize == 256U, "the message above names the bound");

		const auto face = TrueTypeFace::open(filepath);

		if ( face == nullptr )
		{
			/* NOTE: Traced by the face, with the reason. */
			return false;
		}

		const auto baseline = face->baseline(fontSize);

		if ( !baseline.has_value() )
		{
			return refuse("is refused: the font does not have this size");
		}

		const auto maxCellWidth = fontSize * TrueTypeFace::MaxWidthFactor;
		const auto spaceWidth = emptyCellWidth(*face, fontSize);

		/* Render the 256 cells, each as wide as its character's advance. */
		/* NOTE: One allocation of 256 cells on a cold path (the indices are checked by the vector, not a std::array). */
		std::vector< Pixmap< precision_t > > cells(ASCIICount);
		std::vector< uint32_t > glyphIndices(ASCIICount, 0U);
		std::bitset< ASCIICount > absentCells;
		uint32_t widestCell = 0;

		for ( size_t index = 0; index < ASCIICount; ++index )
		{
			const auto character = ASCIIGlyphArray< precision_t >::characterOf(static_cast< uint8_t >(index));

			if ( !Unicode::isControl(character) )
			{
				glyphIndices[index] = face->glyphIndex(character);
				absentCells.set(index, glyphIndices[index] == 0 && !Unicode::isSpace(character));
			}

			if ( glyphIndices[index] == 0 )
			{
				cells[index] = Pixmap< precision_t >{spaceWidth, fontSize, ChannelMode::Grayscale};
				widestCell = std::max(widestCell, spaceWidth);

				continue;
			}

			const auto rendered = face->render(glyphIndices[index], fontSize);

			if ( !rendered.has_value() )
			{
				return refuse("has a character that does not render");
			}

			/* Horizontal placement: a negative left bearing (an italic overhang) shifts the glyph right, inside the cell. */
			const auto shift = static_cast< uint32_t >(std::max(-rendered->left, 0));
			const auto column = static_cast< uint32_t >(rendered->left + static_cast< int32_t >(shift));
			const auto cellWidth = std::max({rendered->advance + shift, column + rendered->width, 1U});

			if ( cellWidth > maxCellWidth )
			{
				return refuse("has a character wider than 8 sizes");
			}

			cells[index] = Pixmap< precision_t >{cellWidth, fontSize, ChannelMode::Grayscale};

			/* Vertical placement: the bitmap's top row sits `top` rows above the baseline. Rows outside the cell are clipped
			 * (a glyph taller than the font's ascender + descender). */
			copyToCell(cells[index], *rendered, {.column = column, .top = static_cast< int64_t >(*baseline) - static_cast< int64_t >(rendered->top)});

			/* NOTE: The grid of a fixed-width font is the widest ASCII or Latin-1 letter, as it was before the cells 80 to
			 * 9F held a character: a long dash or a Œ never widens it. */
			if ( character < ASCIICount )
			{
				widestCell = std::max(widestCell, cellWidth);
			}
		}

		if ( fixedWidth )
		{
			fitToGrid(cells, absentCells, widestCell);
		}

		auto & glyphs = this->getGlyphArray(fontSize);

		/* NOTE: No letter spacing: each cell is as wide as its glyph's advance. */
		if ( !glyphs.writeGlyphData([&cells] (size_t index) { return std::move(cells[index]); }, fixedWidth, 0U) )
		{
			return false;
		}

		glyphs.setAbsentCells(absentCells);
		glyphs.setBaseline(*baseline);

		/* NOTE: A fixed-width font keeps its grid: no pair adjustment. */
		if ( !fixedWidth )
		{
			glyphs.setKerning(readKerning< precision_t >(*face, glyphIndices, fontSize));
		}

		m_glyphCache = std::make_shared< GlyphCache< precision_t > >(face);

		return true;
	}

	/* Explicit instantiation. Fonts are 8-bit greyscale glyph maps; TextProcessor only ever takes a Font by reference, so
	 * no other precision reaches this method. A missing instantiation fails at LINK time, named by the linker. The WHOLE
	 * class is instantiated (Font.hpp declares it extern): every member compiles here, as base
	 * test_TemplateInstantiation.cpp does for the header-only templates. */
	template class Font< uint8_t >;
}
