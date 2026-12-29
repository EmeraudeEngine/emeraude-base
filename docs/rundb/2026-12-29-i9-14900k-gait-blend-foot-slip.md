---
id: 2026-12-29-i9-14900k-gait-blend-foot-slip
title: How much the feet of three real characters slide, a clip chosen by a threshold against the gait blend
date: 2026-12-29
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB (no GPU involved)"
    os: "Debian 13, Linux 7.2.9"
    driver: "none"
build: g++ -O1, the headers of the lot (no duration is measured)
heads:
  projet-alpha: main@05ad40ab + the working tree of the lot (its characters)
  emeraude-engine: develop@5096f6b0 + the working tree of the lot
  emeraude-base: develop@2a76152 + the working tree of the lot
idle: false (a build at the same time). No duration is measured here
supersedes: []
tags: [animation, skeletal, blend, locomotion]
---

# How much the feet of three real characters slide, a clip chosen by a threshold against the gait blend

## Goal

Does `analyzeGait()` read real clips right? Does the foot that is down stay where it is, at every speed?

## Setup

- A program of its own, linked to the library: `analyzeGait()` on the walk and the run of each character, `GaitBlend::build()`,
  then 8 s at a settled speed, 240 steps a second, `advance()` and `evaluate()`.
- The clips, resampled at 60 Hz: the revenant (glTF, drawn 2.448 times its size), the paladin (FBX, 1.1014 times, the horizontal
  travel of its hips removed as the engine's loader does), the fox of the Khronos samples (glTF, 0.01).
- The slip: the speed of a toe over the ground (its own plus the one of the body), over the speed of the body, averaged on the
  instants where that foot is down in EVERY clip that is mixed: under 15 % of its lift, going back faster than half the speed of
  the clip.
- *Before*: the clip a walker chose. Idle under 0.35 m/s; the walk; the run from 2.3 m/s (revenant), 3.0 (paladin), 1.6 (fox): the
  application chose it by the distance to the target, a speed stands for it here. Its rate followed the speed, between 0.5 and
  1.5, for the revenant only.
- *Sink*: how far under its mean height in the stance a toe goes over the cycle.

## Results

The analysis, against the travel of the root the clips were cut from:

| Clip | real | on the toes | on the ankles |
|---|---|---|---|
| revenant, walk | 1.592 m/s | 1.619 | 1.595 |
| revenant, run | 3.034 | 2.954 | 2.871 |
| paladin, walk | 1.544 | 1.515 | 1.434 |
| paladin, run | 4.262 | 4.305 | 3.838 |

The slip of the toes, in %, and the sink, in cm (before → after):

| Speed | revenant | | paladin | | fox, hind feet | |
|---|---|---|---|---|---|---|
| | slip | sink | slip | sink | slip | sink |
| 0.25 × the walk | 97 → 9.1 | 0.7 → 3.6 | 307 → 75 | 0.6 → 5.4 | 100 → 40 | 0.0 → 0.8 |
| 0.5 × the walk | 5.5 → 6.8 | 0.7 → 3.9 | 104 → 50 | 0.6 → 7.0 | 140 → 41 | 0.7 → 1.0 |
| 0.75 × the walk | 5.4 → 5.3 | 0.7 → 2.4 | 36 → 26 | 0.6 → 4.9 | 66 → 41 | 0.7 → 0.8 |
| the walk | 5.2 → 5.0 | 0.7 → 0.7 | 8.9 → 9.2 | 0.6 → 0.6 | 41 → 41 | 0.7 → 0.7 |
| 1/4 of the way to the run | 5.2 → 3.5 | 0.7 → 0.4 | 31 → 8.1 | 0.6 → 1.1 | 34 → 15 | 0.7 → 0.6 |
| halfway | 5.2 → 4.2 | 0.7 → 0.4 | 48 → 7.8 | 0.6 → 1.9 | 32 → 12 | 0.7 → 0.9 |
| 3/4 | 6.7 → 5.2 | 0.5 → 0.5 | 20 → 7.4 | 1.8 → 1.6 | 24 → 15 | 2.1 → 1.4 |
| the run | 6.7 → 6.4 | 0.5 → 0.5 | 10 → 10 | 1.8 → 1.9 | 22 → 22 | 2.1 → 2.1 |
| 1.25 × the run | 6.7 → 6.2 | 0.5 → 0.5 | 23 → 9.9 | 1.8 → 1.9 | 29 → 22 | 2.1 → 2.1 |
| 1.5 × the run | 6.6 → 6.1 | 0.5 → 0.5 | 35 → 9.7 | 1.8 → 1.9 | 39 → 21 | 2.1 → 2.1 |

## Observations

- Between two gaits the blend slides no more than its clips do alone.
- ⚠️ Under the walk the toes sink, just before they land: two poses of a leg mixed by their rotations stretch it. The paladin's
  rest is a guard, hips lower and turned: half a walk mixed with it slides by 50 %.
- ⚠️ A first version of the measure took the lowest foot for the one that is down: it blamed the blend for a slip of 85 % at half
  the walk, reading the instant the toes sink. The stance is read in the clips, never in the mix.
- The fox slides by 41 % in its own walk: the clip is made so.

## References

- `docs/subsystems/source-tree/45-animation-gait-blend.md`, `src/Testing/test_AnimationGait.cpp`.
