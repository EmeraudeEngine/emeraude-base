---
id: 2026-12-20-i7-13850hx-msvc-ucrt-exp-log-pow
title: Exponentials, logarithms and powers of MSVC's UCRT against the correctly rounded value — the float domain and the base's real inputs
date: 2026-12-20
kind: measurement
machines:
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB RAM"
    os: "Windows 11 26H2, ucrtbase.dll 10.0.26100.10248, MSVC cl 19.44"
    driver: "n/a (CPU only)"
build: Release (the base's flags, /O2 /fp:precise /MD)
heads:
  emeraude-base: develop@5de98f9
idle: true
supersedes: []
tags: [portable-floating-point, exp, log, pow, tanh, determinism, msvc, peer]
---

# Exponentials, logarithms and powers of MSVC's UCRT against the correctly rounded value

## Goal

The first measurement of item `portable-exp-log-pow` (owner, 2026-12-20: measured first, then ranked and ported). It
answers where MSVC's C library gives a result that is not correctly rounded, over the float domain of each function the
base calls with a float, and which of the base's call sites receive a wrong result on the inputs the base really gives
them. Run by the Windows peer session, recorded here by the owning session from its report.

## Setup

- The base links `/MD`: the values come from the user's Windows UCRT (`ucrtbase.dll` 10.0.26100.10248), not from the
  compiler. MSVC did NOT vectorize these calls under `/fp:precise` (C5002, reason 1102). A vectorizable loop gives the
  scalar results bit for bit (6 × 67 M inputs, 0 differ).
- **Float domain**: every non-NaN input (4 278 190 082 per function) against the double function rounded once. A case
  where that reference lies within 4 double ulps of a float rounding boundary is counted as "uncertain".
- **Exact check**: an 80-digit decimal evaluation of 4000 sampled differing cases per function, plus every uncertain
  case. The reference was right in 23 999 of the 24 000 sampled cases, MSVC wrong; the uncertain cases add at most 5
  missed ones (log 4, log10 1).
- **Real inputs**: a throwaway probe recorded every distinct (site, arguments, result) of the base's 55 call sites during
  the whole base suite (3020 tests) and the decimator's fingerprints. Every record was checked against the exact value.
- The sweep programs, the probe header and its substitution diff stayed in the peer's scratch directory (not in the
  repository); they compile with g++ and clang++ too (`#pragma loop` only warns).

## Results

### A. The whole float domain, MSVC against correctly rounded (every error ≤ 1 ulp)

| function | not correctly rounded |
|---|---|
| expf | 23 280 |
| exp2f | 168 364 |
| logf | 210 637 |
| log2f | 313 550 |
| log10f | 2 418 508 |
| tanhf | 4 289 534 (0.10 %) |

### B. powf over the families the base uses (every float in range)

| family | inputs | not correctly rounded |
|---|---|---|
| `powf(x, 2.0F)`, x ∈ [2^-63, 2^63] | 1.06 G | 122 505 — **not x·x** (against the exact square rounded once) |
| sRGB decode `powf(x, 2.4F)`, x ∈ (0, 1] | all | 4 010 156 (0.38 %) |
| sRGB encode `powf(x, 1/2.4F)` | all | 91 148 |
| decibels `powf(10, ±y)`, y ∈ [2^-20, 7.2] | 191 M | 8 360 / 11 676 |
| semitones `powf(2, ±y)`, y ∈ [2^-20, 4] | 184 M | 6 520 / 9 620 |
| random x ∈ [0, 1), y ∈ [0.05, 20.05) | 2·10^8 | 24 849 |

Double:
- `std::pow(float r, 3)` (`Math::sphereVolume`) is the DOUBLE pow: 427 722 of 335 M results are not correctly rounded
  (r ∈ [2^-20, 2^20], reference (r·r)·r exact then one rounding), **but after its cast to float, 0 differ**.
- `pow(10, n)`, n = 0..22: exact.
- 100 000 random inputs each, exact check: exp 470, log 11, log10 12, pow 52 not correctly rounded.

### C. The base's real inputs — the sites with a wrong result

The fingerprints call none of these functions.

| site | function | wrong / distinct inputs | feeds |
|---|---|---|---|
| `TreeSkinner.hpp`, `pow(heightRatio, trunkBendExponent)` (both lines; the exponent is 2) | powf | 35 / 300 000 (4.4 M calls, capped) and 2 / 32 021 | the tree wind-bend vertex weights (rendering) |
| `PixelFactory/Reduction.cpp`, sRGB encode `pow(linear, 1/2.4)` | powf | 1 / 3 987 | texture reduction |
| `FileFormatMIDI.hpp`, portamento `exp2` | exp2f | 1 / 2 000 | sound |
| `Synthesizer.hpp`, saturation `tanh` | tanhf | 112 / 6 212 (1.8 %) | sound |

Every other site that the suite reaches gave 0 wrong results on its real inputs:
- DiamondSquare `pow(2, -hurst)`;
- the gems' superellipse powers (ShapeGenerator CushionCut, MarquiseCut, PearCut);
- TreeSkeleton, TreeParametricGrower, TreeGrowthCurve;
- CurveTessellation (double);
- Astronomy and SolarSystem (double);
- `sphereVolume`;
- Synthesizer / Processor;
- the MIDI pitch bend.

Not exercised by the suite:
- `BaseUtility::round`'s `pow(10, n)` (exact, B);
- the deprecated `getE`;
- SolarSystem's second `log10`;
- DLSSoundBank's `lround(-200 · log10)` (integer result).

### D. What reaches physics

- `sphereVolume` → the Toolkit's mass: proven identical (B).
- DiamondSquare's decay → ground heights → the physics of balls-of-steel, collision, lighten-marbles, terrain and
  water-world. `powf(2, -h)` was checked exactly for h = 0.5 … 2, the values in use (1.0 and 1.25) included: every one
  correctly rounded on MSVC. Over all h, 0.005 % are not.
- projet-alpha's city replay was already identical on this machine at engine 89895c45 (the trigonometry round).
- Nothing else in the base feeds physics.

## Observations

- This measures MSVC against correct rounding, NOT MSVC against glibc: glibc's binary32 functions are not all
  correctly rounded either, so where Windows and Linux actually part is a subset of the counts above.
- `pow(x, 2)` is not `x * x` on MSVC: an integer exponent written as a `pow` is a portability defect by itself.
- No physics site is affected today; the parts reach geometry (tree skinning), a texture reduction and sound.
- Owner decision 2026-12-20 ("CORE-MATH + structural exponents"):
  - CORE-MATH's binary32 expf, exp2f, logf, log2f, log10f, powf and tanhf are ported behind `Math::` wrappers under
    `EMERAUDE_PORTABLE_FLOATING_POINT`, and the geometry, texture and terrain sites go through them;
  - a structural exponent becomes arithmetic (`pow(h, 2)` → `h * h`, the 8-bit sRGB decode a 256-entry table);
  - double and sound stay on the C library, documented as non-portable.
  The work is item `portable-exp-log-pow`.
- Unreal Engine 5's `FMath::Pow` / `Exp` / `Loge` call the platform's C library: no guarantee across OS. Unity's Burst
  offers `FloatMode.Deterministic` for cross-platform determinism.

## References

- Item `portable-exp-log-pow`; source-tree doc 32 (the trigonometric wrappers); run
  `2026-12-19-rpi5-portable-trig-migration`.
