/*
 * src/IO/CacheDirectory.hpp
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
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <stop_token>
#include <string_view>

namespace EmEn::Base::IO
{
	/**
	 * @brief The name of the stamp file ensureCacheSchema() keeps in a cache directory. It holds the schema the entries
	 * were written for; pruneCacheDirectories() never counts nor removes it.
	 */
	inline constexpr std::string_view CacheSchemaFilename{".cache-schema"};

	/**
	 * @brief What ensureCacheSchema() did.
	 */
	enum class CacheSchemaStatus : uint8_t
	{
		Kept,    /* The stamp named this schema: nothing was touched. */
		Cleared, /* The stamp was absent or named another schema: every entry was removed and the stamp written. */
		Failed   /* The directory could not be created, read or cleared, or the stamp could not be written (logged). */
	};

	/**
	 * @brief Returns the textual name of a cache schema status.
	 * @param status The status.
	 * @return const char *
	 */
	[[nodiscard]]
	constexpr
	const char *
	to_cstring (CacheSchemaStatus status) noexcept
	{
		switch ( status )
		{
			case CacheSchemaStatus::Kept : return "Kept";
			case CacheSchemaStatus::Cleared : return "Cleared";
			case CacheSchemaStatus::Failed : return "Failed";
		}

		return "Unknown";
	}

	/**
	 * @brief Makes sure a cache directory only holds entries written for one schema (owner decision 2026-12-19, engine
	 * item renderer-cache-pruning: a version stamp per cache directory).
	 * @details The directory is created when missing. Its stamp file (CacheSchemaFilename) holds the schema its entries
	 * were written for: when the stamp is absent or names another schema, every entry of the directory is removed (the
	 * files, the sub-directories with their content, the symbolic links themselves — never what they point to), then the
	 * stamp is written. A cache whose keys or file layout change gives a new schema string: its old entries, which
	 * nothing would ever read again, are freed at once instead of waiting for their age.
	 * @note The stamp is written only after a complete clear: a clear that failed is retried at the next call.
	 * @note Two processes of different schemas sharing a directory clear each other's entries at every call: the
	 * schema belongs to the program, a directory serves one program version at a time.
	 * @param directory The cache directory.
	 * @param schema The schema the caller writes, e.g. "texture-cache key 2 layout 4". @pre not empty, one line.
	 * @return CacheSchemaStatus
	 */
	[[nodiscard]]
	CacheSchemaStatus ensureCacheSchema (const std::filesystem::path & directory, std::string_view schema) noexcept;

	/**
	 * @brief Marks a cache entry as used now: its modification time becomes the current time.
	 * @details pruneCacheDirectories() removes the entries in their least recently used order, and the ones unused for
	 * too long, by this time: a cache calls it on every entry it served. The modification time, not the access time,
	 * which most systems update lazily or never (Linux relatime / noatime, Windows by default).
	 * @note Any thread. A file another process removed meanwhile is not an error: false, nothing logged.
	 * @param filepath The entry.
	 * @return bool True when the time was set.
	 */
	bool touchCacheEntry (const std::filesystem::path & filepath) noexcept;

	/**
	 * @brief The limits pruneCacheDirectories() enforces. A zero means "no limit" for that rule.
	 */
	struct CachePrunePolicy final
	{
		/** @brief The total size every directory together may keep, in bytes. */
		uint64_t maxTotalBytes{0};
		/** @brief An entry unused for longer than this is removed, whatever the total. */
		std::chrono::seconds maxUnusedAge{0};
	};

	/**
	 * @brief What pruneCacheDirectories() found and did.
	 */
	struct CachePruneReport final
	{
		/** @brief The entries found (regular files, the stamp files excluded). */
		uint64_t scannedFiles{0};
		/** @brief Their total size, in bytes. */
		uint64_t scannedBytes{0};
		/** @brief The entries removed because they were unused for longer than the policy's age. */
		uint64_t removedForAge{0};
		/** @brief The entries removed to bring the total under the policy's size, least recently used first. */
		uint64_t removedForSize{0};
		/** @brief The bytes removed by both rules. */
		uint64_t removedBytes{0};
		/** @brief The entries that could not be removed (logged). */
		uint64_t failedRemovals{0};
		/** @brief The entries left alone because they were used while the pruning ran. */
		uint64_t skippedInUse{0};
		/** @brief False when the stop was requested, a directory could not be walked, or the walk hit its entry cap. */
		bool completed{false};
	};

	/**
	 * @brief The most entries pruneCacheDirectories() collects in one call: past it the walk stops (completed false).
	 * It bounds the memory of one call; a renderer cache holds a few tens of thousands.
	 */
	inline constexpr size_t MaxPrunedCacheEntries{1000000};

	/**
	 * @brief Prunes cache directories together, as one cache (owner decision 2026-12-19, engine item
	 * renderer-cache-pruning: one budget, least recently used first, plus an age).
	 * @details Every directory is walked recursively; its regular files are the entries (the stamp files of
	 * ensureCacheSchema(), symbolic links and anything else are neither counted nor removed). Then:
	 * 1. every entry whose modification time is older than `now - policy.maxUnusedAge` is removed;
	 * 2. while the total of what is left exceeds `policy.maxTotalBytes`, the least recently used entry is removed, over
	 *    every directory together.
	 * Before removing an entry its modification time is read again: an entry used since the walk (touchCacheEntry() by
	 * this or another process) is left alone. A missing directory is an empty one.
	 * @note Cooperating processes sharing the directories should not prune at the same time (one would remove what the
	 * other is counting): the caller serializes them, e.g. with an IO::FileLock beside the directories.
	 * @note Blocking, and as long as the walk: run it on a thread of its owner. The stop token is checked at every entry.
	 * @param directories The cache directories.
	 * @param policy The limits.
	 * @param now The current time of the file clock (a parameter, for the tests).
	 * @param stopToken The stop token of the calling thread.
	 * @return CachePruneReport
	 */
	[[nodiscard]]
	CachePruneReport pruneCacheDirectories (std::span< const std::filesystem::path > directories, const CachePrunePolicy & policy, std::filesystem::file_time_type now, const std::stop_token & stopToken) noexcept;
}
