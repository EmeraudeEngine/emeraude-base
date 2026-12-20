---
id: portable-exp-log-pow
title: Exponentials, logarithms and powers — measure where the C libraries part, then make them portable
status: open
priority: high
scope: src/Math/CorrectlyRounded.hpp, src/Math/Base.hpp, the direct std::exp / exp2 / log / log2 / log10 / pow / tanh calls of src/
opened: 2026-12-20
tags: [portable-floating-point, determinism, core-math]
needs: [windows]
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

## What remains

- List every call: function, float or double, what it feeds (physics, geometry, a texture, sound, a cold path).
- Measure on Windows (MSVC's UCRT), then on macOS (Apple's libm), against the correctly rounded value, on the inputs the
  base really gives them (the suite, the decimator's fingerprints, the shape and texture generators, projet-alpha's
  physics bench and city replay) and over the float domain of each function used with a float. The `needs` lists the
  next OS to run.
- Bring the measurement to the owner: which sites part, what they change, the cost of porting each function from
  CORE-MATH (MIT, the same project as the trigonometry), and the alternatives.

## References

- Source-tree doc 32 (the port rules, the proof method, the inverse functions' lot of 2026-12-20).
