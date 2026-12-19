---
id: 2026-12-19-rpi5-base-suite-linux-arm64
title: The base suite on Linux arm64 (GCC 14), first run — four failures, three of them from GCC's default FP contraction
date: 2026-12-19
kind: validation
machines:
  - hardware: "Raspberry Pi 5 Model B Rev 1.1, 4x Cortex-A76 2.4 GHz (arm64), 8 GB RAM, NVMe SSD"
    os: "Debian 13.8, kernel 6.18 (rpi-2712), glibc 2.41, GCC 14.2.0 (Debian 14.2.0-19), CMake 3.31.6, Ninja 1.12.1"
    driver: "-"
build: Release
heads:
  emeraude-base: develop@140ef88ad58c0d03d964bac14f66cfbccf6c08b8
idle: true
supersedes: []
tags: [arm64, linux, gcc, fp-contraction, char-signedness, sanitizers]
---

# The base suite on Linux arm64 (GCC 14), first run — four failures, three of them from GCC's default FP contraction

## Goal

Does emeraude-base build and pass its suite on Linux arm64 with GCC, a combination no machine had covered before
(Linux x86-64 GCC, macOS arm64 AppleClang and Windows x64 MSVC were the three)?

## Setup

- Standalone base build, Ninja, external dependencies `linux.arm64-Release-glibc2.41` / `-Debug-` (local output of
  ext-deps-generator). Configure with `-DAPP_ARCH=arm64`: at this head the base still assumed `x86_64` off Apple
  (fixed the same day, `docs/integration.md` § 1).
- `libfontconfig-dev` was not installed: its headers came from the Debian package unpacked aside
  (`-DFontconfig_INCLUDE_DIR` / `-DFontconfig_LIBRARY`, the system's libfontconfig.so.1). No other difference.
- Builds `cmake --build <dir> --target EmeraudeBaseUnitTests -j4` (ASan: `-j3`); suites `ctest --output-on-failure
  -j4`, under `systemd-run --user --scope -p MemoryMax=7G -p MemorySwapMax=0`. Machine otherwise idle.
- Four runs:
  1. Release, `-DEMERAUDE_ENABLE_TESTS=On` (the option `EMERAUDE_PORTABLE_FLOATING_POINT` Off, the default);
  2. the same with `-DEMERAUDE_PORTABLE_FLOATING_POINT=ON` (at this head: `-ffp-contract=off` + the correctly rounded
     trigonometry define);
  3. Debug, `-DEMERAUDE_ENABLE_ASAN=On -DEMERAUDE_ENABLE_UBSAN=On` (option Off);
  4. Release, option Off, with the fixes of the same day applied: `-ffp-contract=off` unconditional, `Hash::FNV1a()`
     on unsigned octets with its known-answer test, the `String.toNumber` test independent of `char` signedness.

## Results

| Run | Build | Warnings / errors | Suite | Result |
|---|---|---|---|---|
| 1 Release, option Off | 508 s | 0 / 0 | 52 s | `99% tests passed, 4 tests failed out of 3014` |
| 2 Release, option On | 459 s | 0 / 0 | — | `100% tests passed, 0 tests failed out of 3014` |
| 3 Debug ASan + UBSan, option Off | 491 s | 0 / 0 | 1355 s | `100% tests passed, 0 tests failed out of 3014`, 0 sanitizer report |
| 4 Release, option Off, fixes | 465 s | 0 / 0 | — | `100% tests passed, 0 tests failed out of 3015` |

Not run in every run: 6 `Disabled` and 4 `Skipped` (`BlobTrait.pathWithALoneSurrogate`, the three
`NetworkHTTPSClientLive` tests), as on Linux x86-64.

Failures of run 1, exact lines:

```
MathCorrectlyRounded.SineIsGolden    resultBits(function(input)) Which is: 3015425327  entry.expected Which is: 3015425326  input bits 0x40490fdb
                                     (the same +1 on 0x40c90fdb, 0xc0490fdb, 0xc0c90fdb)
MathCorrectlyRounded.CosineIsGolden  Which is: 3007036719  expected 3007036718  input bits 0x3fc90fdb (and 0xbfc90fdb)
PortableRandom.RealsAreGolden        uniformReal< double >(doubles, -5.0, 5.0) Which is: -1.8745751703066571  expected -1.8745751703066569
                                     Which is: 4.0404110388737946  expected 4.0404110388737955
String.toNumber                      String::toNumber< char >("127") Which is: '\x7F' (127)  std::numeric_limits< char >::max() Which is: '\xFF' (255)
```

The double-precision sine of the float π (0x40490FDB), rounded to float, is 0xB3BBBD2E; the exact value lies at 0.483
of the ulp between 0xB3BBBD2E and 0xB3BBBD2F: the expected value is the correctly rounded one, arm64 gave the other.

## Observations

- **FP contraction.** Runs 1 and 2 differ by the flags only, on the same source: the three floating-point failures
  are GCC's contraction. GCC's C++ default is `-ffp-contract=fast`, which fuses `a * b + c` into an FMA even across
  statements (the test TUs compile with `-std=c++20`; the ISO-mode exception exists for C only). x86-64 without
  `-march` has no FMA, and Apple clang's default `on` fuses within one expression only, so neither had shown it.
  CORE-MATH supports `off` or `on`, never `fast` (README § FMA contraction). Run 3 passes because GCC fuses only
  when it optimizes (`-O0` here). Owner decision the same day: `-ffp-contract=off` unconditional on GCC / Clang (run 4).
- **Plain `char` is unsigned on Linux arm64** (AAPCS64), signed on x86-64 and Apple arm64: `toNumber< char >` is
  right and the test assumed signed. The same property made `Hash::FNV1a()` sign-extend a byte >= 0x80 everywhere but
  here (owner decision: hash unsigned octets, as the reference algorithm).
- The suite has one more test in run 4 (`Hash.fnv1aKnownAnswers`).
- The library's object modules compile with `-std=gnu++20` (63 TUs), the tests with `-std=c++20`: item
  `object-modules-compile-with-gnu-extensions`.

## References

- `docs/integration.md` (§ 1 the architecture, § Portable floating point), `docs/subsystems/source-tree/32-math-correctly-rounded.md`,
  `23-portable-random.md`, `02-base-specific-rules.md` § Hash.
- emeraude-engine run `2026-12-17-apple-m6-fp-contract-off-bench` (the contraction's first measurement).
