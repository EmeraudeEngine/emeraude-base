/*
 * src/PixelFactory/GlyphCache.hpp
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
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>

/* Local inclusions. */
#include "FlatHashMap.hpp"
#include "Glyph.hpp"
#include "Mutex.hpp"
#include "Pixmap.hpp"
#include "ThreadSafety.hpp"
#include "TrueTypeFace.hpp"
#include "Types.hpp"

namespace EmEn::Base::PixelFactory
{
	/**
	 * @brief Converts a coverage (0 to 255) to a pixmap element.
	 * @tparam precision_t The pixmap element type.
	 * @param coverage The coverage.
	 * @return precision_t
	 */
	template< typename precision_t >
	[[nodiscard]]
	constexpr
	precision_t
	coverageToElement (uint8_t coverage) noexcept
	{
		if constexpr ( std::is_floating_point_v< precision_t > )
		{
			return static_cast< precision_t >(coverage) / static_cast< precision_t >(255);
		}
		else
		{
			return static_cast< precision_t >((static_cast< uint64_t >(coverage) * static_cast< uint64_t >(std::numeric_limits< precision_t >::max())) / 255U);
		}
	}

	/**
	 * @brief The characters of a font file rendered on demand, each one kept for the next time it is drawn.
	 * @note ANY THREAD. The memory is bounded (MaxBytes): past it the cache starts again empty, as Unreal Engine's Slate
	 * flushes its font atlases. A glyph already given stays valid: it shares its pixels.
	 * @tparam precision_t The type of number for pixmap precision. Default uint8_t.
	 */
	template< typename precision_t = uint8_t >
	requires (std::is_arithmetic_v< precision_t >)
	class GlyphCache final
	{
		public:

			/** @brief The memory the kept characters may take: about 11 000 ideographs of 16 pixels. */
			static constexpr size_t MaxBytes{size_t{4} * 1024 * 1024};

			/**
			 * @brief Constructs the cache of a font.
			 * @param face The open font, never null.
			 */
			explicit
			GlyphCache (std::shared_ptr< const TrueTypeFace > face) noexcept
				: m_face{std::move(face)}
			{

			}

			/**
			 * @brief Returns the open font.
			 * @return const TrueTypeFace &
			 */
			[[nodiscard]]
			const TrueTypeFace &
			face () const noexcept
			{
				return *m_face;
			}

			/**
			 * @brief Returns a character at a size, rendered now if it was not kept.
			 * @param codePoint The character.
			 * @param size The size, the height of a line in pixels.
			 * @return std::optional< Glyph< precision_t > > Nothing when the font lacks the character, or cannot render it.
			 */
			[[nodiscard]]
			std::optional< Glyph< precision_t > >
			find (char32_t codePoint, uint32_t size) noexcept EMEN_EXCLUDES(m_access)
			{
				const auto key = (static_cast< uint64_t >(size) << 32U) | codePoint;

				{
					const MutexLock lock{m_access};

					if ( const auto * kept = m_glyphs.find(key); kept != nullptr )
					{
						return *kept;
					}
				}

				/* NOTE: Rendered without the lock (the face has its own): two threads that miss the same character render
				 * it twice, and one of the two is kept. */
				auto glyph = this->render({.codePoint = codePoint, .size = size});
				const auto bytes = EntryBytes + (glyph.has_value() && glyph->pixmap() != nullptr ? glyph->pixmap()->template bytes< size_t >() : 0U);

				const MutexLock lock{m_access};

				if ( m_bytes + bytes > MaxBytes )
				{
					m_glyphs = Glyphs{};
					m_bytes = 0;
				}

				if ( m_glyphs.tryEmplace(key, glyph).second )
				{
					m_bytes += bytes;
				}

				return glyph;
			}

			/**
			 * @brief Returns the memory the font file and the kept characters take.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			bytes () const noexcept EMEN_EXCLUDES(m_access)
			{
				const MutexLock lock{m_access};

				return m_face->bytes() + m_bytes;
			}

		private:

			using Glyphs = FlatHashMap< uint64_t, std::optional< Glyph< precision_t > > >;

			/** @brief What a kept character costs beside its pixels: two slots of the map (at most half full), the shared
			 * pixmap. A missing one is kept too, so that it is searched once. */
			static constexpr size_t EntryBytes{(size_t{2} * (sizeof(uint64_t) + sizeof(std::optional< Glyph< precision_t > >) + sizeof(size_t))) + sizeof(Pixmap< precision_t >) + 32U};

			/** @brief A character at a size. */
			struct Request final
			{
				char32_t codePoint{0};
				uint32_t size{0};
			};

			/**
			 * @brief Renders a character.
			 * @param request The character and its size.
			 * @return std::optional< Glyph< precision_t > >
			 */
			[[nodiscard]]
			std::optional< Glyph< precision_t > >
			render (const Request & request) const noexcept
			{
				const auto glyphIndex = m_face->glyphIndex(request.codePoint);

				if ( glyphIndex == 0 )
				{
					return std::nullopt;
				}

				const auto character = m_face->render(glyphIndex, request.size);

				if ( !character.has_value() )
				{
					return std::nullopt;
				}

				if ( character->coverage.empty() )
				{
					return Glyph< precision_t >{character->advance};
				}

				auto pixmap = std::make_shared< Pixmap< precision_t > >(character->width, character->height, ChannelMode::Grayscale);

				std::ranges::transform(character->coverage, pixmap->data().begin(), coverageToElement< precision_t >);

				return Glyph< precision_t >{std::move(pixmap), {.left = character->left, .top = character->top, .advance = character->advance}};
			}

			/* NOTE: Never changed after the construction: read without the lock. */
			std::shared_ptr< const TrueTypeFace > m_face;
			mutable Mutex m_access;
			Glyphs m_glyphs EMEN_GUARDED_BY(m_access);
			size_t m_bytes EMEN_GUARDED_BY(m_access){0};
	};
}
