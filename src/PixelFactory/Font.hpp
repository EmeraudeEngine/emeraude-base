/*
 * src/PixelFactory/Font.hpp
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
#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>

/* Local inclusions. */
#include "FileIO.hpp"
#include "FlatHashMap.hpp"
#include "Glyph.hpp"
#include "GlyphCache.hpp"
#include "IO/IO.hpp"
#include "Logging/Logging.hpp"
#include "Math/Space2D/AARectangle.hpp"
#include "PixelFactory/Types.hpp"
#include "Pixmap.hpp"
#include "Processor.hpp"
#include "Unicode.hpp"

namespace EmEn::Base::PixelFactory
{
	static constexpr auto DefaultFontSize{16U};
	static constexpr auto ASCIICount{256U};
	static constexpr auto FontMapDivisor{16U};
	/** @brief A proportional pixmap font spaces its glyphs by one pixel per this many pixels of height. */
	static constexpr auto PixmapLetterSpacingStep{16U};

	/**
	 * @brief Font format type.
	 */
	enum class FontType: uint8_t
	{
		None,
		PixmapFont,
		TrueTypeFont
	};

	/**
	 * @brief The glyph array for a specific font size: 256 cells rendered once, for the characters of Western Europe.
	 * @note A cell is a code of Windows-1252: ASCII, the Latin-1 letters (A0 to FF, the same number as in Unicode), and in
	 * 80 to 9F the 27 characters French and English need beside them (œ, €, the curved quotes, the long dashes…). A chars
	 * map (Font::parsePixmap()) is laid out that way. Reference: the WHATWG Encoding Standard, index windows-1252
	 * (https://encoding.spec.whatwg.org/#windows-1252).
	 * @tparam precision_t The type of number for pixmap precision. Default uint8_t.
	 */
	template< typename precision_t = uint8_t >
	class ASCIIGlyphArray
	{
		public:

			/**
			 * @brief Constructs an ASCII glyph array.
			 * @param height The size/height of the font.
			 */
			explicit
			ASCIIGlyphArray (uint32_t height) noexcept
				: m_height(height)
			{

			}

			/**
			 * @brief Completes the glyph array with a function calling each character.
			 * @param getGlyph A function to get the pixmap for the current character.
			 * @param fixedWidth Declares the font with a fixed width.
			 * @param letterSpacing The pixels a text layout adds after each glyph (0 when the glyphs carry their own
			 * advance).
			 * @return bool
			 */
			template< typename GetGlyphFunc >
			[[nodiscard]]
			bool
			writeGlyphData (const GetGlyphFunc & getGlyph, bool fixedWidth, uint32_t letterSpacing)
			{
				m_fixedWidth = fixedWidth;
				m_letterSpacing = letterSpacing;
				m_widestChar = 0;
				m_kerning = KerningTable{};
				m_absentCells.reset();

				for ( size_t index = 0; index < ASCIICount; index++ )
				{
					const auto glyph = getGlyph(index);

					if ( !glyph.isValid() || glyph.height() > m_height )
					{
						Logging::error("PixelFactory::Font", (std::stringstream{} << "ASCIIGlyphArray::writeGlyphData(), unable to read glyph #" << index).str());

						return false;
					}

					m_glyphs[index] = glyph;

					if ( m_fixedWidth == false )
					{
						const auto width = glyph.width();

						if ( width > m_widestChar )
						{
							m_widestChar = width;
						}
					}
				}

				if ( m_fixedWidth )
				{
					m_widestChar = m_glyphs[0].width();
				}

				return true;
			}

			/**
			 * @brief Returns whether the font size as been completed with a fixed width.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isFixedWidth () const noexcept
			{
				return m_fixedWidth;
			}

			/**
			 * @brief Returns the widest character in the array.
			 * @note With fixed width font, this function will return the fixed width value.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			widestChar () const noexcept
			{
				return m_widestChar;
			}

			/**
			 * @brief Returns the pixels a text layout adds after each glyph.
			 * @note 0 when the glyphs carry their own advance (a TrueType cell, a fixed-width cell).
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			letterSpacing () const noexcept
			{
				return m_letterSpacing;
			}

			/** @brief The pair adjustments: key (left << 8 | right), value in pixels (negative closes the pair up). */
			using KerningTable = FlatHashMap< uint16_t, int16_t >;

			/**
			 * @brief Sets the pair adjustments of this size (a TrueType font's 'kern' pairs, Font::readTrueTypeFile()).
			 * @note Replaced by the next writeGlyphData(), which clears them.
			 * @param pairs The adjustments; only non-zero ones are worth storing.
			 */
			void
			setKerning (KerningTable pairs) noexcept
			{
				m_kerning = std::move(pairs);
			}

			/**
			 * @brief Returns the pen adjustment between two characters, in pixels (0 when the pair has none).
			 * @param left The character before.
			 * @param right The character after.
			 * @return int32_t
			 */
			[[nodiscard]]
			int32_t
			kerning (uint8_t left, uint8_t right) const noexcept
			{
				const auto * adjustment = m_kerning.find(static_cast< uint16_t >((static_cast< uint16_t >(left) << 8U) | right));

				return adjustment == nullptr ? 0 : static_cast< int32_t >(*adjustment);
			}

			/**
			 * @brief Returns the number of kerned pairs.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			kerningPairCount () const noexcept
			{
				return m_kerning.size();
			}

			/**
			 * @brief Returns the height of characters.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			height () const noexcept
			{
				return m_height;
			}

			/**
			 * @brief Returns the character a cell holds.
			 * @param cell The cell.
			 * @return char32_t 0 for the five cells Windows-1252 leaves undefined.
			 */
			[[nodiscard]]
			static
			constexpr
			char32_t
			characterOf (uint8_t cell) noexcept
			{
				return cell < FirstPunctuationCell || cell >= FirstPunctuationCell + Punctuation.size() ? char32_t{cell} : std::span{Punctuation}[static_cast< size_t >(cell - FirstPunctuationCell)];
			}

			/**
			 * @brief Returns the cell of a character, whether the font has it or not.
			 * @param codePoint The character.
			 * @return std::optional< uint8_t > Nothing for a character without a cell.
			 */
			[[nodiscard]]
			static
			constexpr
			std::optional< uint8_t >
			cellOf (char32_t codePoint) noexcept
			{
				if ( codePoint < FirstPunctuationCell || (codePoint >= 0xA0 && codePoint < ASCIICount) )
				{
					return static_cast< uint8_t >(codePoint);
				}

				if ( codePoint < ASCIICount )
				{
					return std::nullopt;
				}

				const auto position = std::ranges::distance(Punctuation.begin(), std::ranges::find(Punctuation, codePoint));

				if ( std::cmp_equal(position, Punctuation.size()) )
				{
					return std::nullopt;
				}

				return static_cast< uint8_t >(FirstPunctuationCell + position);
			}

			/**
			 * @brief Declares the cells that do not hold their character: find() answers nothing for them.
			 * @note Cleared by the next writeGlyphData().
			 * @param cells One bit for each cell.
			 */
			void
			setAbsentCells (const std::bitset< ASCIICount > & cells) noexcept
			{
				m_absentCells = cells;
			}

			/**
			 * @brief Sets the baseline, and draws the box that stands for a missing character on it.
			 * @param baseline The baseline, in rows from the top of a cell. Kept inside the cell.
			 */
			void
			setBaseline (uint32_t baseline)
			{
				m_baseline = std::min(baseline, m_height);

				/* An outline three quarters as high as the letters, one thickness of blank on each side. */
				const auto thickness = std::max(1U, m_height / 16U);
				const auto boxHeight = std::max(thickness * 3U, (m_baseline * 3U) / 4U);
				const auto boxWidth = std::max(thickness * 3U, (boxHeight * 2U) / 3U);

				auto box = std::make_shared< Pixmap< precision_t > >(boxWidth, boxHeight, ChannelMode::Grayscale);

				for ( uint32_t row = 0; row < boxHeight; ++row )
				{
					for ( uint32_t column = 0; column < boxWidth; ++column )
					{
						if ( row < thickness || row >= boxHeight - thickness || column < thickness || column >= boxWidth - thickness )
						{
							box->data()[(static_cast< size_t >(row) * boxWidth) + column] = coverageToElement< precision_t >(255);
						}
					}
				}

				m_missingGlyph = Glyph< precision_t >{std::move(box), {.left = static_cast< int32_t >(thickness), .top = static_cast< int32_t >(boxHeight), .advance = boxWidth + (2U * thickness)}};

				if ( m_fixedWidth )
				{
					m_missingGlyph = m_missingGlyph.onGrid(m_widestChar);
				}
			}

			/**
			 * @brief Returns the baseline, in rows from the top of a cell.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			baseline () const noexcept
			{
				return m_baseline;
			}

			/**
			 * @brief Returns a character ready to be drawn.
			 * @warning The pixels are those of this array: it must outlive the glyph.
			 * @param codePoint The character.
			 * @return std::optional< Glyph< precision_t > > Nothing for a character without a cell, or whose cell the font
			 * does not fill.
			 */
			[[nodiscard]]
			std::optional< Glyph< precision_t > >
			find (char32_t codePoint) const noexcept
			{
				const auto cell = ASCIIGlyphArray::cellOf(codePoint);

				if ( !cell.has_value() || m_absentCells.test(*cell) )
				{
					return std::nullopt;
				}

				const auto & pixmap = std::span{m_glyphs}[*cell];

				/* NOTE: Shares no ownership (an aliasing pointer on nothing): no atomic operation on the path of every
				 * Latin letter. */
				return Glyph< precision_t >{
					std::shared_ptr< const Pixmap< precision_t > >{std::shared_ptr< void >{}, &pixmap},
					{
						.left = 0,
						.top = static_cast< int32_t >(m_baseline),
						.advance = m_fixedWidth ? m_widestChar : static_cast< uint32_t >(pixmap.width()),
						.letterSpacing = m_letterSpacing
					}
				};
			}

			/**
			 * @brief Returns the box that stands for a character no font has, or for a damaged text.
			 * @return const Glyph< precision_t > &
			 */
			[[nodiscard]]
			const Glyph< precision_t > &
			missingGlyph () const noexcept
			{
				return m_missingGlyph;
			}

			/**
			 * @brief Returns the pixmap for a character.
			 * @param ASCIICode ASCII code for the character.
			 * @return const Pixmap< precision_t > &
			 */
			[[nodiscard]]
			const Pixmap< precision_t > &
			glyph (uint8_t ASCIICode) const noexcept
			{
				return m_glyphs[ASCIICode];
			}

			/**
			 * @brief Returns the size of the font in bytes.
			 * @tparam output_t The type of output data. Default uint32_t.
			 * @return output_t
			 */
			template< typename output_t = uint32_t >
			[[nodiscard]]
			output_t
			bytes () const noexcept
			{
				output_t bytes = 0;

				for ( const auto & glyph : m_glyphs )
				{
					bytes += glyph.bytes();
				}

				return bytes;
			}

		private:

			/** @brief The first cell that does not hold the character of the same number. */
			static constexpr uint8_t FirstPunctuationCell{0x80};

			/** @brief The characters of the cells 80 to 9F (0: undefined). */
			static constexpr std::array< char32_t, 32 > Punctuation{
				0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017D, 0,
				0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178
			};

			std::array< Pixmap< precision_t >, ASCIICount > m_glyphs;
			KerningTable m_kerning;
			Glyph< precision_t > m_missingGlyph;
			std::bitset< ASCIICount > m_absentCells;
			uint32_t m_baseline{0};
			uint32_t m_widestChar{0};
			uint32_t m_letterSpacing{0};
			uint32_t m_height{0};
			bool m_fixedWidth{false};
	};

	/**
	 * @brief The font class to read a true type font or a bitmap and store multiple size of it.
	 * @tparam precision_t The type of number for pixmap precision. Default uint8_t.
	 */
	template< typename precision_t = uint8_t >
	requires (std::is_arithmetic_v< precision_t >)
	class Font final
	{
		public:

			/**
			 * @brief Constructs the font.
			 */
			Font () noexcept = default;

			/**
			 * @brief Reads a font file. At this point, this could be a true type font format or a bitmap.
			 * @param filepath A reference to a filesystem path.
			 * @param fontSize The desired font size.
			 * @param fixedWidth Enable each glyph to be the same size at the end of the process. Otherwise, each glyph will be cropped to the minimal width.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			readFile (const std::filesystem::path & filepath, uint32_t fontSize, bool fixedWidth)
			{
				switch ( Font::findFileType(filepath) )
				{
					case FontType::PixmapFont :
					{
						Pixmap< precision_t > charsMap;

						if ( !FileIO::read(filepath, charsMap) )
						{
							Logging::error("PixelFactory::Font", (std::stringstream{} << "Font::readFile(), can't load pixel data from " << IO::toU8String(filepath) << " file !").str());

							return false;
						}

						return this->parsePixmap(charsMap, fontSize, fixedWidth);
					}

					case FontType::TrueTypeFont :
						return this->readTrueTypeFile(filepath, fontSize, fixedWidth);

					case FontType::None :
						Logging::error("PixelFactory::Font", (std::stringstream{} << "Font::readFile(), the font file " << IO::toU8String(filepath) << " is not handled !").str());

					return false;
				}

				return false;
			}

			/**
			 * @brief Parses a pixmap as a 16 x 16 ASCII chars map.
			 * @param charsMap A reference to the pixmap.
			 * @param fontSize The desired font size.
			 * @param fixedWidth Enable each glyph to be the same size at the end of the process. Otherwise, each glyph will be cropped to the minimal width.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			parsePixmap (const Pixmap< precision_t > & charsMap, uint32_t fontSize, bool fixedWidth)
			{
				if ( !charsMap.isValid() )
				{
					Logging::error("PixelFactory::Font", "Font::parsePixmap(), the chars map is empty !");

					return false;
				}

				if ( charsMap.channelMode() != ChannelMode::Grayscale )
				{
					Logging::error("PixelFactory::Font", "Font::parsePixmap(), the chars map must be a grayscale !");

					return false;
				}

				if ( charsMap.width() % FontMapDivisor > 0 || charsMap.height() % FontMapDivisor > 0 )
				{
					Logging::error("PixelFactory::Font", "Font::parsePixmap(), invalid chars map dimensions !");

					return false;
				}

				auto & glyphArray = this->getGlyphArray(fontSize);

				const auto glyphWidth = static_cast< uint32_t >(charsMap.width() / FontMapDivisor);
				const auto glyphHeight = static_cast< uint32_t >(charsMap.height() / FontMapDivisor);

				const auto written = glyphArray.writeGlyphData([&] (size_t index) {
					const auto coordX = static_cast< uint32_t >(index) % FontMapDivisor;
					const auto coordY = static_cast< uint32_t >(std::floor(index / FontMapDivisor)); // Vulkan API
					//const auto coordY = static_cast< uint32_t >(15 - ((charNum - coordX) / FontMapDivisor)); // OpenGL API

					/* Crop the target out of the character map. */
					auto glyph = Processor< precision_t >::crop(charsMap, {
						coordX * glyphWidth, coordY * glyphHeight,
						glyphWidth, glyphHeight
					});

					/* NOTE: The crop drops the glyph's side bearings: the array's letter spacing gives the gap back. */
					if ( !fixedWidth )
					{
						glyph = Processor< precision_t >::crop(glyph, Font::getUsableWidth(glyph));
					}

					/* If the height fits, output the pixmap. */
					if ( glyph.height() == fontSize )
					{
						return glyph;
					}

					/* NOTE: Scaled with ITS OWN aspect ratio: every glyph used to take the CELL's width, so a proportional
					 * font below its cell size came out monospaced and stretched ('i' and '.' as wide as 'W' at 16 and 24 px,
					 * the engine's FontResource sizes — 2026-10-17). A fixed-width glyph keeps the cell's width anyway. */
					const auto scaledWidth = static_cast< uint32_t >(std::max(1.0F, std::round(static_cast< float >(glyph.width()) * static_cast< float >(fontSize) / static_cast< float >(glyph.height()))));

					return Processor< precision_t >::resize(glyph, scaledWidth, fontSize);
				}, fixedWidth, fixedWidth ? 0U : std::max(1U, fontSize / PixmapLetterSpacingStep));

				if ( written )
				{
					Font::readCells(glyphArray);
				}

				return written;
			}

			/**
			 * @brief Returns the glyph list for a specific size.
			 * @warning The output can be nullptr.
			 * @note If the size do not exist, the closest one will be selected.
			 * @param size The font size.
			 * @return const ASCIIGlyphArray< precision_t > *
			 */
			[[nodiscard]]
			const ASCIIGlyphArray< precision_t > *
			glyphs (uint32_t size) const
			{
				auto arrayIt = m_fonts.find(size);

				if ( arrayIt == m_fonts.cend() )
				{
					const auto closestSize = findClosestSize(size);

					if ( closestSize == 0UL )
					{
						Logging::error("PixelFactory::Font", (std::stringstream{} << "Font::glyphs(), the font size " << size << " is not loaded (no size is) !").str());

						return nullptr;
					}

					arrayIt = m_fonts.find(closestSize);
				}

				return &arrayIt->second;
			}

			/**
			 * @brief Returns a character ready to be drawn, whatever its place in Unicode.
			 * @note ANY THREAD once the font is read. A font file renders the character at the size asked (it is kept for the
			 * next time); a chars map only has the characters of its cells, at the sizes it was parsed for.
			 * @warning The font must outlive the glyph.
			 * @param codePoint The character.
			 * @param size The size, the height of a line in pixels.
			 * @return std::optional< Glyph< precision_t > > Nothing when the font does not have the character at this size.
			 */
			[[nodiscard]]
			std::optional< Glyph< precision_t > >
			findGlyph (char32_t codePoint, uint32_t size) const noexcept
			{
				if ( m_glyphCache != nullptr )
				{
					return m_glyphCache->find(codePoint, size);
				}

				const auto arrayIt = m_fonts.find(size);

				return arrayIt == m_fonts.cend() ? std::nullopt : arrayIt->second.find(codePoint);
			}

			/**
			 * @brief Returns the pen adjustment between two characters of a font file, in pixels.
			 * @note For the characters without a cell: the pairs of two cells are in ASCIIGlyphArray::kerning().
			 * @param left The character before.
			 * @param right The character after.
			 * @param size The size, the height of a line in pixels.
			 * @return int32_t 0 when the pair has none, and for a chars map.
			 */
			[[nodiscard]]
			int32_t
			kerning (char32_t left, char32_t right, uint32_t size) const noexcept
			{
				if ( m_glyphCache == nullptr || !m_glyphCache->face().hasKerning() )
				{
					return 0;
				}

				const auto & face = m_glyphCache->face();

				return face.kerning(face.glyphIndex(left), face.glyphIndex(right), size);
			}

			/**
			 * @brief Returns the size of the font in bytes.
			 * @tparam output_t The type of output data. Default uint32_t.
			 * @return output_t
			 */
			template< typename output_t = uint32_t >
			[[nodiscard]]
			output_t
			bytes () const noexcept
			{
				output_t bytes = m_glyphCache == nullptr ? output_t{0} : static_cast< output_t >(m_glyphCache->bytes());

				for ( const auto & [size, font] : m_fonts )
				{
					bytes += font.bytes();
				}

				return bytes;
			}

			/**
			 * @brief Converts a char to an integer.
			 * @tparam integer_t The type of integer to return the ASCII code.
			 * @param ASCII ASCII code for the character.
			 * @return integer_t
			 */
			template< typename integer_t = int32_t >
			[[nodiscard]]
			static
			integer_t
			charToInt (char ASCII) noexcept
			{
				/* NOTE: First convert to an unsigned char. */
				return static_cast< integer_t >(static_cast< uint8_t >(ASCII));
			}

			/**
			 * @brief Returns a rectangle around the valid pixels on X axis.
			 * @param glyph A reference to a pixmap.
			 * @return Math::Space2D::AARectangle< uint32_t >
			 */
			[[nodiscard]]
			static
			Math::Space2D::AARectangle< uint32_t >
			getUsableWidth (const Pixmap< precision_t > & glyph) noexcept
			{
				const auto isColumnEmpty = [&glyph] (uint32_t coordX)
				{
					for ( uint32_t coordY = 0; coordY < glyph.height(); coordY++ )
					{
						if ( glyph.pixelElement(coordX, coordY, Channel::Red) > 0 )
						{
							return false;
						}
					}

					return true;
				};

				/* Gets the first column of pixels where a color changes. */
				uint32_t offset = 0U;

				for ( uint32_t coordX = 0; coordX < glyph.width(); coordX++ )
				{
					if ( !isColumnEmpty(coordX) )
					{
						break;
					}

					offset++;
				}

				if ( offset >= glyph.width() )
				{
					return {glyph.halfWidth(), glyph.height()};
				}

				/* Gets the last column of pixels where a color is present. */
				uint32_t width = glyph.width() - offset;

				for ( uint32_t coordX = glyph.width(); coordX-- > 0U; )
				{
					if ( !isColumnEmpty(coordX) )
					{
						break;
					}

					width = coordX - offset + 1;
				}

				return {offset, 0U, width, glyph.height()};
			}

			/**
			 * @brief STL streams printable object.
			 * @param out A reference to the stream output.
			 * @param obj A reference to the object to print.
			 * @return std::ostream &
			 */
			friend
			std::ostream &
			operator<< (std::ostream & out, const Font & obj)
			{
				out << "Font data (" << obj.m_fonts.size() << " sizes cached):" "\n";

				for ( const auto & [size, glyphArray] : obj.m_fonts )
				{
					out << "  - Size: " << size
						<< " (Height: " << glyphArray.height()
						<< ", FixedWidth: " << std::boolalpha << glyphArray.isFixedWidth()
						<< ", Widest: " << glyphArray.widestChar() << ")" "\n";
				}

				return out;
			}

			/**
			 * @brief Stringifies the object.
			 * @param obj A reference to the object to print.
			 * @return std::string
			 */
			friend
			std::string
			to_string (const Font & obj)
			{
				std::stringstream output;

				output << obj;

				return output.str();
			}

		private:

			/**
			 * @brief Returns the closest font size.
			 * @param targetSize The desired font size.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			findClosestSize (uint32_t targetSize) const noexcept
			{
				if ( m_fonts.empty() )
				{
					return 0;
				}

				const auto upper = m_fonts.lower_bound(targetSize);

				if ( upper == m_fonts.cbegin() )
				{
					return upper->first;
				}

				if ( upper == m_fonts.cend() )
				{
					return std::prev(upper)->first;
				}

				const auto lower = std::prev(upper);

				const uint32_t diffUpper = upper->first - targetSize;
				const uint32_t diffLower = targetSize - lower->first;

				if ( diffLower <= diffUpper )
				{
					return lower->first;
				}

				return upper->first;
			}

			/**
			 * @brief Gets or creates the glyph array for a size.
			 * @param size The desired font size.
			 * @return ASCIIGlyphArray< precision_t > &
			 */
			[[nodiscard]]
			ASCIIGlyphArray< precision_t > &
			getGlyphArray (uint32_t size)
			{
				auto it = m_fonts.find(size);

				if ( it == m_fonts.end() )
				{
					it = m_fonts.emplace(size, ASCIIGlyphArray< precision_t >{size}).first;
				}

				return it->second;
			}

			/**
			 * @brief Reads what a chars map does not say from its pixels: the cells it leaves empty, and the baseline (under
			 * the 'H').
			 * @param glyphArray A reference to the glyph array, already written.
			 */
			static
			void
			readCells (ASCIIGlyphArray< precision_t > & glyphArray) noexcept
			{
				/* The row under the last one that holds ink, 0 for an empty cell. */
				const auto inkBottom = [] (const Pixmap< precision_t > & glyph) -> uint32_t {
					for ( uint32_t row = glyph.height(); row > 0; --row )
					{
						for ( uint32_t column = 0; column < glyph.width(); ++column )
						{
							if ( glyph.pixelElement(column, row - 1U, Channel::Red) > 0 )
							{
								return row;
							}
						}
					}

					return 0;
				};

				std::bitset< ASCIICount > absentCells;

				for ( uint32_t index = 0; index < ASCIICount; ++index )
				{
					const auto cell = static_cast< uint8_t >(index);
					const auto character = ASCIIGlyphArray< precision_t >::characterOf(cell);

					absentCells.set(index, !Unicode::isControl(character) && !Unicode::isSpace(character) && inkBottom(glyphArray.glyph(cell)) == 0);
				}

				glyphArray.setAbsentCells(absentCells);

				const auto baseline = inkBottom(glyphArray.glyph(static_cast< uint8_t >('H')));

				glyphArray.setBaseline(baseline > 0 ? baseline : (glyphArray.height() * 13U) / 16U);
			}

			/**
			 * @brief Reads a TrueType (or any FreeType-readable outline) font file into the glyph array of fontSize, and keeps
			 * it open: findGlyph() renders the characters without a cell on demand, at any size.
			 * @note The font size is the LINE height in pixels (TrueTypeFace), so every glyph fits its fontSize-high cell and
			 * sits on a common baseline. Each of the 256 cells holds its character's glyph, as wide as its advance
			 * (fixedWidth: all as wide as the widest Latin-1 one, the glyph centred); a control code, and a character the
			 * font lacks, is an empty cell as wide as the space — the second one is declared absent.
			 * @note The last font file read is the one kept open, whatever the sizes read before.
			 * @param filepath A reference to a filesystem path (read through IO, UTF-8 safe).
			 * @param fontSize The desired font size, in [1, 256] (the height of one glyph cell): anything else is refused.
			 * @param fixedWidth Enable each glyph to be the same width at the end of the process.
			 * @return bool False (and a trace) for an unreadable file, a non-font, a refused size, a glyph that does not
			 * render or a hostile glyph wider than 8 font sizes; nothing is stored then for a failure before the glyphs.
			 * @note Defined in Font.cpp: a cold path. FreeType itself stays in TrueTypeFace.cpp.
			 */
			bool
			readTrueTypeFile (const std::filesystem::path & filepath, uint32_t fontSize, bool fixedWidth);

			/**
			 * @brief Determines the type of the font file.
			 * @param filepath A reference to a filesystem path.
			 * @return FontType
			 */
			static
			FontType
			findFileType (const std::filesystem::path & filepath) noexcept
			{
				const auto extension = IO::getFileExtension(filepath, true);

				if ( extension == "ttf" || extension == "otf" )
				{
					return FontType::TrueTypeFont;
				}

				if ( extension == "bmp" )
				{
					return FontType::PixmapFont;
				}

				if ( extension == "tga" )
				{
					return FontType::PixmapFont;
				}

				if ( extension == "png" )
				{
					return FontType::PixmapFont;
				}

				if ( extension == "jpg" || extension == "jpeg" )
				{
					return FontType::PixmapFont;
				}

				return FontType::None;
			}

			std::map< uint32_t, ASCIIGlyphArray< precision_t > > m_fonts;
			/* NOTE: The font file kept open, null for a chars map. Shared by the copies of the font: it locks itself. */
			std::shared_ptr< GlyphCache< precision_t > > m_glyphCache;
	};

	/* NOTE: readTrueTypeFile() is defined in Font.cpp (a cold path), which instantiates the whole
	 * specialization: every member of Font< uint8_t > is compiled there, every other translation unit uses it. */
	extern template class Font< uint8_t >;
}
