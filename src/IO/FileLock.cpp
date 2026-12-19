/*
 * src/IO/FileLock.cpp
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

#include "FileLock.hpp"

/* STL inclusions. */
#include <utility>

/* Third-party inclusions. */
#if IS_WINDOWS
	#ifndef WIN32_LEAN_AND_MEAN
	#define WIN32_LEAN_AND_MEAN
	#endif

	#include <Windows.h>
#else
	#include <cerrno>

	#include <fcntl.h>
	#include <sys/file.h>
	#include <unistd.h>
#endif

#if IS_WINDOWS
namespace
{
	/* NOTE: The one byte a Windows lock covers: at offset 2^63 - 1, far beyond the end of the (empty) lock file. A Windows
	 * range lock is mandatory: over the whole range it made the lock file unreadable to every other program while held
	 * (a backup or an archive of the directory failed on it, measured 2026-12-19); beyond the end, nobody's read or
	 * write ever meets it. Locking past the end of a file is allowed (LockFileEx documentation). */
	constexpr DWORD LockedOffsetLow{0xFFFFFFFFU};
	constexpr DWORD LockedOffsetHigh{0x7FFFFFFFU};
	constexpr DWORD LockedLength{1U};

	/**
	 * @brief Returns the OVERLAPPED structure that places the locked byte.
	 * @note Positional aggregate initialization: the offsets sit in the first member of the structure's anonymous union,
	 * so no union member is accessed (Internal, InternalHigh, {Offset, OffsetHigh}, hEvent).
	 * @return OVERLAPPED
	 */
	[[nodiscard]]
	OVERLAPPED
	lockedRange () noexcept
	{
		return OVERLAPPED{0, 0, {{.Offset = LockedOffsetLow, .OffsetHigh = LockedOffsetHigh}}, nullptr};
	}
}
#endif

namespace EmEn::Base::IO
{
	FileLock
	FileLock::tryAcquire (const std::filesystem::path & filepath) noexcept
	{
		FileLock lock;
		lock.m_filepath = filepath;

#if IS_WINDOWS
		/* NOTE: Every share mode: other holders open the same lock file; the exclusion is the range lock below. The
		 * default security attributes make the handle non-inheritable (a child process never holds the lock). */
		auto * const handle = CreateFileW(filepath.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

		if ( handle == INVALID_HANDLE_VALUE )
		{
			const auto code = GetLastError();

			lock.m_error = std::error_code{static_cast< int >(code), std::system_category()};
			/* NOTE: A sharing violation means a holder that does not cooperate opened it exclusively: held all the same. */
			lock.m_status = code == ERROR_SHARING_VIOLATION ? FileLockStatus::Held : FileLockStatus::Failed;

			return lock;
		}

		auto overlapped = lockedRange();

		if ( LockFileEx(handle, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, LockedLength, 0, &overlapped) == FALSE )
		{
			const auto code = GetLastError();

			static_cast< void >(CloseHandle(handle));

			lock.m_error = std::error_code{static_cast< int >(code), std::system_category()};
			lock.m_status = code == ERROR_LOCK_VIOLATION ? FileLockStatus::Held : FileLockStatus::Failed;

			return lock;
		}

		lock.m_handle = handle;
#else
		/* NOTE: O_CLOEXEC: a program started by this process (exec) never inherits the descriptor, hence the lock. */
		const int descriptor = ::open(filepath.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0666);

		if ( descriptor < 0 )
		{
			lock.m_error = std::error_code{errno, std::generic_category()};
			lock.m_status = FileLockStatus::Failed;

			return lock;
		}

		/* NOTE: LOCK_NB never waits; a signal may still interrupt the call. A few attempts at most. */
		constexpr int MaxAttempts{4};

		int result = -1;
		int code = 0;

		for ( int attempt = 0; attempt < MaxAttempts; ++attempt )
		{
			result = ::flock(descriptor, LOCK_EX | LOCK_NB);
			code = result == 0 ? 0 : errno;

			if ( result == 0 || code != EINTR )
			{
				break;
			}
		}

		if ( result != 0 )
		{
			static_cast< void >(::close(descriptor));

			lock.m_error = std::error_code{code, std::generic_category()};
			lock.m_status = code == EWOULDBLOCK ? FileLockStatus::Held : FileLockStatus::Failed;

			return lock;
		}

		lock.m_descriptor = descriptor;
#endif

		lock.m_status = FileLockStatus::Acquired;

		return lock;
	}

	FileLock::~FileLock ()
	{
		this->reset();
	}

	FileLock::FileLock (FileLock && other) noexcept
	{
		this->take(other);
	}

	FileLock &
	FileLock::operator= (FileLock && other) noexcept
	{
		if ( this != &other )
		{
			this->reset();
			this->take(other);
		}

		return *this;
	}

	void
	FileLock::reset () noexcept
	{
#if IS_WINDOWS
		if ( m_handle != nullptr )
		{
			/* NOTE: Unlocked explicitly: Windows releases the locks of a closed handle only "eventually". */
			auto overlapped = lockedRange();

			static_cast< void >(UnlockFileEx(m_handle, 0, LockedLength, 0, &overlapped));
			static_cast< void >(CloseHandle(m_handle));

			m_handle = nullptr;
		}
#else
		if ( m_descriptor >= 0 )
		{
			static_cast< void >(::flock(m_descriptor, LOCK_UN));
			static_cast< void >(::close(m_descriptor));

			m_descriptor = -1;
		}
#endif

		m_filepath.clear();
		m_error.clear();
		m_status = FileLockStatus::Empty;
	}

	void
	FileLock::take (FileLock & other) noexcept
	{
		m_filepath = std::move(other.m_filepath);
		m_error = std::exchange(other.m_error, std::error_code{});
#if IS_WINDOWS
		m_handle = std::exchange(other.m_handle, nullptr);
#else
		m_descriptor = std::exchange(other.m_descriptor, -1);
#endif
		m_status = std::exchange(other.m_status, FileLockStatus::Empty);

		other.m_filepath.clear();
	}
}
