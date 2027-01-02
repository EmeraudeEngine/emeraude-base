/*
 * src/PixelFactory/TrueTypeFace.hpp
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
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <vector>

/* Local inclusions. */
#include "Mutex.hpp"
#include "ThreadSafety.hpp"

namespace EmEn::Base::PixelFactory
{
	/**
	 * @brief An open font file (TrueType, OpenType, any outline FreeType reads) that renders its characters on demand, at
	 * any size.
	 * @note The size is the LINE height in pixels: the font's ascender minus its descender is scaled to it (FreeType
	 * FT_SIZE_REQUEST_TYPE_REAL_DIM), so every character fits a line of that height.
	 * @note ANY THREAD: a FreeType face serves one caller at a time, every function takes the lock of the face.
	 * @note The file stays in memory as long as the face: FreeType reads it at each character.
	 * @note FreeType is kept out of this header: a consumer never defines FT_* symbols in its own binary, where they
	 * would interpose the system FreeType of a library the process loads (cmake/HideThirdPartyExports.cmake).
	 */
	class TrueTypeFace final
	{
		public:

			/** @brief FreeType's own objects, defined in the .cpp: nothing outside can make them, so open() is the only way
			 * to get a face. */
			class Handles;

			/** @brief The largest size rendered (pixels, the height of a line — owner decision 2026-10-08: ample for any
			 * title). */
			static constexpr uint32_t MaxSize{256};

			/** @brief The widest character accepted, in sizes (a hostile outline could ask for far more). */
			static constexpr uint32_t MaxWidthFactor{8};

			/** @brief A rendered character. */
			struct RenderedCharacter final
			{
				/** @brief The coverage of each pixel (0 to 255), row by row from the top: width × height. */
				std::vector< uint8_t > coverage;
				/** @brief The columns of the bitmap (0 for a character without ink). */
				uint32_t width{0};
				/** @brief The rows of the bitmap (0 for a character without ink). */
				uint32_t height{0};
				/** @brief The column of the first pixel, from the pen (negative: left of it). */
				int32_t left{0};
				/** @brief The row of the first pixel, in rows above the baseline. */
				int32_t top{0};
				/** @brief How far the character moves the pen, in pixels. */
				uint32_t advance{0};
			};

			/**
			 * @brief Opens a font file, its first face.
			 * @note A trust boundary: an unreadable file, a file that is no font and a truncated one are refused with a trace.
			 * @param filepath A reference to a filesystem path (read through IO, UTF-8 safe).
			 * @return std::shared_ptr< TrueTypeFace > The face, or nullptr.
			 */
			[[nodiscard]]
			static std::shared_ptr< TrueTypeFace > open (const std::filesystem::path & filepath) noexcept;

			/**
			 * @brief Constructs a face on FreeType's objects: open() calls it.
			 * @param handles The objects, never null.
			 */
			explicit TrueTypeFace (std::unique_ptr< Handles > handles) noexcept;

			/** @brief Copy constructor. */
			TrueTypeFace (const TrueTypeFace & copy) noexcept = delete;

			/** @brief Move constructor. */
			TrueTypeFace (TrueTypeFace && copy) noexcept = delete;

			/** @brief Copy assignment. @return TrueTypeFace & */
			TrueTypeFace & operator= (const TrueTypeFace & copy) noexcept = delete;

			/** @brief Move assignment. @return TrueTypeFace & */
			TrueTypeFace & operator= (TrueTypeFace && copy) noexcept = delete;

			/** @brief Closes the font. */
			~TrueTypeFace ();

			/**
			 * @brief Returns the index of a character in the font.
			 * @param codePoint The character.
			 * @return uint32_t 0 when the font lacks it.
			 */
			[[nodiscard]]
			uint32_t glyphIndex (char32_t codePoint) const noexcept EMEN_EXCLUDES(m_access);

			/**
			 * @brief Returns the baseline of a size, in rows from the top of the line.
			 * @param size The size, in [1, MaxSize].
			 * @return std::optional< uint32_t > Nothing when the font does not have the size.
			 */
			[[nodiscard]]
			std::optional< uint32_t > baseline (uint32_t size) const noexcept EMEN_EXCLUDES(m_access);

			/**
			 * @brief Renders a character.
			 * @param glyphIndex The index of the character, from glyphIndex(). 0 renders the font's own missing-glyph box.
			 * @param size The size, in [1, MaxSize].
			 * @return std::optional< RenderedCharacter > Nothing (and a trace) for a size the font does not have, a damaged
			 * outline, a character wider than MaxWidthFactor sizes.
			 */
			[[nodiscard]]
			std::optional< RenderedCharacter > render (uint32_t glyphIndex, uint32_t size) const noexcept EMEN_EXCLUDES(m_access);

			/**
			 * @brief Returns the pen adjustment between two characters, rounded to whole pixels.
			 * @note ⚠️ FreeType reads the legacy 'kern' table only: a font that kerns through OpenType GPOS alone answers 0
			 * (that needs a shaper). Reference: FreeType, "Glyph Conventions" § Kerning
			 * (https://freetype.org/freetype2/docs/glyphs/glyphs-4.html).
			 * @param leftIndex The index of the character before.
			 * @param rightIndex The index of the character after.
			 * @param size The size, in [1, MaxSize].
			 * @return int32_t 0 when the pair has none, or when the font lacks one of the two.
			 */
			[[nodiscard]]
			int32_t kerning (uint32_t leftIndex, uint32_t rightIndex, uint32_t size) const noexcept EMEN_EXCLUDES(m_access);

			/**
			 * @brief Returns whether the font has pair adjustments (kerning()).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasKerning () const noexcept
			{
				return m_hasKerning;
			}

			/**
			 * @brief Returns the memory the font file takes.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			bytes () const noexcept
			{
				return m_fileBytes;
			}

		private:

			mutable Mutex m_access;
			const std::unique_ptr< Handles > m_handles EMEN_PT_GUARDED_BY(m_access);
			const size_t m_fileBytes;
			const bool m_hasKerning;
	};
}
