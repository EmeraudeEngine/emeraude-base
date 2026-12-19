---
id: 2026-12-19-rpi5-portable-trig-migration
title: The base's trigonometry through the portable wrappers — what moves, option Off and On (Linux arm64)
date: 2026-12-19
kind: measurement
machines:
  - hardware: "Raspberry Pi 5 Model B Rev 1.1, 4x Cortex-A76 2.4 GHz (arm64), 8 GB RAM, NVMe SSD"
    os: "Debian 13.8, kernel 6.18 (rpi-2712), GCC 14.2.0 (Debian 14.2.0-19), glibc 2.41"
    driver: "n/a (CPU only)"
build: Release (Ninja -j4, under a 7 GB memory cap)
heads:
  emeraude-base: develop@ebf2675 (+ the migration lot, before its commit)
idle: true
supersedes: []
tags: [portable-floating-point, trigonometry, determinism, arm64, peer]
---

# The base's trigonometry through the portable wrappers — what moves, option Off and On (Linux arm64)

## Goal

The owner decided (2026-12-19, option "everything in one lot") to route the base's last 201 direct `std::sin` / `cos` /
`tan` / `atan2` lines through `Math::sine()` / `cosine()` / `tangent()` / `arcTangent2()`. The run answers what that
moves, with `EMERAUDE_PORTABLE_FLOATING_POINT` Off and On, and whether a gated test pins the bits. Run by the Linux arm64
peer session, recorded here by the owning session from its report.

## Setup

- Two worktrees at `ebf2675`: the unmigrated reference, and the migration (13 files, 201 lines; each removed line equals
  its added line once the wrapper names are mapped back to `std::`; 9 include lines added).
- Each tree built twice, with the option Off and On. The define was checked in the compile commands: 0 TUs with it Off,
  167 On. 0 `-std=gnu++20` in every tree.
- The base suite with `ctest -j4`. The decimator's golden fingerprints were printed by hand from each binary
  (`VertexFactoryShapeDecimator.DISABLED_PrintGoldenFingerprints`: an FNV of positions, normals, UVs and tangents).
- A scratch probe, linked with each build's exact flags, generated the four float cylinders of projet-alpha's `city`
  demo, whose collision meshes feed the physics replay: bin (0.24, 0.26, 0.9, 12 slices), signal pole (0.06, 0.06,
  2.45, 8), lamp pole (0.09, 0.06, 6, 8) and signal lens (0.1, 0.1, 0.02, 12).

## Results

| Tree | Option | Build | Suite |
|---|---|---|---|
| unmigrated | Off | EXIT 0, 0 warning | 3025 / 3025 |
| unmigrated | On | EXIT 0, 516 s, 0 warning | 3025 / 3025 |
| migrated | Off | EXIT 0, 435 s, 0 warning | 3025 / 3025 |
| migrated | On | EXIT 0, 443 s, 0 warning | 3025 / 3025 |

Every suite run had 4 skipped tests and 6 disabled ones (the usual set). A final run of the delivered lot failed only
`ThreadPool.ParallelPixmapDrawing` (speedups 1.32 Off and 1.29 On, against that test's former floor of 1.5); that test
is unrelated, and its floor was lowered the same day.

Decimator fingerprints. They are equal in the unmigrated Off, unmigrated On and migrated Off trees. In the migrated On
tree, 2 of 8 change:

| Case | Before | Migrated, On |
|---|---|---|
| sphere48 | 1056 tris 561 verts 5dd60e3ae66f624b | identical |
| sphere300 | 21900 tris 11113 verts 300b5a9479f1f25d | 21900 tris 11112 verts a50699b142af9ba |
| torus | 1228 tris 713 verts 691551392794e85c | 1228 tris 713 verts f7b9a411a41dce34 |
| geodesic | 2048 tris 1083 verts 343770a0a439337b | identical |
| hollowedCube | 80 tris 100 verts 6baf854c88a6e1fe | identical |
| capsule | 570 tris 327 verts 295c52dae496ea24 | identical |
| cylinder | 440 tris 379 verts 7c1fa163617fb646 | identical |
| sphere48-normalmap | 594 tris 2112 verts adc1eeaf7761a280, nm 309dab5bb6746ed9 | identical |

The city cylinders' positions and full-vertex hashes are identical in all four builds: bin positions
dd9ee5e97d49c14a, signal pole 956b433f310b65b9, lamp pole 29adab2ab80e61e2, signal lens 1415bd1bf579d81d.

## Observations

- Option Off moves nothing, by construction: the wrappers call the same `std::` function.
- Option On moves the float output wherever glibc 2.41's `sinf` / `cosf` differ from the correctly rounded value. An ulp
  on one generated vertex can change the decimator's TOPOLOGY: sphere300 loses a vertex.
- No gated test pins those bits.
- The city cylinders do not move on this machine: at those angles (multiples of 2π/8 and 2π/12) glibc already returns
  the correctly rounded value. On macOS and Windows the migration moves them onto these bits wherever their libm
  differed; that is the purpose of the option, and the three-OS replay is the proof.

## References

- Source-tree doc 32 (`docs/subsystems/source-tree/32-math-correctly-rounded.md`), § What the base migration moved.
- The former base item `portable-trigonometry-migration` (closed by this lot).
