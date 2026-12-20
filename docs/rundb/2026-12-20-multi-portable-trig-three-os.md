---
id: 2026-12-20-multi-portable-trig-three-os
title: The base's trigonometry through the portable wrappers — the golden fingerprints and the city replay on Linux, Windows and macOS
date: 2026-12-20
kind: validation
machines:
  - hardware: "Desktop, Intel Core i9-14900K 24 cores / 32 threads, 128 GB RAM, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13 (x86-64), GCC 14.2.0, glibc 2.41"
    driver: "n/a for the base; the city replay on the NVIDIA proprietary driver 620.70.10"
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB RAM, NVIDIA RTX 3500 Ada Laptop 12 GB"
    os: "Windows 11 26H2, MSVC 19.44 (the UCRT of the system)"
    driver: "n/a for the base; the city replay on the NVIDIA driver of that machine"
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory"
    os: "macOS 27, Apple clang 21.0.0 (clang-2100.5.3.3), SDK MacOSX27.3, arm64"
    driver: "MoltenVK 1.4.2 (\"Apple M6 (Performance mode)\")"
build: Release
heads:
  linux: "emeraude-base develop@5313b59 (its tree, before the commit); projet-alpha main and emeraude-engine develop of that day"
  windows: "emeraude-base develop@5313b59, emeraude-engine develop@89895c45, projet-alpha main@9120e45"
  macos: "emeraude-base develop@5de98f9, emeraude-engine develop@75366da6, projet-alpha main@9120e454"
idle: true
supersedes: []
tags: [portable-floating-point, trigonometry, determinism, golden, replay, peer]
---

# The base's trigonometry through the portable wrappers — the fingerprints and the city replay on three OS

## Goal

After the base's last direct `sin` / `cos` / `tan` / `atan2` calls went through `Math::sine()` / `cosine()` /
`tangent()` / `arcTangent2()` (commit 5313b59, run `2026-12-19-rpi5-portable-trig-migration` for Linux arm64), this run
answers two questions. Do the golden decimator fingerprints become identical on the three OS with
`EMERAUDE_PORTABLE_FLOATING_POINT` On? And does projet-alpha's recorded city replay give the same physics digests on each
OS? The Windows and macOS legs were run by the peer sessions and are recorded here by the owning session, from their
exact report lines.

## Setup

- **Fingerprints**: `VertexFactoryShapeDecimator.DISABLED_PrintGoldenFingerprints`, read from the XML
  (`--gtest_also_run_disabled_tests --gtest_filter=*PrintGoldenFingerprints* --gtest_output=xml:`), with the option On
  (projet-alpha's tree) and Off (a standalone base tree).
- **Base suite**: Release, option On.
- **City replay**: projet-alpha `--load-demo city --demo-options replay=replay-1797636457.json` (recorded on Linux,
  sha256 `aca531af…c957a2`, copied into each machine's captures folder for the run, then removed). The verdict line is
  the engine's own.

## Results

### Golden fingerprints, option On

| case | Linux x86-64 (GCC, glibc) | Windows (MSVC, UCRT) | macOS (Apple clang, libm) |
|---|---|---|---|
| sphere48 | 5dd60e3ae66f624b | = Linux | = Linux |
| sphere300 | 11112 verts a50699b142af9ba | = Linux | = Linux |
| torus | f7b9a411a41dce34 | = Linux | = Linux |
| hollowedCube | 6baf854c88a6e1fe | = Linux | = Linux |
| capsule | 295c52dae496ea24 | = Linux | = Linux |
| cylinder | 7c1fa163617fb646 | = Linux | = Linux |
| geodesic | 343770a0a439337b | **2e2367ba9aa52a4f** | **da0c436e420cfa5** |
| sphere48-normalmap | adc1eeaf7761a280 nm 309dab5bb6746ed9 | **acc1eb9d8acf852f nm c931022e27154289** | **1c94652632606554 nm a560947d01b09197** |

### Option Off (each OS's own libm)

| case | Linux | Windows | macOS |
|---|---|---|---|
| sphere300 | 11113 verts 300b5a9479f1f25d | 11112 verts 3f8bb2deb42f0f87 | = its On value (11112 a50699b142af9ba) |
| torus | 691551392794e85c | f7b9a411a41dce34 | = its On value |
| geodesic | — | — | 1b55fe1e78e3fc87 |
| sphere48-normalmap | — | — | = its On value |

macOS Off: sphere48, sphere300, torus, hollowedCube, capsule and cylinder are identical to On.

### Base suite (Release, option On)

| OS | ran | passed | skipped | failed |
|---|---|---|---|---|
| Linux x86-64 | 3025 | 3021 | 4 | 0 |
| Windows | 3020 | 3014 | 6 | 0 |
| macOS | 3023 | 3016 | 7 (the usual macOS set) | 0 |

ThreadPool passed on each (Windows speedup 5.85; macOS against the 1.10 floor). Windows: the Release (490/490) and Debug
(603/603) build steps, 0 error, 0 warning. macOS: 0 error, 0 warning.

### City replay

The same verdict line on the three OS:
`Replay of 'replay-1797636457.json': the same physics digests on all 1162 common cycles.`

## Observations

- With the option On, six of the eight goldens are identical on the three OS. With it Off, each C library gives its own
  sphere300 and torus (glibc even one more vertex): the trigonometry migration is what makes them portable.
- **geodesic** parts because of `std::acos` (the inverse trigonometry was not ported yet). MSVC's `acosf` is not
  correctly rounded, which the Windows session proved with a probe. On macOS the value moves with the option (On
  da0c436e420cfa5, Off 1b55fe1e78e3fc87). Item `portable-inverse-trigonometry` ports it.
- **sphere48-normalmap** parts because of `std::sort` ties in `generateLightmapUV()`: 11 tied heights among 594, ordered
  differently by libstdc++, MSVC's STL and libc++. It does not move with the option on macOS. With `std::stable_sort` the
  Windows session got `542eada1dd431769 nm 2d68e5b7a00ba288`, and the Linux cross-check gave exactly the same, which
  proves the cause on both sides. Item `lightmap-uv-order-depends-on-the-standard-library` breaks the ties on the
  triangle index.
- The physics is identical across the three OS on the recorded city drive (1162 cycles), the migration included.

## References

- Run `2026-12-19-rpi5-portable-trig-migration` (Linux arm64, the migration itself); source-tree doc 32.
- Items `portable-inverse-trigonometry`, `lightmap-uv-order-depends-on-the-standard-library`.
