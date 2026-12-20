/*
 * src/Testing/test_NetworkHTTPRequest.cpp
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

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* STL inclusions. */
#include <array>
#include <initializer_list>
#include <string>
#include <vector>

/* Local inclusions. */
#include "DiagnosticsCapture.hpp"
#include "IO/IO.hpp"
#include "Logging/Severity.hpp"
#include "Network/HTTPHeaders.hpp"
#include "Network/HTTPRequest.hpp"
#include "Network/HTTPResponse.hpp"
#include "Network/URI.hpp"

using namespace EmEn::Base::Network;

namespace
{
	/** @brief The request line (the text before the first CRLF) of a GET on http://example.com + path. */
	std::string
	requestLine (const std::string & path)
	{
		URI resource{"http://example.com"};
		resource.setPath(EmEn::Base::IO::u8path(path));

		const auto text = HTTPRequest{HTTPRequest::Method::GET, resource}.toString();

		return text.substr(0, text.find("\r\n"));
	}
}

/* 2026-10-12: the request line carries ONE leading slash and the path as is. It wrote " /" before a path that already
 * starts with one ("GET //a/b"), through std's operator<<, which quotes a path ("GET /\"/a/b\""). */
TEST(NetworkHTTPRequest, requestLineAbsolutePath)
{
	EXPECT_EQ(requestLine("/a/b"), "GET /a/b HTTP/1.1");
}

TEST(NetworkHTTPRequest, requestLineRelativePath)
{
	EXPECT_EQ(requestLine("a/b"), "GET /a/b HTTP/1.1");
}

TEST(NetworkHTTPRequest, requestLineEmptyPath)
{
	EXPECT_EQ(requestLine(""), "GET / HTTP/1.1");
}

/* 2026-11-07 (base item http-request-tostring-drops-query): the request line was built from the DECODED path and dropped
 * the query — "%20" went out as a raw space (an invalid request line), "%2F" as a separator, "?x=1" vanished. It now
 * carries the URI's encoded bytes (URI::resource()), still with ONE leading slash. */
TEST(NetworkHTTPRequest, requestLineCarriesTheEncodedPathAndTheQuery)
{
	const HTTPRequest request{HTTPRequest::Method::GET, URI{"https://example.com/a%20b/c%2Fd?x=1&y=%26z"}};
	const auto text = request.toString();

	EXPECT_EQ(text.substr(0, text.find("\r\n")), "GET /a%20b/c%2Fd?x=1&y=%26z HTTP/1.1");
}

TEST(NetworkHTTPRequest, requestLineEscapesARawSpaceInThePath)
{
	EXPECT_EQ(requestLine("/a b"), "GET /a%20b HTTP/1.1");
}

TEST(NetworkHTTPRequest, requestLineKeepsTheQueryOfARelativePath)
{
	const HTTPRequest request{"GET a/b?k=v HTTP/1.1\r\n"};
	const auto text = request.toString();

	EXPECT_EQ(text.substr(0, text.find("\r\n")), "GET /a/b?k=v HTTP/1.1");
}

/* An invalid request (no method, or neither a URI nor a path) is never written: method() is nullptr for Method::NONE,
 * and streaming it was undefined behaviour (2026-11-07). toString() returns an empty string and logs an error. */
TEST(NetworkHTTPRequest, anInvalidRequestWritesNothingAndLogsAnError)
{
	std::string withoutMethod{"unset"};
	std::string withoutResource{"unset"};

	const auto captured = EmEn::Base::Testing::captureDiagnostics([&withoutMethod, &withoutResource] () {
		withoutMethod = HTTPRequest{}.toString();

		HTTPRequest request;
		request.setMethod(HTTPRequest::Method::GET);
		withoutResource = request.toString();
	});

	EXPECT_EQ(withoutMethod, "");
	EXPECT_EQ(withoutResource, "");
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Network::HTTPRequest"), 2U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

/* A malformed incoming request is refused through Logging, never straight to std::cerr (2026-11-07): parseFirstLine()
 * and the parsing constructor wrote their refusals raw, past the sink. */
TEST(NetworkHTTPRequest, aMalformedRequestIsRefusedThroughLoggingNotStderr)
{
	bool noTargetValid{true};
	bool unknownMethodValid{true};

	const auto captured = EmEn::Base::Testing::captureDiagnostics([&noTargetValid, &unknownMethodValid] () {
		noTargetValid = HTTPRequest{"GET\r\n"}.isValid();
		unknownMethodValid = HTTPRequest{"FETCH /a HTTP/1.1\r\n"}.isValid();
	});

	EXPECT_FALSE(noTargetValid);
	EXPECT_FALSE(unknownMethodValid);
	/* Per request: parseFirstLine()'s refusal, then the constructor's. */
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Network::HTTPRequest"), 4U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	EXPECT_TRUE(captured.standardOutput.empty()) << captured.standardOutput;
}

/* The coverage pass (2026-10-17): the method table, the request parse path, HTTP/0.9 output, the version table, and the
 * status line of a response (the trust boundary: HTTPResponseParser feeds it the server's bytes). */
TEST(NetworkHTTPRequest, everyMethodRoundTrips)
{
	for ( const auto method : {HTTPRequest::Method::GET, HTTPRequest::Method::HEAD, HTTPRequest::Method::POST, HTTPRequest::Method::OPTIONS,
		HTTPRequest::Method::CONNECT, HTTPRequest::Method::TRACE, HTTPRequest::Method::PUT, HTTPRequest::Method::PATCH, HTTPRequest::Method::DELETE} )
	{
		const auto * const name = HTTPRequest::method(method);

		ASSERT_NE(name, nullptr);
		EXPECT_EQ(HTTPRequest::parseMethod(name), method) << name;
	}

	EXPECT_EQ(HTTPRequest::method(HTTPRequest::Method::NONE), nullptr);
	EXPECT_EQ(HTTPRequest::parseMethod("get"), HTTPRequest::Method::NONE);
	EXPECT_EQ(HTTPRequest::parseMethod(""), HTTPRequest::Method::NONE);
}

TEST(NetworkHTTPRequest, parsedRequestKeepsItsLineAndHeaders)
{
	const HTTPRequest request{"POST /upload HTTP/1.0\r\nHost: example.com\r\nX-Empty:\r\nContent-Type :  text/plain  \r\n"};

	ASSERT_TRUE(request.isValid());
	EXPECT_EQ(request.method(), HTTPRequest::Method::POST);
	EXPECT_EQ(EmEn::Base::IO::toGenericU8String(request.resource().path()), "/upload");
	EXPECT_EQ(request.version(), HTTPHeaders::Version::HTTP10);
	EXPECT_EQ(request.value("host"), "example.com");
	EXPECT_EQ(request.value("X-Empty"), "");
	EXPECT_EQ(request.value("Content-Type"), "text/plain");
	EXPECT_EQ(request.value("Missing"), "");
}

TEST(NetworkHTTPRequest, malformedRequestsAreRefused)
{
	std::array< bool, 5 > accepted{true, true, true, true, true};

	/* The refusals are captured (2026-11-07, Windows peer): uncaptured, they reached the suite's stderr. */
	const auto captured = EmEn::Base::Testing::captureDiagnostics([&accepted] () {
		/* No target, an unknown method, nothing at all. */
		accepted[0] = HTTPRequest{"GET\r\n"}.isValid();
		accepted[1] = HTTPRequest{"FETCH /a HTTP/1.1\r\n"}.isValid();
		accepted[2] = HTTPRequest{""}.isValid();

		/* A header line without a colon, or with an empty name: the parse reports it. */
		HTTPRequest request;
		accepted[3] = request.parse("GET /a HTTP/1.1\r\nno colon here\r\n");
		accepted[4] = request.parse("GET /a HTTP/1.1\r\n: no name\r\n");
	});

	EXPECT_EQ(accepted, (std::array< bool, 5 >{false, false, false, false, false}));
	/* Per invalid request line: parseFirstLine()'s refusal, the header parse's, then the constructor's. */
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Network::HTTPRequest"), 6U);
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Network::HTTPHeaders"), 3U);
	/* One per malformed header line. */
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Warning, "Network::HTTPHeaders"), 2U);
	EXPECT_EQ(captured.messages.size(), 11U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
	EXPECT_TRUE(captured.standardOutput.empty()) << captured.standardOutput;
}

TEST(NetworkHTTPRequest, http09RequestHasNoVersionAndHeadersFollow)
{
	URI resource{"http://example.com"};
	resource.setPath(EmEn::Base::IO::u8path("/x"));

	const HTTPRequest request{HTTPRequest::Method::HEAD, resource, HTTPHeaders::Version::HTTP09};

	EXPECT_EQ(request.toString(), "HEAD /x\r\nHost: example.com\r\n\r\n");
}

TEST(NetworkHTTPRequest, versionTableRoundTrips)
{
	for ( const auto version : {HTTPHeaders::Version::HTTP09, HTTPHeaders::Version::HTTP10, HTTPHeaders::Version::HTTP11, HTTPHeaders::Version::HTTP20, HTTPHeaders::Version::HTTP30} )
	{
		EXPECT_EQ(HTTPHeaders::parseVersion(HTTPHeaders::version(version)), version);
	}
}

TEST(NetworkHTTPResponse, statusLines)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	{
		const HTTPResponse response{"HTTP/1.1 404\r\n"};

		ASSERT_TRUE(response.isValid());
		EXPECT_EQ(response.codeResponse(), 404);
		EXPECT_EQ(response.textResponse(), "");
	}

	{
		const HTTPResponse response{"HTTP/1.0 200 OK fine\r\nConnection: keep-alive\r\n"};

		ASSERT_TRUE(response.isValid());
		EXPECT_EQ(response.textResponse(), "OK fine");
		EXPECT_TRUE(response.keepConnectionAlive());
		EXPECT_EQ(response.toString(), "HTTP/1.0 200 OK fine\r\nConnection: keep-alive\r\n\r\n");
	}

	/* Out of the 100-599 range, not a number, no code at all. */
	EXPECT_FALSE(HTTPResponse{"HTTP/1.1 99 Low\r\n"}.isValid());
	EXPECT_FALSE(HTTPResponse{"HTTP/1.1 600 High\r\n"}.isValid());
	EXPECT_FALSE(HTTPResponse{"HTTP/1.1 abc\r\n"}.isValid());
	EXPECT_FALSE(HTTPResponse{"HTTP/1.1\r\n"}.isValid());

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Network::HTTPResponse"), 4U);
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Network::HTTPHeaders"), 4U);
	EXPECT_EQ(captured.countWithoutDebug(), 8U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(NetworkHTTPResponse, statusLineIsStrict)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	/* RFC 9112 § 4: status-line = HTTP-version SP 3DIGIT SP [ reason-phrase ]; HTTP-version = "HTTP/" DIGIT "." DIGIT. */
	EXPECT_FALSE(HTTPResponse{"HTTP/1.1 200abc OK\r\n"}.isValid());
	EXPECT_FALSE(HTTPResponse{"HTTP/1.1 +200 OK\r\n"}.isValid());
	EXPECT_FALSE(HTTPResponse{"HTTP/1.1 099 Low\r\n"}.isValid());
	EXPECT_FALSE(HTTPResponse{"HTTP/1.1 2000 OK\r\n"}.isValid());
	EXPECT_FALSE(HTTPResponse{"FOO 200 OK\r\n"}.isValid());
	EXPECT_FALSE(HTTPResponse{"SSH-2.0 200 OK\r\n"}.isValid());
	EXPECT_FALSE(HTTPResponse{"HTTP/2.0 200 OK\r\n"}.isValid());
	EXPECT_FALSE(HTTPResponse{"HTTP/1.10 200 OK\r\n"}.isValid());
	EXPECT_FALSE(HTTPResponse{"http/1.1 200 OK\r\n"}.isValid());

	/* A higher HTTP/1 minor version is read as 1.1 (RFC 9110 § 2.5). */
	const HTTPResponse response{"HTTP/1.2 200 OK\r\n"};
	ASSERT_TRUE(response.isValid());
	EXPECT_EQ(response.version(), HTTPHeaders::Version::HTTP11);

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Network::HTTPResponse"), 9U);
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Network::HTTPHeaders"), 9U);
	EXPECT_EQ(captured.countWithoutDebug(), 18U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(NetworkHTTPRequest, theHostFieldFollowsTheResourceAuthority)
{
	/* RFC 9110 § 7.2: Host is the URI's authority without the userinfo. It held the host name alone (no port), and a
	 * second resource kept the FIRST Host (the header map keeps the first value of a name) — 2026-10-18. */
	HTTPRequest request{HTTPRequest::Method::GET, URI{"http://alpha.example.net:8080/a"}};
	EXPECT_EQ(request.value("Host"), "alpha.example.net:8080");

	request.setResource(URI{"https://beta.example.net/b"});
	EXPECT_EQ(request.value("Host"), "beta.example.net");

	const HTTPRequest withUserinfo{HTTPRequest::Method::GET, URI{"https://user:secret@gamma.example.net/c"}};
	EXPECT_EQ(withUserinfo.value("Host"), "gamma.example.net");

	/* A resource set without the header leaves the previous one alone. */
	request.setResource(URI{"https://delta.example.net/d"}, true);
	EXPECT_EQ(request.value("Host"), "beta.example.net");

	/* set() replaces, add() keeps the first value. */
	EXPECT_TRUE(request.add("Accept", "text/plain"));
	EXPECT_TRUE(request.add("Accept", "text/html"));
	EXPECT_EQ(request.value("Accept"), "text/plain");
	EXPECT_TRUE(request.set("accept", "application/json"));
	EXPECT_EQ(request.value("Accept"), "application/json");
}


/* 2026-11-07 (base item http-headers-accept-crlf): add() / set() stored any name and value, and toString() wrote them as
 * "name: value\r\n" — a CR or LF injected a header (and with a body, split the message). A field is now refused unless
 * its name is an RFC 9110 § 5.6.2 token and its value holds no control character but HTAB (§ 5.5; obs-text allowed):
 * nothing is stored, an Error is logged on "Network::HTTPHeaders". The result is ignored with a cast here so the test also
 * compiled against the old void API (failing before). */
TEST(NetworkHTTPRequest, aHeaderFieldWithAControlCharacterOrABadNameIsRefused)
{
	struct Field
	{
		std::string name;
		std::string value;
	};

	const std::array< Field, 6 > refused{{
		{.name = "X-Crlf", .value = "a\r\nInjected: yes"},
		{.name = "X-Nul", .value = std::string{"a\0b", 3}},
		{.name = "X-Del", .value = "a\x7F"},
		{.name = "Bad Name", .value = "v"},
		{.name = "X\r\nInjected", .value = "v"},
		{.name = "", .value = "v"}
	}};

	HTTPRequest request{HTTPRequest::Method::GET, URI{"https://example.com/a"}};
	std::string text;

	const auto captured = EmEn::Base::Testing::captureDiagnostics([&refused, &request, &text] () {
		for ( const auto & field : refused )
		{
			static_cast< void >(request.add(field.name, field.value));
		}

		static_cast< void >(request.set("X-Lf", "a\nInjected: yes"));
		text = request.toString();
	});

	/* Nothing but the Host field reached the message. */
	EXPECT_EQ(text, "GET /a HTTP/1.1\r\nHost: example.com\r\n\r\n");
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Network::HTTPHeaders"), refused.size() + 1);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

/* What the rule keeps: HTAB inside a value, an empty value, obs-text (a UTF-8 "é", RFC 9110 § 5.5). */
TEST(NetworkHTTPRequest, aHeaderFieldWithHTABAnEmptyValueOrObsTextIsKept)
{
	HTTPRequest request{HTTPRequest::Method::GET, URI{"https://example.com/a"}};

	EXPECT_TRUE(request.add("X-Tab", "a\tb"));
	EXPECT_TRUE(request.add("X-Empty", ""));
	EXPECT_TRUE(request.set("X-Latin", "caf\xC3\xA9"));

	const auto text = request.toString();

	EXPECT_NE(text.find("X-Tab: a\tb\r\n"), std::string::npos) << text;
	EXPECT_NE(text.find("X-Empty: \r\n"), std::string::npos) << text;
	EXPECT_NE(text.find("X-Latin: caf\xC3\xA9\r\n"), std::string::npos) << text;
}

/* The parse goes through add(): a received field that add() refuses makes the parse fail, so a response carrying one is
 * refused (RFC 9110 § 5.5 allows rejecting it; owner decision 2026-11-07, strict). */
TEST(NetworkHTTPRequest, aReceivedHeaderFieldThatIsRefusedInvalidatesTheResponse)
{
	bool controlValid{true};
	bool badNameValid{true};
	bool goodValid{false};

	const auto captured = EmEn::Base::Testing::captureDiagnostics([&controlValid, &badNameValid, &goodValid] () {
		controlValid = HTTPResponse{"HTTP/1.1 200 OK\r\nX-A: a\x01" "b\r\n"}.isValid();
		badNameValid = HTTPResponse{"HTTP/1.1 200 OK\r\nBad Name: v\r\n"}.isValid();
		goodValid = HTTPResponse{"HTTP/1.1 200 OK\r\nX-A: a\tb\r\nX-Empty:\r\n"}.isValid();
	});

	EXPECT_FALSE(controlValid);
	EXPECT_FALSE(badNameValid);
	EXPECT_TRUE(goodValid);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

/* The reason phrase reached toString() as given (2026-11-07): RFC 9112 § 4 allows HTAB, SP, VCHAR and obs-text only. The
 * setter refuses a text with any other control character (the previous text stays), the constructor keeps an empty
 * text, and a received status line carrying one is refused. */
TEST(NetworkHTTPRequest, aReasonPhraseWithAControlCharacterIsRefused)
{
	std::string constructedText{"unset"};
	std::string constructedString;
	std::string setText;
	bool receivedValid{true};

	const auto captured = EmEn::Base::Testing::captureDiagnostics([&] () {
		const HTTPResponse constructed{200, "OK\r\nInjected: yes"};
		constructedText = constructed.textResponse();
		constructedString = constructed.toString();

		HTTPResponse response{404, "Not Found"};
		static_cast< void >(response.setTextResponse("A\nB"));
		setText = response.textResponse();

		receivedValid = HTTPResponse{"HTTP/1.1 200 O\x01K\r\n"}.isValid();
	});

	EXPECT_EQ(constructedText, "");
	EXPECT_EQ(constructedString.find("Injected"), std::string::npos) << constructedString;
	EXPECT_EQ(setText, "Not Found");
	EXPECT_FALSE(receivedValid);
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "Network::HTTPResponse"), 3U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

/* The head parse reported a refused start line as "unable to identify the HTTP header !" (2026-11-09): a status line
 * refused for its reason phrase read as a header problem. It now names the start line, for a request line and a status
 * line alike, and a head made of separators only as an empty head (String::explode() turns "" into one empty line, which
 * the request-line check refuses: that case stays a refused start line). */
TEST(NetworkHTTPRequest, aRefusedStartLineIsReportedAsSuch)
{
	const auto captured = EmEn::Base::Testing::captureDiagnostics([] () {
		static_cast< void >(HTTPRequest{"FETCH /a HTTP/1.1\r\n"});
		static_cast< void >(HTTPResponse{"HTTP/1.1 200 O\x01K\r\n"});
		static_cast< void >(HTTPRequest{"\r\n"});
	});

	std::vector< std::string > headMessages;

	for ( const auto & logged : captured.messages )
	{
		if ( logged.tag == "Network::HTTPHeaders" )
		{
			headMessages.push_back(logged.message);
		}
	}

	EXPECT_EQ(headMessages, (std::vector< std::string >{
		"parse(), the start line (request line or status line) was refused, message rejected.",
		"parse(), the start line (request line or status line) was refused, message rejected.",
		"parse(), the message head is empty, message rejected."
	}));
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

/* 2026-12-20 (owner decision, item lightmap-uv-order-depends-on-the-standard-library's sweep): the fields were written in
 * the walk order of their hash table, so the bytes on the wire differed per standard library. They go out sorted by
 * lowercase name, whatever the order and the case they were added in. */
TEST(NetworkHTTPRequest, fieldsAreSerializedSortedByLowercaseName)
{
	HTTPRequest request{HTTPRequest::Method::GET, URI{"http://example.com/x"}};

	for ( const auto * name : {"X-Zeta", "accept", "User-Agent", "x-alpha", "Content-Type", "B", "Cache-Control"} )
	{
		ASSERT_TRUE(request.add(name, "v"));
	}

	EXPECT_EQ(request.toString(),
		"GET /x HTTP/1.1\r\n"
		"accept: v\r\n"
		"B: v\r\n"
		"Cache-Control: v\r\n"
		"Content-Type: v\r\n"
		"Host: example.com\r\n"
		"User-Agent: v\r\n"
		"x-alpha: v\r\n"
		"X-Zeta: v\r\n"
		"\r\n");
}

TEST(NetworkHTTPResponse, fieldsAreSerializedSortedByLowercaseName)
{
	HTTPResponse response{200, "OK"};

	for ( const auto * name : {"X-Zeta", "accept", "User-Agent", "x-alpha", "Content-Type", "B", "Cache-Control"} )
	{
		ASSERT_TRUE(response.add(name, "v"));
	}

	EXPECT_EQ(response.toString(),
		"HTTP/1.1 200 OK\r\n"
		"accept: v\r\n"
		"B: v\r\n"
		"Cache-Control: v\r\n"
		"Content-Type: v\r\n"
		"User-Agent: v\r\n"
		"x-alpha: v\r\n"
		"X-Zeta: v\r\n"
		"\r\n");
}
