## IO::FileLock — an exclusive file lock held as an object (Dec 2026)

`src/IO/FileLock.hpp`, `src/IO/FileLock.cpp`. Created for the engine's journals (engine item
`tracer-truncates-a-journal-another-process-writes`, owner decisions 2026-12-19: a lock on the three OS, a primitive of
the foundation, on a dedicated `.lock` file).

### The contract

- `FileLock::tryAcquire(path)` opens the file (created empty when missing; its directory must exist) and asks for an
  exclusive lock WITHOUT waiting. The token says what happened: `FileLockStatus::Acquired` (held until `reset()`, a
  move assignment that replaces it, or the destruction), `Held` (another holder has it), `Failed` (`error()` says why:
  a missing directory, a refused permission). `Empty` is the default, released or moved-from state.
- Move-only (one owner per lock), like `ScopedRegistration`. Nothing is logged: the caller decides what a `Held` or a
  `Failed` attempt means and says it.
- The system drops the lock when its process ends, a crash included: a lock never outlives its process, so a stale
  lock file is just an empty file.
- **Advisory**: the lock says who owns a NAME between cooperating holders; it never stops anyone from writing. Lock a
  dedicated empty file beside the resource (`journal-main.log.lock`), never the resource itself, and never delete the
  lock file (two processes could then lock two files of the same name).

### Per OS

| OS | Calls | Same process | Child process |
|---|---|---|---|
| Linux, macOS | `open(O_RDWR \| O_CREAT \| O_CLOEXEC, 0666)` + `flock(LOCK_EX \| LOCK_NB)` (`EWOULDBLOCK` = `Held`; `EINTR` retried, 4 attempts) | a second token conflicts (the lock belongs to the open file description) | not inherited (close-on-exec) |
| Windows | `CreateFileW(OPEN_ALWAYS, every share mode)` + `LockFileEx(LOCKFILE_EXCLUSIVE_LOCK \| LOCKFILE_FAIL_IMMEDIATELY)` on ONE byte at offset 2^63 - 1 (`ERROR_LOCK_VIOLATION` or a sharing violation = `Held`); `UnlockFileEx` before `CloseHandle` at the release | a second token conflicts (locks belong to the handle) | not inherited (default security attributes) |

⚠️ A Windows range lock is MANDATORY: locked over the whole range, the empty lock file could not be read by anyone while
held (a reader got `PermissionError`, measured 2026-12-19: an archive of the cache directory would fail on it). The
byte locked far beyond the end of the file is never met by a read or a write.

⚠️ Why `flock()` and not `fcntl(F_SETLK)`: POSIX record locks belong to the PROCESS (a second lock of the same process
succeeds, and closing ANY descriptor of the file drops them all). ⚠️ A network file system may emulate `flock()` with
record locks (Linux NFS): the cross-process exclusion stays, the same-process one may not.

### Tests

`src/Testing/test_IOFileLock.cpp` (`IOFileLock.*`, 10 tests): the default token, the first attempt (Acquired, the file
created), a held lock file stays readable, a second token (Held), `reset()` and the destruction release, the move and
the move assignment (the lock held before is released), a missing directory (Failed with an error), and another
PROCESS (the test binary as a child, `ProcessTestChild` mode `lock <path>`: exit 11 while the parent holds the lock, 10
once released). Windows, MSVC Release, 2026-12-19: 10/10.
