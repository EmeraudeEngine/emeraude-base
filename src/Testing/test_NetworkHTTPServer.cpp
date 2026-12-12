/*
 * src/Testing/test_NetworkHTTPServer.cpp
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

#include <gtest/gtest.h>

/* Project configuration. */
#include "emeraude_platform.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cerrno>
#include <atomic>
#include <chrono>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "asio.hpp"
#if !IS_WINDOWS
	#include <arpa/inet.h>
	#include <fcntl.h>
	#include <netinet/in.h>
	#include <sys/socket.h>
#endif

/* Local inclusions. */
#include "DiagnosticsCapture.hpp"
#include "IO/IO.hpp"
#include "Logging/Severity.hpp"
#include "Network/GracefulCloser.hpp"
#include "Network/HTTPSClient.hpp"
#include "Network/HTTPServer.hpp"
#include "Network/TLSConnection.hpp"
#include "Network/URI.hpp"
#include "TemporaryPath.hpp"

using namespace EmEn::Base::Network;

namespace
{
	/** @brief A parsed raw response. */
	struct RawResponse
	{
		int status{0};
		std::string head;
		std::string body;
	};

	/**
	 * @brief Sends raw bytes to 127.0.0.1:port and reads until the server closes.
	 * @param port The port.
	 * @param request The raw request bytes.
	 * @return std::string Everything the server sent.
	 */
	std::string
	rawExchange (uint16_t port, std::string_view request)
	{
		asio::io_context ioContext;
		asio::ip::tcp::socket socket{ioContext};
		asio::error_code ec;

		socket.connect(asio::ip::tcp::endpoint{asio::ip::make_address("127.0.0.1"), port}, ec);

		if ( ec )
		{
			return {};
		}

		static_cast< void >(asio::write(socket, asio::buffer(request.data(), request.size()), ec));

		std::string received;
		std::array< char, 65536 > buffer{};

		while ( true )
		{
			const auto bytes = socket.read_some(asio::buffer(buffer), ec);

			received.append(buffer.data(), bytes);

			if ( ec )
			{
				break;
			}
		}

		return received;
	}

	/** @brief What a client read until the end of the stream, and HOW the stream ended. */
	struct RawEnding
	{
		std::string received;
		/** @brief asio::error::eof for a graceful close (FIN); connection_reset / broken_pipe for a RST. */
		asio::error_code end;
		/** @brief The second of two writes sent after the end, 50 ms apart: fails once the server has reset. */
		asio::error_code lateWrite;
	};

	/**
	 * @brief Connects, sends raw bytes at once, waits, then reads until the server closes, and says HOW the stream
	 * ended. A server that closes while some of those bytes are still unread sends a RST instead of a FIN (RFC 1122
	 * § 4.2.2.13): Linux then ends the read on connection_reset, and Windows may even discard what it had received.
	 * @param port The port.
	 * @param request The bytes sent at once.
	 * @param delay The wait before reading (the server answers and closes meanwhile).
	 * @param afterEnd Bytes written twice after the end, 50 ms apart (a client still sending its body): a server
	 * draining them keeps both writes alive; a server that reset makes the second one fail. Default none.
	 * @return RawEnding
	 */
	RawEnding
	rawExchangeEnding (uint16_t port, std::string_view request, std::chrono::milliseconds delay, std::string_view afterEnd = {})
	{
		asio::io_context ioContext;
		asio::ip::tcp::socket socket{ioContext};
		asio::error_code ec;

		socket.connect(asio::ip::tcp::endpoint{asio::ip::make_address("127.0.0.1"), port}, ec);

		if ( ec )
		{
			return {.received = {}, .end = ec, .lateWrite = {}};
		}

		static_cast< void >(asio::write(socket, asio::buffer(request.data(), request.size()), ec));

		std::this_thread::sleep_for(delay);

		RawEnding ending;
		std::array< char, 65536 > buffer{};

		while ( true )
		{
			const auto bytes = socket.read_some(asio::buffer(buffer), ec);

			ending.received.append(buffer.data(), bytes);

			if ( ec )
			{
				ending.end = ec;

				break;
			}
		}

		if ( !afterEnd.empty() )
		{
			static_cast< void >(asio::write(socket, asio::buffer(afterEnd.data(), afterEnd.size()), ending.lateWrite));
			std::this_thread::sleep_for(std::chrono::milliseconds{50});
			static_cast< void >(asio::write(socket, asio::buffer(afterEnd.data(), afterEnd.size()), ending.lateWrite));
		}

		return ending;
	}

	/**
	 * @brief Splits the first response of a raw stream.
	 * @param raw The raw bytes.
	 * @return RawResponse
	 */
	RawResponse
	firstResponse (const std::string & raw)
	{
		RawResponse response;

		if ( raw.size() < 12 || !raw.starts_with("HTTP/1.1 ") )
		{
			return response;
		}

		for ( size_t index = 9; index < 12; ++index )
		{
			if ( raw[index] < '0' || raw[index] > '9' )
			{
				return response;
			}

			response.status = (response.status * 10) + (raw[index] - '0');
		}

		const auto headEnd = raw.find("\r\n\r\n");

		if ( headEnd == std::string::npos )
		{
			return response;
		}

		response.head = raw.substr(0, headEnd + 2);
		response.body = raw.substr(headEnd + 4);

		return response;
	}

	/**
	 * @brief Returns a GET request for 127.0.0.1:port.
	 * @param port The port.
	 * @param target The target.
	 * @param extraHeaders Complete header lines.
	 * @return std::string
	 */
	std::string
	get (uint16_t port, std::string_view target, std::string_view extraHeaders = {})
	{
		return "GET " + std::string{target} + " HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) + "\r\n" + std::string{extraHeaders} + "Connection: close\r\n\r\n";
	}

	/** @brief Options for a loopback test server: an ephemeral port, short timeouts. */
	HTTPServerOptions
	testOptions ()
	{
		HTTPServerOptions options;
		options.address = "127.0.0.1";
		options.port = 0;
		options.name = "Test server";
		options.requestTimeoutSeconds = 2;
		options.idleTimeoutSeconds = 2;

		return options;
	}

	/** @brief A handler answering "hello" with the request's path in a header. */
	void
	helloHandler (const std::shared_ptr< HTTPServerConnection > & connection)
	{
		connection->respond(200, "text/plain", "hello", "X-Path: " + connection->request().path() + "\r\n");
	}

	/**
	 * @brief Writes a file of 'size' bytes, byte i = i * 7 mod 251.
	 * @param size The size.
	 * @return std::filesystem::path
	 */
	std::filesystem::path
	patternFile (size_t size)
	{
		auto filepath = EmEn::Base::Testing::uniqueTemporaryPath("emeraude-httpserver-test-" + std::to_string(size) + ".bin");
		std::string content(size, '\0');

		for ( size_t index = 0; index < size; ++index )
		{
			content[index] = static_cast< char >((index * 7) % 251);
		}

		std::ofstream file{filepath, std::ios::binary | std::ios::trunc};
		file.write(content.data(), static_cast< std::streamsize >(content.size()));

		return filepath;
	}
}

TEST(NetworkHTTPServer, ByteRangeParsing)
{
	using Range = std::optional< std::pair< uint64_t, uint64_t > >;

	bool unsatisfiable = false;

	EXPECT_EQ(parseByteRange("bytes=10-19", 100, unsatisfiable), (Range{{10, 10}}));
	EXPECT_EQ(parseByteRange("bytes=90-", 100, unsatisfiable), (Range{{90, 10}}));
	/* The last position is clamped to the size. */
	EXPECT_EQ(parseByteRange("bytes=90-500", 100, unsatisfiable), (Range{{90, 10}}));
	/* A suffix: the last N bytes, clamped. */
	EXPECT_EQ(parseByteRange("bytes=-30", 100, unsatisfiable), (Range{{70, 30}}));
	EXPECT_EQ(parseByteRange("bytes=-500", 100, unsatisfiable), (Range{{0, 100}}));
	EXPECT_FALSE(unsatisfiable);

	/* Unsatisfiable: past the end, an empty suffix. */
	EXPECT_FALSE(parseByteRange("bytes=100-", 100, unsatisfiable).has_value());
	EXPECT_TRUE(unsatisfiable);
	EXPECT_FALSE(parseByteRange("bytes=-0", 100, unsatisfiable).has_value());
	EXPECT_TRUE(unsatisfiable);

	/* Ignored (the whole file is served): malformed, another unit, several ranges, a sign, an overflow. */
	for ( const auto * const value : {"bytes=20-10", "items=0-1", "bytes=0-1,5-6", "bytes=+1-2", "bytes=a-b", "bytes=", "bytes=99999999999999999999-"} )
	{
		EXPECT_FALSE(parseByteRange(value, 100, unsatisfiable).has_value()) << value;
		EXPECT_FALSE(unsatisfiable) << value;
	}
}

TEST(NetworkHTTPServer, AnswersOnLoopback)
{
	HTTPServer server{testOptions()};

	ASSERT_TRUE(server.start(helloHandler));
	ASSERT_NE(server.port(), 0);
	EXPECT_EQ(server.baseURL(), "http://127.0.0.1:" + std::to_string(server.port()));

	const auto response = firstResponse(rawExchange(server.port(), get(server.port(), "/a/b?x=1")));

	EXPECT_EQ(response.status, 200);
	EXPECT_EQ(response.body, "hello");
	EXPECT_NE(response.head.find("X-Path: /a/b\r\n"), std::string::npos);
	EXPECT_NE(response.head.find("Content-Length: 5\r\n"), std::string::npos);

	server.stop();
	EXPECT_FALSE(server.isRunning());
	EXPECT_EQ(server.port(), 0);
}

#if !IS_WINDOWS
namespace
{
	/** @brief What a descriptor of this process is, for the close-on-exec test. */
	struct LocalSocket
	{
		bool listening{false};
		bool closeOnExec{false};
	};

	/**
	 * @brief Finds the IPv4 TCP sockets of this process whose LOCAL port is the given one.
	 * @param port The local port.
	 * @return std::vector< LocalSocket >
	 */
	std::vector< LocalSocket >
	socketsOnLocalPort (uint16_t port)
	{
		std::vector< LocalSocket > found;

		for ( int descriptor = 3; descriptor < 4096; ++descriptor )
		{
			const int flags = ::fcntl(descriptor, F_GETFD);

			if ( flags < 0 )
			{
				continue;
			}

			sockaddr_in address{};
			socklen_t length = sizeof(address);

			if ( ::getsockname(descriptor, reinterpret_cast< sockaddr * >(&address), &length) != 0 || address.sin_family != AF_INET || ntohs(address.sin_port) != port )
			{
				continue;
			}

			/* NOTE: A listening socket has no peer (ENOTCONN); an accepted one has. Not SO_ACCEPTCONN: XNU does not answer
			 * it through getsockopt() (ENOPROTOOPT on every socket, macOS-PA 2026-11-12). */
			sockaddr_in peer{};
			socklen_t peerLength = sizeof(peer);
			const bool listening = ::getpeername(descriptor, reinterpret_cast< sockaddr * >(&peer), &peerLength) != 0 && errno == ENOTCONN;

			found.push_back({.listening = listening, .closeOnExec = (flags & FD_CLOEXEC) != 0});
		}

		return found;
	}

	/**
	 * @brief Waits (2 s at most) until the server's side of a client connection shows on the port, then lists the
	 * sockets on it.
	 * @note Linux: read as soon as the accepted socket shows — it is private FROM ITS CREATION (accept4() with
	 * SOCK_CLOEXEC, Network::acceptPrivately()). Elsewhere no system call accepts atomically (XNU has no accept4()):
	 * the server makes the socket private right AFTER the accept, so the wait also lasts until every socket on the
	 * port is private — the test then checks "private once handed to the server", and a socket never made private
	 * still fails at the end of the wait. Owner decision 2026-12-01 (macOS: 34 failures in 300 without that wait).
	 * @param port The server's port.
	 * @return std::vector< LocalSocket >
	 */
	std::vector< LocalSocket >
	socketsOnceAccepted (uint16_t port)
	{
		std::vector< LocalSocket > sockets;

		for ( int attempt = 0; attempt < 200; ++attempt )
		{
			sockets = socketsOnLocalPort(port);

			const bool accepted = std::ranges::any_of(sockets, [] (const auto & socket) { return !socket.listening; });
#if IS_LINUX
			const bool settled = accepted;
#else
			const bool settled = accepted && std::ranges::all_of(sockets, &LocalSocket::closeOnExec);
#endif

			if ( settled )
			{
				break;
			}

			std::this_thread::sleep_for(std::chrono::milliseconds{10});
		}

		return sockets;
	}
}

/* A process the engine starts (a dialog, a desktop command) must never inherit a server socket: it would keep the port
 * after the engine stops (measured 2026-11-11: a zenity dialog held the console and MCP ports). */
TEST(NetworkHTTPServer, SocketsAreNotInheritedByChildProcesses)
{
	HTTPServer server{testOptions()};

	ASSERT_TRUE(server.start(helloHandler));

	const auto port = server.port();

	/* A client connection held open: the server side of it is an accepted socket. */
	asio::io_context ioContext;
	asio::ip::tcp::socket client{ioContext};
	asio::error_code error;
	client.connect({asio::ip::make_address("127.0.0.1"), port}, error);

	ASSERT_FALSE(error) << error.message();

	const auto sockets = socketsOnceAccepted(port);
	const auto listening = std::ranges::count_if(sockets, &LocalSocket::listening);
	const auto inherited = std::ranges::count_if(sockets, [] (const LocalSocket & socket) { return !socket.closeOnExec; });

	ASSERT_EQ(listening, 1);
	ASSERT_GE(std::ssize(sockets) - listening, 1);

	EXPECT_EQ(inherited, 0) << inherited << " of the " << sockets.size() << " server sockets (the listening one and the accepted ones) are inherited by child processes";

	client.close(error);
	server.stop();
}
#endif

TEST(NetworkHTTPServer, RefusesForeignHostAndOrigin)
{
	HTTPServer server{testOptions()};

	ASSERT_TRUE(server.start(helloHandler));

	const auto port = server.port();
	const auto foreignHost = "GET / HTTP/1.1\r\nHost: attacker.example:" + std::to_string(port) + "\r\nConnection: close\r\n\r\n";

	EXPECT_EQ(firstResponse(rawExchange(port, foreignHost)).status, 403);
	EXPECT_EQ(firstResponse(rawExchange(port, get(port, "/", "Origin: http://attacker.example\r\n"))).status, 403);
	EXPECT_EQ(firstResponse(rawExchange(port, get(port, "/", "Origin: http://127.0.0.1:" + std::to_string(port) + "\r\n"))).status, 200);
}

TEST(NetworkHTTPServer, BearerToken)
{
	auto options = testOptions();
	options.bearerToken = "s3cret";

	HTTPServer server{options};

	ASSERT_TRUE(server.start(helloHandler));

	const auto port = server.port();
	const auto refused = firstResponse(rawExchange(port, get(port, "/")));

	EXPECT_EQ(refused.status, 401);
	EXPECT_NE(refused.head.find("WWW-Authenticate: Bearer\r\n"), std::string::npos);
	EXPECT_EQ(firstResponse(rawExchange(port, get(port, "/", "Authorization: Bearer s3creT\r\n"))).status, 401);
	EXPECT_EQ(firstResponse(rawExchange(port, get(port, "/", "Authorization: Bearer s3cret!\r\n"))).status, 401);
	EXPECT_EQ(firstResponse(rawExchange(port, get(port, "/", "Authorization: Bearer s3cret\r\n"))).status, 200);
}

TEST(NetworkHTTPServer, NonLoopbackNeedsAToken)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	auto options = testOptions();
	options.address = "0.0.0.0";

	HTTPServer refused{options};
	EXPECT_FALSE(refused.start(helloHandler));
	EXPECT_FALSE(refused.isRunning());

	options.address = "not-an-address";

	HTTPServer invalid{options};
	EXPECT_FALSE(invalid.start(helloHandler));

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "HTTPServer"), 2U);
	EXPECT_EQ(captured.countWithoutDebug(), 2U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(NetworkHTTPServer, RefusesSmugglingAndBadFraming)
{
	auto options = testOptions();
	options.maxBodyBytes = 64;

	HTTPServer server{options};

	ASSERT_TRUE(server.start(helloHandler));

	const auto port = server.port();
	const auto host = "Host: 127.0.0.1:" + std::to_string(port) + "\r\n";

	/* Two Content-Length, two Host, two Range: refused, never chosen between. */
	EXPECT_EQ(firstResponse(rawExchange(port, "POST / HTTP/1.1\r\n" + host + "Content-Length: 1\r\nContent-Length: 2\r\n\r\nab")).status, 400);
	EXPECT_EQ(firstResponse(rawExchange(port, "GET / HTTP/1.1\r\n" + host + host + "\r\n")).status, 400);
	EXPECT_EQ(firstResponse(rawExchange(port, "GET / HTTP/1.1\r\n" + host + "Range: bytes=0-1\r\nRange: bytes=2-3\r\n\r\n")).status, 400);
	/* No chunked bodies. */
	EXPECT_EQ(firstResponse(rawExchange(port, "POST / HTTP/1.1\r\n" + host + "Transfer-Encoding: chunked\r\n\r\n0\r\n\r\n")).status, 501);
	/* A POST says its length; a length is digits only and bounded. */
	EXPECT_EQ(firstResponse(rawExchange(port, "POST / HTTP/1.1\r\n" + host + "\r\n")).status, 411);
	EXPECT_EQ(firstResponse(rawExchange(port, "POST / HTTP/1.1\r\n" + host + "Content-Length: -1\r\n\r\n")).status, 400);
	EXPECT_EQ(firstResponse(rawExchange(port, "POST / HTTP/1.1\r\n" + host + "Content-Length: 65\r\n\r\n")).status, 413);
	/* A malformed request line, an unknown version. */
	EXPECT_EQ(firstResponse(rawExchange(port, "GET\r\n" + host + "\r\n")).status, 400);
	EXPECT_EQ(firstResponse(rawExchange(port, "GET / HTTP/2.0\r\n" + host + "\r\n")).status, 400);
}

TEST(NetworkHTTPServer, RefusesOversizedHead)
{
	auto options = testOptions();
	options.maxHeaderBytes = 256;
	options.maxBodyBytes = 16;

	HTTPServer server{options};

	ASSERT_TRUE(server.start(helloHandler));

	const auto port = server.port();
	const auto request = "GET / HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) + "\r\nX-Padding: " + std::string(1024, 'a') + "\r\n\r\n";

	EXPECT_EQ(firstResponse(rawExchange(port, request)).status, 431);
}

TEST(NetworkHTTPServer, KeepAliveServesPipelinedRequests)
{
	HTTPServer server{testOptions()};

	ASSERT_TRUE(server.start(helloHandler));

	const auto port = server.port();
	const auto host = "Host: 127.0.0.1:" + std::to_string(port) + "\r\n";
	const auto raw = rawExchange(port, "GET /one HTTP/1.1\r\n" + host + "\r\nGET /two HTTP/1.1\r\n" + host + "Connection: close\r\n\r\n");

	EXPECT_NE(raw.find("X-Path: /one\r\n"), std::string::npos);
	EXPECT_NE(raw.find("X-Path: /two\r\n"), std::string::npos);
	EXPECT_NE(raw.find("Connection: keep-alive\r\n"), std::string::npos);
}

TEST(NetworkHTTPServer, ServesFilesWithRanges)
{
	/* Larger than one chunk (256 KiB), not a multiple of it. */
	constexpr size_t Size{(600 * 1024) + 13};
	const auto filepath = patternFile(Size);

	std::string expected;
	{
		std::ifstream file{filepath, std::ios::binary};
		expected.assign(std::istreambuf_iterator< char >{file}, std::istreambuf_iterator< char >{});
	}
	ASSERT_EQ(expected.size(), Size);

	HTTPServer server{testOptions()};

	ASSERT_TRUE(server.start([&filepath] (const std::shared_ptr< HTTPServerConnection > & connection) {
		if ( connection->request().path() == "/missing" )
		{
			connection->respondFile(EmEn::Base::IO::u8path(EmEn::Base::IO::toU8String(filepath) + ".absent"), "application/octet-stream");

			return;
		}

		connection->respondFile(filepath, "application/octet-stream");
	}));

	const auto port = server.port();

	const auto whole = firstResponse(rawExchange(port, get(port, "/file")));
	EXPECT_EQ(whole.status, 200);
	EXPECT_NE(whole.head.find("Accept-Ranges: bytes\r\n"), std::string::npos);
	EXPECT_NE(whole.head.find("Content-Length: " + std::to_string(Size) + "\r\n"), std::string::npos);
	EXPECT_TRUE(whole.body == expected);

	const auto middle = firstResponse(rawExchange(port, get(port, "/file", "Range: bytes=262140-262150\r\n")));
	EXPECT_EQ(middle.status, 206);
	EXPECT_NE(middle.head.find("Content-Range: bytes 262140-262150/" + std::to_string(Size) + "\r\n"), std::string::npos);
	EXPECT_EQ(middle.body, expected.substr(262140, 11));

	const auto tail = firstResponse(rawExchange(port, get(port, "/file", "Range: bytes=-7\r\n")));
	EXPECT_EQ(tail.status, 206);
	EXPECT_EQ(tail.body, expected.substr(Size - 7));

	const auto resumed = firstResponse(rawExchange(port, get(port, "/file", "Range: bytes=1000-\r\n")));
	EXPECT_EQ(resumed.status, 206);
	EXPECT_TRUE(resumed.body == expected.substr(1000));

	const auto beyond = firstResponse(rawExchange(port, get(port, "/file", "Range: bytes=" + std::to_string(Size) + "-\r\n")));
	EXPECT_EQ(beyond.status, 416);
	EXPECT_NE(beyond.head.find("Content-Range: bytes */" + std::to_string(Size) + "\r\n"), std::string::npos);

	/* An If-Range needs a validator this server does not emit: the whole file. */
	EXPECT_EQ(firstResponse(rawExchange(port, get(port, "/file", "Range: bytes=0-1\r\nIf-Range: \"x\"\r\n"))).status, 200);

	const auto head = firstResponse(rawExchange(port, "HEAD /file HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) + "\r\nConnection: close\r\n\r\n"));
	EXPECT_EQ(head.status, 200);
	EXPECT_NE(head.head.find("Content-Length: " + std::to_string(Size) + "\r\n"), std::string::npos);
	EXPECT_TRUE(head.body.empty());

	EXPECT_EQ(firstResponse(rawExchange(port, get(port, "/missing"))).status, 404);

	server.stop();

	std::error_code ec;
	std::filesystem::remove(filepath, ec);
}

TEST(NetworkHTTPServer, AnswersFromAnotherThreadThroughPost)
{
	HTTPServer server{testOptions()};
	std::weak_ptr< HTTPServerConnection > pending;
	std::atomic< bool > received{false};

	ASSERT_TRUE(server.start([&pending, &received] (const std::shared_ptr< HTTPServerConnection > & connection) {
		pending = connection;
		received = true;
	}));

	const auto port = server.port();

	std::thread worker{[&server, &pending, &received] () {
		while ( !received )
		{
			std::this_thread::sleep_for(std::chrono::milliseconds{5});
		}

		server.post([&pending] () {
			if ( const auto connection = pending.lock() )
			{
				connection->respond(200, "application/json", "{}");
			}
		});
	}};

	const auto response = firstResponse(rawExchange(port, get(port, "/")));

	worker.join();

	EXPECT_EQ(response.status, 200);
	EXPECT_EQ(response.body, "{}");
}

TEST(NetworkHTTPServer, StreamsGetTheirLastWordsAtShutdown)
{
	HTTPServer server{testOptions()};
	std::atomic< uint64_t > closedId{0};
	std::atomic< bool > streaming{false};

	ASSERT_TRUE(server.start(
		[&streaming] (const std::shared_ptr< HTTPServerConnection > & connection) {
			connection->startStream("text/event-stream", "Cache-Control: no-cache\r\n", ":\n\n", 15);
			connection->sendStream("data: first\n\n");
			streaming = true;
		},
		[] (HTTPServerConnection & connection) {
			connection.writeNowAndClose("data: last\n\n");
		},
		[&closedId] (uint64_t id) {
			closedId = id;
		}
	));

	const auto port = server.port();

	std::thread stopper{[&server, &streaming] () {
		while ( !streaming )
		{
			std::this_thread::sleep_for(std::chrono::milliseconds{5});
		}

		std::this_thread::sleep_for(std::chrono::milliseconds{100});
		server.stop();
	}};

	const auto raw = rawExchange(port, get(port, "/events"));

	stopper.join();

	EXPECT_EQ(firstResponse(raw).status, 200);
	EXPECT_NE(raw.find("Content-Type: text/event-stream\r\n"), std::string::npos);
	EXPECT_EQ(raw.find("Content-Length"), std::string::npos);
	EXPECT_NE(raw.find("data: first\n\n"), std::string::npos);
	EXPECT_NE(raw.find("data: last\n\n"), std::string::npos);
	EXPECT_NE(closedId.load(), 0U);
}

TEST(NetworkHTTPServer, BoundsConnections)
{
	auto options = testOptions();
	options.maxConnections = 1;
	/* The idle holder must outlive the refused attempt (see RefusalAtTheCapEndsWithAFin). */
	options.idleTimeoutSeconds = 30;

	HTTPServer server{options};

	ASSERT_TRUE(server.start(helloHandler));

	const auto port = server.port();

	/* A first client holds the only slot, idle. */
	asio::io_context ioContext;
	asio::ip::tcp::socket holder{ioContext};
	asio::error_code ec;
	holder.connect(asio::ip::tcp::endpoint{asio::ip::make_address("127.0.0.1"), port}, ec);
	ASSERT_FALSE(ec);

	/* NOTE: the accept of the holder runs on the network thread; leave it the time to register. */
	std::this_thread::sleep_for(std::chrono::milliseconds{100});

	EXPECT_EQ(firstResponse(rawExchange(port, get(port, "/"))).status, 503);

	holder.close(ec);
}

TEST(NetworkHTTPServer, RefusalAtTheCapEndsWithAFin)
{
	auto options = testOptions();
	options.maxConnections = 1;
	/* The idle holder must outlive every refused attempt: with the 2 s of testOptions(), the server closed it while a
	 * slow runner was still refusing (GitHub macOS, 14 of 20 attempts in 2 s, 2026-10-13), and the slot it freed
	 * answered 200. */
	options.idleTimeoutSeconds = 30;

	HTTPServer server{options};

	ASSERT_TRUE(server.start(helloHandler));

	const auto port = server.port();

	asio::io_context ioContext;
	asio::ip::tcp::socket holder{ioContext};
	asio::error_code ec;
	holder.connect(asio::ip::tcp::endpoint{asio::ip::make_address("127.0.0.1"), port}, ec);
	ASSERT_FALSE(ec);

	std::this_thread::sleep_for(std::chrono::milliseconds{100});

	/* The 503 path never reads the request: closing with it unread is a RST, and on Windows a RST discards the 503 the
	 * client has not read yet (BoundsConnections failed 3 % there, 2026-10-06). The stream must end with a FIN. The
	 * request may still be in flight when the server refuses: repeated, so that at least some runs have it unread. */
	for ( int attempt = 0; attempt < 20; ++attempt )
	{
		const auto ending = rawExchangeEnding(port, get(port, "/"), std::chrono::milliseconds{20});

		EXPECT_EQ(firstResponse(ending.received).status, 503);
		EXPECT_EQ(ending.end, asio::error::eof) << "attempt " << attempt << ": " << ending.end.message();
	}

	holder.close(ec);
}

TEST(NetworkHTTPServer, RefusedBodyEndsWithAFin)
{
	auto options = testOptions();
	options.maxBodyBytes = 1024;

	HTTPServer server{options};

	ASSERT_TRUE(server.start(helloHandler));

	const auto port = server.port();
	/* The client refused at its head keeps sending its body, as a real one does. A server closing at once resets the
	 * connection (the FIN of its shutdown comes first, so Linux still reads the 413 then EOF, but Windows may discard
	 * the 413 on that RST); a graceful close keeps reading — under the drain bound (64 KiB) — so the client's writes
	 * after the 413 succeed. */
	const auto request = "POST /upload HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) + "\r\nContent-Length: 1000000\r\n\r\n" + std::string(4096, 'x');

	const auto ending = rawExchangeEnding(port, request, std::chrono::milliseconds{100}, std::string(4096, 'y'));

	EXPECT_EQ(firstResponse(ending.received).status, 413);
	EXPECT_EQ(ending.end, asio::error::eof) << ending.end.message();
	EXPECT_FALSE(ending.lateWrite) << ending.lateWrite.message();
}

namespace
{
	/**
	 * @brief A connected loopback pair on one io_context: the server side and the client side.
	 * @param ioContext A reference to the io_context.
	 * @param server A reference to the server-side socket to fill.
	 * @param client A reference to the client-side socket to fill.
	 * @return bool
	 */
	bool
	loopbackPair (asio::io_context & ioContext, asio::ip::tcp::socket & server, asio::ip::tcp::socket & client)
	{
		asio::error_code ec;
		asio::ip::tcp::acceptor acceptor{ioContext};
		const asio::ip::tcp::endpoint endpoint{asio::ip::make_address("127.0.0.1"), 0};

		acceptor.open(endpoint.protocol(), ec);
		acceptor.bind(endpoint, ec);
		acceptor.listen(1, ec);
		client.connect(acceptor.local_endpoint(ec), ec);
		acceptor.accept(server, ec);

		return !ec && server.is_open() && client.is_open();
	}
}

TEST(NetworkGracefulCloser, AFinishedSocketStopsCountingAtOnce)
{
	asio::io_context ioContext;
	asio::ip::tcp::socket server{ioContext};
	asio::ip::tcp::socket client{ioContext};

	ASSERT_TRUE(loopbackPair(ioContext, server, client));

	GracefulCloser closer{1};

	closer.close(std::move(server));

	EXPECT_EQ(closer.lingering(), 1U);

	/* The client closes: the closer's drain reads EOF and finishes. ONE handler only — the cancelled deadline's handler,
	 * which still holds the lingering socket, has not run yet. A finished socket must not count against the cap any more:
	 * it did until 2026-10-06, and a refusal right behind it fell back to an immediate close, a RST (Windows 19/50, macOS
	 * 4 %, BoundsConnections' follow-up test). */
	asio::error_code ec;
	client.close(ec);

	ASSERT_EQ(ioContext.run_one(), 1U);

	EXPECT_EQ(closer.lingering(), 0U);

	ioContext.run();
}

TEST(NetworkGracefulCloser, BeyondTheCapClosesAtOnce)
{
	asio::io_context ioContext;
	asio::ip::tcp::socket serverA{ioContext};
	asio::ip::tcp::socket clientA{ioContext};
	asio::ip::tcp::socket serverB{ioContext};
	asio::ip::tcp::socket clientB{ioContext};

	ASSERT_TRUE(loopbackPair(ioContext, serverA, clientA));
	ASSERT_TRUE(loopbackPair(ioContext, serverB, clientB));

	GracefulCloser closer{1, std::chrono::milliseconds{200}};

	closer.close(std::move(serverA));
	closer.close(std::move(serverB));

	/* A lingers (its client is still open); B, beyond the cap of 1, was closed at once. */
	EXPECT_EQ(closer.lingering(), 1U);

	/* A's deadline closes it, without its client ever closing. */
	ioContext.run_for(std::chrono::milliseconds{1000});

	EXPECT_EQ(closer.lingering(), 0U);

	asio::error_code ec;
	clientA.close(ec);
	clientB.close(ec);
}

TEST(NetworkHTTPServer, PrivateNetworkAddresses)
{
	const auto isPrivate = [] (const char * text) {
		return isPrivateNetworkAddress(asio::ip::make_address(text));
	};

	for ( const auto * const address : {"127.0.0.1", "127.255.255.254", "10.0.0.1", "10.255.255.255", "172.16.0.0", "172.31.255.255", "192.168.1.10", "169.254.0.1", "::1", "fe80::1", "febf::1", "fc00::1", "fdff::1", "::ffff:192.168.1.10"} )
	{
		EXPECT_TRUE(isPrivate(address)) << address;
	}

	/* The edges just outside each range, and public ones. */
	for ( const auto * const address : {"9.255.255.255", "11.0.0.0", "172.15.255.255", "172.32.0.0", "192.167.255.255", "192.169.0.0", "169.253.255.255", "169.255.0.0", "8.8.8.8", "100.64.0.1", "0.0.0.0", "fec0::1", "fe7f::1", "fbff::1", "fe00::1", "2001:db8::1", "::", "::ffff:8.8.8.8"} )
	{
		EXPECT_FALSE(isPrivate(address)) << address;
	}
}

TEST(NetworkHTTPServer, CleartextDownloadFromAPrivatePeer)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	constexpr size_t Size{(300 * 1024) + 5};
	const auto source = patternFile(Size);
	std::error_code ec;
	const auto destination = EmEn::Base::Testing::uniqueTemporaryPath("emeraude-httpserver-test-download.bin");

	auto options = testOptions();
	options.bearerToken = "peer-token";

	HTTPServer server{options};

	ASSERT_TRUE(server.start([&source] (const std::shared_ptr< HTTPServerConnection > & connection) {
		connection->respondFile(source, "application/octet-stream");
	}));

	const URI uri{server.baseURL() + "/files/pattern.bin"};
	asio::ssl::context tlsContext{asio::ssl::context::tls_client};

	HTTPRequestOptions authorized;
	authorized.headers.emplace_back("Authorization", "Bearer peer-token");

	/* Refused unless the client opts in: https only by default. */
	{
		const HTTPSClient client{tlsContext};
		DownloadReport report;

		EXPECT_FALSE(client.download(uri, destination, authorized, {}, &report));
		EXPECT_EQ(report.outcome, DownloadOutcome::BadScheme);
	}

	HTTPSClientOptions clientOptions;
	clientOptions.allowPrivateCleartext = true;
	clientOptions.useEnvironmentProxy = false;

	const HTTPSClient client{tlsContext, clientOptions};

	/* Without the token: the server's 401. */
	{
		DownloadReport report;

		EXPECT_FALSE(client.download(uri, destination, {}, &report));
		EXPECT_EQ(report.outcome, DownloadOutcome::HTTPStatus);
		EXPECT_EQ(report.statusCode, 401);
	}

	/* With it: the whole file, byte for byte (the Host field carries the port, which the loopback server checks). */
	{
		DownloadReport report;

		ASSERT_TRUE(client.download(uri, destination, authorized, {}, &report));
		EXPECT_EQ(std::filesystem::file_size(destination, ec), Size);

		std::ifstream expectedFile{source, std::ios::binary};
		std::ifstream actualFile{destination, std::ios::binary};
		const std::string expected{std::istreambuf_iterator< char >{expectedFile}, std::istreambuf_iterator< char >{}};
		const std::string actual{std::istreambuf_iterator< char >{actualFile}, std::istreambuf_iterator< char >{}};

		EXPECT_TRUE(expected == actual);
	}

	/* A public address is refused before anything is sent, even opted in. */
	{
		DownloadReport report;

		EXPECT_FALSE(client.download(URI{"http://8.8.8.8:9/never"}, destination, authorized, {}, &report));
		EXPECT_EQ(report.outcome, DownloadOutcome::Unreachable);
	}

	server.stop();

	std::filesystem::remove(source, ec);
	std::filesystem::remove(destination, ec);

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Network::HTTPSClient"), 2U);
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Network::TLSConnection"), 1U);
	EXPECT_EQ(captured.countWithoutDebug(), 3U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

/* Ave Robustus II P0 (2026-10-08): stop() posted its shutdown handler with references to its own stack frame and waited
 * at most 3 s. When the network thread was busy past that bound, the handler stayed queued; a later start() restarts
 * the same io_context, so the stale handler ran then — on a dead stack frame, and it closed the RESTARTED server's
 * acceptor. The restarted server must answer. */
TEST(NetworkHTTPServer, RestartAfterATimedOutStopStillAnswers)
{
	HTTPServer server{testOptions()};
	std::atomic_bool handlerEntered{false};

	ASSERT_TRUE(server.start([&handlerEntered] (const std::shared_ptr< HTTPServerConnection > & connection) {
		handlerEntered = true;

		/* Longer than stop()'s 3 s bound: the network thread is busy here when stop() gives up. */
		std::this_thread::sleep_for(std::chrono::milliseconds{3500});

		connection->respond(200, "text/plain", "slow");
	}));

	const auto firstPort = server.port();

	std::thread client{[firstPort] () {
		static_cast< void >(rawExchange(firstPort, get(firstPort, "/slow")));
	}};

	for ( int attempt = 0; attempt < 400 && !handlerEntered; ++attempt )
	{
		std::this_thread::sleep_for(std::chrono::milliseconds{5});
	}

	ASSERT_TRUE(handlerEntered);

	server.stop();

	client.join();

	ASSERT_TRUE(server.start(helloHandler));
	ASSERT_NE(server.port(), 0);

	const auto response = firstResponse(rawExchange(server.port(), get(server.port(), "/again")));

	EXPECT_EQ(response.status, 200);

	server.stop();
}

namespace
{
	/**
	 * @brief Holds a loopback port the way another program would: a plain listener, no socket option. It guards the
	 * Windows case too: a server binding with SO_REUSEADDR would share that port instead of being refused.
	 */
	class PortOccupier final
	{
		public:

			PortOccupier ()
				: m_acceptor{m_ioContext}
			{
				asio::error_code ec;

				/* NOTE: a plain listener, no option, as another program opens one: on Windows, a server that set
				 * SO_REUSEADDR would bind ON it and share the port; setListeningAddressSharing() must make it refused. */
				m_acceptor.open(asio::ip::tcp::v4(), ec);
				m_acceptor.bind(asio::ip::tcp::endpoint{asio::ip::make_address("127.0.0.1"), 0}, ec);
				m_acceptor.listen(asio::socket_base::max_listen_connections, ec);

				if ( !ec )
				{
					m_port = m_acceptor.local_endpoint(ec).port();
				}
			}

			[[nodiscard]]
			uint16_t
			port () const noexcept
			{
				return m_port;
			}

		private:

			asio::io_context m_ioContext;
			asio::ip::tcp::acceptor m_acceptor;
			uint16_t m_port{0};
	};
}

TEST(NetworkHTTPServer, TakenPortFailsWithoutTheFallback)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	const PortOccupier occupier;
	ASSERT_NE(occupier.port(), 0);

	auto options = testOptions();
	options.port = occupier.port();

	HTTPServer server{options};
	EXPECT_FALSE(server.start(helloHandler));
	EXPECT_FALSE(server.isRunning());
	EXPECT_EQ(server.port(), 0);

	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "HTTPServer"), 1U);
	EXPECT_EQ(captured.countWithoutDebug(), 1U);
}

TEST(NetworkHTTPServer, TakenPortFallsBackToAnEphemeralOne)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	const PortOccupier occupier;
	ASSERT_NE(occupier.port(), 0);

	auto options = testOptions();
	options.port = occupier.port();
	options.fallbackToEphemeralPort = true;

	HTTPServer server{options};
	ASSERT_TRUE(server.start(helloHandler));
	ASSERT_NE(server.port(), 0);
	EXPECT_NE(server.port(), occupier.port());

	const auto response = firstResponse(rawExchange(server.port(), get(server.port(), "/moved")));
	EXPECT_EQ(response.status, 200);

	server.stop();

	/* One warning names the taken port; nothing else. */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Warning, "HTTPServer"), 1U);
	EXPECT_EQ(captured.countWithoutDebug(), 1U);
}

TEST(NetworkHTTPServer, FreePortIgnoresTheFallback)
{
	/* The fallback changes nothing when the asked port is free: the server listens there. */
	uint16_t freePort = 0;

	{
		const PortOccupier probe;
		freePort = probe.port();
	}

	ASSERT_NE(freePort, 0);

	auto options = testOptions();
	options.port = freePort;
	options.fallbackToEphemeralPort = true;

	HTTPServer server{options};
	ASSERT_TRUE(server.start(helloHandler));
	EXPECT_EQ(server.port(), freePort);

	server.stop();
}
