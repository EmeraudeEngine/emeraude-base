---
id: 2026-12-20-multi-correctly-rounded-exp-log-pow
title: Correctly rounded exponentials, logarithms, powers and tanh — the CORE-MATH port against the original, exhaustively, with GCC and Clang
date: 2026-12-20
kind: measurement
machines:
  - hardware: "Raspberry Pi 5 Model B Rev 1.1, 4x Cortex-A76 2.4 GHz (arm64), 8 GB RAM, NVMe SSD"
    os: "Debian 13.8, kernel 6.18 (rpi-2712), GCC 14.2.0 (Debian 14.2.0-19), glibc 2.41"
    driver: "n/a (CPU only)"
  - hardware: "Desktop, Intel Core i9-14900K 24 cores / 32 threads, 128 GB RAM"
    os: "Debian 13 (x86-64), Debian clang 19.1.7"
    driver: "n/a (CPU only)"
build: Release (-O2, -ffp-contract=off)
heads:
  emeraude-base: develop@b76acf0 + the exponentials lot, v2 then v3 (before its commit)
  core-math: bc3d0280
idle: false
supersedes: []
tags: [portable-floating-point, exponential, logarithm, power, core-math, exhaustive, arm64, peer]
---

# Correctly rounded exponentials, logarithms, powers and tanh — the CORE-MATH port against the original

## Goal

Does the port of CORE-MATH's `expf`, `exp2f`, `logf`, `log2f`, `log10f`, `powf` and `tanhf` in
`Math::CorrectlyRounded` give the original's bits on every input, after its clang-tidy refactor (v3: `pow()` split
along its specials, `isPowerExact()` and `exp2()` along their branches, the tables in designated initializers), with
GCC on arm64 and with Clang on x86-64?

## Setup

- A harness (the Linux arm64 lane's `harness-explogpow.cpp`) compares the port (`-I emeraude-base/src`) with the
  original C files of CORE-MATH bc3d0280 compiled beside it (`-O2 -ffp-contract=off`). Unary functions: every one of
  the 2^32 float bit patterns. `pow`: x^2.4 and x^(1/2.4) for every x of (0, 1]; 10^y and 2^y for every y; 2^32 random
  bit pairs; 2^32 random pairs in range; CORE-MATH's worst cases `powf.wc`; the exact and midpoint candidates.
- arm64: `g++ -std=c++20 -O2 -ffp-contract=off -Wall -Wextra -Wconversion -Wfloat-conversion -Wdouble-promotion
  -Wshadow -Wsign-conversion`, the tree b76acf0 + v2 + v3 rebuilt from the patches (the three v3 files checked byte
  for byte against the tested ones).
- x86-64: `clang++ -std=c++20 -O2 -ffp-contract=off`, the lane's sources after v3, run on 24 cores (`taskset -c 8-31`)
  while the machine ran a replay instance (idle: false; the result is a bit comparison, not a time).

## Results

arm64 (GCC 14.2.0), the lane's report: 0 warning; exp, exp2, log, log2, log10, tanh: 0 mismatches over 2^32 floats
each; pow: x^2.4 and x^(1/2.4) on (0,1] (1 065 353 216 pairs each), 10^y and 2^y (2^32 each), random bits (2^32),
random in range (2^32), `powf.wc` (460 507), exact and midpoint candidates (37 612 830): 0 each; **TOTAL 0**, EXIT 0.

x86-64 (clang 19.1.7), the harness's lines (two runs: every family, then `pow` again with the path of `powf.wc`,
which the first run had not found — its line read `0 mismatches over 0 pairs`):

```
exp: 0 mismatches over 2^32 floats
exp2: 0 mismatches over 2^32 floats
log: 0 mismatches over 2^32 floats
log2: 0 mismatches over 2^32 floats
log10: 0 mismatches over 2^32 floats
tanh: 0 mismatches over 2^32 floats
pow x^2.4 on (0,1]: 0 mismatches over 1065353216 pairs
pow x^(1/2.4) on (0,1]: 0 mismatches over 1065353216 pairs
pow 10^y, every y: 0 mismatches over 4294967296 pairs
pow 2^y, every y: 0 mismatches over 4294967296 pairs
pow random bits: 0 mismatches over 4294967296 pairs
pow random in range: 0 mismatches over 4294967296 pairs
pow powf.wc: 0 mismatches over 460507 pairs
pow exact and midpoint candidates: 0 mismatches over 37612830 pairs
TOTAL 0
```

Negative controls (arm64): the comparison sees a difference — the port's log against the original's log2f gives
2 139 095 038 mismatches, the port's pow(x, 2.4) against the original's powf(x, 2.4 + 1 ulp) on (0, 1] gives
465 180 782; a one-ulp mutant of the new `binaryExponentHardCase()` at 0x3b429d37 gives exactly 1 exp2 mismatch, at
0x3b429d37 (the harness reaches the split-out path).

The base suite (arm64, the lane): `EMERAUDE_PORTABLE_FLOATING_POINT` Off 3050 ran, 3046 passed, 4 skipped, 0 failed;
On the same. Here (x86-64, the gate, On): 3050/3050 ran, 3046 passed, 0 failed, 4 skipped.

## Observations

- The refactor moved control flow only: the same bits as the original on both compilers and both architectures.
- The original's `± 0x1p-25F` / `0x1p-26F` terms of exp2's hard cases are below half an ulp: they only raise the
  inexact flag (a sign-flip mutant of them is equivalent, 0 mismatches). The port raises no flag on purpose
  (source-tree doc 32).
- Not run here: MSVC and Apple Clang (the item `portable-exp-log-pow`, Windows then macOS).

## References

- Item `portable-exp-log-pow`; source-tree doc 32; run `2026-12-20-i7-13850hx-msvc-ucrt-exp-log-pow` (why);
  run `2026-12-20-multi-correctly-rounded-inverse-trig` (the same harness method).
