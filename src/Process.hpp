/*
 * src/Process.hpp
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
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

namespace EmEn::Base
{
	/**
	 * @brief How a run of runProcess() ended.
	 */
	enum class ProcessOutcome : uint8_t
	{
		Exited,      /* The program ran and ended by itself: ProcessResult::exitCode holds its code. */
		NotFound,    /* No executable at the given path, or none of that name in PATH. */
		SpawnFailed, /* The options were refused, or the system could not start the program. */
		TimedOut,    /* The program outlived ProcessOptions::timeout: it was killed, then reaped. */
		Stopped      /* The caller's stop token asked for the end: the program was killed, then reaped. */
	};

	/**
	 * @brief Returns the textual name of a process outcome.
	 * @param outcome The outcome.
	 * @return const char *
	 */
	[[nodiscard]]
	constexpr
	const char *
	to_cstring (ProcessOutcome outcome) noexcept
	{
		switch ( outcome )
		{
			case ProcessOutcome::Exited : return "Exited";
			case ProcessOutcome::NotFound : return "NotFound";
			case ProcessOutcome::SpawnFailed : return "SpawnFailed";
			case ProcessOutcome::TimedOut : return "TimedOut";
			case ProcessOutcome::Stopped : return "Stopped";
		}

		return "Unknown";
	}

	/**
	 * @brief What runProcess() starts, and the bounds it keeps.
	 */
	struct ProcessOptions final
	{
		/** @brief An absolute (or relative) path, or a bare name searched in PATH with findExecutable(). */
		std::filesystem::path executable;
		/** @brief The arguments after the program name (argv[1] onwards), UTF-8. Never interpreted by a shell. */
		std::vector< std::string > arguments;
		/** @brief The longest the program may run; it is killed at that time. Must be positive. */
		std::chrono::milliseconds timeout{30000};
		/** @brief The most output kept (standard output and error together); the rest is read and dropped. Must be positive. */
		std::size_t maxOutputBytes{std::size_t{64} * 1024};
	};

	/**
	 * @brief What a run of runProcess() reports.
	 */
	struct ProcessResult final
	{
		/** @brief The program's standard output and standard error, interleaved as written, at most ProcessOptions::maxOutputBytes. */
		std::string output;
		/** @brief The exit code when the outcome is Exited. POSIX: a program ended by a signal it did not catch gives the
		 * negated signal number (-9 for SIGKILL). 0 for every other outcome. */
		int exitCode{0};
		/** @brief How the run ended. */
		ProcessOutcome outcome{ProcessOutcome::SpawnFailed};
		/** @brief The program wrote more than ProcessOptions::maxOutputBytes: output holds the beginning. */
		bool outputTruncated{false};
	};

	/**
	 * @brief Runs a program to its end, without a shell, and returns its exit code and its output.
	 * @note Blocking: call it from a thread you own, never from a frame or a UI thread. The program gets an empty
	 * standard input (the null device), the caller's environment, and inherits no other handle of the caller.
	 * POSIX: posix_spawn(), its signal mask emptied and its signals to their default; Windows: CreateProcessW() without a
	 * console window, the command line quoted for CommandLineToArgvW().
	 * @note Every program started is reaped before this function returns, whatever the outcome: no zombie, no orphan of
	 * this call (a program it started itself may outlive it).
	 * @note Windows refuses a .cmd or .bat file (SpawnFailed): it only runs through cmd.exe, whose own quoting rules
	 * let an argument inject a command ("BatBadBut", CVE-2024-24576). Owner decision, 2026-12-12.
	 * @note A refusal or a failure is logged (tag "Process") with what and why; Exited is never logged, whatever its code.
	 * @param options What to run and its bounds. An empty executable, a non-positive timeout or output cap, or an
	 * argument holding a NUL character is refused (SpawnFailed).
	 * @param stopToken Checked at least every 50 ms while the program runs: a stop request kills it (Stopped).
	 * @return ProcessResult
	 */
	[[nodiscard]]
	ProcessResult runProcess (const ProcessOptions & options, const std::stop_token & stopToken = {}) noexcept;

	/**
	 * @brief Finds a program the way runProcess() would run it.
	 * @note A name holding a directory separator is a path: it is returned when it names a regular file (executable on
	 * POSIX). A bare name is searched in each directory of PATH, in order; Windows also tries each extension of PATHEXT
	 * when the name has none. The current directory is never searched implicitly.
	 * @param name A program name ("claude") or a path, UTF-8.
	 * @return std::optional< std::filesystem::path > The absolute path found, or nothing.
	 */
	[[nodiscard]]
	std::optional< std::filesystem::path > findExecutable (std::string_view name) noexcept;

	/**
	 * @brief Makes the next runProcess() calls fail as if the system had refused to start the program (SpawnFailed).
	 * @note Test seam for the failure paths of a caller; thread-safe; the count is consumed one call at a time.
	 * @param count How many of the next calls fail.
	 */
	void failNextSpawnsForTesting (uint32_t count) noexcept;
}
