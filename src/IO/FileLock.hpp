/*
 * src/IO/FileLock.hpp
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

/* Project configuration. */
#include "emeraude_platform.hpp"

/* STL inclusions. */
#include <cstdint>
#include <filesystem>
#include <system_error>

namespace EmEn::Base::IO
{
	/**
	 * @brief What a FileLock holds, or why it holds nothing.
	 */
	enum class FileLockStatus : uint8_t
	{
		Empty,    /* No attempt was made, or the lock was released (reset(), a move away). */
		Acquired, /* The lock is held by this token until it is released. */
		Held,     /* Another holder has the lock (another process, or another token of this process). */
		Failed    /* The lock file could not be opened or created, or the system refused the lock: FileLock::error(). */
	};

	/**
	 * @brief Returns the textual name of a file lock status.
	 * @param status The status.
	 * @return const char *
	 */
	[[nodiscard]]
	constexpr
	const char *
	to_cstring (FileLockStatus status) noexcept
	{
		switch ( status )
		{
			case FileLockStatus::Empty : return "Empty";
			case FileLockStatus::Acquired : return "Acquired";
			case FileLockStatus::Held : return "Held";
			case FileLockStatus::Failed : return "Failed";
		}

		return "Unknown";
	}

	/**
	 * @brief An exclusive, non-blocking lock on a file, held as an object: its destruction releases it (owner decision
	 * 2026-12-19, engine item tracer-truncates-a-journal-another-process-writes).
	 *
	 * tryAcquire() opens the file (created empty when it does not exist) and asks the system for an exclusive lock
	 * without waiting: the token then holds it until reset(), a move assignment that replaces it, or its destruction.
	 * The system releases it too when the process ends, a crash included: a lock never outlives its process.
	 * - Linux, macOS: `open(O_RDWR | O_CREAT | O_CLOEXEC)` + `flock(LOCK_EX | LOCK_NB)`. The lock belongs to the open
	 *   file description: a second token of the SAME process conflicts as well, and a child process started later does
	 *   not inherit it (close-on-exec).
	 * - Windows: `CreateFileW(OPEN_ALWAYS, every share mode)` + `LockFileEx(LOCKFILE_EXCLUSIVE_LOCK |
	 *   LOCKFILE_FAIL_IMMEDIATELY)` on one byte far beyond the end of the file (a Windows range lock is mandatory: the
	 *   file itself stays readable by anyone). The handle is not inheritable; a second token of the same process
	 *   conflicts as well.
	 *
	 * The lock is ADVISORY between cooperating holders: it says who owns a name, it does not stop anyone from writing
	 * the file. Lock a dedicated, empty file beside the resource (a "<name>.lock"), never the resource itself: a rename
	 * moves a POSIX lock with its file.
	 * A lock file is never deleted (deleting it while another process opens it would let two holders lock two files of
	 * the same name).
	 *
	 * @note Thread: a token is used by one thread at a time; two tokens may be acquired from different threads.
	 * @note A network file system may emulate flock() with fcntl() locks (Linux NFS), which do not conflict inside one
	 * process: the cross-process guarantee stays, the same-process one may not.
	 */
	class FileLock final
	{
		public:

			/** @brief Constructs an empty token (status Empty, nothing held). */
			FileLock () noexcept = default;

			/**
			 * @brief Tries to lock a file, without waiting.
			 * @param filepath The lock file. Its directory must exist; the file is created empty when missing.
			 * @return FileLock Acquired, Held (someone else has it) or Failed (error() says why). Never blocks.
			 */
			[[nodiscard]]
			static FileLock tryAcquire (const std::filesystem::path & filepath) noexcept;

			/** @brief Destructs the token: releases the lock it holds. */
			~FileLock ();

			/** @brief Copy constructor (deleted: one owner per lock). */
			FileLock (const FileLock & copy) = delete;

			/** @brief Copy assignment (deleted). */
			FileLock & operator= (const FileLock & copy) = delete;

			/**
			 * @brief Move constructor: the lock changes owner, the source becomes Empty.
			 * @param other The token to take the lock from.
			 */
			FileLock (FileLock && other) noexcept;

			/**
			 * @brief Move assignment: the lock held before is released, then the other one is taken.
			 * @param other The token to take the lock from.
			 * @return FileLock &
			 */
			FileLock & operator= (FileLock && other) noexcept;

			/**
			 * @brief Returns whether this token holds the lock.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			owns () const noexcept
			{
				return m_status == FileLockStatus::Acquired;
			}

			/**
			 * @brief Returns what this token holds, or why it holds nothing.
			 * @return FileLockStatus
			 */
			[[nodiscard]]
			FileLockStatus
			status () const noexcept
			{
				return m_status;
			}

			/**
			 * @brief Returns the system error of a Failed (or Held) attempt; empty otherwise.
			 * @return const std::error_code &
			 */
			[[nodiscard]]
			const std::error_code &
			error () const noexcept
			{
				return m_error;
			}

			/**
			 * @brief Returns the lock file given to tryAcquire(); empty for an Empty token.
			 * @return const std::filesystem::path &
			 */
			[[nodiscard]]
			const std::filesystem::path &
			filepath () const noexcept
			{
				return m_filepath;
			}

			/**
			 * @brief Releases the lock now; the token becomes Empty. No effect on a token that holds nothing, except
			 * that it becomes Empty as well.
			 */
			void reset () noexcept;

		private:

			/**
			 * @brief Takes another token's state; the other one becomes Empty.
			 * @param other The token.
			 */
			void take (FileLock & other) noexcept;

			std::filesystem::path m_filepath;
			std::error_code m_error;
#if IS_WINDOWS
			/* NOTE: A Windows HANDLE, nullptr when nothing is held (Windows.h stays out of this header). */
			void * m_handle{nullptr};
#else
			/* NOTE: The open file descriptor, -1 when nothing is held. */
			int m_descriptor{-1};
#endif
			FileLockStatus m_status{FileLockStatus::Empty};
	};
}
