/*
 * src/PixelFactory/Glyph.hpp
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
#include <cstdint>
#include <memory>
#include <type_traits>
#include <utility>

/* Local inclusions. */
#include "Pixmap.hpp"

namespace EmEn::Base::PixelFactory
{
	/** @brief The place of a character's pixels, and how far it moves the pen. In pixels. */
	struct GlyphPlacement final
	{
		/** @brief The column of the first pixel, from the pen (negative: left of it). */
		int32_t left{0};
		/** @brief The row of the first pixel, in rows ABOVE the baseline. */
		int32_t top{0};
		/** @brief How far the pen moves. */
		uint32_t advance{0};
		/** @brief What the font adds after each character, out of its width. */
		uint32_t letterSpacing{0};
	};

	/**
	 * @brief A character of a font at one size, ready to be drawn: its pixels, their place from the pen and the baseline,
	 * and how far it moves the pen.
	 * @note Light to copy: the pixels are shared, never written again.
	 * @tparam precision_t The type of number for pixmap precision. Default uint8_t.
	 */
	template< typename precision_t = uint8_t >
	requires (std::is_arithmetic_v< precision_t >)
	class Glyph final
	{
		public:

			/** @brief Constructs a glyph without a pixel that does not move the pen. */
			Glyph () noexcept = default;

			/**
			 * @brief Constructs a blank: no pixel, a width.
			 * @param advance How far the pen moves, in pixels.
			 */
			explicit
			Glyph (uint32_t advance) noexcept
				: m_width{advance},
				m_advance{advance}
			{

			}

			/**
			 * @brief Constructs a glyph that shares its pixels.
			 * @param pixmap The pixels, in grayscale: the coverage of the character. Null for none.
			 * @param placement Their place, and how far the character moves the pen.
			 */
			Glyph (std::shared_ptr< const Pixmap< precision_t > > pixmap, const GlyphPlacement & placement) noexcept
				: m_pixmap{std::move(pixmap)},
				m_left{placement.left},
				m_top{placement.top},
				m_width{placement.advance},
				m_advance{placement.advance + placement.letterSpacing}
			{
				if ( m_pixmap != nullptr )
				{
					m_width = static_cast< uint32_t >(std::max< int64_t >(m_width, static_cast< int64_t >(m_left) + m_pixmap->width()));
				}
			}

			/**
			 * @brief Returns the pixels of the character, or nullptr for a blank.
			 * @return const Pixmap< precision_t > *
			 */
			[[nodiscard]]
			const Pixmap< precision_t > *
			pixmap () const noexcept
			{
				return m_pixmap.get();
			}

			/**
			 * @brief Returns the column of the first pixel, from the pen (negative: left of it).
			 * @return int32_t
			 */
			[[nodiscard]]
			int32_t
			left () const noexcept
			{
				return m_left;
			}

			/**
			 * @brief Returns the row of the first pixel, in rows above the baseline.
			 * @return int32_t
			 */
			[[nodiscard]]
			int32_t
			top () const noexcept
			{
				return m_top;
			}

			/**
			 * @brief Returns the columns the character takes right of the pen: what must fit at the end of a row.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			width () const noexcept
			{
				return m_width;
			}

			/**
			 * @brief Returns how far the character moves the pen, in pixels.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			advance () const noexcept
			{
				return m_advance;
			}

			/**
			 * @brief Returns the same character on the grid of a fixed-width font: centred in as many cells as it needs
			 * (an ideograph takes two cells of a Latin font, as in a terminal).
			 * @param cellWidth The width of one cell, in pixels. Zero leaves the character as it is.
			 * @return Glyph
			 */
			[[nodiscard]]
			Glyph
			onGrid (uint32_t cellWidth) const noexcept
			{
				if ( cellWidth == 0 || m_advance == 0 )
				{
					return *this;
				}

				auto glyph = *this;
				glyph.m_advance = ((m_width + cellWidth - 1U) / cellWidth) * cellWidth;
				glyph.m_left += static_cast< int32_t >((glyph.m_advance - m_width) / 2U);
				glyph.m_width = glyph.m_advance;

				return glyph;
			}

			/**
			 * @brief Returns the same character drawn lower.
			 * @param rows How much lower, in rows (negative: higher).
			 * @return Glyph
			 */
			[[nodiscard]]
			Glyph
			lowered (int32_t rows) const noexcept
			{
				auto glyph = *this;
				glyph.m_top -= rows;

				return glyph;
			}

		private:

			std::shared_ptr< const Pixmap< precision_t > > m_pixmap;
			int32_t m_left{0};
			int32_t m_top{0};
			uint32_t m_width{0};
			uint32_t m_advance{0};
	};
}
