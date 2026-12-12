/*
 * src/Network/SocketInheritance.cpp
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

#include "Network/SocketInheritance.hpp"

/* Project configuration. */
#include "emeraude_platform.hpp"

/* STL inclusions. */
#include <cerrno>

/* Third-party inclusions. */
#if IS_WINDOWS
	#ifndef WIN32_LEAN_AND_MEAN
	#define WIN32_LEAN_AND_MEAN
	#endif
	#include <Windows.h>
#else
	#include <fcntl.h>
	#include <sys/socket.h>
	#include <unistd.h>
#endif

namespace EmEn::Base::Network
{
	bool
	preventHandleInheritance (std::uintptr_t nativeHandle) noexcept
	{
#if IS_WINDOWS
		/* NOTE: A SOCKET is a kernel handle: SetHandleInformation() is the documented way to drop its inheritance. */
		return SetHandleInformation(reinterpret_cast< HANDLE >(nativeHandle), HANDLE_FLAG_INHERIT, 0) != 0;
#else
		const auto descriptor = static_cast< int >(nativeHandle);

		/* NOTE: fcntl() is the POSIX interface for descriptor flags (a C variadic call, the only one there is). */
		const int flags = ::fcntl(descriptor, F_GETFD);

		if ( flags < 0 )
		{
			return false;
		}

		return (flags & FD_CLOEXEC) != 0 || ::fcntl(descriptor, F_SETFD, flags | FD_CLOEXEC) == 0;
#endif
	}

	namespace
	{
		/**
		 * @brief Opens an asio socket or acceptor, private from its creation on Linux, made private right after elsewhere.
		 * @tparam socket_t An asio TCP socket or acceptor.
		 * @param socket A closed socket or acceptor.
		 * @param protocol The protocol.
		 * @param error Set when it could not be opened.
		 * @return bool True when open and private.
		 */
		template< typename socket_t >
		[[nodiscard]]
		bool
		openPrivatelyImpl (socket_t & socket, const asio::ip::tcp & protocol, asio::error_code & error) noexcept
		{
			error.clear();

#if IS_LINUX
			/* NOTE: SOCK_CLOEXEC at creation: the descriptor is never inheritable, not even for an instant. */
			const int descriptor = ::socket(protocol.family(), protocol.type() | SOCK_CLOEXEC, protocol.protocol());

			if ( descriptor < 0 )
			{
				error = asio::error_code{errno, asio::error::get_system_category()};

				return false;
			}

			socket.assign(protocol, descriptor, error);

			if ( error )
			{
				::close(descriptor);

				return false;
			}

			return true;
#else
			socket.open(protocol, error);

			if ( error )
			{
				return false;
			}

			return preventSocketInheritance(socket);
#endif
		}
	}

	bool
	openPrivately (asio::ip::tcp::socket & socket, const asio::ip::tcp & protocol, asio::error_code & error) noexcept
	{
		return openPrivatelyImpl(socket, protocol, error);
	}

	bool
	openPrivately (asio::ip::tcp::acceptor & acceptor, const asio::ip::tcp & protocol, asio::error_code & error) noexcept
	{
		return openPrivatelyImpl(acceptor, protocol, error);
	}

	bool
	setListeningAddressSharing (asio::ip::tcp::acceptor & acceptor, asio::error_code & error) noexcept
	{
		error.clear();

#if IS_WINDOWS
		using exclusive_address_use = asio::detail::socket_option::boolean< SOL_SOCKET, SO_EXCLUSIVEADDRUSE >;

		acceptor.set_option(exclusive_address_use(true), error);
#else
		acceptor.set_option(asio::socket_base::reuse_address(true), error);
#endif

		return !error;
	}

#if IS_LINUX
	bool
	acceptPrivately (asio::ip::tcp::acceptor & acceptor, asio::ip::tcp::socket & socket, asio::error_code & error) noexcept
	{
		error.clear();

		const auto protocol = acceptor.local_endpoint(error).protocol();

		if ( error )
		{
			return false;
		}

		/* NOTE: accept4() with SOCK_CLOEXEC: the connection is never inheritable, not even for an instant. */
		const int descriptor = ::accept4(acceptor.native_handle(), nullptr, nullptr, SOCK_CLOEXEC);

		if ( descriptor < 0 )
		{
			error = asio::error_code{errno, asio::error::get_system_category()};

			return false;
		}

		socket.assign(protocol, descriptor, error);

		if ( error )
		{
			::close(descriptor);

			return false;
		}

		return true;
	}
#endif
}
