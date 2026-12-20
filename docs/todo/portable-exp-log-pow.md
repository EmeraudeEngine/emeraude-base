---
id: portable-exp-log-pow
title: Exponentials, logarithms and powers — measure where the C libraries part, then make them portable
status: in-progress
priority: high
scope: src/Math/CorrectlyRounded.hpp, src/Math/Base.hpp, the direct std::exp / exp2 / log / log2 / log10 / pow / tanh calls of src/
opened: 2026-12-20
tags: [portable-floating-point, determinism, core-math]
needs: [macos]
---

# Exponentials, logarithms and powers — measure where the C libraries part, then make them portable

## Why

After the trigonometric wrappers (source-tree doc 32) and the inverse ones (`arcCosine` / `arcSine` / `arcTangent`, 2026-12-20), the
base still calls the C library directly for `exp` / `exp2` (21 lines), `log` / `log2` / `log10` (10), `pow` (29) and
`tanh` (1), counted on 2026-12-20 outside `src/Testing/`. A float site among them gives different bits per OS wherever
its libm is not correctly rounded: the same defect as `acos` on the geodesic (MSVC against glibc, 2026-12-20). Many of
these calls take a `double` (astronomy) or feed only colours and sound (`pow` in the sRGB conversions, the synthesizer),
where a one-ulp difference may never reach a visible or replayed result.

Owner decision 2026-12-20: a separate item, MEASURED FIRST, then ranked and ported.

## Done (2026-12-20)

The measurement (run `2026-12-20-i7-13850hx-msvc-ucrt-exp-log-pow`), the owner's decisions and the port are in
source-tree doc 32 (§ The exponentials, logarithms and powers since 2026-12-20, § Proof, § Cost, § Traps): CORE-MATH's
seven binary32 functions behind `Math::exponential()` … `hyperbolicTangent()`, the float sites of geometry, textures and
terrain routed, the literal 8-bit sRGB tables, `getE()` deleted. Linux arm64 (GCC 14) and Linux x86-64 (Clang 19): 0
mismatch against the original C, before and after the clang-tidy refactor (run
`2026-12-20-multi-correctly-rounded-exp-log-pow`).

## What remains

- ~~Windows~~ DONE 2026-12-20 (run `2026-12-20-i7-13850hx-msvc-correctly-rounded-exp-log-pow`): MSVC 19.44, the
  suite in Release with `EMERAUDE_PORTABLE_FLOATING_POINT` On and Off, the 17 tests (goldens and sweep hashes) passed,
  the float-domain sweep against the wrappers with an exact check: 0 result that is not correctly rounded.
- **macOS** (`needs`): the base suite in Release, On and Off (the sixteen `MathCorrectlyRounded` tests, their goldens
  and sweep hashes, `PixelFactoryProcessor.sRGBByteTablesAreCorrectlyRounded`), and the same float-domain sweep with
  the exact check (the Windows lane's program can be sent); then the item is closed. (The sixteen tests already passed
  on macOS at base `e3ae59b`, in the macOS lane's build round of 2026-12-20; the sweep was not run there.)

## References

- Source-tree doc 32 (the port rules, the proof method, the inverse functions' lot of 2026-12-20).
