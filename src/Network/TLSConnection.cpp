/*
 * src/Network/TLSConnection.cpp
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

#include "TLSConnection.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <chrono>
#include <compare>
#include <cstddef>
#include <memory>
#include <new>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

/* Third-party inclusions. LibreSSL, through its OpenSSL-compatible API. */
#include <openssl/ssl.h>

/* Third-party inclusions. */
#include <openssl/tls1.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

/* Local inclusions. */
#include "HappyEyeballs.hpp"
#include "IO/IO.hpp"
#include "Logging/Logging.hpp"

namespace EmEn::Base::Network
{
	namespace
	{
		constexpr auto Tag{"Network::TLSConnection"};
		constexpr size_t MaxProxyResponseSize{8192};

		/** @brief How long disconnect() waits for the peer's close_notify after sending its own. */
		constexpr std::chrono::milliseconds CloseNotifyGrace{200};
	}

	TLSConnection::TLSConnection (asio::ssl::context & tlsContext, const TLSConnectionOptions & options) noexcept
		: m_stream(m_ioContext, tlsContext),
		m_options(options)
	{

	}

	namespace
	{
		/**
		 * @brief Returns the host stripped of its IPv6 brackets, for the resolver and the
		 * certificate check.
		 * @note A URI carries an IPv6 literal bracketed ("[::1]") because the authority grammar
		 * needs it; getaddrinfo() and X509_check_ip() want the bare address.
		 */
		std::string
		unbracket (const std::string & host) noexcept
		{
			if ( host.size() >= 2 && host.front() == '[' && host.back() == ']' )
			{
				return host.substr(1, host.size() - 2);
			}

			return host;
		}

		/**
		 * @brief Returns whether a host is an IP literal rather than a name.
		 * @note RFC 6066 §3 forbids an IP literal in SNI, and an IP target must be verified
		 * against the certificate's iPAddress SAN (X509_check_ip), not X509_check_host.
		 */
		bool
		isIPLiteral (const std::string & host) noexcept
		{
			asio::error_code error;

			static_cast< void >(asio::ip::make_address(host, error));

			return !error;
		}
	}

	bool
	isPrivateNetworkAddress (const asio::ip::address & address) noexcept
	{
		asio::ip::address_v4 version4;

		if ( address.is_v6() )
		{
			const auto version6 = address.to_v6();

			if ( !version6.is_v4_mapped() )
			{
				const auto bytes = version6.to_bytes();

				/* ::1, fe80::/10, fc00::/7. */
				return version6.is_loopback() || ( bytes[0] == 0xFE && (bytes[1] & 0xC0) == 0x80 ) || (bytes[0] & 0xFE) == 0xFC;
			}

			version4 = asio::ip::make_address_v4(asio::ip::v4_mapped, version6);
		}
		else
		{
			version4 = address.to_v4();
		}

		const auto bytes = version4.to_bytes();

		/* 127/8, 10/8, 172.16/12, 192.168/16, 169.254/16. */
		return bytes[0] == 127 ||
			bytes[0] == 10 ||
			( bytes[0] == 172 && (bytes[1] & 0xF0) == 16 ) ||
			( bytes[0] == 192 && bytes[1] == 168 ) ||
			( bytes[0] == 169 && bytes[1] == 254 );
	}

	TLSConnection::~TLSConnection ()
	{
		this->disconnect();
	}

	std::chrono::milliseconds
	TLSConnection::capped (std::chrono::milliseconds timeout) const noexcept
	{
		if ( m_deadline == std::chrono::steady_clock::time_point::max() )
		{
			return timeout;
		}

		const auto now = std::chrono::steady_clock::now();

		if ( now >= m_deadline )
		{
			return std::chrono::milliseconds{0};
		}

		/* Rounded UP: a budget of 0.4 ms left must not become 0 and abort an operation that still has time. */
		return std::min(timeout, std::chrono::ceil< std::chrono::milliseconds >(m_deadline - now));
	}

	void
	TLSConnection::runWithTimeout (std::chrono::milliseconds timeout) noexcept
	{
		m_ioContext.restart();

		{
			/* A stop requested from ANOTHER thread ends the wait at once: asio::io_context::stop() is thread-safe, and it
			 * is the only thing that thread does to this connection. Requested already, the callback runs here and the
			 * loop below returns without waiting. The destructor of the callback waits for one in flight: past this
			 * scope nothing touches the context from elsewhere. */
			const std::stop_callback wake{m_stopToken, [this] () {
				m_ioContext.stop();
			}};

			m_ioContext.run_for(this->capped(timeout));
		}

		if ( m_stopToken.stop_requested() )
		{
			/* A context stopped from outside reads "stopped" like one which ran out of work. What is ready is served
			 * WITHOUT waiting, and the context then tells the truth: out of work — the operation completed, it keeps
			 * its result and its connection (a stop ends a wait, it never spoils an operation which had none) — or
			 * not, and the operation still pending is ended below, like on a timeout. */
			m_ioContext.restart();
			m_ioContext.poll();
		}

		if ( !m_ioContext.stopped() )
		{
			/* A timeout, or a stop: closing the socket completes the pending operation
			 * with asio::error::operation_aborted, then the context drains. */
			asio::error_code closeError;

			m_stream.lowest_layer().close(closeError);

			m_ioContext.run();
		}
	}

	void
	TLSConnection::reportTransportFailure (const std::string & message) const noexcept
	{
		if ( m_stopToken.stop_requested() )
		{
			return;
		}

		Logging::error(Tag, message);
	}

	bool
	TLSConnection::establishTcp (const std::string & host, uint16_t port, bool privateOnly) noexcept
	{
		/* Name resolution (async, under the connect timeout). */
		asio::ip::tcp::resolver resolver{m_ioContext};

		asio::error_code resolveError{asio::error::would_block};
		asio::ip::tcp::resolver::results_type endpoints;

		const auto resolvableHost = unbracket(host);

		resolver.async_resolve(resolvableHost, std::to_string(port), [&resolveError, &endpoints] (const asio::error_code & error, asio::ip::tcp::resolver::results_type results) {
			resolveError = error;
			endpoints = std::move(results);
		});

		this->runWithTimeout(m_options.connectTimeout);

		if ( resolveError || endpoints.empty() )
		{
			this->reportTransportFailure("establishTcp(), unable to resolve '" + host + "' : " + IO::systemErrorText(resolveError));

			return false;
		}

		/* ⚠️ EVERY address must be private, not just one: the race below may connect to any of them, and a DNS answer
		 * mixing a public address in would send the cleartext request to it. */
		std::vector< asio::ip::tcp::endpoint > resolved;
		resolved.reserve(endpoints.size());

		for ( const auto & entry : endpoints )
		{
			if ( privateOnly && !isPrivateNetworkAddress(entry.endpoint().address()) )
			{
				Logging::error(Tag, "establishTcp(), '" + host + "' resolves to the non-private address " + entry.endpoint().address().to_string() + ": refused without TLS.");

				return false;
			}

			resolved.push_back(entry.endpoint());
		}

		/* TCP connection (Happy Eyeballs, RFC 8305, under the connect timeout): a name answering IPv6 and IPv4 must
		 * not pay the whole failure of the first family — a refused ::1 costs ~2 s on Windows. */
		const auto ordered = interleaveAddressFamilies(resolved);
		const auto connectError = connectFirstReachable(m_ioContext, ordered, m_stream.next_layer(), this->capped(m_options.connectTimeout), m_stopToken);

		if ( connectError )
		{
			this->reportTransportFailure("establishTcp(), unable to reach '" + host + ':' + std::to_string(port) + "' : " + IO::systemErrorText(connectError));

			return false;
		}

		return true;
	}

	bool
	TLSConnection::tunnelThroughProxy (const std::string & targetHost, uint16_t targetPort) noexcept
	{
		/* Plaintext CONNECT over the raw socket (before any TLS). RFC 7230 §5.4: an IPv6
		 * literal keeps its brackets in an authority. The host itself was validated by
		 * URIDomain (no CR/LF/NUL can reach this request line). */
		const auto bare = unbracket(targetHost);
		const auto authority = ( bare.find(':') != std::string::npos ? '[' + bare + ']' : bare ) + ':' + std::to_string(targetPort);
		const auto request = "CONNECT " + authority + " HTTP/1.1\r\nHost: " + authority + "\r\n\r\n";

		asio::error_code writeError{asio::error::would_block};

		asio::async_write(m_stream.next_layer(), asio::buffer(request), [&writeError] (const asio::error_code & error, size_t /*transferred*/) {
			writeError = error;
		});

		this->runWithTimeout(m_options.writeTimeout);

		if ( writeError )
		{
			this->reportTransportFailure("tunnelThroughProxy(), unable to send the CONNECT request : " + IO::systemErrorText(writeError));

			return false;
		}

		/* Read the proxy response headers up to the blank line (bounded). */
		std::string response;

		while ( response.find("\r\n\r\n") == std::string::npos )
		{
			if ( response.size() >= MaxProxyResponseSize )
			{
				Logging::error(Tag, "tunnelThroughProxy(), the proxy response exceeds the size limit.");

				return false;
			}

			std::array< char, 512 > buffer{};

			asio::error_code readError{asio::error::would_block};
			size_t bytesRead = 0;

			m_stream.next_layer().async_read_some(asio::buffer(buffer), [&readError, &bytesRead] (const asio::error_code & error, size_t transferred) {
				readError = error;
				bytesRead = transferred;
			});

			this->runWithTimeout(m_options.readTimeout);

			if ( readError )
			{
				this->reportTransportFailure("tunnelThroughProxy(), unable to read the proxy response : " + IO::systemErrorText(readError));

				return false;
			}

			response.append(buffer.data(), bytesRead);
		}

		/* Status line: "HTTP/1.x NNN ...". A 2xx means the tunnel is open. */
		const auto firstSpace = response.find(' ');

		if ( firstSpace == std::string::npos || firstSpace + 4 > response.size() )
		{
			Logging::error(Tag, "tunnelThroughProxy(), malformed proxy response status line.");

			return false;
		}

		const auto statusText = response.substr(firstSpace + 1, 3);

		if ( statusText.empty() || statusText.front() != '2' )
		{
			Logging::error(Tag, "tunnelThroughProxy(), the proxy refused the tunnel (status " + statusText + ").");

			return false;
		}

		return true;
	}

	bool
	TLSConnection::performHandshake (const std::string & targetHost) noexcept
	{
		/* TLS setup: SNI, chain verification against the context trust store, and identity
		 * verification. Always enforced. */
		/* NOTE: not const: SSL_ctrl() takes the SNI name as a 'void *' it only reads (it copies it), so a mutable
		 * buffer is handed over without a const-dropping cast. */
		auto verifiedHost = unbracket(targetHost);
		const auto targetIsIP = isIPLiteral(verifiedHost);

		/* Protocol floor: TLS 1.2 (RFC 8996 deprecates TLS 1.0 and 1.1). Set on THIS connection's SSL object, never on
		 * the caller's shared context: every caller is covered, none can lower it, and the context stays untouched.
		 * Cipher policy: the TLS library's defaults (LibreSSL's TLS 1.3 suites and its DEFAULT list for TLS 1.2) —
		 * docs/plans/network-tls/README.md § Protocol floor. */
		if ( SSL_set_min_proto_version(m_stream.native_handle(), TLS1_2_VERSION) != 1 )
		{
			Logging::error(Tag, "performHandshake(), unable to set the TLS 1.2 protocol floor !");

			return false;
		}

		/* RFC 6066 §3: an IP literal must NOT be sent as SNI — some servers reject the
		 * handshake outright when it is. */
		/* NOTE: SSL_ctrl() is what OpenSSL's SSL_set_tlsext_host_name() macro expands to, minus its C-style
		 * '(char *)' cast of a const name. */
		if ( !targetIsIP && SSL_ctrl(m_stream.native_handle(), SSL_CTRL_SET_TLSEXT_HOSTNAME, TLSEXT_NAMETYPE_host_name, verifiedHost.data()) != 1 )
		{
			Logging::error(Tag, "performHandshake(), unable to set the SNI hostname '" + verifiedHost + "' !");

			return false;
		}

		asio::error_code setupError;

		m_stream.set_verify_mode(asio::ssl::verify_peer, setupError);

		if ( !setupError )
		{
			if ( targetIsIP )
			{
				/* An IP target is verified against the certificate's iPAddress SAN: X509_check_host,
				 * which asio::ssl::host_name_verification uses, would reject a correctly-issued
				 * IP-SAN certificate. Only the leaf (depth 0) carries the identity. */
				m_stream.set_verify_callback([verifiedHost] (bool preverified, asio::ssl::verify_context & context) {
					if ( !preverified )
					{
						return false;
					}

					if ( X509_STORE_CTX_get_error_depth(context.native_handle()) != 0 )
					{
						return true;
					}

					auto * certificate = X509_STORE_CTX_get_current_cert(context.native_handle());

					if ( certificate == nullptr )
					{
						return false;
					}

					return X509_check_ip_asc(certificate, verifiedHost.c_str(), 0) == 1;
				}, setupError);
			}
			else
			{
				m_stream.set_verify_callback(asio::ssl::host_name_verification{verifiedHost}, setupError);
			}
		}

		if ( setupError )
		{
			Logging::error(Tag, "performHandshake(), unable to configure the peer verification : " + IO::systemErrorText(setupError));

			return false;
		}

		/* TLS handshake (async, under the handshake timeout). */
		asio::error_code handshakeError{asio::error::would_block};

		m_stream.async_handshake(asio::ssl::stream_base::client, [&handshakeError] (const asio::error_code & error) {
			handshakeError = error;
		});

		this->runWithTimeout(m_options.handshakeTimeout);

		if ( handshakeError )
		{
			this->reportTransportFailure("performHandshake(), the TLS handshake with '" + targetHost + "' failed : " + IO::systemErrorText(handshakeError));

			return false;
		}

		return true;
	}

	bool
	TLSConnection::connect (const std::string & hostname, uint16_t port) noexcept
	{
		if ( m_connected )
		{
			Logging::error(Tag, "connect(), the connection is already established (single-use object) !");

			return false;
		}

		if ( !this->establishTcp(hostname, port) )
		{
			return false;
		}

		if ( !this->performHandshake(hostname) )
		{
			/* The peer was reached and refused us: that is not the same failure as never
			 * having reached it, and only the caller can act on the difference. */
			m_handshakeRefused = true;

			return false;
		}

		m_connected = true;

		return true;
	}

	bool
	TLSConnection::connectViaProxy (const std::string & proxyHost, uint16_t proxyPort, const std::string & targetHost, uint16_t targetPort) noexcept
	{
		if ( m_connected )
		{
			Logging::error(Tag, "connectViaProxy(), the connection is already established (single-use object) !");

			return false;
		}

		/* Reach the proxy, open the plaintext CONNECT tunnel to the target, then
		 * run the end-to-end TLS handshake with the target through the tunnel. */
		if ( !this->establishTcp(proxyHost, proxyPort) || !this->tunnelThroughProxy(targetHost, targetPort) )
		{
			return false;
		}

		if ( !this->performHandshake(targetHost) )
		{
			m_handshakeRefused = true;

			return false;
		}

		m_connected = true;

		return true;
	}

	bool
	TLSConnection::connectCleartextPrivate (const std::string & hostname, uint16_t port) noexcept
	{
		if ( m_connected )
		{
			Logging::error(Tag, "connectCleartextPrivate(), the connection is already established (single-use object) !");

			return false;
		}

		if ( !this->establishTcp(hostname, port, true) )
		{
			return false;
		}

		m_cleartext = true;
		m_connected = true;

		return true;
	}

	bool
	TLSConnection::write (const char * data, size_t size) noexcept
	{
		if ( !m_connected )
		{
			Logging::error(Tag, "write(), the connection is not established !");

			return false;
		}

		asio::error_code writeError{asio::error::would_block};
		size_t bytesWritten = 0;

		const auto onWritten = [&writeError, &bytesWritten] (const asio::error_code & error, size_t transferred) {
			writeError = error;
			bytesWritten = transferred;
		};

		if ( m_cleartext )
		{
			asio::async_write(m_stream.next_layer(), asio::buffer(data, size), onWritten);
		}
		else
		{
			asio::async_write(m_stream, asio::buffer(data, size), onWritten);
		}

		this->runWithTimeout(m_options.writeTimeout);

		if ( writeError || bytesWritten != size )
		{
			this->reportTransportFailure("write(), unable to send " + std::to_string(size) + " bytes : " + IO::systemErrorText(writeError));

			m_connected = false;

			return false;
		}

		return true;
	}

	std::optional< size_t >
	TLSConnection::read (char * buffer, size_t capacity) noexcept
	{
		if ( !m_connected )
		{
			Logging::error(Tag, "read(), the connection is not established !");

			return std::nullopt;
		}

		asio::error_code readError{asio::error::would_block};
		size_t bytesRead = 0;

		const auto onRead = [&readError, &bytesRead] (const asio::error_code & error, size_t transferred) {
			readError = error;
			bytesRead = transferred;
		};

		if ( m_cleartext )
		{
			m_stream.next_layer().async_read_some(asio::buffer(buffer, capacity), onRead);
		}
		else
		{
			m_stream.async_read_some(asio::buffer(buffer, capacity), onRead);
		}

		this->runWithTimeout(m_options.readTimeout);

		if ( !readError )
		{
			return bytesRead;
		}

		/* Clean end of stream: the peer sent close_notify (or the TCP stream ended after it). */
		if ( readError == asio::error::eof )
		{
			m_connected = false;

			return 0;
		}

		/* ⚠️ stream_truncated means the connection was cut WITHOUT close_notify — the signature of
		 * a truncation attack. Reporting it as a clean end lets a half-delivered body framed by
		 * "read until close" be accepted as complete. It is an error, not an end. */
		if ( readError == asio::ssl::error::stream_truncated )
		{
			m_connected = false;

			Logging::error(Tag, "read(), the peer closed the connection without close_notify: the response is truncated.");

			return std::nullopt;
		}

		this->reportTransportFailure("read(), unable to read from the peer : " + IO::systemErrorText(readError));

		m_connected = false;

		return std::nullopt;
	}

	bool
	TLSConnection::isOpenAndIdle () noexcept
	{
		if ( !m_connected )
		{
			return false;
		}

		auto & socket = m_stream.next_layer();
		asio::error_code error;

		socket.non_blocking(true, error);

		if ( error )
		{
			return false;
		}

		std::array< char, 1 > probe{};

		/* NOTE: The returned count is not needed: whatever arrived (a byte, or 0 at the end of the stream) disqualifies. */
		static_cast< void >(socket.receive(asio::buffer(probe), asio::socket_base::message_peek, error));

		asio::error_code restoreError;
		socket.non_blocking(false, restoreError);

		if ( (error == asio::error::would_block || error == asio::error::try_again) && !restoreError )
		{
			return true;
		}

		m_connected = false;

		return false;
	}

	void
	TLSConnection::disconnect () noexcept
	{
		if ( m_connected && !m_cleartext )
		{
			/* Best-effort TLS close_notify. Ours goes out at once; waiting for the peer's answer is NOT required (RFC 8446
			 * § 6.1), so it is bounded by a short grace: a kept-alive connection closed while the server still holds it
			 * open (the HTTPSClient pool's eviction) would otherwise hold its caller for the whole write timeout — 30 s
			 * per connection, measured 2026-10-07. */
			asio::error_code shutdownError{asio::error::would_block};

			m_stream.async_shutdown([&shutdownError] (const asio::error_code & error) {
				shutdownError = error;
			});

			this->runWithTimeout(std::min(m_options.writeTimeout, CloseNotifyGrace));

			m_connected = false;
		}

		if ( m_stream.lowest_layer().is_open() )
		{
			asio::error_code closeError;

			m_stream.lowest_layer().close(closeError);
		}

		m_connected = false;
	}
}
