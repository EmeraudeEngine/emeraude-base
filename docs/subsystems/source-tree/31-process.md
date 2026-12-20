## Process — run a program to its end, without a shell (2026-12-12)

`src/Process.hpp` / `.cpp` (module `core`): `runProcess()`, `findExecutable()`, `ProcessOptions`, `ProcessResult`,
`ProcessOutcome`, `failNextSpawnsForTesting()`. Owner decisions 2026-12-12: the engine registers its MCP relay with
Claude Code by running `claude mcp add`; the library had no way to start a program, so it gets one, with this
contract.

**The contract.**
- **Blocking**, bounded by `ProcessOptions::timeout` (30 s by default, must be positive) and by the caller's
  `std::stop_token`, checked at least every 50 ms. Call it from a thread you own, never from a frame or a UI thread.
- **No shell, ever.** The program and its arguments go to the system as a list: `posix_spawn()` on Linux and macOS,
  `CreateProcessW()` on Windows with a command line quoted for `CommandLineToArgvW()` (the MSVC runtime's rules:
  backslashes are literal except before a quote). A test sends quotes, backslashes, an empty argument, shell syntax
  (`$(…)`, `` ` ``, `|`, `&`, `%PATH%`, `^`) and UTF-8: each comes back unchanged.
- **Windows refuses a `.cmd` / `.bat`** (`SpawnFailed`, logged): a batch file runs only through `cmd.exe`, whose own
  parsing lets an argument inject a command ("BatBadBut", CVE-2024-24576). `claude` installed by npm is such a file;
  the native installer's `claude.exe` is not. The caller falls back to showing the command to copy.
- **What the program gets**: an empty standard input (the null device), the caller's environment, standard output and
  standard error into ONE pipe (`ProcessResult::output`, in the order written), and no other handle of the caller —
  POSIX: every other descriptor is close-on-exec (the library's own sockets since 1.6.3, the pipe here) and macOS adds
  `POSIX_SPAWN_CLOEXEC_DEFAULT`; Windows: `PROC_THREAD_ATTRIBUTE_HANDLE_LIST` names the only two inherited handles. The
  POSIX program starts with no blocked signal and with SIGPIPE, SIGINT, SIGTERM, SIGHUP, SIGQUIT, SIGCHLD, SIGUSR1,
  SIGUSR2 and SIGALRM at their default disposition, whatever the caller changed (an application ignores SIGPIPE).
- **The output is capped** (`maxOutputBytes`, 64 KiB by default): the rest is still READ and dropped, so a talkative
  program never blocks on a full pipe (`outputTruncated` says so). Proven by a 1 MiB writer against a 1000-byte cap.
- **Reaped, always**: a program that outlives its timeout or a stop request is killed (`SIGKILL` /
  `TerminateProcess()`) and waited for before the function returns. A program it started itself may outlive it, and may
  keep the pipe open: the end of the program, not the end of the pipe, ends the collection.
- **Outcomes**: `Exited` (`exitCode`; POSIX: a program ended by an uncaught signal gives the negated signal number),
  `NotFound`, `SpawnFailed` (refused options — empty executable, non-positive timeout or cap, a NUL in an argument —, a
  batch file on Windows, the system's refusal, or the exit status lost because the process ignores SIGCHLD), `TimedOut`,
  `Stopped`. A refusal or failure is logged under the tag `Process`; `Exited` never is, whatever its code.
- **`findExecutable(name)`**: a name holding a directory is a path, returned when it names a regular file (executable
  on POSIX); a bare name is searched in each ABSOLUTE directory of `PATH` in order — an empty or relative entry would
  search the current directory, never done implicitly. Windows tries each `PATHEXT` extension when the name has none.
  `runProcess()` resolves its executable through it.

**Tests** (`src/Testing/test_Process.cpp`, 15 on Linux): the test binary starts ITSELF as the program under test —
`main()` hands over to `Testing::runProcessTestChild()` when its first argument is
`--emeraude-process-test-child` (`src/Testing/ProcessTestChild.*`: modes `exit`, `streams`, `echo`, `write`, `sleep`,
`stdin`, `signal`), so no external program is needed on any OS. Covered: exit codes, both streams, the argument
round-trip, the cap and the drain, the empty input, the timeout and the stop (each followed by `waitpid(-1, WNOHANG)` =
`ECHILD`: nothing left to reap), not found by path and by name, the four refused options, the forced failure (one run
only), `findExecutable()`, the signal end (POSIX), no descriptor left open (Linux `/proc/self/fd`; since 2026-12-20
macOS `/dev/fd`, and Windows `GetProcessHandleCount()` after one warm-up call: a process's first child leaves three
handles of the system open for good, then the count holds), the batch-file refusal (Windows).

**Verified** 2026-12-12 on Linux (GCC 14 and clang 19, Release): the 15 tests, the whole suite 2937/2937, ASan / UBSan
2937/2937 and 0 report, TSan 0 report on the 15. macOS and Windows: not yet run (the Windows branch is compiled by
the peers only). macOS, 2026-12-20 (Apple M6, AppleClang 21.0.0, Release): `noDescriptorIsLeftOpen` on `/dev/fd` passes
twice, and fails (8 descriptors after against 4 before) with the parent's pipe ends leaked on purpose; the whole suite
ran 3050 tests, 3043 passed, 7 skipped (the usual macOS ones), 0 failed.

**Verified** 2026-12-20 on Windows (MSVC 19.44, Release): the 15 tests; `noDescriptorIsLeftOpen` 10 runs out of 10,
and it fails when the child's thread handle is leaked on purpose (+2 handles: one per measured call). Without the
warm-up it failed every time (106 handles, then 109 after the first call and still 109 after six exits and four
timeouts).

**Traps.**
- A pipe end that lands on 0, 1 or 2 (the caller closed a standard stream) would be overwritten by the program's own
  redirections: `moveAboveStandardStreams()` moves it first.
- macOS has no `pipe2()`: between `pipe()` and `fcntl(FD_CLOEXEC)` another thread's `fork()` may inherit the pipe; it
  then only delays the end of the pipe, which the reaping does not wait for.
- `environ` is not reachable from a macOS shared library: `_NSGetEnviron()`.
