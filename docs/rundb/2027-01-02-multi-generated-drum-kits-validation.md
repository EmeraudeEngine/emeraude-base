---
id: 2027-01-02-multi-generated-drum-kits-validation
title: The kits of generated drums on macOS, Windows and a Raspberry Pi
date: 2027-01-02
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357"
  - hardware: "Lenovo laptop, Intel Core i7-13850HX, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 Pro 10.0.26300"
    driver: "'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
  - hardware: "Raspberry Pi 5 Model B, 4x Cortex-A76 at 2.4 GHz (arm64), 8 GB"
    os: "Debian 13, Linux arm64"
    driver: "'llvmpipe' (Mesa 26.2.8-1~bpo13+0~rpt1 (LLVM 19.1.7)), driver version 26.2.8, Vulkan 1.4.354"
build: Release
heads:                       # the second lot; the first one in Setup
  projet-alpha: main@8614dccb
  projet-alpha.data: main@7838898
  emeraude-engine: develop@f5322ecc
  emeraude-base: develop@c46bcbd9
idle: true                   # but macOS, second lot: load 5.1 to 5.7 of 12 cores, its builds had just ended
supersedes: []
tags: [audio, midi, synthesis, drums, arm64]
---
# The kits of generated drums on macOS, Windows and a Raspberry Pi

## Goal
Do the kits of `DrumSynthesizer` build and give the same levels on the three other platforms as on Linux x86-64, and does a program that
keeps the levels of its songs throw away those of the former sound?

## Setup
- Two lots, each on the three machines: the orchestra (base `67cebea5`, engine `36835f9e`, projet-alpha `81bb6fc2`), then Room, Power
  and TR-808 (the heads above).
- The testbed without a scene, `--window-less`, `--disable-cef`, the validation layer inserted, OpenAL Soft's wave writer, a cache directory
  of its own that holds the stamp of the former sound and a false entry. Three launches: that directory, the same again, then `FluidR3`.
- The time: from `play()` to the first position above 0. One reading each.
- Windows: one launch without a song first, so that the other caches of the engine were ready.

## Results
Builds, 0 error and 0 warning: Release and Debug on macOS and Windows (`/W4 /WX`), Release on the Raspberry Pi (GCC 14.2.0).

| Base suite, Release | Orchestra: ran, passed, skipped | Room, Power, TR-808: ran, passed, skipped |
|---|---|---|
| macOS | 3576, 3571, 5 | 3579, 3574, 5 |
| Windows | 3573, 3567, 6 | 3576, 3570, 6 |
| Raspberry Pi 5 | 3577, 3573, 4 | 3580, 3576, 4 |

`theSoundVersionFollowsTheSound` passes on the three in both lots: the peaks of Linux x86-64 hold within 0.5 %, the five kits included.

Seconds before the song, its level to find, then kept:

| Song (kit) | macOS | Windows | Raspberry Pi 5 |
|---|---|---|---|
| `Warcraft/Human3` (orchestra), first lot | 0.48, 0.16 | 0.82, 0.17 | 2.35, 0.46 |
| `Warcraft/Orc2` (orchestra), first lot | 0.48, 0.13 | 0.89, 0.17 | 2.28, 0.41 |
| `DukeNukem3D/Ahgeez` (several), first lot | 0.64, 0.08 | 1.28, 0.07 | 2.45, 0.08 |
| `Doom/001` (standard), first lot | 0.26, 0.09 | 0.39, 0.07 | 1.00, 0.12 |
| `DukeNukem3D/Alienz` (Power) | 0.36, 0.09 | 0.56, 0.05 | 1.44, 0.10 |
| `DukeNukem3D/Stalker` (Room) | 0.46, 0.09 | 0.86, 0.09 | 2.04, 0.17 |
| `Wolfenstein3D/FunkYou` (TR-808) | 0.18, 0.06 | 0.24, 0.05 | 0.65, 0.05 |
| `Warcraft/Human3` (orchestra) | 0.50, 0.13 | 0.83, 0.19 | 2.09, 0.47 |

The former stamp and its entry are gone after the first launch of each lot, the stamp becomes "sound 2", then "sound 3". Every launch: exit 0,
0 `VUID-`, 0 underrun line.

## Observations
- A song of the orchestra waits longer with its level kept: its timpani, which ring for 3 s, are generated at its opening.
- NOT run: a real audio device, listening by ear on these machines (the owner listened on Linux), a Debug instance, the sanitizers.

## References
`docs/subsystems/wavefactory/04-technical-details.md` § The kits of drums.
