/*
 * src/Network/SecureRandom.cpp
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

#include "SecureRandom.hpp"

/* STL inclusions. */
#include <algorithm>
#include <climits>
#include <cstdint>
#include <string_view>
#include <vector>

/* Third-party inclusions. */
#include <openssl/rand.h>

/* Local inclusions. */
#include "Logging/Logging.hpp"

namespace EmEn::Base::Network
{
	bool
	fillSecureRandom (std::span< uint8_t > bytes) noexcept
	{
		/* NOTE: RAND_bytes() takes an int: a larger buffer is filled in slices. */
		constexpr size_t MaxSlice{static_cast< size_t >(INT_MAX)};

		while ( !bytes.empty() )
		{
			const auto slice = std::min(bytes.size(), MaxSlice);

			if ( RAND_bytes(bytes.data(), static_cast< int >(slice)) != 1 ) [[unlikely]]
			{
				Logging::error("SecureRandom", "the secure random generator failed (RAND_bytes): no secret can be made.");

				return false;
			}

			bytes = bytes.subspan(slice);
		}

		return true;
	}

	std::string
	secureRandomHex (size_t byteCount) noexcept
	{
		if ( byteCount == 0 || byteCount > MaxSecureRandomBytes ) [[unlikely]]
		{
			Logging::error("SecureRandom", "secureRandomHex(): " + std::to_string(byteCount) + " bytes asked, between 1 and " + std::to_string(MaxSecureRandomBytes) + " accepted.");

			return {};
		}

		std::vector< uint8_t > bytes(byteCount);

		if ( !fillSecureRandom(bytes) ) [[unlikely]]
		{
			return {};
		}

		constexpr std::string_view Digits{"0123456789abcdef"};

		std::string text;
		text.reserve(byteCount * 2);

		for ( const auto byte : bytes )
		{
			const auto value = static_cast< unsigned >(byte);

			text.push_back(Digits[value >> 4U]);
			text.push_back(Digits[value & 0x0FU]);
		}

		return text;
	}
}
