---
id: portable-exp-log-pow
title: Exponentials, logarithms and powers — measure where the C libraries part, then make them portable
status: in-progress
priority: high
scope: src/Math/CorrectlyRounded.hpp, src/Math/Base.hpp, the direct std::exp / exp2 / log / log2 / log10 / pow / tanh calls of src/
opened: 2026-12-20
tags: [portable-floating-point, determinism, core-math]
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

## Measured (2026-12-20, Windows)

Run `2026-12-20-i7-13850hx-msvc-ucrt-exp-log-pow`:
- MSVC's UCRT is not correctly rounded on any of `expf`, `exp2f`, `logf`, `log2f`, `log10f`, `powf` or `tanhf` over the
  float domain (every error ≤ 1 ulp). `powf(x, 2)` is not `x * x`.
- On the base's real inputs, four sites get a wrong result: TreeSkinner's bend weights, Reduction's sRGB encode, the
  MIDI portamento and the Synthesizer's saturation. No physics site is hit.

## Owner decisions (2026-12-20)

- **"CORE-MATH + structural exponents"**:
  - port CORE-MATH's binary32 `expf`, `exp2f`, `logf`, `log2f`, `log10f`, `powf` and `tanhf` behind `Math::exponential`
    / `exponential2` / `logarithm` / `logarithm2` / `logarithm10` / `power` / `hyperbolicTangent`, under
    `EMERAUDE_PORTABLE_FLOATING_POINT`;
  - route the float sites of geometry, textures and terrain through them;
  - double and sound stay on the C library, listed in doc 32 as non-portable.
  - Set aside: the structural exponents alone (the other float sites stay on libm), and porting the sound too
    (bit-exact audio).
- **TreeSkinner's bend exponent** is a parameter (default 2): `Math::power(heightRatio, e)`. A correctly rounded x^2 is
  exactly `fl(x * x)`, so the default keeps a multiplication's bits. The card's `pow(top ? 1 : 0, e)` becomes
  `top ? 1 : 0`. Set aside: a special case for 2, an integer exponent.
- **The 8-bit sRGB tables** (Reduction's `sRGBTables()`): literal `constexpr` arrays generated once by the original
  CORE-MATH `powf`, and a unit test that recomputes each entry through `CorrectlyRounded` with bit equality. Unreal
  Engine 5 and Unity decode 8-bit sRGB through a fixed table too. Set aside: building the table at first use through
  `Math::power` (portable with the option On only).
- **`getE()`** (deprecated, no caller in the base, the engine, projet-alpha or a downstream application) is deleted.

## What remains

- The port and the site migration: the Linux arm64 lane, in progress (exhaustive comparisons against the original C).
- The proof on the three OS: the run's sweep against the new wrappers (0 not correctly rounded), the base suite, the
  goldens; Windows and macOS through the peers.

## References

- Source-tree doc 32 (the port rules, the proof method, the inverse functions' lot of 2026-12-20).
