/*
 * src/PixelFactory/TrueTypeFace.cpp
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

#include "TrueTypeFace.hpp"

/* STL inclusions. */
#include <algorithm>
#include <limits>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

/* Third-party inclusions. */
#include "ft2build.h" // IWYU pragma: keep
#include FT_FREETYPE_H // IWYU pragma: keep

/* Local inclusions. */
#include "IO/IO.hpp"
#include "Logging/Logging.hpp"

namespace EmEn::Base::PixelFactory
{
	namespace
	{
		constexpr auto Tag{"PixelFactory::TrueTypeFace"};

		/** @brief Releases a FreeType library handle (RAII, Ave Robustus II rule 1). */
		struct FreeTypeLibraryDeleter final
		{
			void
			operator() (FT_Library library) const noexcept
			{
				FT_Done_FreeType(library);
			}
		};

		/** @brief Releases a FreeType face handle (RAII). */
		struct FreeTypeFaceDeleter final
		{
			void
			operator() (FT_Face face) const noexcept
			{
				FT_Done_Face(face);
			}
		};

		using FreeTypeLibrary = std::unique_ptr< FT_LibraryRec_, FreeTypeLibraryDeleter >;
		using FreeTypeFace = std::unique_ptr< FT_FaceRec_, FreeTypeFaceDeleter >;

		/**
		 * @brief Reads a big-endian 32-bit integer.
		 * @pre offset + 4 <= data.size().
		 * @param data A reference to the bytes.
		 * @param offset The offset.
		 * @return uint32_t
		 */
		[[nodiscard]]
		uint32_t
		readBigEndian32 (const std::vector< FT_Byte > & data, size_t offset) noexcept
		{
			return (static_cast< uint32_t >(data[offset]) << 24U) | (static_cast< uint32_t >(data[offset + 1]) << 16U) | (static_cast< uint32_t >(data[offset + 2]) << 8U) | static_cast< uint32_t >(data[offset + 3]);
		}

		/**
		 * @brief Checks that every table an sfnt font (TrueType, OpenType) declares lies inside the file.
		 * @note FreeType is lenient with a truncated file: the face opens, and a glyph whose data is cut renders EMPTY, so
		 * a truncated font loads as an invisible one. The sfnt table directory (offset 12: 16-byte records of tag,
		 * checksum, offset, length) tells where each table ends; a collection ('ttcf') points at its first font's
		 * directory. Reference: OpenType specification, "Organization of an OpenType Font"
		 * (https://learn.microsoft.com/en-us/typography/opentype/spec/otff).
		 * @param data A reference to the whole file.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		sfntTablesInsideFile (const std::vector< FT_Byte > & data) noexcept
		{
			constexpr size_t SfntHeaderSize{12};
			constexpr size_t TableRecordSize{16};

			size_t directory = 0;

			if ( data.size() >= 16 && data[0] == 't' && data[1] == 't' && data[2] == 'c' && data[3] == 'f' )
			{
				directory = readBigEndian32(data, 12);
			}

			if ( directory > data.size() || data.size() - directory < SfntHeaderSize )
			{
				return false;
			}

			const auto tableCount = (static_cast< size_t >(data[directory + 4]) << 8U) | static_cast< size_t >(data[directory + 5]);

			if ( (data.size() - directory - SfntHeaderSize) / TableRecordSize < tableCount )
			{
				return false;
			}

			for ( size_t table = 0; table < tableCount; ++table )
			{
				const auto record = directory + SfntHeaderSize + (table * TableRecordSize);
				const auto end = static_cast< uint64_t >(readBigEndian32(data, record + 8)) + static_cast< uint64_t >(readBigEndian32(data, record + 12));

				if ( end > data.size() )
				{
					return false;
				}
			}

			return true;
		}

		/**
		 * @brief Returns the coverage (0 to 255) of one pixel of a row of a rendered FreeType bitmap.
		 * @pre The bitmap is FT_PIXEL_MODE_GRAY or FT_PIXEL_MODE_MONO, and the row holds the column.
		 * @note A GRAY bitmap may use fewer than 256 levels (num_grays).
		 * @param bitmap A reference to the bitmap.
		 * @param row The bytes of the row.
		 * @param column The column.
		 * @return uint8_t
		 */
		[[nodiscard]]
		uint8_t
		pixelCoverage (const FT_Bitmap & bitmap, std::span< const FT_Byte > row, uint32_t column) noexcept
		{
			if ( bitmap.pixel_mode == FT_PIXEL_MODE_MONO )
			{
				return (row[column >> 3U] & (0x80U >> (column & 7U))) != 0U ? 255U : 0U;
			}

			const auto value = static_cast< uint32_t >(row[column]);

			if ( bitmap.num_grays == 256U || bitmap.num_grays < 2U )
			{
				return static_cast< uint8_t >(value);
			}

			return static_cast< uint8_t >(std::min< uint32_t >((value * 255U) / (static_cast< uint32_t >(bitmap.num_grays) - 1U), 255U));
		}

		/**
		 * @brief Returns the coverage of every pixel of a rendered FreeType bitmap, row by row from the top.
		 * @pre The bitmap is FT_PIXEL_MODE_GRAY or FT_PIXEL_MODE_MONO.
		 * @note A negative pitch stores the rows bottom-up (FreeType "bitmap flow").
		 * @param bitmap A reference to the bitmap.
		 * @return std::vector< uint8_t >
		 */
		[[nodiscard]]
		std::vector< uint8_t >
		bitmapCoverage (const FT_Bitmap & bitmap) noexcept
		{
			const auto pitch = static_cast< int64_t >(bitmap.pitch);
			const auto rowBytes = static_cast< size_t >(pitch < 0 ? -pitch : pitch);
			const std::span< const FT_Byte > bytes{bitmap.buffer, rowBytes * bitmap.rows};

			std::vector< uint8_t > coverage;
			coverage.reserve(static_cast< size_t >(bitmap.width) * bitmap.rows);

			for ( uint32_t row = 0; row < bitmap.rows; ++row )
			{
				const auto memoryRow = static_cast< size_t >(pitch >= 0 ? row : bitmap.rows - 1U - row);
				const auto rowData = bytes.subspan(memoryRow * rowBytes, rowBytes);

				for ( uint32_t column = 0; column < bitmap.width; ++column )
				{
					coverage.push_back(pixelCoverage(bitmap, rowData, column));
				}
			}

			return coverage;
		}

		/**
		 * @brief Rounds a FreeType 26.6 fixed-point length to whole pixels, half away from zero.
		 * @param length The length.
		 * @return int64_t
		 */
		[[nodiscard]]
		constexpr
		int64_t
		toPixels (FT_Pos length) noexcept
		{
			return (static_cast< int64_t >(length) + (length < 0 ? -32 : 32)) / 64;
		}
	}

	class TrueTypeFace::Handles final
	{
		public:

			/**
			 * @brief Takes the objects of an open font.
			 * @param fileData The whole file, which the face reads [std::move].
			 * @param library The FreeType library [std::move].
			 * @param face The open face [std::move].
			 */
			Handles (std::vector< FT_Byte > fileData, FreeTypeLibrary library, FreeTypeFace face) noexcept
				: m_fileData{std::move(fileData)},
				m_library{std::move(library)},
				m_face{std::move(face)}
			{

			}

			/** @brief Returns the face, never null. @return FT_Face */
			[[nodiscard]]
			FT_Face
			face () const noexcept
			{
				return m_face.get();
			}

			/** @brief Returns the selected size, 0 when there is none. @return uint32_t */
			[[nodiscard]]
			uint32_t
			size () const noexcept
			{
				return m_size;
			}

			/** @brief Returns the size of the file. @return size_t */
			[[nodiscard]]
			size_t
			fileBytes () const noexcept
			{
				return m_fileData.size();
			}

			/**
			 * @brief Scales the face to a size, unless it already is.
			 * @note The size is the LINE: ascender minus descender = size pixels, so every glyph fits the line. A nominal
			 * (em) size would put the ascenders and descenders of most fonts outside it. Reference: FreeType, "Glyph
			 * Conventions" (https://freetype.org/freetype2/docs/glyphs/glyphs-3.html).
			 * @param size The size.
			 * @return bool False when it is out of [1, MaxSize] or the font does not have it.
			 */
			[[nodiscard]]
			bool
			select (uint32_t size) noexcept
			{
				if ( size == 0 || size > MaxSize )
				{
					return false;
				}

				if ( size == m_size )
				{
					return true;
				}

				FT_Size_RequestRec request{};
				request.type = FT_SIZE_REQUEST_TYPE_REAL_DIM;
				request.width = static_cast< FT_Long >(size) * 64;
				request.height = static_cast< FT_Long >(size) * 64;

				/* NOTE: A refused request may leave the face at any size: none is selected then. */
				m_size = FT_Request_Size(m_face.get(), &request) == 0 ? size : 0;

				return m_size != 0;
			}

		private:

			/* NOTE: The order matters: the face reads the file and is destroyed BEFORE it, and BEFORE the library that
			 * created it. */
			std::vector< FT_Byte > m_fileData;
			FreeTypeLibrary m_library;
			FreeTypeFace m_face;
			uint32_t m_size{0};
	};

	namespace
	{
		/**
		 * @brief Renders a character of a face.
		 * @pre A size is selected (Handles::select()).
		 * @param handles A reference to the objects of the face, whose lock the caller holds.
		 * @param glyphIndex The index of the character.
		 * @param character The character to fill.
		 * @return std::string_view Why it failed, empty for a success.
		 */
		[[nodiscard]]
		std::string_view
		renderCharacter (const TrueTypeFace::Handles & handles, uint32_t glyphIndex, TrueTypeFace::RenderedCharacter & character) noexcept
		{
			if ( FT_Load_Glyph(handles.face(), glyphIndex, FT_LOAD_RENDER) != 0 )
			{
				return "failed to render";
			}

			const auto * slot = handles.face()->glyph;
			const auto & bitmap = slot->bitmap;
			const auto hasInk = bitmap.width > 0 && bitmap.rows > 0;

			if ( hasInk && bitmap.pixel_mode != FT_PIXEL_MODE_GRAY && bitmap.pixel_mode != FT_PIXEL_MODE_MONO )
			{
				return "has an unhandled pixel mode";
			}

			const auto advance = std::max< int64_t >(toPixels(slot->advance.x), 0);
			const auto bound = static_cast< int64_t >(handles.size()) * TrueTypeFace::MaxWidthFactor;

			/* NOTE: Every side is bounded: the place and the size come from the file. */
			if ( advance > bound || std::cmp_greater(bitmap.width, bound) || std::cmp_greater(bitmap.rows, bound) || std::cmp_greater(slot->bitmap_left, bound) || std::cmp_less(slot->bitmap_left, -bound) || std::cmp_greater(slot->bitmap_top, bound) || std::cmp_less(slot->bitmap_top, -bound) )
			{
				return "is larger than any character may be";
			}

			character.advance = static_cast< uint32_t >(advance);

			if ( !hasInk )
			{
				return {};
			}

			character.width = bitmap.width;
			character.height = bitmap.rows;
			character.left = slot->bitmap_left;
			character.top = slot->bitmap_top;
			character.coverage = bitmapCoverage(bitmap);

			return {};
		}
	}

	TrueTypeFace::TrueTypeFace (std::unique_ptr< Handles > handles) noexcept
		: m_handles{std::move(handles)},
		m_fileBytes{m_handles->fileBytes()},
		m_hasKerning{FT_HAS_KERNING(m_handles->face())}
	{

	}

	TrueTypeFace::~TrueTypeFace () = default;

	std::shared_ptr< TrueTypeFace >
	TrueTypeFace::open (const std::filesystem::path & filepath) noexcept
	{
		const auto refuse = [&filepath] (std::string_view reason) {
			Logging::error(Tag, (std::stringstream{} << "TrueTypeFace::open(), the font file " << IO::toU8String(filepath) << ' ' << reason << " !").str());

			return std::shared_ptr< TrueTypeFace >{};
		};

		/* NOTE: The file is read through IO (UTF-8 paths on every platform) and handed to FreeType from memory. */
		std::vector< FT_Byte > fileData;

		if ( !IO::fileGetContents(filepath, fileData) || fileData.empty() || std::cmp_greater(fileData.size(), std::numeric_limits< FT_Long >::max()) )
		{
			return refuse("cannot be read");
		}

		FT_Library rawLibrary = nullptr;

		if ( FT_Init_FreeType(&rawLibrary) != 0 )
		{
			return refuse("cannot be opened, FreeType 2 did not start");
		}

		FreeTypeLibrary library{rawLibrary};
		FT_Face rawFace = nullptr;

		/* Face index 0 (always available). */
		if ( FT_New_Memory_Face(library.get(), fileData.data(), static_cast< FT_Long >(fileData.size()), 0, &rawFace) != 0 )
		{
			return refuse("is not a usable font");
		}

		FreeTypeFace face{rawFace};

		if ( FT_IS_SFNT(face.get()) && !sfntTablesInsideFile(fileData) )
		{
			return refuse("is truncated (a table ends past the end of the file)");
		}

		/* NOTE: Moving the vector keeps its storage: the face goes on reading the same bytes. */
		return std::make_shared< TrueTypeFace >(std::make_unique< Handles >(std::move(fileData), std::move(library), std::move(face)));
	}

	uint32_t
	TrueTypeFace::glyphIndex (char32_t codePoint) const noexcept
	{
		const MutexLock lock{m_access};

		return FT_Get_Char_Index(m_handles->face(), static_cast< FT_ULong >(codePoint));
	}

	std::optional< uint32_t >
	TrueTypeFace::baseline (uint32_t size) const noexcept
	{
		const MutexLock lock{m_access};

		if ( !m_handles->select(size) )
		{
			return std::nullopt;
		}

		/* The scaled ascender (26.6, rounded up). */
		const auto ascender = static_cast< int64_t >(m_handles->face()->size->metrics.ascender);

		return static_cast< uint32_t >(std::clamp< int64_t >((ascender + 63) / 64, 0, size));
	}

	std::optional< TrueTypeFace::RenderedCharacter >
	TrueTypeFace::render (uint32_t glyphIndex, uint32_t size) const noexcept
	{
		RenderedCharacter character;
		std::string_view failure;

		{
			const MutexLock lock{m_access};

			failure = m_handles->select(size) ? renderCharacter(*m_handles, glyphIndex, character) : "is not available: the font does not have this size";
		}

		/* NOTE: Traced once the lock is released: the trace may call anything. */
		if ( !failure.empty() )
		{
			Logging::error(Tag, (std::stringstream{} << "TrueTypeFace::render(), the glyph " << glyphIndex << " at the size " << size << ' ' << failure << " !").str());

			return std::nullopt;
		}

		return character;
	}

	int32_t
	TrueTypeFace::kerning (uint32_t leftIndex, uint32_t rightIndex, uint32_t size) const noexcept
	{
		if ( !m_hasKerning || leftIndex == 0 || rightIndex == 0 )
		{
			return 0;
		}

		const MutexLock lock{m_access};

		FT_Vector delta{};

		if ( !m_handles->select(size) || FT_Get_Kerning(m_handles->face(), leftIndex, rightIndex, FT_KERNING_DEFAULT, &delta) != 0 )
		{
			return 0;
		}

		/* Bounded by the widest character (a hostile table). */
		const auto bound = static_cast< int64_t >(size) * MaxWidthFactor;

		return static_cast< int32_t >(std::clamp(toPixels(delta.x), -bound, bound));
	}
}
