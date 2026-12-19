/*
 * src/Testing/ProcessTestChild.cpp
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

#include "ProcessTestChild.hpp"

/* STL inclusions. */
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>

/* Local inclusions. */
#include "emeraude_platform.hpp"
#include "IO/FileLock.hpp"
#include "IO/IO.hpp"

#if IS_WINDOWS
	#ifndef WIN32_LEAN_AND_MEAN
	#define WIN32_LEAN_AND_MEAN
	#endif

	#include <Windows.h>
	#include <shellapi.h>

	#include "String.hpp"
#else
	#include <csignal>

	#include <unistd.h>

	#if IS_MACOS
		#include <mach-o/dyld.h>
	#endif
#endif

namespace
{
	/** @brief Which standard stream a child write goes to. */
	enum class Stream : uint8_t
	{
		Output,
		Error
	};

	/**
	 * @brief Writes bytes to one of the child's standard streams.
	 * @param stream The stream.
	 * @param bytes The bytes.
	 * @return bool
	 */
	bool
	writeTo (Stream stream, std::string_view bytes) noexcept
	{
		while ( !bytes.empty() )
		{
#if IS_WINDOWS
			DWORD written = 0;
			const auto handle = ::GetStdHandle(stream == Stream::Output ? STD_OUTPUT_HANDLE : STD_ERROR_HANDLE);

			if ( ::WriteFile(handle, bytes.data(), static_cast< DWORD >(std::min< std::size_t >(bytes.size(), 65536)), &written, nullptr) == FALSE || written == 0 )
			{
				return false;
			}
#else
			const auto written = ::write(stream == Stream::Output ? STDOUT_FILENO : STDERR_FILENO, bytes.data(), bytes.size());

			if ( written <= 0 )
			{
				return false;
			}
#endif

			bytes.remove_prefix(static_cast< std::size_t >(written));
		}

		return true;
	}

	/**
	 * @brief Parses a non-negative integer argument.
	 * @param text The text.
	 * @return std::optional< long long >
	 */
	[[nodiscard]]
	std::optional< long long >
	parseCount (std::string_view text) noexcept
	{
		long long value = 0;
		const auto * const last = std::to_address(text.end());
		const auto [end, error] = std::from_chars(std::to_address(text.begin()), last, value);

		if ( error != std::errc{} || end != last || value < 0 )
		{
			return std::nullopt;
		}

		return value;
	}

	/**
	 * @brief Writes each argument after the mode on its own line, as UTF-8.
	 * @note Windows reads the wide command line: main()'s narrow arguments are in the ANSI code page.
	 * @param arguments The arguments of main().
	 * @return int
	 */
	[[nodiscard]]
	int
	echoArguments ([[maybe_unused]] std::span< char * const > arguments) noexcept
	{
#if IS_WINDOWS
		int count = 0;
		auto * const wideArguments = ::CommandLineToArgvW(::GetCommandLineW(), &count);

		if ( wideArguments == nullptr )
		{
			return 3;
		}

		bool written = true;

		for ( const std::wstring_view argument : std::span< wchar_t * const >{wideArguments, static_cast< std::size_t >(count)}.subspan(std::min< std::size_t >(3, static_cast< std::size_t >(count))) )
		{
			written = written && writeTo(Stream::Output, EmEn::Base::String::utf16ToUTF8(std::u16string{argument.begin(), argument.end()}) + '\n');
		}

		::LocalFree(wideArguments);

		return written ? 0 : 3;
#else
		for ( const std::string_view argument : arguments.subspan(3) )
		{
			if ( !writeTo(Stream::Output, std::string{argument} + '\n') )
			{
				return 3;
			}
		}

		return 0;
#endif
	}

	/**
	 * @brief Writes a count of 'a' to the standard output.
	 * @param countText The count, as text.
	 * @return int
	 */
	[[nodiscard]]
	int
	writeBytes (std::string_view countText) noexcept
	{
		const auto count = parseCount(countText);

		if ( !count.has_value() )
		{
			return 2;
		}

		const std::string block(4096, 'a');
		auto left = static_cast< std::size_t >(count.value_or(0));

		while ( left > 0 )
		{
			const auto size = std::min(left, block.size());

			if ( !writeTo(Stream::Output, std::string_view{block}.substr(0, size)) )
			{
				return 3;
			}

			left -= size;
		}

		return 0;
	}

	/**
	 * @brief Writes "eof" when the standard input is already at its end, "data" otherwise.
	 * @return int
	 */
	[[nodiscard]]
	int
	reportStandardInput () noexcept
	{
		char byte = 0;

#if IS_WINDOWS
		DWORD received = 0;
		const auto endReached = ::ReadFile(::GetStdHandle(STD_INPUT_HANDLE), &byte, 1, &received, nullptr) == FALSE || received == 0;
#else
		const auto endReached = ::read(STDIN_FILENO, &byte, 1) == 0;
#endif

		return writeTo(Stream::Output, endReached ? "eof\n" : "data\n") ? 0 : 3;
	}

	/**
	 * @brief Runs one child mode.
	 * @param arguments The arguments of main(), the switch and the mode included.
	 * @return int The exit code.
	 */
	[[nodiscard]]
	int
	runMode (std::span< char * const > arguments) noexcept
	{
		if ( arguments.size() < 3 )
		{
			return 2;
		}

		const std::string_view mode{arguments[2]};
		const std::string_view parameter{arguments.size() >= 4 ? arguments[3] : ""};

		if ( mode == "exit" )
		{
			const auto code = parseCount(parameter);

			return code.value_or(256) <= 255 ? static_cast< int >(code.value_or(0)) : 2;
		}

		if ( mode == "streams" )
		{
			return writeTo(Stream::Output, "out\n") && writeTo(Stream::Error, "err\n") ? 0 : 3;
		}

		if ( mode == "echo" )
		{
			return echoArguments(arguments);
		}

		if ( mode == "write" )
		{
			return writeBytes(parameter);
		}

		if ( mode == "sleep" )
		{
			std::this_thread::sleep_for(std::chrono::seconds{60});

			return 0;
		}

		if ( mode == "stdin" )
		{
			return reportStandardInput();
		}

		if ( mode == "lock" )
		{
			/* NOTE: The lock is released when this process ends: the exit code tells what the attempt found. */
			const auto lock = EmEn::Base::IO::FileLock::tryAcquire(EmEn::Base::IO::u8path(std::string{parameter}));

			switch ( lock.status() )
			{
				case EmEn::Base::IO::FileLockStatus::Acquired : return 10;
				case EmEn::Base::IO::FileLockStatus::Held : return 11;
				case EmEn::Base::IO::FileLockStatus::Failed : return 12;
				case EmEn::Base::IO::FileLockStatus::Empty : return 13;
			}

			return 2;
		}

#if !IS_WINDOWS
		if ( mode == "signal" )
		{
			static_cast< void >(std::raise(SIGTERM));

			return 4;
		}
#endif

		return 2;
	}
}

namespace EmEn::Base::Testing
{
	std::optional< int >
	runProcessTestChild (int argc, char * * argv) noexcept
	{
		if ( argc < 3 || argv == nullptr )
		{
			return std::nullopt;
		}

		const std::span< char * const > arguments{argv, static_cast< std::size_t >(argc)};

		if ( std::string_view{arguments[1]} != ProcessTestChildSwitch )
		{
			return std::nullopt;
		}

		return runMode(arguments);
	}

	std::filesystem::path
	testExecutablePath () noexcept
	{
#if IS_WINDOWS
		std::wstring buffer(32768, L'\0');
		const auto length = ::GetModuleFileNameW(nullptr, buffer.data(), static_cast< DWORD >(buffer.size()));

		if ( length == 0 || length >= buffer.size() )
		{
			return {};
		}

		buffer.resize(length);

		return std::filesystem::path{buffer};
#elif IS_MACOS
		uint32_t size = 0;

		static_cast< void >(::_NSGetExecutablePath(nullptr, &size));

		std::string buffer(size, '\0');

		if ( ::_NSGetExecutablePath(buffer.data(), &size) != 0 )
		{
			return {};
		}

		buffer.resize(std::char_traits< char >::length(buffer.c_str()));

		std::error_code error;
		auto canonical = std::filesystem::canonical(buffer, error);

		return error ? std::filesystem::path{} : canonical;
#else
		std::error_code error;
		auto path = std::filesystem::read_symlink("/proc/self/exe", error);

		return error ? std::filesystem::path{} : path;
#endif
	}
}
