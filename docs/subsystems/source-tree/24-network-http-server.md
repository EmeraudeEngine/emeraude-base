# Network::HTTPServer, and the client's cleartext path to private addresses (2026-10-04)

## `Network::HTTPServer` (`src/Network/HTTPServer.hpp`)

A small HTTP/1.1 server on its own network thread (asio). It was the engine MCP server's own code; the owner chose
(2026-10-04) to extract it here when engine resource sharing needed the same server: one audited parser instead of
two. Users: the engine's `Console::MCP::Server` and `Resources::SharingServer`.

- **Life**: `HTTPServer{options}`, `start(onRequest, onStreamShutdown, onClosed)` binds and starts the thread
  (`port = 0` → an ephemeral port, read back with `port()`; `HTTPServerOptions::fallbackToEphemeralPort`, 2026-12-11:
  a port this process cannot take — `address_in_use`, or `access_denied`, as Windows reports a port held exclusively —
  is retried on an ephemeral one with a warning, and `port()` gives it; port 0 asked, or any other error, is not
  retried; tests `TakenPortFailsWithoutTheFallback`, `TakenPortFallsBackToAnEphemeralOne`,
  `FreePortIgnoresTheFallback`); `stop()` gives each stream its last words
  (`onStreamShutdown` → `writeNowAndClose()`), closes every socket ON the network thread, joins; bounded to 3 s.
  When the network thread is busy past the bound (a slow request handler), the queued shutdown handler is ABANDONED:
  once the thread is joined, `stop()` closes everything itself (`closeEverything()`) and drains the io_context queue
  (bounded `poll()` rounds), so no socket stays open for a waiting client and no stale handler survives into a later
  `start()` (Ave Robustus II, 2026-10-08 — before, the client of the busy handler waited forever, and a restart ran
  the stale handler on a dead stack frame and closed the restarted server's acceptor; test
  `RestartAfterATimedOutStopStillAnswers`).
- **Threading**: every socket operation and every handler on the network thread. Work done elsewhere answers
  through `post()` (thread-safe; the caller keeps the server alive while it may call it). Hold a connection as a
  `std::weak_ptr` to answer later.
- **One answer per request**: `respond()` (a body; HEAD gets the head), `respondEmpty()`, `respondFile()` (streamed
  in 256 KiB chunks, never loaded whole; a single `Range` → 206 / 416, `If-Range` → the whole file, since no
  validator is emitted; a stalled reader is cut after `requestTimeoutSeconds` per chunk), or `startStream()` (no
  length, a keep-alive payload every N seconds — the MCP SSE streams).
- **Checks before the handler runs**: a non-loopback binding refuses to START without a bearer token; a loopback
  binding accepts only its own names in `Host` (DNS rebinding); a present `Origin` must be this server's; the bearer
  is compared in constant time. **Framing**: duplicated `Content-Length` / `Host` / `Authorization` / `Origin` /
  `Transfer-Encoding` / `Range` → 400 (request smuggling, RFC 9112 § 6.3), `Transfer-Encoding` → 501, a POST
  without a length → 411, a length over `maxBodyBytes` → 413, a head over `maxHeaderBytes` → 431, too many
  connections → 503 at accept. Idle and request timeouts (slowloris).
- **Every final answer ends with a FIN, never a RST (2026-10-06)**: the 503 at accept and every "Connection: close"
  answer (the 400 / 411 / 413 / 431 / 501 refusals included) hand their socket to `Network::GracefulCloser`
  (`src/Network/GracefulCloser.hpp`): `shutdown(send)`, then the client's late bytes are read and discarded until it
  closes, then `close()` — bounded by 1 s, 64 KiB and 64 sockets lingering at once (beyond: an immediate close, a
  RST accepted under a flood; owner decisions). ⚠️ The cap was first `maxConnections` and a socket counted until its
  last handler ran: two refusals in a row then fell back to a RST (`RefusalAtTheCapEndsWithAFin` 19/50 on Windows, 4 %
  on macOS, never on Linux's epoll order). Fixed the same day: a fixed cap, and a socket stops counting when closed.
  **Accepted on the three OS (2026-10-06, base 42c8b85)**: Windows `BoundsConnections` 200/200 (6/200 failed before),
  `RefusalAtTheCapEndsWithAFin` 50/50 (19/50 before the accounting fix), the 18 network tests 900/900; macOS the same
  test 100/100 (96/100 before), ASan clean; full suite 2364 everywhere (Windows' only failure: the known
  `DebugStatistics.timerMeasuresBusyWork`, item `process-cpu-time-resolution-contract`). `stop()` aborts the lingering ones. The public
  `HTTPServerConnection::close()` stays immediate (errors, timeouts, shutdown); only `closeGracefully()` (after a
  flushed final answer) lingers. Why: docs/caution-points.md § Network, *closing over unread bytes is a RST*.
- `parseByteRange()` is public and tested on its own (RFC 9110 § 14.1.2: several ranges, another unit or a
  malformed value are IGNORED — the whole representation is served).

## Sockets private to this process (`Network/SocketInheritance.hpp`, 2026-11-12)

asio opens its sockets WITHOUT close-on-exec, and `accept()` does not set it either: every process the application
starts (a dialog, a desktop command) inherited the server's listening socket and its connections, and kept the port
after the application ended (measured 2026-11-11: a dialog held a console port and the MCP port of a killed engine; the
next launch could not bind them).

- `Network::preventSocketInheritance(socket)` (any open asio socket or acceptor) and
  `Network::preventHandleInheritance(nativeHandle)` (a descriptor or a SOCKET, widened to `std::uintptr_t`): POSIX
  `FD_CLOEXEC` (`fcntl`, `SocketInheritance.cpp`), Windows `SetHandleInformation(…, HANDLE_FLAG_INHERIT, 0)`.
- Applied by `HTTPServer` (the acceptor after `open()`, every accepted connection) and `HappyEyeballs` (every attempt's
  socket after `open()`, so every client connection of the HTTPS client and of the engine's `TCPClient`). A refusal is a
  warning (the socket still works); the engine applies the same to its own servers.
- Test: `NetworkHTTPServer.SocketsAreNotInheritedByChildProcesses` (POSIX) finds the listening socket and an accepted
  one among this process's descriptors by their local port and checks `FD_CLOEXEC`: it FAILED before the fix (both
  inherited), passes after.

**Private from the creation, not after it (2026-12-01).** Setting the flag AFTER `open()` or `accept()` left a window:
a process started by another thread between the two calls inherited the descriptor. The engine's release gate saw it
(ASan, 32 shards in parallel: the test found the accepted socket still inheritable); reproduced at 2 failures in 1280
runs (32 processes × 40 repetitions under ASan), 0 in 3200 after the fix.

- `Network::openPrivately(socket | acceptor, protocol, error)`: Linux creates the descriptor with `SOCK_CLOEXEC`
  (`::socket()`, then `assign()`); elsewhere `open()` then `preventSocketInheritance()`. Used by `HTTPServer` (the
  acceptor) and `HappyEyeballs` (every attempt's socket).
- `Network::acceptPrivately(acceptor, socket, error)` (Linux only): `accept4(…, SOCK_CLOEXEC)` on a NON-BLOCKING
  acceptor. `HTTPServer::accept()` on Linux waits for the listening socket's readiness (`async_wait(wait_read)`), then
  takes one connection; `would_block` / `try_again` / `connection_aborted` / `interrupted` re-arm the wait, any other
  error goes through `onAcceptFailure()` (the former policy: an abort ends the loop, no descriptor / no memory end it
  with an error, anything else re-arms). The accepted connection is handled by `onAccepted()` on every system.
- ⚠️ **macOS and Windows keep the window**: macOS has neither `SOCK_CLOEXEC` nor `accept4()`; Windows'
  `WSA_FLAG_NO_HANDLE_INHERIT` is not used yet. A process started at that instant may inherit the socket unless its
  starter closes everything in the child — which the engine's own starter does on Linux and macOS (`closefrom`,
  `POSIX_SPAWN_CLOEXEC_DEFAULT`); an application that starts processes itself should do the same.
- The test is strict on Linux only (the accepted socket must be private as soon as it shows); elsewhere it waits
  (2 s at most) until the server has made it private — macOS without that wait: 34 failures in 300 (macOS peer,
  2026-12-01), the window above (owner decision: strict where the system allows it, bounded elsewhere).

**How a listening port is shared (`Network::setListeningAddressSharing()`, 2026-12-11).** Every listener used to set
`SO_REUSEADDR` before `bind()`, on every system. On POSIX it only lets a listener bind again over the TIME_WAIT
connections of its predecessor; a port another socket listens on is still refused. ⚠️ On Windows it means something
else: the bind SUCCEEDS on a port another non-exclusive socket already holds, and both share it — a server took over a
port another program listened on, and no "port taken" fallback could ever trigger. The helper sets `SO_REUSEADDR` on
POSIX and `SO_EXCLUSIVEADDRUSE` on Windows (a Windows listener does not need `SO_REUSEADDR` for TIME_WAIT). Used by
`HTTPServer` (`listenOn()`) and by the engine's own listeners (remote console, `Net::TCPServer`). The fallback tests hold
the port with a PLAIN listener, as another program would, so they guard the Windows case.

## Secure random bytes (`Network/SecureRandom.hpp`, 2026-12-11)

`Network::fillSecureRandom(span)` and `Network::secureRandomHex(byteCount = 32)` (lowercase hex, 64 characters by
default): LibreSSL's `RAND_bytes()` (seeded by the system: `getrandom()` / `getentropy()` / `BCryptGenRandom()`),
thread-safe. For a SECRET — a bearer token, a nonce; first user: the engine's MCP server, which makes a new token at
each start when none is configured. ⚠️ Never `Randomizer`, `PortableRandom` or `std::random_device` for a secret: the
first two are reproducible by design, and the standard does not promise the third is unpredictable. A failure is
logged and answered (`false`, or an empty string); a count of 0 or over `MaxSecureRandomBytes` (4096) is refused with
an error. Tests `test_NetworkSecureRandom.cpp` (4).

## Cleartext HTTP in the client (`HTTPSClientOptions::allowPrivateCleartext`)

`HTTPSClient` refuses `http://`. For an engine peer on the LAN, where no trusted certificate exists, the owner chose
(2026-10-04) a cleartext path limited to private addresses:

- Off by default. With it, an `http://` URI is spoken without TLS through `TLSConnection::connectCleartextPrivate()`,
  which refuses unless EVERY address the host resolves to is private (`isPrivateNetworkAddress()`: 127/8, 10/8,
  172.16/12, 192.168/16, 169.254/16, ::1, fe80::/10, fc00::/7, an IPv4-mapped address by its IPv4 part). Every
  address, not one: the connection race (`connectFirstReachable()`, Happy Eyeballs) may reach any of them, and a
  mixed DNS answer would carry the request to a public one. Never through a proxy.
- `https://` is unaffected; a redirect from `https://` to `http://` stays refused; the caller's headers are dropped
  on a redirect to another origin, and the scheme is now part of the origin (`sameOrigin()`).
- Nothing is encrypted: a bearer token sent this way is readable on the network.

## Two client additions on the way

- **`Host` carries a non-default port** (RFC 9110 § 7.2). It was the bare host: a loopback server checking its own
  name (this one) refused `127.0.0.1` for `127.0.0.1:<port>`. Proof: `NetworkHTTPServer.CleartextDownloadFromAPrivatePeer`.
- **`HTTPRequestOptions::stopToken`** — the caller's cancellation, a `std::stop_token` (2026-11-14; it was
  `cancel`, a pointer to an `std::atomic< bool >` the caller had to keep alive — **API change**). Once its source has
  requested a stop, from any thread, the exchange ends at the next transport read: `DownloadOutcome::Cancelled`, a
  partial file removed. A default token never stops. **The stop ends the transport step in flight AT ONCE**
  (2026-11-14, second step): `TLSConnection::setStopToken()` — a `std::stop_callback` in `runWithTimeout()`, the one
  place where every step waits, calls `asio::io_context::stop()` on the connection's own loop (thread-safe: the only
  thing the stopping thread does to the connection). The connection's thread then serves what is ready WITHOUT
  waiting (`restart()` + `poll()`) and closes the socket only when the operation is STILL pending, which completes it
  aborted. A connect, a handshake, a write and a read are covered alike; a step that fails once the stop is requested
  is `Cancelled` whatever the step, said once as information, and the connection logs nothing (a stop is not a
  failure of the transport). Before it, the token was only looked at between two reads: a read parked on a silent
  peer waited its timeout, 30 s by default.
  **A stop ends a WAIT, never an operation which had none**: bytes already received, or a small write the system's
  buffers take, still complete under a stopped token and the connection stays open — a stop arriving as an exchange
  completes spoils neither the exchange nor the connection. (The first version closed the socket whenever the token
  was stopped: a write the kernel had taken answered `true` on a connection closed and still said connected, which a
  complete response would have put back in the idle pool. Found on re-reading the diff, before any commit.)
  **Nothing STARTS once the token is stopped**: `performHop()` looks at the token before it takes an idle connection
  or opens one. It used to look before the first read only — after the request had left: on a kept-alive connection,
  where a request needs no wait to be sent, the server received (and could act upon) a call cancelled before it was
  made. Test `NetworkHTTPSClient.aRequestUnderAStoppedTokenSendsNothing` (failing before: the server saw 2 requests
  for 1).
  ⚠️ A context stopped from outside reads `stopped()` like one which ran out of work: `restart()` + `poll()` make it
  tell the truth again (out of work = the operation completed). ⚠️ A name resolution in flight is not interruptible,
  by a stop no more than by the deadline (the note of `setDeadline()`; owner decision 2026-11-06, no c-ares:
  `docs/plans/network-tls/README.md` § The total budget). Tests:
  `NetworkTLSConnection.aStopRequestedFromAnotherThreadReturnsAParkedRead` (returns 202 ms after a stop requested at
  200 ms, under a 20 s read timeout), `…ReturnsAParkedHandshake` (200 ms),
  `NetworkTLSConnection.aStopNeverSpoilsAnOperationWhichDoesNotWait` (failing on the first version: the connection
  closed after a write which had succeeded),
  `NetworkHTTPSClient.aStopRequestedWhileThePeerIsSilentCancelsTheRequestAtOnce` (failing before: `Cancelled` after
  2046 ms, when the server answered),
  `NetworkHTTPSClient.aStopRequestedFromAnotherThreadCancelsTheRequest` (the server's handler requests it),
  `NetworkHTTPSClient.aStopRequestedDuringADownloadEndsItAndRemovesThePartialFile` (none existed for the flag).
  And a `download()` overload with `HTTPRequestOptions` (headers, stop token; a body is refused: `BadRequest`).

## The fields are written sorted by lowercase name (owner decision, 2026-12-20)

`HTTPRequest::toString()` and `HTTPResponse::toString()` wrote the fields in the walk order of `HTTPHeaders`' hash table:
the bytes on the wire differed per standard library. They now go through `HTTPHeaders::serializeFields()`, which sorts
them by lowercase name (ASCII: a valid field name is a token). RFC 9110 § 5.3 makes the order of DIFFERENT field names
meaningless and the table holds one value per name, so nothing changes in meaning; the bytes are the same everywhere and a
test can pin them (`NetworkHTTPRequest.fieldsAreSerializedSortedByLowercaseName`, `NetworkHTTPResponse.…`). No API
change. Set aside: the insertion order curl and the UE5 / Unity HTTP clients keep (a container change: a vector plus a
case-insensitive index), with no consumer that needs it. The library-wide sweep:
`36-orders-the-standard-leaves-open.md`.

## Tests (`src/Testing/test_NetworkHTTPServer.cpp`, 23)

Ranges, loopback answer, foreign Host / Origin, bearer, non-loopback without token, smuggling and framing, oversized
head, pipelined keep-alive, files with ranges / HEAD / 404, an answer posted from another thread, stream last words
at shutdown, the connection bound, the graceful close (`RefusalAtTheCapEndsWithAFin`: 20 refusals end on EOF, not
on a reset; `RefusedBodyEndsWithAFin`: a client refused at its head keeps writing its body after the 413 — both
FAILED before the GracefulCloser, 2026-10-06), the closer itself (`NetworkGracefulCloser.AFinishedSocketStopsCountingAtOnce`:
one handler after the client's close, the count is 0 — it was 1, deterministically; `BeyondTheCapClosesAtOnce`),
the private-address classifier (every range edge), a cleartext download from a
private peer (refused without the opt-in, 401 without the token, byte-exact with it, a public address refused), the
port fallback (a taken port fails without it, falls back with it, a free port ignores it; 2026-12-11).

⚠️ The two cap tests (`BoundsConnections`, `RefusalAtTheCapEndsWithAFin`) hold the only slot with an IDLE client: the
server closes it after `idleTimeoutSeconds`, which frees the slot. They set 30 s, not the 2 s of `testOptions()`: on a
slow runner (a downstream consumer's GitHub macOS CI ctest, 2026-10-13) 20 refusals took 2.9 s, the holder was closed at
2 s and the last 6 attempts answered 200. A test that holds a slot outlives every step that needs it.
