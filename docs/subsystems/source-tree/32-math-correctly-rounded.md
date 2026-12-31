## Math: correctly rounded float trigonometry — the same bits on every platform (2026-12-17)

`src/Math/CorrectlyRounded.hpp` (header-only, module `math`): `CorrectlyRounded::sin()`, `cos()`, `tan()`, `atan2()`
and, since 2026-12-20, `acos()`, `asin()`, `atan()`, `exp()`, `exp2()`, `log()`, `log2()`, `log10()`, `pow()`,
`tanh()` of a `float`, and the dispatching wrappers `Math::sine()`, `cosine()`, `tangent()`, `arcTangent2()`,
`arcCosine()`, `arcSine()`, `arcTangent()`, `exponential()`, `exponential2()`, `logarithm()`, `logarithm2()`,
`logarithm10()`, `power()`, `hyperbolicTangent()` of `src/Math/Base.hpp`. Owner decisions 2026-12-17: port CORE-MATH, behind the same opt-in option as the contraction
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
`sinf.c`, `cosf.c`, `tanf.c` (Alexei Sibidanov) and `atan2f.c` (Alexei Sibidanov, Paul Zimmermann); on 2026-12-20, from
the same commit, `acosf.c`, `asinf.c` and `atanf.c` (Alexei Sibidanov), owner decision "Trigo inverse d'abord"; then,
the same day, `expf.c`, `exp2f.c`, `tanhf.c`, `log2f.c`, `log10f.c` (Alexei Sibidanov), `logf.c` and `powf.c` (Alexei
Sibidanov, Paul Zimmermann), owner decision "CORE-MATH + structural exponents" taken on the measurement of MSVC's UCRT
(emeraude-base run `2026-12-20-i7-13850hx-msvc-ucrt-exp-log-pow`: over the float domain MSVC misses the correctly
rounded value on 23 280 `expf` to 4 289 534 `tanhf` inputs, 0.38 % of the sRGB decodes `powf(x, 2.4)`, and
`powf(x, 2)` is not `x * x` on 122 505 inputs; set aside: leaving them on the C library, or only rewriting the sites).
A correctly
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
no floating-point exception raised on purpose (an overflow, an underflow or a division by zero returns its infinity or
zero directly; `powf.c`'s save and restore of the inexact flag around an exact result is gone); the NaN returned for an
invalid argument is `std::numeric_limits< float >::quiet_NaN()` (the original's `0.0f / 0.0f` has another sign bit on
x86-64 than on arm64; `log10f.c` builds a negative one). In `powf.c`'s `is_exact()` the port answers false where the
original shifts by 32 bits or more (an undefined shift, reached only for |y| >= 2^32 with x = 2^e, whose result
overflows or underflows before the test), computes `e · n` on 64 bits, and leaves out a product `m^y` the original
computes and never reads; the three log files share their reciprocal table, `expf.c` and `exp2f.c` their tables and
polynomials (identical in the sources, checked).

**The contract.**
- Every float input, the specials included: `sin(±0) = ±0`, `cos(±0) = 1`, an infinity gives a NaN, a NaN propagates.
  `acos()` / `asin()` of an argument outside [-1, 1] (an infinity included) give a NaN, as the standard library does;
  `acos(1) = +0`, `acos(-1)` = π rounded; `atan(±∞)` = ±π/2 rounded, `atan(±0) = ±0`.
  `atan2` follows C's Annex F for zeros and infinities (`atan2(±0, -0) = ±π`, `atan2(±∞, -∞) = ±3π/4`…).
  `exp(+∞) = +∞`, `exp(-∞) = +0`, an overflow gives +∞, an underflow +0 or a subnormal; `exp2()` of an integer is the
  exact power of two. `log()` / `log2()` / `log10()` of ±0 give -∞, of a negative number (or -∞) a NaN, of +∞ +∞;
  `log2()` of a power of two and `log10()` of a power of ten are exact. `pow()` follows C's Annex F: `x^±0 = 1` and
  `1^y = 1` even for a quiet NaN, `(-1)^±∞ = 1`, a negative base with a non-integer finite exponent gives a NaN, `±0`
  with a negative exponent gives `±∞` (the sign kept for an odd integer exponent); an exact result is exact.
  `tanh(±∞) = ±1`.
- **A NaN's payload is not part of the contract**: x86-64 and arm64 propagate NaN operands differently. The tests and
  the hashes fold every NaN into one value.
- The default rounding mode (to nearest, ties to even) is assumed, as everywhere in the cascade.
- A `double` is never routed: the wrappers send it to the standard library (the physics computes in float).

**The wrappers** (`Math/Base.hpp`): with `EMERAUDE_PORTABLE_FLOATING_POINT` defined, `sine< float >()` calls
`CorrectlyRounded::sin()` (same for the others); without it, and for a `double`, they call `std::sin()`… so a
build without the option compiles exactly what it compiled before — except the 2026-12-20 rewrites that hold in both
builds: the literal sRGB byte tables, `sphereVolume()`'s float cube and `Utility::round()`'s powers of ten. `Math/Base.hpp` includes `CorrectlyRounded.hpp` only
when the option is on. The define comes from `EMERAUDE_COMPILE_DEFINITIONS` (the three platform branches), which the
base's flags target and the engine (PUBLIC) propagate: every consumer of the engine sees the same inline bodies (no ODR
split between a library and its application).

**Where it is used** (the sites a measurement proved, plus the rotation primitives they call):
- base `Matrix::rotationX()` / `rotationY()` / `rotationZ()` / `rotation(radian, axis)`; `Quaternion::setFromEulerAngles()`,
  `fromAngleAxis()`, `toAngleAxis()` (the `2 atan2(|v|, w)`), `setFromScaledAxis()` (`RigidBody::integrateOrientation()`,
  every substep);
- engine: the wheel slip angles of `SoftStepSolver`, the Ackermann steering of `Vehicle`, `rotatedAbout()` and the
  slope cosine of `Scene.physics.cpp`, the walkable cosine of `CharacterController`.
- **Every other call of the base since 2026-12-19** (owner decision 2026-12-17, the whole base in one lot): `Math/`
  (`Astronomy`, `SolarSystem`, `Quaternion` slerp and `eulerAngles()`, `Vector::angle2D()` and `rotateTowards()`, the
  degree helpers `cotan()` / `fastCotan()`, `cosineInterpolation()`), `VertexFactory/` (`ShapeGenerator`, `TreeSkinner`,
  `TreeParameters`, `TextureCoordinates`, `FileFormatMDx`), `WaveFactory/` (`Synthesizer`, `FileFormatMIDI`) and
  `PixelFactory/Reduction.cpp`: 201 lines in 13 files. Only the wrappers themselves (8 lines) and the definitions of
  `CorrectlyRounded.hpp` call the C functions; projet-alpha's gate step `portable-math` refuses any other direct call of
  the base (the tests keep theirs: they compute expected values with the standard library on purpose). Since 2026-12-20 the
  inverse functions too: the 18 direct `std::acos` / `asin` / `atan` of `src/` (`Astronomy` 4, `SolarSystem` 4,
  `Quaternion` 3 — the slerp's two `acos`, `eulerAngles()`'s `asin` —, `Vector` 2 — `angle()` and the cone test of
  `rotateTowards()` —, `ShapeGenerator` (the geodesic's V), `ShapeProcessor` (the unwrap's seam angle),
  `TextureCoordinates`, `TreeParametricGrower`; the deprecated `getPi()` (`atan(1) × 4`), called by nobody in the base,
  the engine, projet-alpha or a downstream application, was deleted — owner decision 2026-12-20; use
  `std::numbers::pi_v`).
- **The exponentials, logarithms and powers since 2026-12-20** (owner decisions of that day; each names the option set
  aside):
  - Through the wrappers, the float sites of geometry, textures and terrain: `TreeSkeleton` (the pipe-model radii, 2),
    `TreeParametricGrower` (flare, clone share, child radius, 3), `TreeGrowthCurve` (`heightFactor()`'s two `exp` and its
    `pow`, the crown length), `ShapeGenerator`'s gem superellipses (cushion, marquise, pear, 4), `TreeSkinner`'s trunk
    bend weight (2), `CurveTessellation`'s centripetal parameter (a template, double in its uses: there it still reaches
    `std::pow`), `PixelFactory/Reduction.cpp`'s `sRGBToLinear()` / `linearToSRGB()` (for a 16-bit or float channel),
    `DiamondSquare`'s per-level decay as `exponential2(-hurst)` (the same correctly rounded value as `pow(2, -hurst)`,
    cheaper).
  - `TreeSkinner`'s exponent is an option (`trunkBendExponent`, 2 by default, clamped to 1e-3 or more): decision Q1,
    `Math::power(heightRatio, e)` — a correctly rounded `x^2` IS `x * x` rounded once, so the default keeps a
    multiplication's bits and any other value stays right; set aside: a special case for 2, or an integer option. The
    billboard card's weight `pow(top ? 1 : 0, e)` became `top ? 1 : 0` (0^e = 0 and 1^e = 1 for e > 0).
  - Decision Q2: the two 8-bit sRGB tables of `Reduction.cpp` (256 decoded bytes, 255 encoder thresholds) are LITERALS
    generated once by the original CORE-MATH `powf` with `sRGBToLinear()`'s float arithmetic (the generator stayed in a
    scratch directory; the run file of the lot cites it), and `PixelFactoryProcessor.sRGBByteTablesAreCorrectlyRounded`
    recomputes every entry through `CorrectlyRounded::pow()`: the 8-bit decode is the same everywhere even with the
    option Off, at no startup cost. Set aside: building them at the first call through `Math::power()` (portable only
    with the option). Unreal Engine 5 and Unity decode 8-bit sRGB through a fixed table or the GPU's sRGB formats too.
  - Structural exponents become arithmetic: `sphereVolume()` of a float cubes it as `(r · r) · r` in double (a float's
    square is exact there, so one rounding: the bits of a correctly rounded `pow(r, 3)`; a double radius keeps
    `std::pow`); `Utility::round()` builds `10^precision` by multiplications (exact up to 10^22, stopped once infinite).
  - Decision Q3: `getE()` (deprecated, unused, a double `pow`) is deleted, like `getPi()`.
  - **Not portable, on purpose** (they stay on the C library): the sound — `WaveFactory/Synthesizer` (envelopes,
    compressor, saturation `tanh`, pitch), `MIDIRenderer` (pitch bend, portamento; in `FileFormatMIDI` until 2026-12-31), `Processor` (decibels),
    `DLSSoundBank` (an integer result): audio never enters a replayed or hashed state, and the MIDI noise is already
    `std::random_device`; the double sites — `SolarSystem` and `Astronomy` (`exp`, `log`, `log10`), `getE()` until its
    deletion: the wrappers send a double to the standard library by rule. The measurement found wrong results on MSVC
    at the saturation `tanh` (112 of 6 212 inputs) and the portamento `exp2` (1 of 2 000): audible nowhere, bits only.
- Not yet routed: the engine's and projet-alpha's remaining direct calls (their own items `portable-trigonometry-migration`).
  A new deterministic computation calls the wrappers.

**What the base migration moved** (2026-12-19, measured on Linux arm64, Raspberry Pi 5, glibc 2.41, GCC 14.2.0, Release,
base `ebf2675` + the lot; run `docs/rundb/2026-12-19-rpi5-portable-trig-migration.md`). Of the 201 lines, 61 take a `double` (Astronomy, SolarSystem, Reduction, one line each of
Synthesizer and FileFormatMIDI), 9 a `float` (FileFormatMDx, four lines of FileFormatMIDI, two of Synthesizer) and 131
are templates (111 in ShapeGenerator, float in every engine use).
- Option Off: nothing moves by construction (the wrappers call the same `std::` function); the base suite passes, 3025 of
  3025, before and after.
- Option On: a `double` does not move; a `float` takes the correctly rounded value where glibc's differs. The base suite
  passes, 3025 of 3025 (no gated test pins those bits). The decimator's golden fingerprints
  (`VertexFactoryShapeDecimator.DISABLED_PrintGoldenFingerprints`, FNV of positions, normals, UVs and tangents) change in
  2 of 8 cases; the other six (sphere48, geodesic, hollowedCube, capsule, cylinder, sphere48-normalmap) are identical:

  | Case | Before (std, On or Off) | After (On) |
  |---|---|---|
  | sphere300 | 21900 tris, 11113 verts, `300b5a9479f1f25d` | 21900 tris, 11112 verts, `a50699b142af9ba` |
  | torus | 1228 tris, 713 verts, `691551392794e85c` | 1228 tris, 713 verts, `f7b9a411a41dce34` |

  One ulp on a generated vertex can change the decimator's TOPOLOGY (sphere300 loses a vertex), not only a coordinate.
  Later, independently of the trigonometry (2026-12-20, On and Off alike): `sphere48-normalmap` moved from
  `adc1eeaf7761a280 nm 309dab5bb6746ed9` to `542eada1dd431769 nm 2d68e5b7a00ba288` (594 tris, 2112 verts) when the
  lightmap packing stopped leaving its height ties to `std::sort` (it was `acc1eb9d8acf852f nm c931022e27154289` with
  MSVC); the other seven did not move (`36-orders-the-standard-leaves-open.md`).
- The four float cylinders of projet-alpha's `city` demo (bin 0.24/0.26/0.9/12 slices, signal pole 0.06/0.06/2.45/8, lamp
  pole 0.09/0.06/6/8, signal lens 0.1/0.1/0.02/12: their collision meshes feed the replay) are bit-identical before and
  after on this machine: glibc 2.41 already returns the correctly rounded value at those angles. On macOS and Windows the
  migration moves them onto these bits wherever their libm differed: that is the fix, and the three-OS replay is its
  proof.
- Linux x86-64 (glibc 2.41, GCC 14.2.0, Release, option On, 2026-12-20): projet-alpha's physics bench
  (`physics-bench.py`, the `collision-debug` stations) is identical to the bit before and after the migration, 58
  stations × 1800 cycles, every quantity.

**What the inverse functions' migration moved** (2026-12-20, Linux arm64, Raspberry Pi 5, glibc 2.41, GCC 14.2.0,
Release; base `5de98f9` + the tie-order lot + this one): nothing on Linux, under the option Off (the wrappers call the
same `std::` function) and On (glibc 2.41's `acosf` / `asinf` / `atanf` are correctly rounded: the port gives their bits on
every float, measured). The base suite passes, 3028 of 3032 (4 skipped), in both builds; the eight decimator goldens are
unchanged in both. On Windows, where MSVC's functions are not correctly rounded, the geodesic golden is expected to
move from `2e2367ba9aa52a4f` onto Linux's `343770a0a439337b` with the option On (its UV is `acos(Y) / π`; a throwaway
probe routing those calls through a correctly rounded value gave it): the peers' run is the proof.

**What the exponentials' migration moved** (2026-12-20, same machine and compiler, Release; base `5de98f9` + the
tie-order lot + the inverse functions + this one): nothing on Linux. The base suite passes, 3036 of 3040 (4 skipped), Off
and On; the eight decimator goldens are those of the inverse functions' lot, in both builds; the two literal sRGB tables
equal, bit for bit, the ones glibc 2.41's `powf` used to build (0 of 256 decodes, 0 of 255 thresholds differ). Where MSVC
parts (run `2026-12-20-i7-13850hx-msvc-ucrt-exp-log-pow`, its section C): the tree skinning's bend weights (35 of
300 000 inputs), one texture-reduction encode, and the 8-bit sRGB decode everywhere (0.38 % of the float domain) now
take the correctly rounded bits; nothing of it reaches the physics (the run's section D). The peers' run is the proof.

**Proof.**
- Exhaustive, against the ORIGINAL C code (compiled by GCC 14, Linux x86-64): `sin`, `cos`, `tan` on all 2^32 floats,
  0 mismatch; `atan2` on the 4 781 hard cases of CORE-MATH's `atan2f.wc` (each with its four signs and both orders), an
  869 × 869 grid of specials and powers of two, and 2^34 pseudo-random pairs (uniform bits, near-equal magnitudes,
  magnitudes 2^20 to 2^30 apart): 17 180 662 593 pairs, 0 mismatch. The port built by Clang with
  `-march=native -ffp-contract=on` (FMA contracted) still matches on all 2^32 floats. The harness was a scratch program,
  not kept; its method is this paragraph.
- `acos`, `asin`, `atan` (2026-12-20): exhaustive, the port against the ORIGINAL C (GCC 14.2.0, Linux arm64, both with
  `-ffp-contract=off`), all 2^32 floats each, 0 mismatch (NaNs folded); a negative control (the port's `acos` against
  the original `asinf`) reports 2 130 706 434 mismatches, so the harness sees a difference. The port also equals glibc
  2.41's `acosf` / `asinf` / `atanf` on every float. The Clang leg runs on Linux x86-64 (no Clang on the Raspberry Pi).
  The harness was a scratch program, not kept.
- `exp`, `exp2`, `log`, `log2`, `log10`, `tanh` (2026-12-20): the same harness (GCC 14.2.0 on Linux arm64, Clang 19 on
  Linux x86-64, before and after the clang-tidy refactor; run `2026-12-20-multi-correctly-rounded-exp-log-pow`), all
  2^32 floats each, 0 mismatch.
  `pow` (2^64 pairs, not exhaustible), 0 mismatch on every family: `x^2.4` and `x^(1/2.4)` for every float x of (0, 1]
  (1 065 353 216 pairs each), `10^y` and `2^y` for every float y (2^32 each), 2^32 seeded random bit pairs, 2^32 random
  pairs whose result stays in range, the 460 507 hard cases of CORE-MATH's `powf.wc`, and 37 612 830 generated exact and
  midpoint candidates (`m · 2^e`, m odd below 2^12, with every integer exponent in [-16, 16] and both signs; exact
  2^k-th powers with exponents `n · 2^-k`) — CORE-MATH's own `exact.c` needs MPFR's headers, absent from the Raspberry
  Pi. Negative controls: the port's `log` against the original `log2f`, 2 139 095 038 mismatches; `pow(x, 2.4)` against
  the original with the exponent one ulp higher, 465 180 782.
  Windows (2026-12-20, MSVC 19.44, run `2026-12-20-i7-13850hx-msvc-correctly-rounded-exp-log-pow`): the goldens and
  sweep hashes of the unit tests bit for bit with `EMERAUDE_PORTABLE_FLOATING_POINT` On and Off, and an MSVC-built
  float-domain sweep of the wrappers (every float for the six one-argument functions, the `pow` families above) whose
  doubtful cases were checked exactly: 0 result that is not correctly rounded. The UCRT's DOUBLE functions rounded to
  float were wrong on 12 of those inputs: a double reference filters, only the exact check proves.
- Unit tests `test_MathCorrectlyRounded.cpp`: golden bits computed by the original (the hard cases of each function,
  the boundaries of every path, subnormals, the largest float, infinities, NaN, both signs, random bits), plus a sweep
  hash over every 4093rd float (and 2^20 atan2 pairs): six tests, nine since the inverse functions (2026-12-20, their
  golden values from the original C on Linux arm64: 84, 84 and 92 inputs), sixteen since the exponentials (the same day,
96 to 112 inputs each and 294 `pow` pairs, sweep hashes over every 4093rd float and 2^20 `pow` pairs), a failure on one OS is a portability defect of the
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
there. The inverse functions on a Raspberry Pi 5 (Cortex-A76, GCC 14 `-O2`, 2^22 dependent calls, best of 7, machine
idle, 2026-12-20; 2^22 calls on a precomputed array, results summed — a throughput: the calls are independent, the
2026-12-20 text said "dependent" by mistake): `acos` 13.3 ns against glibc's 11.7, `asin` 13.1 / 12.2, `atan` 16.2 /
12.9 — the port is 8 to 26 % SLOWER there than glibc 2.41, whose versions are CORE-MATH's too (compiled into the
library, not inline). The exponentials, same machine and method (no other CPU user): `exp` 7.2 / 6.6 ns (inputs in
±20), `exp2` 8.6 / 6.1, `log` 8.1 / 6.5, `log2` 6.8 / 6.6, `log10` 8.4 / 8.5 (inputs in (0, 1000]), `tanh` 10.9 / 8.8
(±5), `pow` 27.1 / 11.8 (`x^2.4` on (0, 1]) and 27.0 / 11.8 (`1.7^y`, y in ±4). `pow` is 2.3 times glibc's (an
ARM-optimized routine, not guaranteed correctly rounded); the original C `cr_powf` costs 31.0 ns there (its save and
restore of the inexact flag), so the gap is CORE-MATH's algorithm, not the port. The other platforms are not measured
yet. Apple M6 against Apple's libm: 2.4 / 3.9-4.0, 2.5 / 4.2, 2.2 / 4.2, 2.2 / 4.5; Windows i7-13850HX against the
static UCRT: 2.8-3.4 / 6.3-7.5, 2.8-3.1 / 6.4-7.5, 3.6-4.0 / 6.1-6.7, 6.0-6.5 / 14.4-14.6. Faster everywhere.

**Traps.**
- ⚠️ Never "simplify" an expression of the port (regroup a sum, hoist a product, replace the shift by `std::round`):
  the correct rounding was established for THESE operations. Rerun the exhaustive comparison after any edit.
- ⚠️ A local variable named `sine` / `cosine` hides the wrappers in its own initializer (`const auto sine = sine(x)`
  does not compile): the base's rotation code names them `sinAngle` / `cosAngle`. Inside `Math/` the wrappers are called
  unqualified, so a local or a parameter named `cosine` / `tangent` in the same scope (there are such values in
  `SolarSystem`, `CurveTessellation`, `Space3D/Casts/ShapeCast`, `Space3D/Contacts`) hides them too: the call fails to
  compile, never silently; qualify it `Math::cosine()` as `Vector::rotateTowards()` does.
- ⚠️ A migrated `float` site that feeds the physics changes its bits with the option On: `Vector::rotateTowards()` (the
  turning of projet-alpha's walkers and drone) and `ShapeGenerator` (the city's collision meshes) are such sites. Record a
  new replay after the change and run the physics bench (`physics-bench.py --compare`), never compare across it.
- ⚠️ An integer exponent is never written as a `pow()`: MSVC's `powf(x, 2.0F)` is not `x * x` on 122 505 inputs (run
  `2026-12-20-i7-13850hx-msvc-ucrt-exp-log-pow`). A structural square or cube is a multiplication (a float's cube in
  double, as `sphereVolume()` does); a power that is an option goes through `Math::power()`.
- ⚠️ The sRGB byte tables of `Reduction.cpp` are literals: never rebuild them through a C library's `pow`. A change of
  the transfer function regenerates them with the original CORE-MATH `powf` (the generator is described in the lot's
  run) and `sRGBByteTablesAreCorrectlyRounded` must pass.
- ⚠️ `-ffast-math` (`EMERAUDE_ENABLE_FP_OPTIMIZATION`) may fold `(x + C) - C` and reassociate the polynomials: the
  port's guarantee does not hold under it.
