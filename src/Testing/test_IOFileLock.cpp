/*
 * src/Testing/test_IOFileLock.cpp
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
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "IO/FileLock.hpp"
#include "IO/IO.hpp"
#include "Process.hpp"
#include "ProcessTestChild.hpp"
#include "TemporaryPath.hpp"

namespace
{
	using EmEn::Base::IO::FileLock;
	using EmEn::Base::IO::FileLockStatus;

	/**
	 * @brief A lock file path unique to this test process, removed when the test ends.
	 */
	class ScopedLockPath final
	{
		public:

			/**
			 * @brief Builds the path and removes a leftover of an earlier run.
			 * @param leaf The file name.
			 */
			explicit
			ScopedLockPath (const char * leaf)
				: m_path{EmEn::Base::Testing::uniqueTemporaryPath(leaf)}
			{
				std::error_code error;
				static_cast< void >(std::filesystem::remove(m_path, error));
			}

			/** @brief Removes the lock file. */
			~ScopedLockPath ()
			{
				std::error_code error;
				static_cast< void >(std::filesystem::remove(m_path, error));
			}

			ScopedLockPath (const ScopedLockPath & copy) = delete;
			ScopedLockPath (ScopedLockPath && copy) = delete;
			ScopedLockPath & operator= (const ScopedLockPath & copy) = delete;
			ScopedLockPath & operator= (ScopedLockPath && copy) = delete;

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
	 * @brief Runs the test binary as a child that tries the lock (ProcessTestChild mode "lock").
	 * @param path The lock file.
	 * @return int The child's exit code: 10 Acquired, 11 Held, 12 Failed; -1 when it did not exit by itself.
	 */
	[[nodiscard]]
	int
	childLockAttempt (const std::filesystem::path & path)
	{
		EmEn::Base::ProcessOptions options;
		options.executable = EmEn::Base::Testing::testExecutablePath();
		options.arguments.emplace_back(EmEn::Base::Testing::ProcessTestChildSwitch);
		options.arguments.emplace_back("lock");
		options.arguments.emplace_back(EmEn::Base::IO::toU8String(path));

		const auto result = EmEn::Base::runProcess(options);

		return result.outcome == EmEn::Base::ProcessOutcome::Exited ? result.exitCode : -1;
	}
}

TEST(IOFileLock, aDefaultTokenIsEmpty)
{
	const FileLock lock;

	EXPECT_EQ(lock.status(), FileLockStatus::Empty);
	EXPECT_FALSE(lock.owns());
	EXPECT_TRUE(lock.filepath().empty());
	EXPECT_FALSE(lock.error());
}

TEST(IOFileLock, theFirstAttemptAcquiresAndCreatesTheFile)
{
	const ScopedLockPath scoped{"emeraude-filelock-first.lock"};

	const auto lock = FileLock::tryAcquire(scoped.path());

	EXPECT_EQ(lock.status(), FileLockStatus::Acquired);
	EXPECT_TRUE(lock.owns());
	EXPECT_EQ(lock.filepath(), scoped.path());
	EXPECT_TRUE(EmEn::Base::IO::fileExists(scoped.path()));
}

TEST(IOFileLock, aHeldLockFileStaysReadable)
{
	const ScopedLockPath scoped{"emeraude-filelock-readable.lock"};

	const auto lock = FileLock::tryAcquire(scoped.path());
	ASSERT_TRUE(lock.owns());

	/* NOTE: A backup or an archive of the directory reads every file: the held lock must not refuse it. */
	std::string content{"not read"};

	EXPECT_TRUE(EmEn::Base::IO::fileGetContents(scoped.path(), content));
	EXPECT_TRUE(content.empty());
}

TEST(IOFileLock, aSecondTokenFindsTheLockHeld)
{
	const ScopedLockPath scoped{"emeraude-filelock-second.lock"};

	const auto first = FileLock::tryAcquire(scoped.path());
	ASSERT_TRUE(first.owns());

	const auto second = FileLock::tryAcquire(scoped.path());

	EXPECT_EQ(second.status(), FileLockStatus::Held);
	EXPECT_FALSE(second.owns());
	EXPECT_TRUE(first.owns());
}

TEST(IOFileLock, resetReleasesTheLock)
{
	const ScopedLockPath scoped{"emeraude-filelock-reset.lock"};

	auto first = FileLock::tryAcquire(scoped.path());
	ASSERT_TRUE(first.owns());

	first.reset();

	EXPECT_EQ(first.status(), FileLockStatus::Empty);
	EXPECT_FALSE(first.owns());

	const auto second = FileLock::tryAcquire(scoped.path());

	EXPECT_TRUE(second.owns());
}

TEST(IOFileLock, theDestructionReleasesTheLock)
{
	const ScopedLockPath scoped{"emeraude-filelock-destruction.lock"};

	{
		const auto first = FileLock::tryAcquire(scoped.path());
		ASSERT_TRUE(first.owns());
	}

	const auto second = FileLock::tryAcquire(scoped.path());

	EXPECT_TRUE(second.owns());
}

TEST(IOFileLock, aMoveTransfersTheLock)
{
	const ScopedLockPath scoped{"emeraude-filelock-move.lock"};

	auto source = FileLock::tryAcquire(scoped.path());
	ASSERT_TRUE(source.owns());

	{
		const FileLock target{std::move(source)};

		/* cppcheck-suppress accessMoved ; the test asserts the moved-from state, part of the documented contract. */
		EXPECT_EQ(source.status(), FileLockStatus::Empty);
		EXPECT_TRUE(target.owns());
		EXPECT_EQ(target.filepath(), scoped.path());
		EXPECT_EQ(FileLock::tryAcquire(scoped.path()).status(), FileLockStatus::Held);
	}

	EXPECT_TRUE(FileLock::tryAcquire(scoped.path()).owns());
}

TEST(IOFileLock, aMoveAssignmentReleasesTheLockHeldBefore)
{
	const ScopedLockPath scopedA{"emeraude-filelock-assign-a.lock"};
	const ScopedLockPath scopedB{"emeraude-filelock-assign-b.lock"};

	auto lockA = FileLock::tryAcquire(scopedA.path());
	auto lockB = FileLock::tryAcquire(scopedB.path());
	ASSERT_TRUE(lockA.owns());
	ASSERT_TRUE(lockB.owns());

	lockA = std::move(lockB);

	EXPECT_TRUE(lockA.owns());
	EXPECT_EQ(lockA.filepath(), scopedB.path());
	EXPECT_TRUE(FileLock::tryAcquire(scopedA.path()).owns());
	EXPECT_EQ(FileLock::tryAcquire(scopedB.path()).status(), FileLockStatus::Held);
}

TEST(IOFileLock, aMissingDirectoryFails)
{
	const auto path = EmEn::Base::Testing::uniqueTemporaryPath("emeraude-filelock-missing-directory") / "file.lock";

	const auto lock = FileLock::tryAcquire(path);

	EXPECT_EQ(lock.status(), FileLockStatus::Failed);
	EXPECT_FALSE(lock.owns());
	EXPECT_TRUE(lock.error());
}

TEST(IOFileLock, anotherProcessFindsTheLockHeldThenFree)
{
	const ScopedLockPath scoped{"emeraude-filelock-process.lock"};

	{
		const auto lock = FileLock::tryAcquire(scoped.path());
		ASSERT_TRUE(lock.owns());

		EXPECT_EQ(childLockAttempt(scoped.path()), 11);
	}

	EXPECT_EQ(childLockAttempt(scoped.path()), 10);
}
