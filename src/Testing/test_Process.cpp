/*
 * src/Testing/test_Process.cpp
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
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <stop_token>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "DiagnosticsCapture.hpp"
#include "emeraude_platform.hpp"
#include "IO/IO.hpp"
#include "Logging/Severity.hpp"
#include "Process.hpp"
#include "ProcessTestChild.hpp"
#include "TemporaryPath.hpp"

#if IS_WINDOWS
	#include <fstream>

	#ifndef WIN32_LEAN_AND_MEAN
	#define WIN32_LEAN_AND_MEAN
	#endif

	#include <Windows.h>
#else
	#include <cerrno>
	#include <csignal>

	#include <sys/wait.h>
#endif

namespace
{
	using EmEn::Base::ProcessOptions;
	using EmEn::Base::ProcessOutcome;

	/**
	 * @brief Returns the options that run the test binary as a child in a mode.
	 * @param arguments The mode and its arguments.
	 * @return ProcessOptions
	 */
	[[nodiscard]]
	ProcessOptions
	childOptions (std::vector< std::string > arguments)
	{
		ProcessOptions options;
		options.executable = EmEn::Base::Testing::testExecutablePath();
		options.arguments.emplace_back(EmEn::Base::Testing::ProcessTestChildSwitch);

		for ( auto & argument : arguments )
		{
			options.arguments.emplace_back(std::move(argument));
		}

		return options;
	}

	/**
	 * @brief Returns the output with Windows line ends made plain.
	 * @param output The output.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string
	plainLines (std::string output)
	{
		std::erase(output, '\r');

		return output;
	}

#if !IS_WINDOWS
	/**
	 * @brief Returns whether this process has no child left to reap (every program runProcess() started was reaped).
	 * @return bool
	 */
	[[nodiscard]]
	bool
	noChildLeft () noexcept
	{
		int status = 0;

		return ::waitpid(-1, &status, WNOHANG) == -1 && errno == ECHILD;
	}
#endif
}

TEST(BaseProcess, theTestBinaryKnowsItsOwnPath)
{
	const auto path = EmEn::Base::Testing::testExecutablePath();

	ASSERT_FALSE(path.empty());
	EXPECT_TRUE(path.is_absolute());

	std::error_code error;
	EXPECT_TRUE(std::filesystem::is_regular_file(path, error));
}

TEST(BaseProcess, anExitCodeIsReported)
{
	const auto result = EmEn::Base::runProcess(childOptions({"exit", "7"}));

	EXPECT_EQ(result.outcome, ProcessOutcome::Exited);
	EXPECT_EQ(result.exitCode, 7);
	EXPECT_TRUE(result.output.empty()) << result.output;
	EXPECT_FALSE(result.outputTruncated);

	const auto success = EmEn::Base::runProcess(childOptions({"exit", "0"}));

	EXPECT_EQ(success.outcome, ProcessOutcome::Exited);
	EXPECT_EQ(success.exitCode, 0);

#if !IS_WINDOWS
	EXPECT_TRUE(noChildLeft());
#endif
}

TEST(BaseProcess, bothOutputStreamsAreCaptured)
{
	const auto result = EmEn::Base::runProcess(childOptions({"streams"}));

	ASSERT_EQ(result.outcome, ProcessOutcome::Exited);
	EXPECT_EQ(result.exitCode, 0);
	/* One pipe for both: the order is the order of the writes. */
	EXPECT_EQ(plainLines(result.output), "out\nerr\n");
}

TEST(BaseProcess, argumentsReachTheProgramUnchanged)
{
	/* No shell ever sees them: quotes, backslashes, spaces, shell syntax, an empty argument and UTF-8 come back as
	 * given (Windows: the CommandLineToArgvW() quoting rules). */
	const std::vector< std::string > arguments{
		"plain",
		"",
		"with space",
		"tab\there",
		"quote\"inside",
		"\"quoted\"",
		"trailing\\",
		"trailing\\\\",
		R"(slash\"quote)",
		R"(a\\\"b)",
		"$(echo injected);`id`|&>%PATH%^!",
		"\xC3\xA9t\xC3\xA9 \xE2\x9C\x93"
	};

	std::vector< std::string > childArguments{"echo"};
	childArguments.insert(childArguments.end(), arguments.begin(), arguments.end());

	const auto result = EmEn::Base::runProcess(childOptions(childArguments));

	ASSERT_EQ(result.outcome, ProcessOutcome::Exited);
	ASSERT_EQ(result.exitCode, 0) << result.output;

	std::string expected;

	for ( const auto & argument : arguments )
	{
		expected += argument + '\n';
	}

	EXPECT_EQ(plainLines(result.output), expected);
}

TEST(BaseProcess, theOutputIsCappedAndTheRestIsStillRead)
{
	/* 1 MiB against a 1000-byte cap: a program blocked on a full pipe would never end, so its end proves the rest was
	 * read and dropped. */
	auto options = childOptions({"write", "1048576"});
	options.maxOutputBytes = 1000;

	const auto result = EmEn::Base::runProcess(options);

	ASSERT_EQ(result.outcome, ProcessOutcome::Exited);
	EXPECT_EQ(result.exitCode, 0);
	EXPECT_EQ(result.output.size(), 1000U);
	EXPECT_EQ(result.output, std::string(1000, 'a'));
	EXPECT_TRUE(result.outputTruncated);
}

TEST(BaseProcess, aLargeOutputUnderTheCapIsComplete)
{
	auto options = childOptions({"write", "200000"});
	options.maxOutputBytes = 200000;

	const auto result = EmEn::Base::runProcess(options);

	ASSERT_EQ(result.outcome, ProcessOutcome::Exited);
	EXPECT_EQ(result.output.size(), 200000U);
	EXPECT_FALSE(result.outputTruncated);
}

TEST(BaseProcess, theStandardInputIsEmpty)
{
	const auto result = EmEn::Base::runProcess(childOptions({"stdin"}));

	ASSERT_EQ(result.outcome, ProcessOutcome::Exited);
	EXPECT_EQ(plainLines(result.output), "eof\n");
}

TEST(BaseProcess, aProgramThatOutlivesItsTimeoutIsKilledAndReaped)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	auto options = childOptions({"sleep"});
	options.timeout = std::chrono::milliseconds{300};

	const auto start = std::chrono::steady_clock::now();
	const auto result = EmEn::Base::runProcess(options);
	const auto elapsed = std::chrono::steady_clock::now() - start;

	EXPECT_EQ(result.outcome, ProcessOutcome::TimedOut);
	EXPECT_GE(elapsed, std::chrono::milliseconds{300});
	EXPECT_LT(elapsed, std::chrono::seconds{5});

#if !IS_WINDOWS
	EXPECT_TRUE(noChildLeft());
#endif

	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Warning, "Process"), 1U);
	EXPECT_EQ(captured.countWithoutDebug(), 1U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(BaseProcess, aStopRequestKillsTheProgram)
{
	std::stop_source stopSource;

	const std::jthread stopper{[&stopSource] {
		std::this_thread::sleep_for(std::chrono::milliseconds{200});

		static_cast< void >(stopSource.request_stop());
	}};

	const auto start = std::chrono::steady_clock::now();
	const auto result = EmEn::Base::runProcess(childOptions({"sleep"}), stopSource.get_token());
	const auto elapsed = std::chrono::steady_clock::now() - start;

	EXPECT_EQ(result.outcome, ProcessOutcome::Stopped);
	EXPECT_LT(elapsed, std::chrono::seconds{5});

#if !IS_WINDOWS
	EXPECT_TRUE(noChildLeft());
#endif
}

TEST(BaseProcess, aMissingProgramIsNotFound)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	ProcessOptions byPath;
	byPath.executable = EmEn::Base::Testing::uniqueTemporaryPath("emeraude-no-such-program") / "missing";

	EXPECT_EQ(EmEn::Base::runProcess(byPath).outcome, ProcessOutcome::NotFound);

	ProcessOptions byName;
	byName.executable = "emeraude-no-such-program-in-path";

	EXPECT_EQ(EmEn::Base::runProcess(byName).outcome, ProcessOutcome::NotFound);

	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Warning, "Process"), 2U);
	EXPECT_EQ(captured.countWithoutDebug(), 2U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(BaseProcess, invalidOptionsAreRefused)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	EXPECT_EQ(EmEn::Base::runProcess(ProcessOptions{}).outcome, ProcessOutcome::SpawnFailed);

	auto noTime = childOptions({"exit", "0"});
	noTime.timeout = std::chrono::milliseconds{0};
	EXPECT_EQ(EmEn::Base::runProcess(noTime).outcome, ProcessOutcome::SpawnFailed);

	auto noRoom = childOptions({"exit", "0"});
	noRoom.maxOutputBytes = 0;
	EXPECT_EQ(EmEn::Base::runProcess(noRoom).outcome, ProcessOutcome::SpawnFailed);

	auto withNul = childOptions({"echo", std::string{"a\0b", 3}});
	EXPECT_EQ(EmEn::Base::runProcess(withNul).outcome, ProcessOutcome::SpawnFailed);

	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Process"), 4U);
	EXPECT_EQ(captured.countWithoutDebug(), 4U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(BaseProcess, aForcedFailureIsASpawnFailureAndOnlyOne)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	EmEn::Base::failNextSpawnsForTesting(1);

	EXPECT_EQ(EmEn::Base::runProcess(childOptions({"exit", "0"})).outcome, ProcessOutcome::SpawnFailed);
	EXPECT_EQ(EmEn::Base::runProcess(childOptions({"exit", "0"})).outcome, ProcessOutcome::Exited);

	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Process"), 1U);
	EXPECT_EQ(captured.countWithoutDebug(), 1U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(BaseProcess, findExecutableSearchesPathAndTakesAPathAsGiven)
{
	EXPECT_FALSE(EmEn::Base::findExecutable("").has_value());
	EXPECT_FALSE(EmEn::Base::findExecutable("emeraude-no-such-program-in-path").has_value());
	EXPECT_FALSE(EmEn::Base::findExecutable(std::string{"s\0h", 3}).has_value());

#if IS_WINDOWS
	const auto shell = EmEn::Base::findExecutable("cmd");
#else
	const auto shell = EmEn::Base::findExecutable("sh");
#endif

	ASSERT_TRUE(shell.has_value());
	EXPECT_TRUE(shell.value_or(std::filesystem::path{}).is_absolute());

	const auto self = EmEn::Base::Testing::testExecutablePath();
	const auto found = EmEn::Base::findExecutable(self.string());

	ASSERT_TRUE(found.has_value());

	std::error_code error;
	EXPECT_TRUE(std::filesystem::equivalent(found.value_or(std::filesystem::path{}), self, error));
}

#if IS_WINDOWS
TEST(BaseProcess, aBatchFileIsRefused)
{
	const auto script = EmEn::Base::Testing::uniqueTemporaryPath("emeraude-process-test.cmd");

	{
		std::ofstream file{script};
		file << "@echo off\r\nexit 0\r\n";
	}

	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	ProcessOptions options;
	options.executable = script;

	EXPECT_EQ(EmEn::Base::runProcess(options).outcome, ProcessOutcome::SpawnFailed);

	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Process"), 1U);
	EXPECT_EQ(captured.countWithoutDebug(), 1U);

	std::error_code error;
	std::filesystem::remove(script, error);
}
#else
TEST(BaseProcess, aSignalEndIsTheNegatedSignalNumber)
{
	const auto result = EmEn::Base::runProcess(childOptions({"signal"}));

	EXPECT_EQ(result.outcome, ProcessOutcome::Exited);
	EXPECT_EQ(result.exitCode, -SIGTERM);
	EXPECT_TRUE(noChildLeft());
}
#endif

#if IS_LINUX || IS_MACOS || IS_WINDOWS
TEST(BaseProcess, noDescriptorIsLeftOpen)
{
	/* NOTE: The process's own descriptors, one entry each: /proc/self/fd on Linux, /dev/fd on macOS (the walk's own
	 * directory descriptor is counted by both calls alike). Windows counts every kernel handle the process holds
	 * (GetProcessHandleCount()): the pipe ends, the null input, the child's process and thread handles. */
	const auto openDescriptors = [] {
#if IS_WINDOWS
		DWORD count = 0;

		EXPECT_NE(::GetProcessHandleCount(::GetCurrentProcess(), &count), FALSE);

		return static_cast< std::size_t >(count);
#else
	#if IS_LINUX
		const std::filesystem::path descriptors{"/proc/self/fd"};
	#else
		const std::filesystem::path descriptors{"/dev/fd"};
	#endif
		std::size_t count = 0;

		const auto walked = EmEn::Base::IO::forEachDirectoryEntry(descriptors, false, [&count] (const std::filesystem::directory_entry &) {
			++count;

			return true;
		});

		EXPECT_TRUE(walked) << "The walk of " << descriptors << " failed.";

		return count;
#endif
	};

#if IS_WINDOWS
	/* NOTE: The first child a Windows process starts leaves three handles open for good, the system's own (measured
	 * 2026-12-20: 106 handles, then 109 after the first call and still 109 after six more exits and four timeouts):
	 * one warm-up call first, so that the count compares what each later call leaves behind. */
	EXPECT_EQ(EmEn::Base::runProcess(childOptions({"streams"})).outcome, ProcessOutcome::Exited);
#endif

	const auto before = openDescriptors();

	EXPECT_EQ(EmEn::Base::runProcess(childOptions({"streams"})).outcome, ProcessOutcome::Exited);

	auto timedOut = childOptions({"sleep"});
	timedOut.timeout = std::chrono::milliseconds{100};

	/* The timeout's warning is expected: captured, not asserted here. */
	const EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	EXPECT_EQ(EmEn::Base::runProcess(timedOut).outcome, ProcessOutcome::TimedOut);
	EXPECT_EQ(openDescriptors(), before);
}
#endif
