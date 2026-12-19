/*
 * src/Testing/ProcessTestChild.hpp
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
#include <filesystem>
#include <optional>
#include <string_view>

namespace EmEn::Base::Testing
{
	/** @brief The first argument that turns the test binary into the program runProcess() starts in test_Process.cpp. */
	constexpr std::string_view ProcessTestChildSwitch{"--emeraude-process-test-child"};

	/**
	 * @brief Runs the test binary as a child program when its first argument is ProcessTestChildSwitch.
	 * @note Modes (the second argument): "exit <code>", "streams" (writes "out" to its standard output, then "err" to its
	 * standard error), "echo" (writes each following argument on its own line), "write <bytes>" (writes that many 'a'),
	 * "sleep" (sleeps 60 s), "stdin" (writes "eof" when its standard input is already at its end), "signal" (POSIX:
	 * raises SIGTERM), "lock <path>" (tries IO::FileLock::tryAcquire() on the path: exits 10 Acquired, 11 Held, 12 Failed). The child writes straight to its standard streams: it is the program under test, not a test.
	 * @param argc The argument count of main().
	 * @param argv The arguments of main().
	 * @return std::optional< int > The exit code of the child, or nothing when the binary runs the tests.
	 */
	[[nodiscard]]
	std::optional< int > runProcessTestChild (int argc, char * * argv) noexcept;

	/**
	 * @brief Returns the absolute path of the running test binary.
	 * @return std::filesystem::path Empty when the system cannot tell.
	 */
	[[nodiscard]]
	std::filesystem::path testExecutablePath () noexcept;
}
