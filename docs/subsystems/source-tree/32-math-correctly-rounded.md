## Math: correctly rounded float trigonometry — the same bits on every platform (2026-12-17)

`src/Math/CorrectlyRounded.hpp` (header-only, module `math`): `CorrectlyRounded::sin()`, `cos()`, `tan()`, `atan2()`
of a `float`, and the dispatching wrappers `Math::sine()`, `cosine()`, `tangent()`, `arcTangent2()` of
`src/Math/Base.hpp`. Owner decisions 2026-12-17: port CORE-MATH, behind the same opt-in option as the contraction
(`EMERAUDE_PORTABLE_FLOATING_POINT`, Off by default; the contraction half left the option on 2026-12-19 and is always
off, see below), through wrappers, at the sites the physics proved plus the rotation
primitives, proven by golden values and an exhaustive comparison.

**Why.** The C libraries' float `sinf` / `cosf` / `tanf` / `atan2f` are not correctly rounded, and each one rounds
differently: over every positive float of [2^-24, 4) (`sinf`, `cosf`; other ranges for the others, about 2 × 10^8
values each), glibc 2.41, Apple's libm and the MSVC static UCRT disagree with the correctly rounded value on up to
millions of inputs, small angles included (`sinf`: 977 906 / 1 000 029 / 53 250 inputs; no two libraries share a hash
for any function; glibc's `tanf` and `atan2f` are correctly rounded, Apple's and MSVC's are not). The engine's physics integrates rotations through them every
substep, and a one-ulp difference grows into a visibly different trajectory: after `-ffp-contract=off` the bench still
differed between the three OS on 9 to 14 of its 53 stations, most of them parting first on an orientation. Routing
those calls through one deterministic implementation made the three OS bit-identical on all 53 stations. Runs:
emeraude-engine `docs/rundb/2026-12-17-multi-libm-float-trig-cross-os-drift.md` and the port's own run beside it.

**What it is.** A port of CORE-MATH (https://core-math.gitlabpages.inria.fr/, INRIA, MIT license, commit bc3d0280):
`sinf.c`, `cosf.c`, `tanf.c` (Alexei Sibidanov) and `atan2f.c` (Alexei Sibidanov, Paul Zimmermann). A correctly
rounded function returns the float nearest to the exact value: there is only one right answer, so every correct
implementation, every compiler and every CPU gives the same bits. The authors state the correct rounding of their code
with or without FMA contraction, provided it is used "either everywhere or nowhere" (README § FMA contraction, which
recommends `-ffp-contract=off` or `on` in production and cites GCC bug 106902): GCC's C++ default,
`-ffp-contract=fast`, fuses across statements and is NOT covered. Built that way on Linux arm64 (GCC 14, 2026-12-19),
`sin()` returned 0xB3BBBD2F for π (0x40490FDB) instead of the correctly rounded 0xB3BBBD2E (the exact value lies at
0.483 of the ulp), and `cos()` the same one-ulp error on ±π/2: `SineIsGolden` and `CosineIsGolden` failed (run
`docs/rundb/2026-12-19-rpi5-base-suite-linux-arm64.md`). Hence the
base's `EMERAUDE_COMPILE_OPTIONS` carry `-ffp-contract=off` unconditionally since that day (`docs/integration.md`); a
target that compiles this header without those options is outside its contract.

**The port** keeps every floating-point expression of the original, in the same order and grouping. What changed (the
header's comment lists it too): `std::bit_cast` for the type punning; a portable 64 × 64 → 128 multiplication for the
large-argument reduction (MSVC has no `__int128`); roundeven as `(x + 1.5 × 2^52) - 1.5 × 2^52` (the same integer for
|x| < 2^51, here below 2^31; no library call); unsigned arithmetic where the original wraps a signed `int`; no `errno`,
no floating-point exception raised on purpose; the NaN returned for an infinite argument is
`std::numeric_limits< float >::quiet_NaN()` (the original's `0.0f / 0.0f` has another sign bit on x86-64 than on arm64).

**The contract.**
- Every float input, the specials included: `sin(±0) = ±0`, `cos(±0) = 1`, an infinity gives a NaN, a NaN propagates.
  `atan2` follows C's Annex F for zeros and infinities (`atan2(±0, -0) = ±π`, `atan2(±∞, -∞) = ±3π/4`…).
- **A NaN's payload is not part of the contract**: x86-64 and arm64 propagate NaN operands differently. The tests and
  the hashes fold every NaN into one value.
- The default rounding mode (to nearest, ties to even) is assumed, as everywhere in the cascade.
- A `double` is never routed: the wrappers send it to the standard library (the physics computes in float).

**The wrappers** (`Math/Base.hpp`): with `EMERAUDE_PORTABLE_FLOATING_POINT` defined, `sine< float >()` calls
`CorrectlyRounded::sin()` (same for the three others); without it, and for a `double`, they call `std::sin()`… so a
build without the option compiles exactly what it compiled before. `Math/Base.hpp` includes `CorrectlyRounded.hpp` only
when the option is on. The define comes from `EMERAUDE_COMPILE_DEFINITIONS` (the three platform branches), which the
base's flags target and the engine (PUBLIC) propagate: every consumer of the engine sees the same inline bodies (no ODR
split between a library and its application).

**Where it is used** (the sites a measurement proved, plus the rotation primitives they call):
- base `Matrix::rotationX()` / `rotationY()` / `rotationZ()` / `rotation(radian, axis)`; `Quaternion::setFromEulerAngles()`,
  `fromAngleAxis()`, `toAngleAxis()` (the `2 atan2(|v|, w)`), `setFromScaledAxis()` (`RigidBody::integrateOrientation()`,
  every substep);
- engine: the wheel slip angles of `SoftStepSolver`, the Ackermann steering of `Vehicle`, `rotatedAbout()` and the
  slope cosine of `Scene.physics.cpp`, the walkable cosine of `CharacterController`.
- NOT routed (no measurement asked for them, or no port): `Quaternion` slerp / `toEulerAngles()` (`acos`, `asin`), the
  degree helpers (`cotan()`…), every other `std::sin` of the cascade (rendering, audio, generators). A new deterministic
  computation calls the wrappers.

**Proof.**
- Exhaustive, against the ORIGINAL C code (compiled by GCC 14, Linux x86-64): `sin`, `cos`, `tan` on all 2^32 floats,
  0 mismatch; `atan2` on the 4 781 hard cases of CORE-MATH's `atan2f.wc` (each with its four signs and both orders), an
  869 × 869 grid of specials and powers of two, and 2^34 pseudo-random pairs (uniform bits, near-equal magnitudes,
  magnitudes 2^20 to 2^30 apart): 17 180 662 593 pairs, 0 mismatch. The port built by Clang with
  `-march=native -ffp-contract=on` (FMA contracted) still matches on all 2^32 floats. The harness was a scratch program,
  not kept; its method is this paragraph.
- Unit tests `test_MathCorrectlyRounded.cpp`: golden bits computed by the original (the hard cases of each function,
  the boundaries of every path, subnormals, the largest float, infinities, NaN, both signs, random bits), plus a sweep
  hash over every 4093rd float (and 2^20 atan2 pairs): six tests, a failure on one OS is a portability defect of the
  port, never a value to re-record. `DispatchFollowsTheOption` checks the wrappers in both builds.
- Cross-OS: a hash of the port over every float (and 2^30 atan2 pairs) is the same on Linux (GCC), macOS arm64
  (AppleClang) and Windows (MSVC); the base suite passes on the three; the engine's physics bench is bit-identical on
  the three, 53 of 53 stations (emeraude-engine run `2026-12-17-multi-correctly-rounded-trig-port-validation`).
- After the clang-tidy refactor of the same day (the double-double helpers on `Detail::DoubleDouble` values, the
  reductions returning a `Reduction`, the tables read through `Detail::tableAt()`, no operation touched): the exhaustive
  comparison again 0 mismatch (GCC, and Clang with FMA contracted) and the port hash unchanged on the three OS
  (emeraude-base run `docs/rundb/2026-12-17-multi-correctly-rounded-trig-refactor-check.md`).

**Cost.** Throughput on an i9-14900K (one core, GCC 14 `-O2`, 2^22 calls in the physics' ranges): `sin` 2.6 ns
against glibc's 4.9, `cos` 2.6 / 4.9, `tan` 3.4 / 3.8, `atan2` 5.0 / 6.2: the port is inline and faster than glibc
there. Apple M6 against Apple's libm: 2.4 / 3.9-4.0, 2.5 / 4.2, 2.2 / 4.2, 2.2 / 4.5; Windows i7-13850HX against the
static UCRT: 2.8-3.4 / 6.3-7.5, 2.8-3.1 / 6.4-7.5, 3.6-4.0 / 6.1-6.7, 6.0-6.5 / 14.4-14.6. Faster everywhere.

**Traps.**
- ⚠️ Never "simplify" an expression of the port (regroup a sum, hoist a product, replace the shift by `std::round`):
  the correct rounding was established for THESE operations. Rerun the exhaustive comparison after any edit.
- ⚠️ A local variable named `sine` / `cosine` hides the wrappers in its own initializer (`const auto sine = sine(x)`
  does not compile): the base's rotation code names them `sinAngle` / `cosAngle`.
- ⚠️ `-ffast-math` (`EMERAUDE_ENABLE_FP_OPTIMIZATION`) may fold `(x + C) - C` and reassociate the polynomials: the
  port's guarantee does not hold under it.
