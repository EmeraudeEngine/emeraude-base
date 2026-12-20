---
id: 2026-12-20-multi-correctly-rounded-inverse-trig
title: Correctly rounded arc cosine, arc sine and arc tangent — the CORE-MATH port against the original, exhaustively, with GCC and Clang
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
  emeraude-base: develop@5de98f9 + the lightmap tie-order lot + the inverse-trigonometry lot (before their commits)
  core-math: bc3d0280
idle: true
supersedes: []
tags: [portable-floating-point, trigonometry, core-math, exhaustive, arm64, peer]
---

# Correctly rounded arc cosine, arc sine and arc tangent — the CORE-MATH port against the original

## Goal

Item `portable-inverse-trigonometry` (owner, 2026-12-20, "Trigo inverse d'abord") ports CORE-MATH's `acosf`, `asinf` and
`atanf` into `Math::CorrectlyRounded` behind the wrappers `Math::arcCosine()` / `arcSine()` / `arcTangent()`. The run
proves the port gives the original's bits on every float with two compilers, and measures what moves and what it costs.
The Linux arm64 leg was run by the peer session, recorded here by the owning session from its report. The owning
session ran the Clang leg on x86-64.

## Setup

- The port: CORE-MATH commit bc3d0280, `src/binary32/{acos,asin,atan}` (Alexei Sibidanov, MIT); the same port rules as
  the trigonometric four (every expression in order, `std::bit_cast`, no `errno`; the out-of-domain NaN is
  `std::numeric_limits<float>::quiet_NaN()`, the original's `0.0f / 0.0f`).
- The harness: every one of the 2^32 floats through the port and through the original C compiled beside it, NaNs folded
  (a NaN equals a NaN whatever its payload). Arm64: GCC 14.2.0. x86-64:
  `clang -O2 -ffp-contract=off -c acosf.c asinf.c atanf.c`, then
  `clang++ -std=c++20 -O2 -ffp-contract=off -I<base>/src harness.cpp *.o -pthread`.
- A negative control: the port's `acos` against the original `asinf`.
- Golden tests: `ArcCosineIsGolden` (84 inputs), `ArcSineIsGolden` (84), `ArcTangentIsGolden` (92), values computed by the
  ORIGINAL C (path boundaries, the hard cases the sources name, specials, both signs, random bits).

## Results

| check | acos | asin | atan |
|---|---|---|---|
| port vs original, all 2^32 floats, GCC 14.2.0 arm64 | 0 | 0 | 0 |
| port vs original, all 2^32 floats, clang 19.1.7 x86-64 | 0 | 0 | 0 |
| port vs glibc 2.41 (arm64) | 0 | 0 | 0 |
| sweep hash | 0xF4D44FA17220853E | 0xE23C66C3CBD66B0F | 0x72F219B2B2EE8F68 |

- Negative control (port `acos` vs original `asinf`): 2 130 706 434 mismatches; the harness sees a difference.
- Base suite, Release, arm64: option Off 3032 ran, 3028 passed, 4 skipped, 0 failed; option On the same. 0 warning in
  both builds.
- Golden fingerprints, arm64: NOTHING moves, Off or On. The eight equal the values after the lightmap tie-order lot
  (sphere48-normalmap 542eada1dd431769 nm 2d68e5b7a00ba288, geodesic 343770a0a439337b in both). glibc 2.41's functions
  are already correctly rounded there.
- Cost on the Pi, 2^22 dependent calls, best of 7, idle (load 1.1):

| function | port | glibc 2.41 |
|---|---|---|
| acos | 13.3 ns | 11.7 ns |
| asin | 13.1 ns | 12.2 ns |
| atan | 16.2 ns | 12.9 ns |

## Observations

- The port is 8 to 26 % slower than glibc on the Pi: glibc 2.41 ships CORE-MATH's own versions compiled, so the port
  buys portability, not speed, there. x86-64, the M6 and MSVC are not measured.
- Expected, NOT proven by this run: on Windows with the option On, the geodesic golden should go from
  2e2367ba9aa52a4f to Linux's 343770a0a439337b (MSVC's `acosf` is not correctly rounded: run
  `2026-12-20-multi-portable-trig-three-os`). The peers' next round proves it.

## References

- Source-tree doc 32; runs `2026-12-20-multi-portable-trig-three-os`, `2026-12-19-rpi5-portable-trig-migration`.
