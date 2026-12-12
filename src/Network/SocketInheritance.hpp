/*
 * src/Network/SocketInheritance.hpp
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

/* Third-party inclusions. */
#include "asio.hpp"
#include "Network/asio_throw_exception.hpp" // IWYU pragma: always_keep

namespace EmEn::Base::Network
{
	/**
	 * @brief Makes a native socket handle private to this process: a process started from here (a dialog, a desktop
	 * command, a tool) never inherits it. Without it, the child keeps the port bound or the connection open after this
	 * process ended (measured 2026-11-11: a dialog held a server's ports after the application was killed).
	 * @note POSIX: FD_CLOEXEC. Windows: the handle loses HANDLE_FLAG_INHERIT. asio opens its sockets without either.
	 * @param nativeHandle The native handle (a descriptor on POSIX, a SOCKET on Windows), widened.
	 * @return bool False when the system refused the change (the socket stays inheritable; the caller reports it).
	 */
	[[nodiscard]]
	bool preventHandleInheritance (std::uintptr_t nativeHandle) noexcept;

	/**
	 * @brief Makes an open asio socket or acceptor private to this process (preventHandleInheritance()).
	 * @note Call it right after the socket is opened (basic_socket::open(), an accepted socket, an acceptor's open()).
	 * @tparam socket_t An asio socket or acceptor type.
	 * @param socket The open socket.
	 * @return bool False when the socket is not open or the system refused the change.
	 */
	template< typename socket_t >
	[[nodiscard]]
	bool
	preventSocketInheritance (socket_t & socket) noexcept
	{
		if ( !socket.is_open() )
		{
			return false;
		}

		return preventHandleInheritance(static_cast< std::uintptr_t >(socket.native_handle()));
	}

	/**
	 * @brief Opens a TCP socket private to this process FROM ITS CREATION where the system allows it.
	 * @note Linux: the descriptor is created with SOCK_CLOEXEC — no instant exists where a process started by another
	 * thread could inherit it. Elsewhere: open(), then preventSocketInheritance(): a window remains between the two
	 * calls (macOS has neither SOCK_CLOEXEC nor accept4(); Windows' WSA_FLAG_NO_HANDLE_INHERIT is not used yet).
	 * Found 2026-12-01: an ASan run of the server's test saw an accepted socket still inheritable (2 in 1280 runs
	 * under load).
	 * @param socket A CLOSED socket.
	 * @param protocol The protocol (IPv4 or IPv6 TCP).
	 * @param error Set when the socket could not be opened.
	 * @return bool True when the socket is open AND private; false with error clear when it is open but stays
	 * inheritable (the caller reports it), false with error set when it is not open.
	 */
	[[nodiscard]]
	bool openPrivately (asio::ip::tcp::socket & socket, const asio::ip::tcp & protocol, asio::error_code & error) noexcept;

	/**
	 * @brief Opens a TCP acceptor private to this process FROM ITS CREATION where the system allows it.
	 * @note Same contract as the socket's overload.
	 * @param acceptor A CLOSED acceptor.
	 * @param protocol The protocol (IPv4 or IPv6 TCP).
	 * @param error Set when the acceptor could not be opened.
	 * @return bool True when open and private; false with error clear when open but inheritable; false with error set
	 * when not open.
	 */
	[[nodiscard]]
	bool openPrivately (asio::ip::tcp::acceptor & acceptor, const asio::ip::tcp & protocol, asio::error_code & error) noexcept;

	/**
	 * @brief Sets how an open acceptor shares its address, before bind(): a port another socket of this machine
	 * listens on is REFUSED, and this process can bind again at once after it closed its own (TIME_WAIT).
	 * @note POSIX: SO_REUSEADDR (it only lets a bind pass over the TIME_WAIT connections of a closed listener; a port
	 * another socket listens on is still refused). Windows: SO_EXCLUSIVEADDRUSE — there SO_REUSEADDR would let the bind
	 * SUCCEED on a port another non-exclusive socket holds, both then sharing it (owner decision 2026-12-11), and no
	 * fallback to another port could ever trigger. A Windows listener does not need SO_REUSEADDR for TIME_WAIT.
	 * @param acceptor An OPEN, not yet bound acceptor.
	 * @param error Set when the system refused the option (the caller may still bind; it reports it).
	 * @return bool
	 */
	bool setListeningAddressSharing (asio::ip::tcp::acceptor & acceptor, asio::error_code & error) noexcept;

#if IS_LINUX
	/**
	 * @brief Accepts ONE pending connection, private to this process from its creation (accept4() with SOCK_CLOEXEC).
	 * @note Linux only: elsewhere accept() hands over an inheritable descriptor, made private right after
	 * (preventSocketInheritance()). The acceptor must be in non-blocking mode (acceptor.non_blocking(true)): with nothing
	 * pending, the call answers would_block instead of waiting.
	 * @param acceptor The listening acceptor, non-blocking.
	 * @param socket A CLOSED socket of the same I/O context, which receives the connection.
	 * @param error Set on a failure: would_block / try_again (nothing pending), connection_aborted (the peer left before
	 * the accept), or the system's error.
	 * @return bool True when the socket holds the accepted connection.
	 */
	[[nodiscard]]
	bool acceptPrivately (asio::ip::tcp::acceptor & acceptor, asio::ip::tcp::socket & socket, asio::error_code & error) noexcept;
#endif
}
