/*
 * src/Testing/test_IOCacheDirectory.cpp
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

/* STL inclusions. */
#include <array>
#include <chrono>
#include <compare>
#include <cstddef>
#include <filesystem>
#include <ratio>
#include <span>
#include <stop_token>
#include <string>
#include <system_error>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "DiagnosticsCapture.hpp"
#include "IO/CacheDirectory.hpp"
#include "IO/IO.hpp"
#include "Logging/Severity.hpp"
#include "TemporaryPath.hpp"

namespace
{
	using namespace EmEn::Base;

	/**
	 * @brief A directory unique to this test process, removed with its content when the test ends.
	 */
	class ScopedDirectory final
	{
		public:

			/**
			 * @brief Builds the path and removes a leftover of an earlier run.
			 * @param leaf The directory name.
			 */
			explicit
			ScopedDirectory (const char * leaf)
				: m_path{Testing::uniqueTemporaryPath(leaf)}
			{
				std::error_code error;
				static_cast< void >(std::filesystem::remove_all(m_path, error));
			}

			/** @brief Removes the directory and its content. */
			~ScopedDirectory ()
			{
				std::error_code error;
				static_cast< void >(std::filesystem::remove_all(m_path, error));
			}

			ScopedDirectory (const ScopedDirectory & copy) = delete;
			ScopedDirectory (ScopedDirectory && copy) = delete;
			ScopedDirectory & operator= (const ScopedDirectory & copy) = delete;
			ScopedDirectory & operator= (ScopedDirectory && copy) = delete;

			/**
			 * @brief Returns the path.
			 * @return const std::filesystem::path &
			 */
			[[nodiscard]]
			const std::filesystem::path &
			path () const noexcept
			{
				return m_path;
			}

		private:

			std::filesystem::path m_path;
	};

	/**
	 * @brief Writes a file of a given size and sets its modification time.
	 * @param path The file.
	 * @param bytes Its size.
	 * @param time Its modification time.
	 * @return bool
	 */
	[[nodiscard]]
	bool
	writeEntry (const std::filesystem::path & path, size_t bytes, std::filesystem::file_time_type time)
	{
		if ( !IO::filePutContents(path, std::string(bytes, 'x')) )
		{
			return false;
		}

		std::error_code error;
		std::filesystem::last_write_time(path, time, error);

		return !error;
	}

	/**
	 * @brief Returns whether a path exists, a dangling symbolic link included.
	 * @param path The path.
	 * @return bool
	 */
	[[nodiscard]]
	bool
	present (const std::filesystem::path & path)
	{
		std::error_code error;

		return std::filesystem::exists(std::filesystem::symlink_status(path, error));
	}

	constexpr std::chrono::hours Day{24};

	/** @brief What ensureCacheSchema() answered to five bad calls, and how many errors they logged. */
	struct SchemaRefusals final
	{
		std::array< IO::CacheSchemaStatus, 5 > statuses{};
		size_t errors{0};
	};

	/**
	 * @brief Calls ensureCacheSchema() with an empty schema, two schemas holding a line break, a schema too long, and an
	 * empty directory, its diagnostics captured.
	 * @param cache The directory (never created by a refusal).
	 * @return SchemaRefusals
	 */
	[[nodiscard]]
	SchemaRefusals
	refuseBadSchemas (const std::filesystem::path & cache)
	{
		const std::string tooLong(257, 's');
		SchemaRefusals refusals;

		const auto diagnostics = Testing::captureDiagnostics([&cache, &tooLong, &refusals] {
			refusals.statuses = {
				IO::ensureCacheSchema(cache, ""),
				IO::ensureCacheSchema(cache, "two\nlines"),
				IO::ensureCacheSchema(cache, "carriage\rreturn"),
				IO::ensureCacheSchema(cache, tooLong),
				IO::ensureCacheSchema({}, "layout 1")
			};
		});

		refusals.errors = diagnostics.count(Severity::Error, "IO");

		return refusals;
	}

	/**
	 * @brief Writes the two targets of the link tests, outside the cache, 400 days old: a file and a directory holding
	 * one file.
	 * @param file The target file.
	 * @param directory The target directory.
	 * @return bool
	 */
	[[nodiscard]]
	bool
	writeLinkTargets (const std::filesystem::path & file, const std::filesystem::path & directory)
	{
		const auto old = std::filesystem::file_time_type::clock::now() - (Day * 400);

		return IO::createDirectory(directory) && writeEntry(file, 50, old) && writeEntry(directory / "deep.bin", 60, old);
	}

	/**
	 * @brief A cache holding two symbolic links, `link.bin` to a file and `linkdir` to a directory, both outside it.
	 * The test is skipped where the system refuses to create a link (Windows without the privilege).
	 */
	class IOCacheDirectoryLinks : public ::testing::Test
	{
		protected:

			void
			SetUp () override
			{
				ASSERT_TRUE(IO::createDirectory(this->cache()));
				ASSERT_TRUE(writeLinkTargets(this->outsideFile(), this->outsideDirectory()));

				std::error_code error;
				std::filesystem::create_symlink(this->outsideFile(), this->cache() / "link.bin", error);

				if ( error )
				{
					GTEST_SKIP() << "No symbolic link here: " << error.message();
				}

				std::filesystem::create_directory_symlink(this->outsideDirectory(), this->cache() / "linkdir", error);
				ASSERT_FALSE(error) << error.message();
			}

			[[nodiscard]]
			std::filesystem::path
			cache () const
			{
				return m_directory.path() / "cache";
			}

			[[nodiscard]]
			std::filesystem::path
			outsideFile () const
			{
				return m_directory.path() / "outside.bin";
			}

			[[nodiscard]]
			std::filesystem::path
			outsideDirectory () const
			{
				return m_directory.path() / "outside";
			}

		private:

			ScopedDirectory m_directory{"emeraude-cache-links"};
	};
}

TEST(IOCacheDirectory, schemaStampCreatesThenKeeps)
{
	const ScopedDirectory directory{"emeraude-cache-schema-create"};
	const auto cache = directory.path() / "cache";

	/* A missing directory is created, its stamp written. */
	EXPECT_EQ(IO::ensureCacheSchema(cache, "layout 1"), IO::CacheSchemaStatus::Cleared);
	EXPECT_TRUE(IO::directoryExists(cache));

	std::string stamp;
	ASSERT_TRUE(IO::fileGetContents(cache / std::filesystem::path{IO::CacheSchemaFilename}, stamp));
	EXPECT_EQ(stamp, "layout 1\n");

	/* The same schema touches nothing. */
	ASSERT_TRUE(writeEntry(cache / "entry.bin", 16, std::filesystem::file_time_type::clock::now()));
	EXPECT_EQ(IO::ensureCacheSchema(cache, "layout 1"), IO::CacheSchemaStatus::Kept);
	EXPECT_TRUE(present(cache / "entry.bin"));
}

TEST(IOCacheDirectory, schemaChangeClearsEveryEntry)
{
	const ScopedDirectory directory{"emeraude-cache-schema-change"};
	const auto cache = directory.path() / "cache";
	const auto outside = directory.path() / "outside.bin";
	const auto now = std::filesystem::file_time_type::clock::now();

	ASSERT_EQ(IO::ensureCacheSchema(cache, "layout 1"), IO::CacheSchemaStatus::Cleared);
	ASSERT_TRUE(writeEntry(cache / "a.bin", 8, now));
	ASSERT_TRUE(IO::createDirectory(cache / "sub" / "deeper"));
	ASSERT_TRUE(writeEntry(cache / "sub" / "deeper" / "b.bin", 8, now));
	ASSERT_TRUE(writeEntry(outside, 8, now));

	EXPECT_EQ(IO::ensureCacheSchema(cache, "layout 2"), IO::CacheSchemaStatus::Cleared);
	EXPECT_FALSE(present(cache / "a.bin"));
	EXPECT_FALSE(present(cache / "sub"));
	EXPECT_TRUE(present(outside));

	std::string stamp;
	ASSERT_TRUE(IO::fileGetContents(cache / std::filesystem::path{IO::CacheSchemaFilename}, stamp));
	EXPECT_EQ(stamp, "layout 2\n");
}

TEST(IOCacheDirectory, schemaRefusesWhatIsNotOneShortLine)
{
	const ScopedDirectory directory{"emeraude-cache-schema-refuse"};
	const auto cache = directory.path() / "cache";
	const auto refusals = refuseBadSchemas(cache);

	EXPECT_EQ(refusals.statuses[0], IO::CacheSchemaStatus::Failed);
	EXPECT_EQ(refusals.statuses[1], IO::CacheSchemaStatus::Failed);
	EXPECT_EQ(refusals.statuses[2], IO::CacheSchemaStatus::Failed);
	EXPECT_EQ(refusals.statuses[3], IO::CacheSchemaStatus::Failed);
	EXPECT_EQ(refusals.statuses[4], IO::CacheSchemaStatus::Failed);
	EXPECT_EQ(refusals.errors, 5U);
	EXPECT_FALSE(present(cache));
}

TEST(IOCacheDirectory, touchMarksTheEntryUsedNow)
{
	const ScopedDirectory directory{"emeraude-cache-touch"};
	const auto entry = directory.path() / "entry.bin";
	const auto old = std::filesystem::file_time_type::clock::now() - (Day * 40);

	ASSERT_TRUE(IO::createDirectory(directory.path()));
	ASSERT_TRUE(writeEntry(entry, 4, old));

	const auto before = std::filesystem::file_time_type::clock::now();

	EXPECT_TRUE(IO::touchCacheEntry(entry));

	std::error_code error;
	const auto time = std::filesystem::last_write_time(entry, error);
	ASSERT_FALSE(error);
	/* NOTE: Compared as a bool, the times printed as nanosecond counts: EXPECT_GE would print the two time points through
	 * libc++'s chrono formatter, whose floating-point std::to_chars needs macOS 13.3 (the deployment target is 13.0); and
	 * libc++'s file_time_type counts in __int128, which a stream cannot print: hence the cast to std::chrono::nanoseconds. */
	EXPECT_TRUE(time + std::chrono::seconds{2} >= before)
		<< "touched at " << std::chrono::duration_cast< std::chrono::nanoseconds >(time.time_since_epoch()).count() << " ns, "
		<< "before " << std::chrono::duration_cast< std::chrono::nanoseconds >(before.time_since_epoch()).count() << " ns";

	/* An entry another process removed is no error worth a log. */
	EXPECT_FALSE(IO::touchCacheEntry(directory.path() / "missing.bin"));
	EXPECT_FALSE(IO::touchCacheEntry({}));
}

TEST(IOCacheDirectory, pruneRemovesWhatIsUnusedForTooLong)
{
	const ScopedDirectory directory{"emeraude-cache-prune-age"};
	const auto cache = directory.path() / "cache";
	const auto now = std::filesystem::file_time_type::clock::now();

	ASSERT_EQ(IO::ensureCacheSchema(cache, "layout 1"), IO::CacheSchemaStatus::Cleared);
	ASSERT_TRUE(writeEntry(cache / "fresh.bin", 10, now - Day));
	ASSERT_TRUE(writeEntry(cache / "old.bin", 20, now - (Day * 31)));
	ASSERT_TRUE(IO::createDirectory(cache / "sub"));
	ASSERT_TRUE(writeEntry(cache / "sub" / "older.bin", 30, now - (Day * 90)));

	const std::array directories{cache};
	const IO::CachePrunePolicy policy{.maxTotalBytes = 0, .maxUnusedAge = std::chrono::duration_cast< std::chrono::seconds >(Day * 30)};
	const auto report = IO::pruneCacheDirectories(directories, policy, now, std::stop_token{});

	EXPECT_TRUE(report.completed);
	EXPECT_EQ(report.scannedFiles, 3U);
	EXPECT_EQ(report.scannedBytes, 60U);
	EXPECT_EQ(report.removedForAge, 2U);
	EXPECT_EQ(report.removedForSize, 0U);
	EXPECT_EQ(report.removedBytes, 50U);
	EXPECT_EQ(report.failedRemovals, 0U);
	EXPECT_TRUE(present(cache / "fresh.bin"));
	EXPECT_FALSE(present(cache / "old.bin"));
	EXPECT_FALSE(present(cache / "sub" / "older.bin"));
	/* The stamp is never an entry. */
	EXPECT_TRUE(present(cache / std::filesystem::path{IO::CacheSchemaFilename}));
}

TEST(IOCacheDirectory, pruneKeepsOneBudgetLeastRecentlyUsedFirst)
{
	const ScopedDirectory directory{"emeraude-cache-prune-size"};
	const auto first = directory.path() / "textures";
	const auto second = directory.path() / "shaders";
	const auto now = std::filesystem::file_time_type::clock::now();

	/* Interleaved ages across the two directories: one budget orders them together. */
	ASSERT_TRUE(IO::createDirectory(first));
	ASSERT_TRUE(IO::createDirectory(second));
	ASSERT_TRUE(writeEntry(first / "t1.bin", 100, now - (Day * 5)));
	ASSERT_TRUE(writeEntry(second / "s1.bin", 100, now - (Day * 4)));
	ASSERT_TRUE(writeEntry(first / "t2.bin", 100, now - (Day * 3)));
	ASSERT_TRUE(writeEntry(second / "s2.bin", 100, now - (Day * 2)));

	const std::array directories{first, second, directory.path() / "missing"};
	const IO::CachePrunePolicy policy{.maxTotalBytes = 250, .maxUnusedAge = std::chrono::seconds{0}};
	const auto report = IO::pruneCacheDirectories(directories, policy, now, std::stop_token{});

	EXPECT_TRUE(report.completed);
	EXPECT_EQ(report.scannedFiles, 4U);
	EXPECT_EQ(report.scannedBytes, 400U);
	EXPECT_EQ(report.removedForAge, 0U);
	EXPECT_EQ(report.removedForSize, 2U);
	EXPECT_EQ(report.removedBytes, 200U);
	EXPECT_FALSE(present(first / "t1.bin"));
	EXPECT_FALSE(present(second / "s1.bin"));
	EXPECT_TRUE(present(first / "t2.bin"));
	EXPECT_TRUE(present(second / "s2.bin"));
}

TEST(IOCacheDirectory, pruneWithoutLimitsOnlyCounts)
{
	const ScopedDirectory directory{"emeraude-cache-prune-none"};
	const auto cache = directory.path() / "cache";
	const auto now = std::filesystem::file_time_type::clock::now();

	ASSERT_TRUE(IO::createDirectory(cache));
	ASSERT_TRUE(writeEntry(cache / "a.bin", 7, now - (Day * 400)));

	const std::array directories{cache};
	const auto report = IO::pruneCacheDirectories(directories, IO::CachePrunePolicy{}, now, std::stop_token{});

	EXPECT_TRUE(report.completed);
	EXPECT_EQ(report.scannedFiles, 1U);
	EXPECT_EQ(report.scannedBytes, 7U);
	EXPECT_EQ(report.removedBytes, 0U);
	EXPECT_TRUE(present(cache / "a.bin"));
}

TEST_F(IOCacheDirectoryLinks, schemaChangeRemovesTheLinksNotTheirTargets)
{
	/* No stamp yet: everything goes, a link removed itself, never what it points to. */
	EXPECT_EQ(IO::ensureCacheSchema(this->cache(), "layout 1"), IO::CacheSchemaStatus::Cleared);
	EXPECT_FALSE(present(this->cache() / "link.bin"));
	EXPECT_FALSE(present(this->cache() / "linkdir"));
	EXPECT_TRUE(present(this->outsideFile()));
	EXPECT_TRUE(present(this->outsideDirectory() / "deep.bin"));
}

TEST_F(IOCacheDirectoryLinks, pruneNeverFollowsNorRemovesASymbolicLink)
{
	const auto now = std::filesystem::file_time_type::clock::now();
	const std::array directories{this->cache()};
	const IO::CachePrunePolicy policy{.maxTotalBytes = 1, .maxUnusedAge = std::chrono::duration_cast< std::chrono::seconds >(Day)};
	const auto report = IO::pruneCacheDirectories(directories, policy, now, std::stop_token{});

	/* The recursive walk enters neither link: the old targets are neither counted nor removed. */
	EXPECT_TRUE(report.completed);
	EXPECT_EQ(report.scannedFiles, 0U);
	EXPECT_TRUE(present(this->cache() / "link.bin"));
	EXPECT_TRUE(present(this->cache() / "linkdir"));
	EXPECT_TRUE(present(this->outsideFile()));
	EXPECT_TRUE(present(this->outsideDirectory() / "deep.bin"));
}

TEST(IOCacheDirectory, pruneStopsAtTheStopRequest)
{
	const ScopedDirectory directory{"emeraude-cache-prune-stop"};
	const auto cache = directory.path() / "cache";
	const auto now = std::filesystem::file_time_type::clock::now();

	ASSERT_TRUE(IO::createDirectory(cache));
	ASSERT_TRUE(writeEntry(cache / "old.bin", 10, now - (Day * 400)));

	std::stop_source stopSource;
	stopSource.request_stop();

	const std::array directories{cache};
	const IO::CachePrunePolicy policy{.maxTotalBytes = 1, .maxUnusedAge = std::chrono::duration_cast< std::chrono::seconds >(Day)};
	const auto report = IO::pruneCacheDirectories(directories, policy, now, stopSource.get_token());

	EXPECT_FALSE(report.completed);
	EXPECT_EQ(report.removedBytes, 0U);
	EXPECT_TRUE(present(cache / "old.bin"));
}
