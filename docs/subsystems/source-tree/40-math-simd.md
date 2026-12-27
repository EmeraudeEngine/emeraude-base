## Math: SIMD — eight floats at a time (2026-12-27)

`src/Math/SIMD.hpp` (header-only, namespace `EmEn::Base::Math::SIMD`): the first piece of the thin layer over the vector instructions the
performance plan asked for (owner decision; no dependency, never the vectorization of the compiler alone). It holds only what its first user
needs, the pairs of the engine's physics step (`Physics::BoxColumns`): read, repeat, compare, gather.

| Function | What it does |
|---|---|
| `Float8::load(span< const float, 8 >)` | reads eight floats, no alignment required |
| `Float8::broadcast(float)` | the same float in the eight lanes |
| `isGreaterThan(other)` | strict comparison, lane by lane; no when one of the two is not a number, like `>` |
| `Mask8::operator|` | yes where one of the two answered yes |
| `Mask8::bits()` | the lane k in the bit k of an integer: `std::countr_zero()` walks the lanes kept |

- **Three versions, one interface**: `SSEFloat8` (x86-64, two registers of four), `NEONFloat8` (arm64, two registers of four),
  `ScalarFloat8` (plain C++, anywhere else). `Float8` and `Mask8` name the one of the architecture. The plain version is compiled on every
  machine and the same tests run on both: it is the reference.
- **No detection at runtime**: SSE and NEON are part of x86-64 and arm64, every processor of the cascade has them. Known gap: AVX2 would
  compare the eight floats with one instruction instead of two; it needs a detection at runtime (`cpu_features`) and a function compiled
  apart. Add it when a measurement asks for it.
- ⚠️ **Why not a plain loop**: MSVC 14.44 does not vectorize the loop of the eight comparisons (`/Qvec-report:2`: C5002, reason 1200) while
  GCC, clang and AppleClang do. Same results, 15.3 ms instead of 3.2 on the same machine, and no warning says so (engine run
  `2026-12-27-multi-broad-phase-trial-compilers`). The explicit instructions are also faster than the vectorized loop: 1.69 ms against 2.03
  with GCC, 1.55 against 2.18 with clang.
- ⚠️ **A new operation** goes in the three versions and in the tests at the same time. An operation whose result the instruction sets do not
  define alike (a minimum with a NaN, an approximate reciprocal) breaks the identical physics on the three OS: state its result for those
  inputs and test it, or leave it out.

Tests: `src/Testing/test_MathSIMD.cpp` (7, each on the plain version and on the one of the architecture): the lane k is the bit k, the 256
sets of answers, strictness, NaN, infinities, signed zeros, the smallest float, unaligned reads, 20 000 random comparisons against `>`.
