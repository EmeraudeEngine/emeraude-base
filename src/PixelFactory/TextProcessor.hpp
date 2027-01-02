/*
 * src/PixelFactory/TextProcessor.hpp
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
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Color.hpp"
#include "Font.hpp"
#include "Glyph.hpp"
#include "Logging/Logging.hpp"
#include "Math/Space2D/AARectangle.hpp"
#include "Pixmap.hpp"
#include "String.hpp"
#include "Types.hpp"
#include "Unicode.hpp"

namespace EmEn::Base::PixelFactory
{
	/**
	 * @brief The text processor is used to write on the targeted pixmap.
	 * @tparam pixel_data_t The pixel component type for the pixmap depth precision. Default uint8_t.
	 * @tparam dimension_t The type of unsigned integer used for pixmap dimension. Default uint32_t.
	 */
	template< typename pixel_data_t = uint8_t, typename dimension_t = uint32_t >
	requires (std::is_arithmetic_v< pixel_data_t > && std::is_unsigned_v< dimension_t >)
	class TextProcessor final
	{
		public:

			/**
			 * @brief Constructs a processor on a pixmap.
			 */
			TextProcessor () noexcept = default;

			/**
			 * @brief Constructs a processor on a pixmap.
			 * @param target A writable reference to a pixmap.
			 */
			explicit
			TextProcessor (Pixmap< pixel_data_t > & target) noexcept
				: m_pixmap(&target),
				m_rectangle(target.rectangle())
			{

			}

			/**
			 * @brief Sets the target pixmap to write on.
			 * @param pixmap A reference to a pixmap.
			 * @return bool
			 */
			bool
			setPixmap (Pixmap< pixel_data_t > & pixmap) noexcept
			{
				if ( !pixmap.isValid() )
				{
					return false;
				}

				m_pixmap = &pixmap;
				m_rectangle = pixmap.rectangle();

				/* NOTE: Recalculate text metrics for the new pixmap dimensions. */
				this->updateMetrics();

				return true;
			}

			/**
			 * @brief Sets a rectangle where to write the text onto the pixmap.
			 * @param rectangle A reference to a rectangle.
			 */
			void
			setRectangle (const Math::Space2D::AARectangle< int32_t > & rectangle) noexcept
			{
				m_rectangle = rectangle;

				this->updateMetrics();
			}

			/**
			 * @brief Returns the rectangle where the text is written onto the pixmap.
			 * @return const Math::Space2D::AARectangle< int32_t > &
			 */
			[[nodiscard]]
			const Math::Space2D::AARectangle< int32_t > &
			rectangle () const noexcept
			{
				return m_rectangle;
			}

			/**
			 * @brief Sets a font to write on the pixmap.
			 * @param font A reference to a font. It must outlive the processor, or its next font.
			 * @param fontSize The size in the font.
			 */
			void
			setFont (const Font< pixel_data_t > & font, uint32_t fontSize) noexcept
			{
				m_font = &font;
				m_selectedFont = font.glyphs(fontSize);

				this->updateMetrics();
			}

			/**
			 * @brief Sets the fonts searched, in order, for a character the font lacks.
			 * @note Unity's TextMesh Pro and Unreal Engine's Slate have the same list. A font file suits it: it renders any
			 * size. They keep the size and the baseline of the font.
			 * @param fonts The fonts, none of them null. They must outlive the processor, or its next list.
			 */
			void
			setFallbackFonts (std::vector< const Font< pixel_data_t > * > fonts) noexcept
			{
				m_fallbackFonts = std::move(fonts);
			}

			/**
			 * @brief Sets the font color.
			 * @param color A reference to a color.
			 */
			void
			setFontColor (const Color< float > & color) noexcept
			{
				m_fontColor = color;
			}

			/**
			 * @brief Set the mode to print characters on the pixmap.
			 * @param mode The draw pixel mode.
			 */
			void
			setDrawMode (DrawPixelMode mode) noexcept
			{
				m_mode = mode;
			}

			/**
			 * @brief Returns the mode to print characters on the pixmap.
			 * @return DrawPixelMode
			 */
			[[nodiscard]]
			DrawPixelMode
			setDrawMode () const noexcept
			{
				return m_mode;
			}

			/**
			 * @brief Set space between lines.
			 * @param lineSpace The space.
			 */
			void
			setLineSpace (dimension_t lineSpace) noexcept
			{
				m_textMetrics.lineSpace = lineSpace;

				this->updateMetrics();
			}

			/**
			 * @brief Returns the current lince space.
			 * @return dimension_t
			 */
			[[nodiscard]]
			dimension_t
			lineSpace () const noexcept
			{
				return m_textMetrics.lineSpace;
			}

			/**
			 * @brief Writes a text on the pixmap with the font and color setup.
			 * @note A character the font lacks comes from the fallback fonts (setFallbackFonts()); one that none has, and each
			 * damaged sequence of the text, is an empty box: the rest of the text goes on.
			 * @note ⚠️ One character after another, from left to right: no shaping (Arabic letters are not joined, an Indic
			 * syllable is not composed) and no right-to-left order.
			 * @param text The text, in UTF-8.
			 * @return bool
			 */
			bool
			write (std::string_view text) noexcept
			{
				if ( m_pixmap == nullptr || !m_rectangle.isValid() )
				{
					Logging::error("PixelFactory::TextProcessor", "TextProcessor::write(), the area is not valid !");

					return false;
				}

				if ( m_selectedFont == nullptr )
				{
					Logging::error("PixelFactory::TextProcessor", "TextProcessor::write(), there is no font selected !");

					return false;
				}

				size_t offset = 0;

				for ( dimension_t row = 0; row < m_textMetrics.maxRows && offset < text.size(); ++row )
				{
					offset = this->writeRow(text, offset, row);
				}

				return true;
			}

		private:

			/** @brief No character before: the start of a row. */
			static constexpr char32_t NoCharacter{0};

			/** @brief The blank of an ideograph's width. */
			static constexpr char32_t IdeographicSpace{0x3000};

			/** @brief A character drawn at a place of a row. */
			struct PlacedGlyph final
			{
				Glyph< pixel_data_t > glyph;
				dimension_t penX{0};
			};

			/** @brief A character read from a text. */
			struct ReadCharacter final
			{
				char32_t codePoint{NoCharacter};
				/** @brief The offset of the character after it. */
				size_t next{0};
			};

			/** @brief A character found in a font. */
			struct FoundGlyph final
			{
				Glyph< pixel_data_t > glyph;
				/** @brief The fallback font that gave it, null when the font of the text did. */
				const Font< pixel_data_t > * fallbackFont{nullptr};
			};

			/** @brief Consecutive characters one fallback font gives, all lowered (or raised) by as much. */
			struct FallbackRun final
			{
				const Font< pixel_data_t > * font{nullptr};
				/** @brief The offset of the first character after them. */
				size_t end{0};
				/** @brief How much lower they are drawn to stay inside the line, in rows (negative: higher). */
				int32_t lowering{0};
			};

			/**
			 * @brief Writes one row of a text.
			 * @note The pen advances in PIXELS: a proportional font by each glyph's own width plus the font's letter spacing,
			 * a fixed-width one by its cell (2026-10-18: every character used to take the widest glyph's cell, a proportional
			 * font came out letter-spaced like a monospaced one).
			 * @pre The area is valid and a font is selected. offset < text.size().
			 * @param text The text, in UTF-8.
			 * @param offset The offset of the row's first character.
			 * @param row The row inside the area.
			 * @return size_t The offset of the next row's first character, the size of the text when it is over.
			 */
			[[nodiscard]]
			size_t
			writeRow (std::string_view text, size_t offset, dimension_t row) noexcept
			{
				const auto areaWidth = static_cast< dimension_t >(m_rectangle.width());

				dimension_t penX = 0;
				/* The character drawn before on this row: its pair adjustment, and the place a combining mark takes. */
				char32_t previous = NoCharacter;
				PlacedGlyph base;
				FallbackRun run;

				while ( offset < text.size() )
				{
					const auto [codePoint, next] = this->readCharacter(text, offset);

					if ( codePoint == U'\n' )
					{
						return next;
					}

					/* NOTE: No space is printed at the beginning of a row. */
					if ( TextProcessor::isInvisible(codePoint) || (codePoint == U' ' && penX == 0) )
					{
						offset = next;

						continue;
					}

					/* NOTE: The space and the next word go to the next row when they overflow this one, unless the word is
					 * wider than a whole row (it is cut where the row ends instead). */
					if ( codePoint == U' ' )
					{
						const auto wordWidth = this->wordWidth(text, next);

						if ( wordWidth <= areaWidth && penX + static_cast< dimension_t >(this->space().advance()) + wordWidth > areaWidth )
						{
							return offset;
						}
					}

					auto found = this->findGlyph(codePoint);

					if ( found.has_value() && found->fallbackFont != nullptr )
					{
						if ( offset >= run.end || found->fallbackFont != run.font )
						{
							run = this->fallbackRun(text, offset, areaWidth);
						}

						found->glyph = found->glyph.lowered(run.lowering);
					}

					/* NOTE: A mark no font has is a box of its own: drawn over its character, it would hide it. */
					if ( found.has_value() && previous != NoCharacter && Unicode::isCombiningMark(codePoint) )
					{
						this->blitMark(found->glyph, base, row);

						offset = next;

						continue;
					}

					const auto & glyph = found.has_value() ? found->glyph : m_selectedFont->missingGlyph();

					/* NOTE: The pair adjustment with the character before (2026-10-27: "AV" closes up). */
					const auto kernedX = this->kernedPen(penX, previous, codePoint);

					/* NOTE: A character that overflows the row goes to the next one, unless it starts the row (wider than
					 * the area: drawn clipped). */
					if ( kernedX > 0 && kernedX + glyph.width() > areaWidth )
					{
						return offset;
					}

					this->blitGlyph(glyph, static_cast< int32_t >(kernedX) + glyph.left(), row);

					penX = kernedX + static_cast< dimension_t >(glyph.advance());
					previous = codePoint;
					base = {glyph, kernedX};
					offset = next;
				}

				return offset;
			}

			/**
			 * @brief Reads one character of a text, a letter and the accents after it as the one character they make (é
			 * written e then U+0301), when a font has that one.
			 * @note A text and its decomposed form give the same picture: the accent of a font is made for a capital, over
			 * a small letter it floats (2027-01-02).
			 * @pre offset < text.size(). A font is selected.
			 * @param text The text, in UTF-8.
			 * @param offset The offset of the character.
			 * @return ReadCharacter
			 */
			[[nodiscard]]
			ReadCharacter
			readCharacter (std::string_view text, size_t offset) const noexcept
			{
				/* NOTE: The first byte of U+0300, the first mark: what starts below is never the end of a composition. */
				constexpr uint8_t FirstMarkByte{0xCC};

				ReadCharacter character{.codePoint = String::decodeUTF8(text, offset), .next = offset};

				while ( offset < text.size() && static_cast< uint8_t >(text[offset]) >= FirstMarkByte )
				{
					const auto composed = Unicode::compose(character.codePoint, String::decodeUTF8(text, offset));

					if ( composed == NoCharacter || !this->findGlyph(composed).has_value() )
					{
						break;
					}

					character = {.codePoint = composed, .next = offset};
				}

				return character;
			}

			/**
			 * @brief Measures the characters one fallback font gives from an offset on, and how much lower they must be drawn
			 * to stay inside the line.
			 * @note Another font may rise higher above its baseline than the font of the text: its tallest characters lost
			 * their first row, or overlapped the line above (2027-01-02). The whole run moves together, a word keeps one
			 * baseline. What is taller than the line keeps its top.
			 * @pre The character at the offset comes from a fallback font. A font is selected.
			 * @param text The text, in UTF-8.
			 * @param offset The offset of the first character.
			 * @param areaWidth The width of a row, in pixels: the run is measured no further.
			 * @return FallbackRun
			 */
			[[nodiscard]]
			FallbackRun
			fallbackRun (std::string_view text, size_t offset, dimension_t areaWidth) const noexcept
			{
				const auto above = static_cast< int32_t >(m_selectedFont->baseline());
				const auto below = static_cast< int32_t >(m_selectedFont->height()) - above;

				FallbackRun run{.end = offset};
				dimension_t width = 0;
				/* What passes the top of the line, and its bottom (negative: the room left). */
				auto over = std::numeric_limits< int32_t >::min();
				auto under = std::numeric_limits< int32_t >::min();

				while ( run.end < text.size() && width <= areaWidth )
				{
					const auto [codePoint, next] = this->readCharacter(text, run.end);

					if ( codePoint == U'\n' )
					{
						break;
					}

					/* NOTE: A space does not part two words of one script. */
					if ( !TextProcessor::isInvisible(codePoint) && !Unicode::isSpace(codePoint) )
					{
						const auto found = this->findGlyph(codePoint);

						if ( !found.has_value() || found->fallbackFont == nullptr || (run.font != nullptr && found->fallbackFont != run.font) )
						{
							break;
						}

						run.font = found->fallbackFont;
						width += static_cast< dimension_t >(found->glyph.advance());

						if ( const auto * pixels = found->glyph.pixmap(); pixels != nullptr )
						{
							over = std::max(over, found->glyph.top() - above);
							under = std::max(under, static_cast< int32_t >(pixels->height()) - found->glyph.top() - below);
						}
					}

					run.end = next;
				}

				if ( over > 0 )
				{
					run.lowering = over;
				}
				else if ( under > 0 )
				{
					run.lowering = -std::min(under, -over);
				}

				return run;
			}

			/**
			 * @brief Returns whether a character leaves no trace, not even a blank: an ignorable one (the soft hyphen, the
			 * joiners, the byte order mark), and the carriage return of a Windows end of line.
			 * @param codePoint The character.
			 * @return bool
			 */
			[[nodiscard]]
			static
			bool
			isInvisible (char32_t codePoint) noexcept
			{
				return codePoint == U'\r' || Unicode::isDefaultIgnorable(codePoint);
			}

			/**
			 * @brief Returns the space of the selected font.
			 * @pre A font is selected.
			 * @return Glyph< pixel_data_t >
			 */
			[[nodiscard]]
			Glyph< pixel_data_t >
			space () const noexcept
			{
				return m_selectedFont->find(U' ').value_or(Glyph< pixel_data_t >{});
			}

			/**
			 * @brief Returns a character ready to be drawn: from the selected font, else from the first fallback font that
			 * has it.
			 * @pre A font is selected.
			 * @param codePoint The character.
			 * @return std::optional< FoundGlyph > Nothing when no font has it, and for U+FFFD (a damaged
			 * sequence): the box of a missing character stands for it.
			 */
			[[nodiscard]]
			std::optional< FoundGlyph >
			findGlyph (char32_t codePoint) const noexcept
			{
				const auto size = m_selectedFont->height();
				const auto cellWidth = m_selectedFont->isFixedWidth() ? m_selectedFont->widestChar() : 0U;

				/* NOTE: A control code is a blank as wide as the space. */
				if ( Unicode::isControl(codePoint) )
				{
					return FoundGlyph{.glyph = this->space()};
				}

				if ( codePoint == Unicode::ReplacementCharacter )
				{
					return std::nullopt;
				}

				if ( const auto glyph = m_selectedFont->find(codePoint); glyph.has_value() )
				{
					return FoundGlyph{.glyph = *glyph};
				}

				if ( const auto glyph = m_font->findGlyph(codePoint, size); glyph.has_value() )
				{
					return FoundGlyph{.glyph = glyph->onGrid(cellWidth)};
				}

				/* NOTE: A typographic space the font lacks is its space, the ideographic one is as wide as the line is high:
				 * no other font is searched for a blank. */
				if ( Unicode::isSpace(codePoint) )
				{
					return FoundGlyph{.glyph = codePoint == IdeographicSpace ? Glyph< pixel_data_t >{size}.onGrid(cellWidth) : this->space()};
				}

				for ( const auto * font : m_fallbackFonts )
				{
					if ( const auto glyph = font->findGlyph(codePoint, size); glyph.has_value() )
					{
						return FoundGlyph{.glyph = glyph->onGrid(cellWidth), .fallbackFont = font};
					}
				}

				return std::nullopt;
			}

			/**
			 * @brief Returns the pen position of a character drawn after another on the same row: moved by the font's
			 * pair adjustment (kerning), never left of the row start. A fixed-width font keeps its grid.
			 * @pre A font is selected.
			 * @param penX The pen position after the previous character.
			 * @param previous The previous character on the row (NoCharacter at the row start: no adjustment).
			 * @param codePoint The character to draw.
			 * @return dimension_t
			 */
			[[nodiscard]]
			dimension_t
			kernedPen (dimension_t penX, char32_t previous, char32_t codePoint) const noexcept
			{
				if ( previous == NoCharacter || m_selectedFont->isFixedWidth() )
				{
					return penX;
				}

				const auto leftCell = ASCIIGlyphArray< pixel_data_t >::cellOf(previous);
				const auto rightCell = ASCIIGlyphArray< pixel_data_t >::cellOf(codePoint);
				const auto adjustment = leftCell.has_value() && rightCell.has_value() ?
					m_selectedFont->kerning(*leftCell, *rightCell) :
					m_font->kerning(previous, codePoint, m_selectedFont->height());

				if ( adjustment >= 0 )
				{
					return penX + static_cast< dimension_t >(adjustment);
				}

				const auto back = static_cast< dimension_t >(-adjustment);

				return back >= penX ? 0 : penX - back;
			}

			/**
			 * @brief Returns the width of the word starting at an offset, up to the next space, line feed or the end of
			 * the text (the letter spacing after its last character excluded).
			 * @pre A font is selected.
			 * @param text The text, in UTF-8.
			 * @param offset The offset of the word's first character.
			 * @return dimension_t
			 */
			[[nodiscard]]
			dimension_t
			wordWidth (std::string_view text, size_t offset) const noexcept
			{
				dimension_t penX = 0;
				dimension_t width = 0;
				char32_t previous = NoCharacter;

				while ( offset < text.size() )
				{
					const auto [codePoint, next] = this->readCharacter(text, offset);

					if ( codePoint == U' ' || codePoint == U'\n' )
					{
						break;
					}

					offset = next;

					if ( TextProcessor::isInvisible(codePoint) )
					{
						continue;
					}

					const auto found = this->findGlyph(codePoint);

					/* NOTE: The same rules as writeRow(): a mark takes no place, a missing one is a box. */
					if ( found.has_value() && previous != NoCharacter && Unicode::isCombiningMark(codePoint) )
					{
						continue;
					}

					const auto & glyph = found.has_value() ? found->glyph : m_selectedFont->missingGlyph();

					penX = this->kernedPen(penX, previous, codePoint);
					width = penX + static_cast< dimension_t >(glyph.width());
					penX += static_cast< dimension_t >(glyph.advance());
					previous = codePoint;
				}

				return width;
			}

			/**
			 * @brief Draws a combining mark over the character it belongs to; the pen does not move.
			 * @note Without a shaping library: a mark of its own width is centred over the character, one the font draws left
			 * of the pen (no advance) is drawn from the end of the character.
			 * @param mark The mark.
			 * @param base The character, and its place on the row.
			 * @param row The row inside the area.
			 */
			void
			blitMark (const Glyph< pixel_data_t > & mark, const PlacedGlyph & base, dimension_t row) noexcept
			{
				const auto origin = static_cast< int32_t >(base.penX);
				const auto baseWidth = static_cast< int32_t >(base.glyph.width());
				const auto markWidth = static_cast< int32_t >(mark.width());
				const auto shift = mark.advance() == 0 ? baseWidth : (baseWidth - markWidth) / 2;

				this->blitGlyph(mark, origin + shift + mark.left(), row);
			}

			/**
			 * @brief Blits a glyph on the target pixmap, on the baseline of a row.
			 * @param glyph The glyph.
			 * @param column The column of its first pixel inside the area (negative: left of it).
			 * @param row The row inside the area.
			 */
			void
			blitGlyph (const Glyph< pixel_data_t > & glyph, int32_t column, dimension_t row) noexcept
			{
				const auto * pixels = glyph.pixmap();

				if ( pixels == nullptr )
				{
					return;
				}

				/* Compute the glyph origin on the pixmap. It stays SIGNED: the text area may start left of or above the
				 * pixmap, and blendFreePixel() clips. The pen and row offsets are bounded by the area size (writeRow(),
				 * updateMetrics()), so they fit an int32_t. */
				const auto originX = m_rectangle.left() + column;
				const auto originY = m_rectangle.top() + static_cast< int32_t >(row * m_textMetrics.lineHeight) + static_cast< int32_t >(m_selectedFont->baseline()) - glyph.top();

				/* NOTE: Use blendFreePixel for bounds-safe pixel operations during resize transitions. */
				for ( dimension_t coordX = 0; coordX < pixels->width(); ++coordX )
				{
					for ( dimension_t coordY = 0; coordY < pixels->height(); ++coordY )
					{
						const auto element = pixels->pixelElement(coordX, coordY, Channel::Red);

						if constexpr ( std::is_floating_point_v< pixel_data_t > )
						{
							m_pixmap->blendFreePixel(originX + static_cast< int32_t >(coordX), originY + static_cast< int32_t >(coordY), m_fontColor, m_mode, element);
						}
						else
						{
							const auto value = static_cast< float >(element) / static_cast< float >(std::numeric_limits< pixel_data_t >::max());

							m_pixmap->blendFreePixel(originX + static_cast< int32_t >(coordX), originY + static_cast< int32_t >(coordY), m_fontColor, m_mode, value);
						}
					}
				}
			}

			/**
			 * @brief Computes line height and line available on the pixmap.
			 */
			void
			updateMetrics () noexcept
			{
				if ( !m_rectangle.isValid() || m_selectedFont == nullptr )
				{
					return;
				}

				m_textMetrics.lineHeight = m_selectedFont->height() + m_textMetrics.lineSpace;

				/* NOTE: AARectangle::height() is never negative. A zero line height fits no row (it used to divide by
				 * zero). Integer division already rounds down. */
				const auto areaHeight = static_cast< dimension_t >(m_rectangle.height());

				m_textMetrics.maxRows = m_textMetrics.lineHeight > 0 ? areaHeight / m_textMetrics.lineHeight : 0;
			}

			Pixmap< pixel_data_t > * m_pixmap{nullptr};
			Math::Space2D::AARectangle< int32_t > m_rectangle;
			/* NOTE: Set together by setFont(): the font, and its glyphs at the selected size. */
			const Font< pixel_data_t > * m_font{nullptr};
			const ASCIIGlyphArray< pixel_data_t > * m_selectedFont{nullptr};
			std::vector< const Font< pixel_data_t > * > m_fallbackFonts;
			Color< float > m_fontColor = White;
			DrawPixelMode m_mode{DrawPixelMode::Normal};
			TextMetrics< dimension_t > m_textMetrics;
	};
}
