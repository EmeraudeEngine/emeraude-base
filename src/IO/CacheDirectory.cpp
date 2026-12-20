/*
 * src/IO/CacheDirectory.cpp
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

#include "CacheDirectory.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <compare>
#include <fstream>
#include <ratio>
#include <string>
#include <system_error>
#include <vector>

/* Local inclusions. */
#include "IO.hpp"
#include "Logging/Logging.hpp"

namespace EmEn::Base::IO
{
	namespace
	{
		constexpr auto LogTag{"IO"};

		/** @brief The longest stamp read back: a schema is one short line; a bigger file is not a stamp. */
		constexpr size_t MaxSchemaStampBytes{256};

		/**
		 * @brief An age above this (about 100 years) is no limit: the subtraction from the file clock's present stays far
		 * from its range on every standard library (libstdc++ counts nanoseconds from 2174).
		 */
		constexpr std::chrono::seconds MaxCacheUnusedAge{std::chrono::hours{24} * 36500};

		/**
		 * @brief Reads the schema a stamp file names: its first line, without its line ending.
		 * @param stampPath The stamp file.
		 * @return std::string Empty when the stamp is absent, unreadable or too long to be one.
		 */
		[[nodiscard]]
		std::string
		readSchemaStamp (const std::filesystem::path & stampPath) noexcept
		{
			if ( !isReadableRegularFile(stampPath) )
			{
				return {};
			}

			std::ifstream file;

			if ( !openInputFile(stampPath, file) )
			{
				return {};
			}

			std::array< char, MaxSchemaStampBytes + 1 > buffer{};

			file.read(buffer.data(), static_cast< std::streamsize >(buffer.size()));

			const auto length = static_cast< size_t >(file.gcount());

			if ( length == 0 || length > MaxSchemaStampBytes )
			{
				return {};
			}

			std::string content{buffer.data(), length};

			if ( const auto end = content.find_first_of("\r\n"); end != std::string::npos )
			{
				content.resize(end);
			}

			return content;
		}

		/**
		 * @brief Removes one entry of a cache directory without following a symbolic link: a file, a link itself, or a
		 * directory with its whole content.
		 * @param path The entry.
		 * @return bool True when the entry is gone (an entry already gone included).
		 */
		[[nodiscard]]
		bool
		removeCacheEntry (const std::filesystem::path & path) noexcept
		{
			std::error_code error;

			const auto status = std::filesystem::symlink_status(systemPath(path), error);

			if ( error )
			{
				return error == std::errc::no_such_file_or_directory;
			}

			if ( std::filesystem::is_directory(status) )
			{
				static_cast< void >(std::filesystem::remove_all(systemTreePath(path), error));
			}
			else
			{
				static_cast< void >(std::filesystem::remove(systemPath(path), error));
			}

			if ( error && error != std::errc::no_such_file_or_directory )
			{
				Logging::error(LogTag, "IO::ensureCacheSchema(), unable to remove " + toU8String(path) + " (" + std::to_string(error.value()) + ": " + systemErrorText(error) + ")");

				return false;
			}

			return true;
		}

		/** @brief A cache entry seen by the walk of pruneCacheDirectories(). */
		struct PrunedEntry final
		{
			std::filesystem::path path;
			std::filesystem::file_time_type time;
			uint64_t bytes{0};
			bool gone{false};
		};

		/** @brief What became of an entry pruneCacheDirectories() tried to remove. */
		enum class RemovalOutcome : uint8_t
		{
			Removed, /* Removed by this call. */
			Gone,    /* Already removed by someone else. */
			InUse,   /* Used since the walk: left alone. */
			Failed   /* The system refused (logged). */
		};

		/**
		 * @brief Removes an entry unless it was used since the walk saw it.
		 * @param entry The entry.
		 * @return RemovalOutcome
		 */
		[[nodiscard]]
		RemovalOutcome
		removeUnlessUsed (const PrunedEntry & entry) noexcept
		{
			const auto path = systemPath(entry.path);

			std::error_code error;

			const auto time = std::filesystem::last_write_time(path, error);

			if ( error )
			{
				return error == std::errc::no_such_file_or_directory ? RemovalOutcome::Gone : RemovalOutcome::Failed;
			}

			if ( time != entry.time )
			{
				return RemovalOutcome::InUse;
			}

			static_cast< void >(std::filesystem::remove(path, error));

			if ( error )
			{
				if ( error == std::errc::no_such_file_or_directory )
				{
					return RemovalOutcome::Gone;
				}

				Logging::error(LogTag, "IO::pruneCacheDirectories(), unable to remove " + toU8String(entry.path) + " (" + std::to_string(error.value()) + ": " + systemErrorText(error) + ")");

				return RemovalOutcome::Failed;
			}

			return RemovalOutcome::Removed;
		}

		/**
		 * @brief Counts what one removal attempt did into the report.
		 * @param outcome The attempt's outcome.
		 * @param entry The entry, marked gone when it is.
		 * @param report The report.
		 * @param counter The rule's counter (age or size).
		 * @return bool True when the entry no longer takes space.
		 */
		bool
		account (RemovalOutcome outcome, PrunedEntry & entry, CachePruneReport & report, uint64_t & counter) noexcept
		{
			switch ( outcome )
			{
				case RemovalOutcome::Removed :
					++counter;
					report.removedBytes += entry.bytes;
					entry.gone = true;
					return true;

				case RemovalOutcome::Gone :
					entry.gone = true;
					return true;

				case RemovalOutcome::InUse :
					++report.skippedInUse;
					return false;

				case RemovalOutcome::Failed :
					++report.failedRemovals;
					return false;
			}

			return false;
		}

		/** @brief How the walk of one directory by pruneCacheDirectories() ended. */
		enum class WalkOutcome : uint8_t
		{
			Complete,   /* Every entry seen. */
			Incomplete, /* The directory could not be walked, or the entry cap was hit. */
			Stopped     /* The stop was requested. */
		};

		/**
		 * @brief Returns whether a directory entry is an entry of a cache: a regular file, not a symbolic link (never
		 * followed, never removed), not a schema stamp.
		 * @param entry The directory entry.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isCacheEntry (const std::filesystem::directory_entry & entry) noexcept
		{
			std::error_code error;

			if ( entry.is_symlink(error) || error )
			{
				return false;
			}

			if ( !entry.is_regular_file(error) || error )
			{
				return false;
			}

			return entry.path().filename() != std::filesystem::path{CacheSchemaFilename};
		}

		/**
		 * @brief Collects the entries of one cache directory, recursively, with their size and time.
		 * @param directory The directory (it exists).
		 * @param entries The list, appended to (at most MaxPrunedCacheEntries in all).
		 * @param report The report: scannedFiles and scannedBytes are counted.
		 * @param stopToken Checked at every entry.
		 * @return WalkOutcome
		 */
		[[nodiscard]]
		WalkOutcome
		collectCacheEntries (const std::filesystem::path & directory, std::vector< PrunedEntry > & entries, CachePruneReport & report, const std::stop_token & stopToken) noexcept
		{
			bool stopped = false;
			bool capped = false;

			const auto walked = forEachDirectoryEntry(directory, true, [&entries, &report, &stopToken, &stopped, &capped] (const std::filesystem::directory_entry & entry) {
				if ( stopToken.stop_requested() )
				{
					stopped = true;

					return false;
				}

				if ( entries.size() >= MaxPrunedCacheEntries )
				{
					capped = true;

					return false;
				}

				if ( !isCacheEntry(entry) )
				{
					return true;
				}

				std::error_code error;

				const auto bytes = entry.file_size(error);

				if ( error )
				{
					return true;
				}

				const auto time = entry.last_write_time(error);

				if ( error )
				{
					return true;
				}

				entries.push_back({entry.path(), time, static_cast< uint64_t >(bytes), false});

				++report.scannedFiles;
				report.scannedBytes += static_cast< uint64_t >(bytes);

				return true;
			});

			if ( stopped )
			{
				return WalkOutcome::Stopped;
			}

			return walked && !capped ? WalkOutcome::Complete : WalkOutcome::Incomplete;
		}

		/**
		 * @brief The age rule: removes every entry unused for longer than the policy allows, whatever the total.
		 * @param entries The entries (the removed ones marked gone).
		 * @param policy The limits (an age of zero, or above MaxCacheUnusedAge, is no limit).
		 * @param now The present of the file clock.
		 * @param report The report.
		 * @param stopToken Checked before each removal.
		 * @return bool False when the stop was requested.
		 */
		[[nodiscard]]
		bool
		pruneByAge (std::vector< PrunedEntry > & entries, const CachePrunePolicy & policy, std::filesystem::file_time_type now, CachePruneReport & report, const std::stop_token & stopToken) noexcept
		{
			if ( policy.maxUnusedAge <= std::chrono::seconds::zero() || policy.maxUnusedAge > MaxCacheUnusedAge )
			{
				return true;
			}

			const auto oldest = now - policy.maxUnusedAge;

			for ( auto & entry : entries )
			{
				if ( stopToken.stop_requested() )
				{
					return false;
				}

				if ( entry.time < oldest )
				{
					static_cast< void >(account(removeUnlessUsed(entry), entry, report, report.removedForAge));
				}
			}

			return true;
		}

		/**
		 * @brief The size rule: removes the least recently used entries, over every directory together, until the total
		 * of what is left fits the policy.
		 * @pre The walk was complete.
		 * @param entries The entries (the removed ones marked gone).
		 * @param policy The limits (a size of zero is no limit).
		 * @param report The report.
		 * @param stopToken Checked before each removal.
		 * @return bool False when the stop was requested.
		 */
		[[nodiscard]]
		bool
		pruneBySize (std::vector< PrunedEntry > & entries, const CachePrunePolicy & policy, CachePruneReport & report, const std::stop_token & stopToken) noexcept
		{
			if ( policy.maxTotalBytes == 0 )
			{
				return true;
			}

			uint64_t total = 0;
			std::vector< PrunedEntry * > candidates;
			candidates.reserve(entries.size());

			for ( auto & entry : entries )
			{
				if ( !entry.gone )
				{
					total += entry.bytes;
					candidates.push_back(&entry);
				}
			}

			/* Least recently used first; the path breaks a tie, so that two runs over the same files agree. */
			std::ranges::sort(candidates, [] (const PrunedEntry * left, const PrunedEntry * right) {
				return left->time != right->time ? left->time < right->time : left->path < right->path;
			});

			for ( auto * entry : candidates )
			{
				if ( total <= policy.maxTotalBytes )
				{
					break;
				}

				if ( stopToken.stop_requested() )
				{
					return false;
				}

				if ( account(removeUnlessUsed(*entry), *entry, report, report.removedForSize) )
				{
					total -= entry->bytes;
				}
			}

			return true;
		}
	}

	CacheSchemaStatus
	ensureCacheSchema (const std::filesystem::path & directory, std::string_view schema) noexcept
	{
		if ( directory.empty() || schema.empty() || schema.size() > MaxSchemaStampBytes || schema.find_first_of("\r\n") != std::string_view::npos )
		{
			Logging::error(LogTag, "IO::ensureCacheSchema(), an empty directory, or a schema that is not one short line, is refused.");

			return CacheSchemaStatus::Failed;
		}

		if ( !createDirectory(directory) )
		{
			return CacheSchemaStatus::Failed;
		}

		const auto stampPath = directory / std::filesystem::path{CacheSchemaFilename};

		if ( readSchemaStamp(stampPath) == schema )
		{
			return CacheSchemaStatus::Kept;
		}

		/* NOTE: Collected first, removed after the walk: a directory changed while it is iterated may skip or repeat. */
		std::vector< std::filesystem::path > entries;
		bool capped = false;

		const auto walked = forEachDirectoryEntry(directory, false, [&entries, &capped] (const std::filesystem::directory_entry & entry) {
			if ( entries.size() >= MaxPrunedCacheEntries )
			{
				capped = true;

				return false;
			}

			if ( entry.path().filename() != std::filesystem::path{CacheSchemaFilename} )
			{
				entries.emplace_back(entry.path());
			}

			return true;
		});

		if ( !walked || capped )
		{
			Logging::error(LogTag, "IO::ensureCacheSchema(), unable to list every entry of " + toU8String(directory) + ": the cache is not cleared.");

			return CacheSchemaStatus::Failed;
		}

		bool cleared = true;

		for ( const auto & entry : entries )
		{
			cleared = removeCacheEntry(entry) && cleared;
		}

		if ( !cleared )
		{
			return CacheSchemaStatus::Failed;
		}

		std::string stamp{schema};
		stamp += '\n';

		if ( !filePutContents(stampPath, stamp) )
		{
			return CacheSchemaStatus::Failed;
		}

		return CacheSchemaStatus::Cleared;
	}

	bool
	touchCacheEntry (const std::filesystem::path & filepath) noexcept
	{
		if ( filepath.empty() )
		{
			return false;
		}

		std::error_code error;

		std::filesystem::last_write_time(systemPath(filepath), std::filesystem::file_time_type::clock::now(), error);

		return !error;
	}

	CachePruneReport
	pruneCacheDirectories (std::span< const std::filesystem::path > directories, const CachePrunePolicy & policy, std::filesystem::file_time_type now, const std::stop_token & stopToken) noexcept
	{
		CachePruneReport report;
		std::vector< PrunedEntry > entries;
		bool complete = true;

		for ( const auto & directory : directories )
		{
			if ( stopToken.stop_requested() )
			{
				return report;
			}

			if ( directory.empty() || !directoryExists(directory) )
			{
				continue;
			}

			switch ( collectCacheEntries(directory, entries, report, stopToken) )
			{
				case WalkOutcome::Complete :
					break;

				case WalkOutcome::Incomplete :
					complete = false;
					break;

				case WalkOutcome::Stopped :
					return report;
			}
		}

		/* 1. The age: whatever the total, an entry unused for longer than the policy allows goes. */
		if ( !pruneByAge(entries, policy, now, report, stopToken) )
		{
			return report;
		}

		/* 2. The size: only on a complete picture (an unknown total cannot be brought under a budget). */
		if ( complete && !pruneBySize(entries, policy, report, stopToken) )
		{
			return report;
		}

		report.completed = complete;

		return report;
	}
}
