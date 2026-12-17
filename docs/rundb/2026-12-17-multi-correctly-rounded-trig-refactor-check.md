---
id: 2026-12-17-multi-correctly-rounded-trig-refactor-check
title: The correctly rounded float trigonometry after its clang-tidy refactor — still identical to CORE-MATH's C on every float, the same hash on Linux, macOS and Windows
date: 2026-12-17
kind: validation
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB"
    os: "Debian 13, glibc 2.41, GCC 14, clang 19"
    driver: "-"
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory"
    os: "macOS 27.2.1, Apple clang 21.0.0 (clang-2100.5.3.3), arm64"
    driver: "-"
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB"
    os: "Windows 11, MSVC 19.44.35230 (x64)"
    driver: "-"
build: Release
heads:
  emeraude-base: develop@d4cb3f0 (+ Math/CorrectlyRounded.hpp, the wrappers, the option, not committed at the time of the run)
  emeraude-engine: develop@00b55d2e (+ the physics sites through the Math wrappers, not committed)
  projet-alpha: main@ef43119e (+ the option on, not committed)
idle: false
supersedes: []
tags: [math, floating-point, core-math, determinism, clang-tidy, msvc, arm64, peers]
---

# The correctly rounded float trigonometry after its clang-tidy refactor — still identical to CORE-MATH's C on every float, the same hash on Linux, macOS and Windows

## Goal

`Math/CorrectlyRounded.hpp` (source-tree doc 32) was validated first by emeraude-engine run
`2026-12-17-multi-correctly-rounded-trig-port-validation`. The cascade gate on the main checkout then found 188
clang-tidy findings on the changed lines that an earlier gate run in a worktree had missed (its submodules were
symbolic links, `git diff` failed, the gate read no changed line). Fixing them restructured the header:
- `Detail::DoubleDouble` values replace the out-parameters of the double-double helpers;
- the reductions return a `Reduction`;
- `multiplyInversePi< word >()` and `reduceLarge< offset >()` take their constant as a template argument;
- the hard-case lookups return a `std::optional`;
- the atan2 helpers take `ArcTangent2Arguments` and `ArcTangent2Octant`;
- the constant tables are read through `Detail::tableAt()` (a fixed-extent `std::span`);
- `Pi` is `std::numbers::pi`.

`Matrix.hpp` gained parentheses and the golden tables of the test became designated initializers. Does the
restructured header still compute exactly the same bits?

## Setup

- **Exhaustive comparison** (Linux): the scratch harness of the first run, built against the new header and linked with
  the ORIGINAL CORE-MATH C objects (commit bc3d0280, `sinf.c`, `cosf.c`, `tanf.c`, `atan2f.c` compiled by GCC 14 -O2).
  - Every float through sin, cos and tan.
  - For atan2:
    - the 4781 lines of `atan2f.wc`, each with every sign and both orders;
    - an 869 × 869 grid of specials;
    - 2^34 random pairs.
  - NaNs folded to 0x7FC00000.
  - Builds: `g++ -std=c++20 -O2`, and `clang++ -std=c++20 -O2 -march=native -ffp-contract=on` (54 `vfmadd` in the
    binary: contraction actually on).
- **Port hash** (the three OS): the scratch `porthash.cpp` of the first run.
  - Input: every 4093rd float through sin, cos and tan, and 2^20 LCG pairs through atan2.
  - Folded into FNV-1a.
  - Builds: Linux `g++ -O2 -ffp-contract=off`, macOS `clang++ -std=c++20 -O2`, Windows `cl /std:c++20 /O2 /EHsc`.
- **Base tests** on each OS, option `EMERAUDE_PORTABLE_FLOATING_POINT` on:
  - `EmeraudeBaseUnitTests --gtest_filter='MathCorrectlyRounded*:MathMatrix*:MathQuaternion*'`;
  - projet-alpha Release rebuilt on top (the engine includes `Matrix.hpp` and `Base.hpp`).
- The peers copied the four changed files (sha256 checked) into their scratch worktrees of the first run. They did not
  have the `#include <iterator>` that include-what-you-use asked for afterwards (an include only).
- Linux was not idle: the cascade gate ran during the comparisons. Nothing here is a timing.

## Results

Exhaustive comparison, port against the original C:

```
sin: 2^32 floats, 0 mismatch
cos: 2^32 floats, 0 mismatch
tan: 2^32 floats, 0 mismatch
atan2: 4781 hard-case lines
atan2: 869 x 869 special grid
atan2: 17180662593 pairs, 0 mismatch
TOTAL MISMATCH 0
```

The same with clang `-march=native -ffp-contract=on` for sin, cos and tan: `TOTAL MISMATCH 0`.

Port hash, verbatim, identical on the three OS and to the first run:

```
sin   dd3f6e2118c9dc7d
cos   bed9d62cf33045e5
tan   09e2af26c30f17ef
atan2 bad8536ae34f9077
```

| OS | Base tests (filtered) | Base build | projet-alpha Release |
|---|---|---|---|
| Linux (GCC 14) | 395 passed, option on and off | 0 error, 0 warning | gate: GCC and clang 0 / 0 |
| macOS (Apple clang 21) | 395 passed; MathCorrectlyRounded 6/6 | 0 error, 0 warning | 0 error, 0 warning (484 steps) |
| Windows (MSVC 19.44, `/W4 /WX`) | 395 passed; MathCorrectlyRounded 6/6 | 0 error, 0 warning | 0 error, 0 warning (480 steps) |

Gate `commit` on the main checkout after the fixes (and the `<iterator>` include):
- builds and tests: GCC Release and clang 0 / 0; base suite 2957/2957 ran (2953 passed, 4 skipped);
- static analysis: clang-tidy 0 on the changed lines, cppcheck 0, include-what-you-use 0.

## Observations

- The refactor is bit-neutral, as intended: every floating-point expression kept its operands, its order and its
  grouping. Only the way values travel between the helpers changed (returned structures instead of references).
- The physics bench was not run again. The functions return the same bits on every input, and `Matrix.hpp` only gained
  parentheses that the precedence rules already implied. The bench result of the first run therefore holds.
- A gate run in a worktree whose submodules are symbolic links proves nothing for the analysers (projet-alpha's gate
  trap). Here it hid 188 findings.

## References

- emeraude-base source-tree doc 32 (`docs/subsystems/source-tree/32-math-correctly-rounded.md`).
- `docs/static-analysis-ledger.md`, the row of the day.
- emeraude-engine runs `2026-12-17-multi-libm-float-trig-cross-os-drift` and
  `2026-12-17-multi-correctly-rounded-trig-port-validation`.
