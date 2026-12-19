---
id: 2026-12-19-rpi5-base-suite-static-analysis-fixes
title: The base suite on Linux arm64 after the two static-analysis fixes (5fa51ae) — green
date: 2026-12-19
kind: validation
machines:
  - hardware: "Raspberry Pi 5 Model B Rev 1.1, 4x Cortex-A76 2.4 GHz (arm64), 8 GB RAM, NVMe SSD"
    os: "Debian 13.8, kernel 6.18 (rpi-2712), GCC 14.2.0 (Debian 14.2.0-19)"
    driver: "-"
build: Release
heads:
  emeraude-base: develop@5fa51ae
idle: true
supersedes: []
tags: [arm64, linux, gcc, cppcheck, peer]
---

# The base suite on Linux arm64 after the two static-analysis fixes (5fa51ae) — green

## Goal

Base 5fa51ae initializes the members of `Candidate` in `HalfSpace.hpp` and moves `testExecutablePath()`'s error code
into the two branches that use it (`ProcessTestChild.cpp`): do they build and pass on Linux arm64 (plain `char`
unsigned)? Run by the ARM peer session, recorded here from its exact lines.

## Setup

- A fresh detached worktree of base 5fa51ae, clean; submodules asio 8806a68, json 55f9368, tinysoundfont 853a0a1.
- The same configuration as run `2026-12-19-rpi5-base-suite-linux-arm64` (its run 4) without the patches: Ninja,
  `-DCMAKE_BUILD_TYPE=Release -DAPP_ARCH=arm64 -DEMERAUDE_ENABLE_TESTS=On` (`EMERAUDE_PORTABLE_FLOATING_POINT` off, the
  default), the external dependencies `linux.arm64-Release-glibc2.41`.
- Build: `--target EmeraudeBaseUnitTests -j4` under a 7 GB memory cap. Suite: `ctest -j4`. nproc 4, otherwise idle.

## Results

- Configure: "-- The C compiler identification is GNU 14.2.0", "-- The CXX compiler identification is GNU 14.2.0".
- Build: EXIT=0 in 476 s; 0 `warning:`, 0 `error:`, 0 `undefined reference`.
- Suite: EXIT=0 in 51.5 s.

```
100% tests passed, 0 tests failed out of 3025
Total Test time (real) =  51.48 sec
```

- 3025/3025 ran: 3021 passed, 0 failed, 4 skipped (`BlobTrait.pathWithALoneSurrogate` and the three
  `NetworkHTTPSClientLive` tests). 6 disabled, not run, the same set as before.
- The same counts as the x86-64 gate (3025 ran, 3021 passed, 4 skipped). Windows (MSVC 19.44, the Windows peer): the
  suite 3020/3020 ran, 3014 passed, 6 skipped; the gate's cppcheck with the Windows defines: 0 on both files.

## Observations

- A fresh `git worktree add` brings no submodule: the first build failed at `GracefulCloser.cpp` ("asio.hpp: No such
  file or directory") until `git submodule init` with local URLs. An environment step, not a code defect.

## References

- The static-analysis ledger, row "Two findings the gate's cppcheck now sees"; projet-alpha item `gate-windows-false-zero`.
