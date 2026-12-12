/*
 * src/Network/SecureRandom.hpp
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
#include <span>
#include <string>

namespace EmEn::Base::Network
{
	/**
	 * @brief Fills a buffer with bytes from a cryptographically secure generator.
	 * @note LibreSSL's `RAND_bytes()`, seeded by the system (getrandom / getentropy / BCryptGenRandom): the same call on
	 * every platform. Never `Randomizer` or `std::random_device` for a secret: neither promises a secure source.
	 * @note Thread-safe.
	 * @param bytes The buffer to fill.
	 * @return bool False (and logged) when the generator failed: the buffer content is then unspecified, never use it.
	 */
	[[nodiscard]]
	bool fillSecureRandom (std::span< uint8_t > bytes) noexcept;

	/**
	 * @brief Returns a secret made of secure random bytes, written in lowercase hexadecimal.
	 * @note For a bearer token, a session key: 32 bytes (the default) give 64 characters and 256 bits.
	 * @note Thread-safe.
	 * @param byteCount The number of random bytes, between 1 and MaxSecureRandomBytes.
	 * @return std::string Twice @p byteCount characters, or an empty string (logged) when the generator failed or the
	 * count is out of range.
	 */
	[[nodiscard]]
	std::string secureRandomHex (size_t byteCount = 32) noexcept;

	/** @brief The largest count secureRandomHex() accepts. */
	inline constexpr size_t MaxSecureRandomBytes{4096};
}
