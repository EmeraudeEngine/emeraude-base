---
id: 2026-12-20-i7-13850hx-msvc-correctly-rounded-exp-log-pow
title: Correctly rounded exponentials, logarithms, powers and tanh on Windows (MSVC) — the base suite and a float-domain sweep
date: 2026-12-20
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB RAM"
    os: "Windows 11 26H2, MSVC 19.44.35230.0, ucrtbase 10.0.26100.10248"
    driver: "n/a (CPU only)"
build: Release (/O2 /Ob2 /fp:precise /MD, Ninja), EMERAUDE_PORTABLE_FLOATING_POINT On and Off
heads:
  emeraude-base: develop@21835a8
idle: true
supersedes: []
tags: [portable-floating-point, exponential, logarithm, power, core-math, windows, peer]
---

# Correctly rounded exponentials, logarithms, powers and tanh on Windows (MSVC)

## Goal

Item `portable-exp-log-pow`, its Windows step: does MSVC build the CORE-MATH port (`Math::CorrectlyRounded`) to the
same bits as GCC and Clang, and is every result it gives over the float domain correctly rounded?

## Setup

Recorded by the session that owns the repository, from the Windows lane's exact lines. Only the base was built.
- Two trees, `EMERAUDE_PORTABLE_FLOATING_POINT` On and Off, Release, 0 error / 0 warning at /W4 /WX in both.
- The suite: `ctest -C Release -j 14`; then the sixteen `MathCorrectlyRounded` tests and
  `PixelFactoryProcessor.sRGBByteTablesAreCorrectlyRounded` alone (`--gtest_filter`, XML), in each tree.
- The sweep: a throwaway program built by MSVC with the base's flags, including `src/Math/CorrectlyRounded.hpp` at
  `21835a8`. Every result compared with the UCRT's DOUBLE function rounded once to float; every case that differs, and
  every case whose double reference lies within 4 double ulps of a float rounding boundary, dumped; every dumped case
  then checked exactly (80-digit decimal, ties to even). Negative control of the checker: it reports `exp(1)` at +1 ulp
  and `pow(10, 0.5)` at +1 ulp as wrong.

## Results

The suite, in each tree: `100% tests passed out of 3046`, EXIT 0 — 3052 listed: 3040 passed, 6 skipped (the two
`IOFileUtils` permission tests, `NetworkHTTPSClientLive` × 3, `VertexFactoryShapeGenerator.shapeComputationsStartNoThread`),
6 disabled, 0 failed (ctest counts a skip as a pass).

`[  PASSED  ] 17 tests.` in On and in Off: every `.expected` bit of the golden tables (Sine … Power) and every sweep hash
of `SweepsAreGolden` equal to the constants of `test_MathCorrectlyRounded.cpp` — exp `0xC535C507D55FBED6`, exp2
`0xDFB618DCE23D675C`, log `0xBBB37A7A151C65B8`, log2 `0x2FBB36C79F7CB585`, log10 `0x607CEA0DCCD0BDCC`, tanh
`0xB3B6FFA9D7656D64`, the two pow hashes `0x2A78E6B3C5C08F0B` / `0x54DDBE9512F98E43`, and the trigonometric ones.

The sweep:

| Function, domain | Tested | Differ from the double reference | Near a boundary |
|---|---|---|---|
| exp, every float | 4278190082 | 0 | 7 |
| exp2, every float | 4278190082 | 2 | 9 |
| log, every float | 4278190082 | 5 | 32 |
| log2, every float | 4278190082 | 0 | 130 |
| log10, every float | 4278190082 | 1 | 33 |
| tanh, every float | 4278190082 | 0 | 0 |
| pow(x, 2), x in [2^-63, 2^63] (exact reference) | 1056964609 | 0 | — |
| pow(x, 2.4F), x in (0, 1] | 1065353216 | 0 | 5 |
| pow(x, 1/2.4F), x in (0, 1] | 1065353216 | 1 | 21 |
| pow(10, y), y in [2^-20, 38.5] | 211419137 | 0 | 2 |
| pow(10, -y), y in [2^-20, 45.5] | 213254145 | 0 | 4 |
| pow(2, y), y in [2^-20, 128] | 226492417 | 1 | 3 |
| pow(2, -y), y in [2^-20, 150] | 227934209 | 1 | 4 |
| pow, random x in [0, 1), y in [0.05, 20.05) | 200000000 | 0 | 4 |
| pow, random bit pairs | 2147483648 | 1 | 2 |

The exact check of the 268 dumped cases: **0 result that is not correctly rounded**. Each of the 12 "differ" cases is
the UCRT's double path wrong and the port right — e.g. `exp2(0x3b429d37)` → `0x3f804385`, the hard case the suite's
one-ulp mutant targets.

Order-independent hashes of every (input, result) pair (splitmix sum), comparable only with the same program: exp
`bfce31e136a7d48f`, exp2 `608fadff1eb1f332`, log `e2c492aaaa9201c3`, log2 `a65b32cd3f9ba8a6`, log10 `de0bea67b0a22aed`,
tanh `42359c76f41dc0d3`.

## Observations

- MSVC builds the port to the bits GCC (arm64) and Clang (x86-64) give: the goldens are constants of the test file.
- The UCRT's DOUBLE functions are not correctly rounded once brought to float on a few inputs (12 found here): a
  double reference is a filter, never a proof; the exact check decides.
- Not done here: the original CORE-MATH C beside the port (the Linux method of run
  `2026-12-20-multi-correctly-rounded-exp-log-pow`); the exact check against correct rounding replaces it.

## References

- Item `portable-exp-log-pow`; source-tree doc 32; runs `2026-12-20-i7-13850hx-msvc-ucrt-exp-log-pow` (the
  measurement that started the item), `2026-12-20-multi-correctly-rounded-exp-log-pow`.
