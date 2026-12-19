/*
 * src/Hash/FNV1a.hpp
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
#include <string_view>

namespace EmEn::Base::Hash
{
	/**
	 * @brief Hashes a string using the FNV-1a algorithm (64-bit).
	 * @note Every character is hashed as an unsigned octet, as the reference algorithm does. A plain char is signed on
	 * x86-64 and Apple arm64 but UNSIGNED on Linux arm64 (AAPCS64): converted directly, a byte >= 0x80 was sign-extended
	 * on the former only, so a non-ASCII string or binary data hashed differently across architectures (found on Linux
	 * arm64, 2026-12-19; docs/subsystems/source-tree/02-base-specific-rules.md § Hash).
	 * @param string A string view.
	 * @return std::size_t
	 */
	[[nodiscard]]
	constexpr
	std::size_t
	FNV1a (const std::string_view string) noexcept
	{
		constexpr std::size_t OffsetBasis{14695981039346656037ULL};
		constexpr std::size_t Prime{1099511628211ULL};

		std::size_t value = OffsetBasis;

		for ( const char character : string )
		{
			value = (value ^ static_cast< std::size_t >(static_cast< unsigned char >(character))) * Prime;
		}

		return value;
	}
}

constexpr
std::size_t
operator""_hash (const char * string, std::size_t)
{
	return EmEn::Base::Hash::FNV1a(string);
}
