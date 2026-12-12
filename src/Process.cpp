/*
 * src/Process.cpp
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

#include "Process.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

/* Local inclusions. */
#include "emeraude_platform.hpp"
#include "Logging/Logging.hpp"

#if IS_WINDOWS
	#ifndef WIN32_LEAN_AND_MEAN
	#define WIN32_LEAN_AND_MEAN
	#endif

	#include <Windows.h>

	#include "String.hpp"
#else
	#include <cerrno>
	#include <csignal>
	#include <cstdlib>

	#include <fcntl.h>
	#include <poll.h>
	#include <spawn.h>
	#include <sys/types.h>
	#include <sys/wait.h>
	#include <unistd.h>

	#if IS_MACOS
		#include <crt_externs.h>
	#endif
#endif

namespace
{
	using namespace EmEn::Base;

	/** @brief The log tag of this file. */
	constexpr auto LogTag{"Process"};

	/** @brief The longest a wait lasts between two checks of the stop token and the deadline. */
	constexpr std::chrono::milliseconds CheckInterval{50};

	/** @brief The size of one read from the output pipe. */
	constexpr std::size_t ReadChunkSize{4096};

	using Clock = std::chrono::steady_clock;

	/**
	 * @brief Returns how many of the next runs fail (failNextSpawnsForTesting()).
	 * @return std::atomic< uint32_t > &
	 */
	[[nodiscard]]
	std::atomic< uint32_t > &
	failingSpawns () noexcept
	{
		static std::atomic< uint32_t > counter{0};

		return counter;
	}

	/**
	 * @brief Consumes one forced failure, if any is pending.
	 * @return bool True when this run must fail.
	 */
	[[nodiscard]]
	bool
	consumeForcedFailure () noexcept
	{
		auto & counter = failingSpawns();
		auto pending = counter.load();

		while ( pending > 0 )
		{
			if ( counter.compare_exchange_weak(pending, pending - 1) )
			{
				return true;
			}
		}

		return false;
	}

	/**
	 * @brief Returns a path as UTF-8, for a log message.
	 * @param path A reference to a path.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string
	pathToUTF8 (const std::filesystem::path & path) noexcept
	{
#if IS_WINDOWS
		const auto & native = path.native();

		return String::utf16ToUTF8(std::u16string{native.begin(), native.end()});
#else
		return path.native();
#endif
	}

	/**
	 * @brief Returns a UTF-8 string as a path.
	 * @param UTF8String The string.
	 * @return std::filesystem::path
	 */
	[[nodiscard]]
	std::filesystem::path
	pathFromUTF8 (std::string_view UTF8String) noexcept
	{
#if IS_WINDOWS
		const auto UTF16String = String::utf8ToUTF16(UTF8String);

		return std::filesystem::path{std::wstring{UTF16String.begin(), UTF16String.end()}};
#else
		return std::filesystem::path{std::string{UTF8String}};
#endif
	}

	/**
	 * @brief Returns whether a path names a file runProcess() may start.
	 * @param path A reference to a path.
	 * @return bool
	 */
	[[nodiscard]]
	bool
	isRunnableFile (const std::filesystem::path & path) noexcept
	{
		std::error_code error;

		if ( !std::filesystem::is_regular_file(path, error) || error )
		{
			return false;
		}

#if IS_WINDOWS
		return true;
#else
		return ::access(path.c_str(), X_OK) == 0;
#endif
	}

	/**
	 * @brief Returns the absolute form of a path, or the path itself when the system cannot tell.
	 * @param path A reference to a path.
	 * @return std::filesystem::path
	 */
	[[nodiscard]]
	std::filesystem::path
	absoluteOf (const std::filesystem::path & path) noexcept
	{
		std::error_code error;
		auto absolute = std::filesystem::absolute(path, error);

		if ( error )
		{
			return path;
		}

		return absolute;
	}

	/**
	 * @brief Returns the milliseconds left before a deadline, at most CheckInterval, at least 0.
	 * @param deadline The deadline.
	 * @return std::chrono::milliseconds
	 */
	[[nodiscard]]
	std::chrono::milliseconds
	nextWait (Clock::time_point deadline) noexcept
	{
		const auto left = std::chrono::duration_cast< std::chrono::milliseconds >(deadline - Clock::now());

		return std::clamp(left, std::chrono::milliseconds{0}, CheckInterval);
	}

	/**
	 * @brief Keeps the output within its cap: what does not fit is dropped and the result marked truncated.
	 * @param result A reference to the result being built.
	 * @param maxBytes The cap.
	 * @param data The bytes just read.
	 * @param size Their count.
	 */
	void
	appendOutput (ProcessResult & result, std::size_t maxBytes, const char * data, std::size_t size) noexcept
	{
		const auto room = maxBytes - std::min(maxBytes, result.output.size());
		const auto kept = std::min(room, size);

		result.output.append(data, kept);

		if ( kept < size )
		{
			result.outputTruncated = true;
		}
	}

#if IS_WINDOWS
	/**
	 * @brief Owns a Windows handle.
	 */
	class OwnedHandle final
	{
		public:

			OwnedHandle () noexcept = default;

			explicit
			OwnedHandle (HANDLE handle) noexcept
				: m_handle(handle)
			{

			}

			OwnedHandle (const OwnedHandle &) = delete;
			OwnedHandle & operator= (const OwnedHandle &) = delete;
			OwnedHandle (OwnedHandle &&) = delete;
			OwnedHandle & operator= (OwnedHandle &&) = delete;

			~OwnedHandle ()
			{
				this->reset();
			}

			[[nodiscard]]
			HANDLE
			get () const noexcept
			{
				return m_handle;
			}

			[[nodiscard]]
			HANDLE *
			receive () noexcept
			{
				this->reset();

				return &m_handle;
			}

			[[nodiscard]]
			bool
			valid () const noexcept
			{
				return m_handle != nullptr && m_handle != INVALID_HANDLE_VALUE;
			}

			void
			reset () noexcept
			{
				if ( this->valid() )
				{
					::CloseHandle(m_handle);
				}

				m_handle = nullptr;
			}

		private:

			HANDLE m_handle{nullptr};
	};

	/**
	 * @brief Reads an environment variable as UTF-16.
	 * @param name The variable name.
	 * @return std::optional< std::wstring > Nothing when it is not set.
	 */
	[[nodiscard]]
	std::optional< std::wstring >
	readEnvironment (const wchar_t * name) noexcept
	{
		const auto size = ::GetEnvironmentVariableW(name, nullptr, 0);

		if ( size == 0 )
		{
			return std::nullopt;
		}

		std::wstring value(size, L'\0');
		const auto written = ::GetEnvironmentVariableW(name, value.data(), size);

		if ( written == 0 || written >= size )
		{
			return std::nullopt;
		}

		value.resize(written);

		return value;
	}

	/**
	 * @brief Splits a list on a separator, dropping the empty entries and the quotes around an entry.
	 * @param list The list.
	 * @param separator The separator.
	 * @return std::vector< std::wstring >
	 */
	[[nodiscard]]
	std::vector< std::wstring >
	splitList (const std::wstring & list, wchar_t separator) noexcept
	{
		std::vector< std::wstring > entries;
		std::size_t start = 0;

		while ( start <= list.size() )
		{
			const auto end = std::min(list.find(separator, start), list.size());
			auto entry = list.substr(start, end - start);

			if ( entry.size() >= 2 && entry.front() == L'"' && entry.back() == L'"' )
			{
				entry = entry.substr(1, entry.size() - 2);
			}

			if ( !entry.empty() )
			{
				entries.emplace_back(std::move(entry));
			}

			start = end + 1;
		}

		return entries;
	}

	/**
	 * @brief Returns whether a path names a batch file (.cmd or .bat, any case).
	 * @param path A reference to a path.
	 * @return bool
	 */
	[[nodiscard]]
	bool
	isBatchFile (const std::filesystem::path & path) noexcept
	{
		auto extension = path.extension().native();

		std::transform(extension.begin(), extension.end(), extension.begin(), [] (wchar_t character) {
			return (character >= L'A' && character <= L'Z') ? static_cast< wchar_t >(character - L'A' + L'a') : character;
		});

		return extension == L".cmd" || extension == L".bat";
	}

	/**
	 * @brief Appends one argument to a command line, quoted so that CommandLineToArgvW() (and the MSVC runtime) gives it
	 * back unchanged.
	 * @note D. Deschamps-Kraemer, "Everyone quotes command line arguments the wrong way", Microsoft, 2011:
	 * backslashes are literal except before a quote, where 2n backslashes give n and a following quote is literal when
	 * the count is odd.
	 * @param commandLine A reference to the command line.
	 * @param argument The argument, UTF-16.
	 */
	void
	appendQuotedArgument (std::wstring & commandLine, const std::wstring & argument) noexcept
	{
		if ( !commandLine.empty() )
		{
			commandLine.push_back(L' ');
		}

		if ( !argument.empty() && argument.find_first_of(L" \t\n\v\"") == std::wstring::npos )
		{
			commandLine.append(argument);

			return;
		}

		commandLine.push_back(L'"');

		for ( auto iterator = argument.begin(); ; ++iterator )
		{
			std::size_t backslashes = 0;

			while ( iterator != argument.end() && *iterator == L'\\' )
			{
				++iterator;
				++backslashes;
			}

			if ( iterator == argument.end() )
			{
				/* Doubled: the closing quote that follows must stay a quote. */
				commandLine.append(backslashes * 2, L'\\');

				break;
			}

			if ( *iterator == L'"' )
			{
				commandLine.append((backslashes * 2) + 1, L'\\');
				commandLine.push_back(L'"');
			}
			else
			{
				commandLine.append(backslashes, L'\\');
				commandLine.push_back(*iterator);
			}
		}

		commandLine.push_back(L'"');
	}

	/**
	 * @brief Kills a started program and reaps it.
	 * @param process The process handle.
	 */
	void
	killAndReap (HANDLE process) noexcept
	{
		::TerminateProcess(process, 1);
		::WaitForSingleObject(process, INFINITE);
	}

	/**
	 * @brief Returns the command line of a program: the program, then each argument, quoted for CommandLineToArgvW().
	 * @param executable The resolved program.
	 * @param arguments The arguments, UTF-8.
	 * @return std::wstring
	 */
	[[nodiscard]]
	std::wstring
	commandLineOf (const std::filesystem::path & executable, const std::vector< std::string > & arguments) noexcept
	{
		std::wstring commandLine;

		appendQuotedArgument(commandLine, executable.native());

		for ( const auto & argument : arguments )
		{
			const auto UTF16Argument = String::utf8ToUTF16(argument);

			appendQuotedArgument(commandLine, std::wstring{UTF16Argument.begin(), UTF16Argument.end()});
		}

		return commandLine;
	}

	/**
	 * @brief Creates the output pipe and the null input, then starts the program with only those two handles (Windows).
	 * @param executable The resolved program.
	 * @param options The run options.
	 * @param process A reference to the handle that receives the started program.
	 * @param readEnd A reference to the handle that receives the read end of the output pipe.
	 * @return bool False when the program could not be started (logged).
	 */
	[[nodiscard]]
	bool
	startProgram (const std::filesystem::path & executable, const ProcessOptions & options, OwnedHandle & process, OwnedHandle & readEnd) noexcept
	{
		/* The output pipe: the write end is inherited by the program alone, the read end stays here. */
		SECURITY_ATTRIBUTES inheritable{};
		inheritable.nLength = sizeof(SECURITY_ATTRIBUTES);
		inheritable.bInheritHandle = TRUE;

		OwnedHandle writeEnd;

		if ( ::CreatePipe(readEnd.receive(), writeEnd.receive(), &inheritable, 0) == FALSE ||
			::SetHandleInformation(readEnd.get(), HANDLE_FLAG_INHERIT, 0) == FALSE )
		{
			Logging::error(LogTag, "runProcess(), the output pipe could not be created (error " + std::to_string(::GetLastError()) + ") !");

			return false;
		}

		const OwnedHandle nullInput{::CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inheritable, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};

		if ( !nullInput.valid() )
		{
			Logging::error(LogTag, "runProcess(), the null device could not be opened (error " + std::to_string(::GetLastError()) + ") !");

			return false;
		}

		/* Only these two handles reach the program, whatever else this process holds inheritable. */
		std::array< HANDLE, 2 > inheritedHandles{nullInput.get(), writeEnd.get()};

		SIZE_T attributeListSize = 0;

		static_cast< void >(::InitializeProcThreadAttributeList(nullptr, 1, 0, &attributeListSize));

		/* NOTE: An opaque Win32 block of the size the system asked for; operator new aligns it for any type. */
		std::vector< std::byte > attributeListStorage(attributeListSize);
		auto * attributeList = reinterpret_cast< LPPROC_THREAD_ATTRIBUTE_LIST >(attributeListStorage.data());

		if ( ::InitializeProcThreadAttributeList(attributeList, 1, 0, &attributeListSize) == FALSE )
		{
			Logging::error(LogTag, "runProcess(), the handle list could not be prepared (error " + std::to_string(::GetLastError()) + ") !");

			return false;
		}

		struct AttributeListGuard final
		{
			LPPROC_THREAD_ATTRIBUTE_LIST list;

			/* NOTE: a constructor, not an aggregate: since C++20 any user-declared constructor (the deleted ones below
			 * included) makes a class a non-aggregate, so a brace-init from the pointer needs this (MSVC C2440). */
			explicit AttributeListGuard (LPPROC_THREAD_ATTRIBUTE_LIST value) noexcept
				: list{value}
			{

			}

			AttributeListGuard (const AttributeListGuard &) = delete;
			AttributeListGuard & operator= (const AttributeListGuard &) = delete;
			AttributeListGuard (AttributeListGuard &&) = delete;
			AttributeListGuard & operator= (AttributeListGuard &&) = delete;

			~AttributeListGuard ()
			{
				::DeleteProcThreadAttributeList(list);
			}
		} attributeListGuard{attributeList};

		if ( ::UpdateProcThreadAttribute(attributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inheritedHandles.data(), sizeof(inheritedHandles), nullptr, nullptr) == FALSE )
		{
			Logging::error(LogTag, "runProcess(), the handle list could not be set (error " + std::to_string(::GetLastError()) + ") !");

			return false;
		}

		STARTUPINFOEXW startup{};
		startup.StartupInfo.cb = sizeof(STARTUPINFOEXW);
		startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
		startup.StartupInfo.hStdInput = nullInput.get();
		startup.StartupInfo.hStdOutput = writeEnd.get();
		startup.StartupInfo.hStdError = writeEnd.get();
		startup.lpAttributeList = attributeList;

		PROCESS_INFORMATION information{};

		/* NOTE: CreateProcessW() may write into the command line buffer: a mutable copy. */
		auto commandLine = commandLineOf(executable, options.arguments);

		if ( ::CreateProcessW(executable.c_str(), commandLine.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr, &startup.StartupInfo, &information) == FALSE )
		{
			Logging::error(LogTag, "runProcess(), the system refused to start '" + pathToUTF8(executable) + "' (error " + std::to_string(::GetLastError()) + ") !");

			return false;
		}

		*process.receive() = information.hProcess;
		::CloseHandle(information.hThread);

		/* The program holds its own copies of the write end and of the null input, closed here when this function
		 * returns: the pipe reports its end once the program (and whatever it started with them) closes them. */
		return true;
	}

	/** @brief What one look at the output pipe found. */
	enum class PipeState : uint8_t
	{
		Data,   /* Bytes were read. */
		Empty,  /* Nothing to read now. */
		Closed  /* Every writer closed its end, or the pipe failed. */
	};

	/**
	 * @brief Reads what the pipe holds now, without blocking.
	 * @param readEnd The read end.
	 * @param result A reference to the result being built.
	 * @param maxBytes The output cap.
	 * @return PipeState
	 */
	[[nodiscard]]
	PipeState
	readAvailable (HANDLE readEnd, ProcessResult & result, std::size_t maxBytes) noexcept
	{
		DWORD available = 0;

		if ( ::PeekNamedPipe(readEnd, nullptr, 0, nullptr, &available, nullptr) == FALSE )
		{
			/* ERROR_BROKEN_PIPE: every writer closed its end, and nothing is left. */
			return PipeState::Closed;
		}

		if ( available == 0 )
		{
			return PipeState::Empty;
		}

		std::array< char, ReadChunkSize > buffer{};
		DWORD received = 0;
		const auto toRead = static_cast< DWORD >(std::min< std::size_t >(available, buffer.size()));

		if ( ::ReadFile(readEnd, buffer.data(), toRead, &received, nullptr) == FALSE || received == 0 )
		{
			return PipeState::Closed;
		}

		appendOutput(result, maxBytes, buffer.data(), received);

		return PipeState::Data;
	}

	/**
	 * @brief Collects the output of a started program until its end, its deadline or a stop request (Windows).
	 * @param executable The resolved program, for the messages.
	 * @param options The run options.
	 * @param stopToken The caller's stop token.
	 * @param process The started program.
	 * @param readEnd The read end of the pipe.
	 * @return ProcessResult
	 */
	[[nodiscard]]
	ProcessResult
	collectUntilEnd (const std::filesystem::path & executable, const ProcessOptions & options, const std::stop_token & stopToken, HANDLE process, HANDLE readEnd) noexcept
	{
		ProcessResult result;

		const auto deadline = Clock::now() + options.timeout;
		bool pipeOpen = true;

		while ( true )
		{
			if ( stopToken.stop_requested() )
			{
				killAndReap(process);
				result.outcome = ProcessOutcome::Stopped;

				return result;
			}

			if ( Clock::now() >= deadline )
			{
				killAndReap(process);
				Logging::warning(LogTag, "runProcess(), '" + pathToUTF8(executable) + "' ran longer than " + std::to_string(options.timeout.count()) + " ms: killed.");
				result.outcome = ProcessOutcome::TimedOut;

				return result;
			}

			if ( pipeOpen )
			{
				const auto state = readAvailable(readEnd, result, options.maxOutputBytes);

				if ( state == PipeState::Data )
				{
					continue;
				}

				pipeOpen = state != PipeState::Closed;
			}

			/* Nothing to read: wait for the program's end, one short step while the pipe is open. */
			const auto wait = static_cast< DWORD >(std::min(nextWait(deadline), pipeOpen ? std::chrono::milliseconds{10} : CheckInterval).count());

			if ( ::WaitForSingleObject(process, wait) != WAIT_OBJECT_0 )
			{
				continue;
			}

			/* Ended: what it wrote before is in the pipe; a program it started may keep the pipe open, so the drain
			 * stops at the first empty look. */
			while ( pipeOpen && readAvailable(readEnd, result, options.maxOutputBytes) == PipeState::Data )
			{
			}

			DWORD exitCode = 0;

			if ( ::GetExitCodeProcess(process, &exitCode) == FALSE )
			{
				Logging::error(LogTag, "runProcess(), the exit code of '" + pathToUTF8(executable) + "' could not be read (error " + std::to_string(::GetLastError()) + ") !");
				result.outcome = ProcessOutcome::SpawnFailed;

				return result;
			}

			result.exitCode = static_cast< int >(exitCode);
			result.outcome = ProcessOutcome::Exited;

			return result;
		}
	}

	/**
	 * @brief Starts the program and collects its output and its end (Windows).
	 * @param executable The resolved program.
	 * @param options The run options.
	 * @param stopToken The caller's stop token.
	 * @return ProcessResult
	 */
	[[nodiscard]]
	ProcessResult
	spawnAndCollect (const std::filesystem::path & executable, const ProcessOptions & options, const std::stop_token & stopToken) noexcept
	{
		OwnedHandle process;
		OwnedHandle readEnd;

		if ( !startProgram(executable, options, process, readEnd) )
		{
			return {};
		}

		return collectUntilEnd(executable, options, stopToken, process.get(), readEnd.get());
	}
#else
	/**
	 * @brief Owns a POSIX file descriptor.
	 */
	class OwnedDescriptor final
	{
		public:

			OwnedDescriptor () noexcept = default;

			OwnedDescriptor (const OwnedDescriptor &) = delete;
			OwnedDescriptor & operator= (const OwnedDescriptor &) = delete;
			OwnedDescriptor (OwnedDescriptor &&) = delete;
			OwnedDescriptor & operator= (OwnedDescriptor &&) = delete;

			~OwnedDescriptor ()
			{
				this->reset();
			}

			[[nodiscard]]
			int
			get () const noexcept
			{
				return m_descriptor;
			}

			void
			reset (int descriptor = -1) noexcept
			{
				if ( m_descriptor >= 0 )
				{
					::close(m_descriptor);
				}

				m_descriptor = descriptor;
			}

		private:

			int m_descriptor{-1};
	};

	/**
	 * @brief Owns a posix_spawn_file_actions_t.
	 */
	struct FileActions final
	{
		posix_spawn_file_actions_t actions{};
		bool initialized{false};

		FileActions () noexcept
			: initialized(::posix_spawn_file_actions_init(&actions) == 0)
		{

		}

		FileActions (const FileActions &) = delete;
		FileActions & operator= (const FileActions &) = delete;
		FileActions (FileActions &&) = delete;
		FileActions & operator= (FileActions &&) = delete;

		~FileActions ()
		{
			if ( initialized )
			{
				::posix_spawn_file_actions_destroy(&actions);
			}
		}
	};

	/**
	 * @brief Owns a posix_spawnattr_t.
	 */
	struct SpawnAttributes final
	{
		posix_spawnattr_t attributes{};
		bool initialized{false};

		SpawnAttributes () noexcept
			: initialized(::posix_spawnattr_init(&attributes) == 0)
		{

		}

		SpawnAttributes (const SpawnAttributes &) = delete;
		SpawnAttributes & operator= (const SpawnAttributes &) = delete;
		SpawnAttributes (SpawnAttributes &&) = delete;
		SpawnAttributes & operator= (SpawnAttributes &&) = delete;

		~SpawnAttributes ()
		{
			if ( initialized )
			{
				::posix_spawnattr_destroy(&attributes);
			}
		}
	};

	/**
	 * @brief Returns the environment of this process, given to the program.
	 * @return char * const *
	 */
	[[nodiscard]]
	char * const *
	currentEnvironment () noexcept
	{
#if IS_MACOS
		/* NOTE: A shared library on macOS cannot reach 'environ' directly (Apple, environ(7)). */
		return *::_NSGetEnviron();
#else
		return ::environ;
#endif
	}

	/**
	 * @brief Moves a descriptor above the three standard ones, keeping it close-on-exec.
	 * @note A pipe end that landed on 0, 1 or 2 (the caller closed a standard stream) would be overwritten by the
	 * program's own redirections.
	 * @param descriptor A reference to the owned descriptor.
	 * @return bool False when it could not be moved.
	 */
	[[nodiscard]]
	bool
	moveAboveStandardStreams (OwnedDescriptor & descriptor) noexcept
	{
		if ( descriptor.get() > STDERR_FILENO )
		{
			return true;
		}

		const auto moved = ::fcntl(descriptor.get(), F_DUPFD_CLOEXEC, STDERR_FILENO + 1);

		if ( moved < 0 )
		{
			return false;
		}

		descriptor.reset(moved);

		return true;
	}

	/**
	 * @brief Creates the output pipe, both ends close-on-exec.
	 * @param readEnd A reference to the read end.
	 * @param writeEnd A reference to the write end.
	 * @return bool
	 */
	[[nodiscard]]
	bool
	createPipe (OwnedDescriptor & readEnd, OwnedDescriptor & writeEnd) noexcept
	{
		std::array< int, 2 > descriptors{-1, -1};

#if IS_LINUX
		if ( ::pipe2(descriptors.data(), O_CLOEXEC) != 0 )
		{
			return false;
		}

		readEnd.reset(descriptors[0]);
		writeEnd.reset(descriptors[1]);
#else
		/* NOTE: macOS has no pipe2(): a program another thread starts between these calls inherits the pipe for its
		 * life (a pipe end kept open only delays the end-of-output this function also detects by the reaping). */
		if ( ::pipe(descriptors.data()) != 0 )
		{
			return false;
		}

		readEnd.reset(descriptors[0]);
		writeEnd.reset(descriptors[1]);

		if ( ::fcntl(readEnd.get(), F_SETFD, FD_CLOEXEC) != 0 || ::fcntl(writeEnd.get(), F_SETFD, FD_CLOEXEC) != 0 )
		{
			return false;
		}
#endif

		if ( !moveAboveStandardStreams(readEnd) || !moveAboveStandardStreams(writeEnd) )
		{
			return false;
		}

		/* The read end never blocks: the loop polls it, and drains it after the program ended. */
		const auto flags = ::fcntl(readEnd.get(), F_GETFL);

		return flags >= 0 && ::fcntl(readEnd.get(), F_SETFL, flags | O_NONBLOCK) == 0;
	}

	/**
	 * @brief Reads everything the pipe holds now, without blocking.
	 * @param readEnd The read end.
	 * @param result A reference to the result being built.
	 * @param maxBytes The output cap.
	 * @return bool False once the pipe reported its end (every writer closed it) or failed.
	 */
	[[nodiscard]]
	bool
	drainPipe (int readEnd, ProcessResult & result, std::size_t maxBytes) noexcept
	{
		std::array< char, ReadChunkSize > buffer{};

		while ( true )
		{
			const auto received = ::read(readEnd, buffer.data(), buffer.size());

			if ( received > 0 )
			{
				appendOutput(result, maxBytes, buffer.data(), static_cast< std::size_t >(received));

				continue;
			}

			if ( received == 0 )
			{
				return false;
			}

			if ( errno == EINTR )
			{
				continue;
			}

			/* NOTE: The same value on Linux and macOS, two values on some systems. */
#if EAGAIN == EWOULDBLOCK
			return errno == EAGAIN;
#else
			return errno == EAGAIN || errno == EWOULDBLOCK;
#endif
		}
	}

	/**
	 * @brief Waits for a program's end, retrying on a signal.
	 * @param pid The program.
	 * @param status A reference to the status read.
	 * @param flags 0 or WNOHANG.
	 * @return pid_t waitpid()'s result.
	 */
	[[nodiscard]]
	pid_t
	waitFor (pid_t pid, int & status, int flags) noexcept
	{
		while ( true )
		{
			const auto reaped = ::waitpid(pid, &status, flags);

			if ( reaped >= 0 || errno != EINTR )
			{
				return reaped;
			}
		}
	}

	/**
	 * @brief Kills a started program and reaps it.
	 * @param pid The program.
	 */
	void
	killAndReap (pid_t pid) noexcept
	{
		int status = 0;

		::kill(pid, SIGKILL);
		static_cast< void >(waitFor(pid, status, 0));
	}

	/**
	 * @brief Prepares the redirections and the signals of the program, then starts it (POSIX).
	 * @param executable The resolved program.
	 * @param options The run options.
	 * @param writeEnd The pipe end the program writes both its streams into.
	 * @return std::optional< pid_t > The program, or nothing when it could not be started (logged).
	 */
	[[nodiscard]]
	std::optional< pid_t >
	startProgram (const std::filesystem::path & executable, const ProcessOptions & options, int writeEnd) noexcept
	{
		FileActions fileActions;
		SpawnAttributes spawnAttributes;

		if ( !fileActions.initialized || !spawnAttributes.initialized )
		{
			Logging::error(LogTag, "runProcess(), the spawn attributes could not be prepared !");

			return std::nullopt;
		}

		/* The program reads the null device and writes both streams into the pipe. Every other descriptor of this
		 * process is close-on-exec, or closed by POSIX_SPAWN_CLOEXEC_DEFAULT on macOS. */
		if ( ::posix_spawn_file_actions_addopen(&fileActions.actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0) != 0 ||
			::posix_spawn_file_actions_adddup2(&fileActions.actions, writeEnd, STDOUT_FILENO) != 0 ||
			::posix_spawn_file_actions_adddup2(&fileActions.actions, writeEnd, STDERR_FILENO) != 0 )
		{
			Logging::error(LogTag, "runProcess(), the redirections could not be prepared !");

			return std::nullopt;
		}

		/* The program starts with no blocked signal and the usual dispositions, whatever this process changed (an
		 * application ignores SIGPIPE, for one). */
		sigset_t emptyMask;
		sigset_t defaultSignals;

		static_cast< void >(sigemptyset(&emptyMask));
		static_cast< void >(sigemptyset(&defaultSignals));

		for ( const auto signalNumber : {SIGPIPE, SIGINT, SIGTERM, SIGHUP, SIGQUIT, SIGCHLD, SIGUSR1, SIGUSR2, SIGALRM} )
		{
			static_cast< void >(sigaddset(&defaultSignals, signalNumber));
		}

#if IS_MACOS
		constexpr auto spawnFlags = static_cast< short >(POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_CLOEXEC_DEFAULT);
#else
		constexpr auto spawnFlags = static_cast< short >(POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF);
#endif

		if ( ::posix_spawnattr_setsigmask(&spawnAttributes.attributes, &emptyMask) != 0 ||
			::posix_spawnattr_setsigdefault(&spawnAttributes.attributes, &defaultSignals) != 0 ||
			::posix_spawnattr_setflags(&spawnAttributes.attributes, spawnFlags) != 0 )
		{
			Logging::error(LogTag, "runProcess(), the spawn attributes could not be set !");

			return std::nullopt;
		}

		/* argv: the program, its arguments, a terminating null. posix_spawn() does not write into them. */
		std::string programName = executable.native();
		std::vector< std::string > argumentStorage = options.arguments;
		std::vector< char * > argv;

		argv.reserve(argumentStorage.size() + 2);
		argv.push_back(programName.data());

		for ( auto & argument : argumentStorage )
		{
			argv.push_back(argument.data());
		}

		argv.push_back(nullptr);

		pid_t pid = -1;

		if ( const auto spawnError = ::posix_spawn(&pid, executable.c_str(), &fileActions.actions, &spawnAttributes.attributes, argv.data(), currentEnvironment()); spawnError != 0 )
		{
			Logging::error(LogTag, "runProcess(), the system refused to start '" + pathToUTF8(executable) + "' (errno " + std::to_string(spawnError) + ") !");

			return std::nullopt;
		}

		return pid;
	}

	/**
	 * @brief Waits for output at most one short step, and reads what came.
	 * @param readEnd The read end of the pipe.
	 * @param pipeOpen Whether the pipe can still bring output.
	 * @param deadline The run's deadline.
	 * @param result A reference to the result being built.
	 * @param maxBytes The output cap.
	 * @return bool Whether the pipe can still bring output afterwards.
	 */
	[[nodiscard]]
	bool
	waitForOutput (int readEnd, bool pipeOpen, Clock::time_point deadline, ProcessResult & result, std::size_t maxBytes) noexcept
	{
		/* NOTE: A short wait while the pipe is open: the program may end while a program it started keeps the pipe
		 * open, and only the reaping tells. */
		const auto wait = static_cast< int >(std::min(nextWait(deadline), std::chrono::milliseconds{10}).count());

		if ( !pipeOpen )
		{
			static_cast< void >(::poll(nullptr, 0, wait));

			return false;
		}

		pollfd watched{};
		watched.fd = readEnd;
		watched.events = POLLIN;

		const auto ready = ::poll(&watched, 1, wait);

		if ( ready > 0 )
		{
			return drainPipe(readEnd, result, maxBytes);
		}

		return ready == 0 || errno == EINTR;
	}

	/**
	 * @brief Collects the output of a started program until its end, its deadline or a stop request (POSIX).
	 * @param executable The resolved program, for the messages.
	 * @param options The run options.
	 * @param stopToken The caller's stop token.
	 * @param pid The started program.
	 * @param readEnd The read end of the pipe.
	 * @return ProcessResult
	 */
	[[nodiscard]]
	ProcessResult
	collectUntilEnd (const std::filesystem::path & executable, const ProcessOptions & options, const std::stop_token & stopToken, pid_t pid, const OwnedDescriptor & readEnd) noexcept
	{
		ProcessResult result;

		const auto deadline = Clock::now() + options.timeout;
		bool pipeOpen = true;

		while ( true )
		{
			if ( stopToken.stop_requested() )
			{
				killAndReap(pid);
				result.outcome = ProcessOutcome::Stopped;

				return result;
			}

			if ( Clock::now() >= deadline )
			{
				killAndReap(pid);
				Logging::warning(LogTag, "runProcess(), '" + pathToUTF8(executable) + "' ran longer than " + std::to_string(options.timeout.count()) + " ms: killed.");
				result.outcome = ProcessOutcome::TimedOut;

				return result;
			}

			pipeOpen = waitForOutput(readEnd.get(), pipeOpen, deadline, result, options.maxOutputBytes);

			int status = 0;
			const auto reaped = waitFor(pid, status, WNOHANG);

			if ( reaped == 0 )
			{
				continue;
			}

			if ( reaped < 0 )
			{
				/* ECHILD: this process ignores SIGCHLD, so the system reaped the program and dropped its status. */
				Logging::error(LogTag, "runProcess(), the end of '" + pathToUTF8(executable) + "' could not be read (errno " + std::to_string(errno) + ") !");
				result.outcome = ProcessOutcome::SpawnFailed;

				return result;
			}

			/* Ended: what it wrote before is in the pipe. */
			if ( pipeOpen )
			{
				static_cast< void >(drainPipe(readEnd.get(), result, options.maxOutputBytes));
			}

			if ( WIFEXITED(status) )
			{
				result.exitCode = WEXITSTATUS(status);
			}
			else if ( WIFSIGNALED(status) )
			{
				result.exitCode = -WTERMSIG(status);
			}

			result.outcome = ProcessOutcome::Exited;

			return result;
		}
	}

	/**
	 * @brief Starts the program and collects its output and its end (POSIX).
	 * @param executable The resolved program.
	 * @param options The run options.
	 * @param stopToken The caller's stop token.
	 * @return ProcessResult
	 */
	[[nodiscard]]
	ProcessResult
	spawnAndCollect (const std::filesystem::path & executable, const ProcessOptions & options, const std::stop_token & stopToken) noexcept
	{
		OwnedDescriptor readEnd;
		OwnedDescriptor writeEnd;

		if ( !createPipe(readEnd, writeEnd) )
		{
			Logging::error(LogTag, "runProcess(), the output pipe could not be created (errno " + std::to_string(errno) + ") !");

			return {};
		}

		const auto pid = startProgram(executable, options, writeEnd.get());

		if ( !pid.has_value() )
		{
			return {};
		}

		/* The program holds its own copy: the pipe reports its end once the program (and whatever it started with
		 * that descriptor) closes it. */
		writeEnd.reset();

		return collectUntilEnd(executable, options, stopToken, *pid, readEnd);
	}
#endif

	/**
	 * @brief Checks the options at the trust boundary.
	 * @param options A reference to the options.
	 * @return bool
	 */
	[[nodiscard]]
	bool
	validOptions (const ProcessOptions & options) noexcept
	{
		if ( options.executable.empty() )
		{
			Logging::error(LogTag, "runProcess(), no executable given !");

			return false;
		}

		if ( options.timeout.count() <= 0 )
		{
			Logging::error(LogTag, "runProcess(), the timeout must be positive !");

			return false;
		}

		if ( options.maxOutputBytes == 0 )
		{
			Logging::error(LogTag, "runProcess(), the output cap must be positive !");

			return false;
		}

		const auto holdsNul = [] (const std::string & argument) {
			return argument.find('\0') != std::string::npos;
		};

		if ( std::ranges::any_of(options.arguments, holdsNul) )
		{
			Logging::error(LogTag, "runProcess(), an argument holds a NUL character !");

			return false;
		}

		return true;
	}
}

namespace EmEn::Base
{
	std::optional< std::filesystem::path >
	findExecutable (std::string_view name) noexcept
	{
		if ( name.empty() || name.find('\0') != std::string_view::npos )
		{
			return std::nullopt;
		}

		const auto requested = pathFromUTF8(name);

		/* A name with a directory is a path, never searched. */
		if ( requested.has_parent_path() || requested.is_absolute() )
		{
#if IS_WINDOWS
			if ( !requested.has_extension() )
			{
				const auto extensions = splitList(readEnvironment(L"PATHEXT").value_or(L".COM;.EXE;.BAT;.CMD"), L';');

				for ( const auto & extension : extensions )
				{
					auto candidate = requested;

					candidate += extension;

					if ( isRunnableFile(candidate) )
					{
						return absoluteOf(candidate);
					}
				}

				return std::nullopt;
			}
#endif

			if ( isRunnableFile(requested) )
			{
				return absoluteOf(requested);
			}

			return std::nullopt;
		}

#if IS_WINDOWS
		const auto pathVariable = readEnvironment(L"PATH");

		if ( !pathVariable )
		{
			return std::nullopt;
		}

		const auto extensions = splitList(readEnvironment(L"PATHEXT").value_or(L".COM;.EXE;.BAT;.CMD"), L';');

		for ( const auto & directory : splitList(*pathVariable, L';') )
		{
			const std::filesystem::path base{directory};

			/* A relative entry would search the current directory: never implicitly. */
			if ( !base.is_absolute() )
			{
				continue;
			}

			if ( requested.has_extension() )
			{
				if ( auto candidate = base / requested; isRunnableFile(candidate) )
				{
					return candidate;
				}

				continue;
			}

			for ( const auto & extension : extensions )
			{
				auto candidate = base / requested;

				candidate += extension;

				if ( isRunnableFile(candidate) )
				{
					return candidate;
				}
			}
		}
#else
		const auto * pathVariable = std::getenv("PATH");

		if ( pathVariable == nullptr )
		{
			return std::nullopt;
		}

		const std::string_view list{pathVariable};
		std::size_t start = 0;

		while ( start <= list.size() )
		{
			const auto end = std::min(list.find(':', start), list.size());
			const auto directory = list.substr(start, end - start);

			start = end + 1;

			/* An empty or relative entry would search the current directory: never implicitly. */
			if ( directory.empty() || directory.front() != '/' )
			{
				continue;
			}

			if ( auto candidate = std::filesystem::path{std::string{directory}} / requested; isRunnableFile(candidate) )
			{
				return candidate;
			}
		}
#endif

		return std::nullopt;
	}

	ProcessResult
	runProcess (const ProcessOptions & options, const std::stop_token & stopToken) noexcept
	{
		if ( consumeForcedFailure() )
		{
			Logging::error(LogTag, "runProcess(), the system refused to start the program (forced by the test seam) !");

			return {};
		}

		if ( !validOptions(options) )
		{
			return {};
		}

		/* A bare name is searched in PATH; anything with a directory is taken as given (findExecutable()). */
		const auto & requested = options.executable;
		const auto executable = findExecutable(pathToUTF8(requested));

		if ( !executable )
		{
			Logging::warning(LogTag, "runProcess(), no program '" + pathToUTF8(requested) + "' to run.");

			ProcessResult result;
			result.outcome = ProcessOutcome::NotFound;

			return result;
		}

#if IS_WINDOWS
		if ( isBatchFile(*executable) )
		{
			Logging::error(LogTag, "runProcess(), '" + pathToUTF8(*executable) + "' is a batch file: it only runs through cmd.exe, whose quoting lets an argument inject a command. Refused.");

			return {};
		}
#endif

		return spawnAndCollect(*executable, options, stopToken);
	}

	void
	failNextSpawnsForTesting (uint32_t count) noexcept
	{
		failingSpawns().store(count);
	}
}
