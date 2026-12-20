---
id: 2026-12-20-rpi5-threadpool-speedup-floor
title: ThreadPool.ParallelPixmapDrawing against its 1.10 floor, idle and under load (Raspberry Pi 5)
date: 2026-12-20
kind: test-series
machines:
  - hardware: "Raspberry Pi 5 Model B Rev 1.1, 4x Cortex-A76 2.4 GHz (arm64), 8 GB RAM, NVMe SSD"
    os: "Debian 13.8, kernel 6.18 (rpi-2712), GCC 14.2.0"
    driver: "n/a (CPU only)"
build: Release (Ninja -j4, EMERAUDE_PORTABLE_FLOATING_POINT Off read in the cache, under a 7 GB memory cap)
heads:
  emeraude-base: develop@5313b59
  emeraude-engine: develop@89895c45
  projet-alpha: main@9120e454
idle: false
supersedes: []
tags: [thread-pool, unit-tests, arm64, timing, peer]
---

# ThreadPool.ParallelPixmapDrawing against its 1.10 floor, idle and under load (Raspberry Pi 5)

## Goal

The test asserted a speedup of 1.5 and failed at random on this machine; the owner set the floor to 1.10 on 2026-12-19
(base 7bb0a06). The series checks the margin of the new floor, on the idle machine and beside a build. Run by the
Linux arm64 peer session, recorded here by the owning session from its report.

## Setup

- The whole suite once (`ctest -j4`).
- 20 runs of the test alone, each a separate process:
  `EmeraudeBaseUnitTests --gtest_filter=ThreadPool.ParallelPixmapDrawing --gtest_output=xml:<scratch>/tp-NN.xml`. Not
  `--gtest_repeat=20`: googletest rewrites the XML after every iteration and keeps only the last `RecordProperty()` set.
  A fresh process also includes the pool's start-up each time.
- Idle: only the desktop ran; the load average was 3.8 at run 1, left over from the suite; 60 °C, not throttled.
- Under load: the same 20 runs while a full `cmake --build -j4 --clean-first` of the base ran in another worktree. The
  build started 20 s before run 1 and ended about 3 min after run 20; the load average went from 4.3 to 6.8.

## Results

Suite: "100% tests passed, 0 tests failed out of 3025", 48.31 s; 3025 ran, 3021 passed, 0 failed, 4 skipped, 6 disabled.

| Series | sequentialMs | parallelMs (4 threads) | Speedup min / median / max | Pass at 1.10 |
|---|---|---|---|---|
| idle | 10183 to 10351 | 8793 to 9007 | 1.1389 / 1.1597 / 1.1716 | 20 / 20 |
| under load | 16865 to 19023 | 11150 to 11612 | 1.4704 / 1.5668 / 1.6574 | 20 / 20 |

Idle speedups, in run order: 1.1716 1.1639 1.1623 1.1574 1.1568 1.1639 1.1574 1.1623 1.1627 1.1574 1.1594 1.1555
1.1600 1.1588 1.1632 1.1615 1.1656 1.1411 1.1499 1.1389.

Under load, in run order: 1.5718 1.6061 1.6147 1.5260 1.6257 1.5944 1.5785 1.4704 1.5528 1.5302 1.5617 1.6574 1.5721
1.6039 1.5459 1.5768 1.5399 1.5214 1.5262 1.5470.

## Observations

- The idle worst case seen, 1.139, leaves a margin of 3.5 % over 1.10. A serialized pool stays at about 1.0, so the
  floor still catches it.
- Every idle run was in the "fast" state of the run of 2026-12-19; the slower state (a 13.8 s sequential leg) did not
  show up. The last three idle runs had a slower parallel leg (8909 to 9007 ms), with no cause found.
- Under load the ratio goes UP. A concurrent build slows the single-thread leg far more (+75 %) than the four-thread
  leg (+30 %): the sequential leg loses its core to the compiler, the parallel one still gets some. So the idle machine
  is this test's worst case, which is also why the suite's own run passed at 1.5 while the test alone failed.

## References

- base commit 7bb0a06 (the floor); `src/Testing/test_ThreadPool.cpp`; projet-alpha `docs/unit-testing.md`.
