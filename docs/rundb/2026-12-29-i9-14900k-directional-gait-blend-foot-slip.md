---
id: 2026-12-29-i9-14900k-directional-gait-blend-foot-slip
title: How much the feet of a real character slide in eight directions, poses mixed joint by joint against feet put back in place
date: 2026-12-29
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB (no GPU involved)"
    os: "Debian 13, Linux 7.2.9"
    driver: "none"
build: g++ -O2, the headers of the lot, the library in Release (no duration is measured)
heads:
  emeraude-base: develop@c0fe35c + the working tree of the lot
idle: false (a build at the same time). No duration is measured here
supersedes: []
tags: [animation, skeletal, blend, locomotion, inverse-kinematics]
---

# How much the feet of a real character slide in eight directions, poses mixed joint by joint against feet put back in place

## Goal

Two gaits whose hips are turned differently, a walk and a step to the side: does the mix of their poses walk? What does putting
the feet back in place (`GaitLegs`, `reachWithLimb()`) change?

## Setup

- A program of its own, linked to the library: `analyzeGait()` on the four walks and the four runs of a paladin (FBX, drawn 1.1014
  times its size, resampled at 60 Hz), two `GaitBlend` on the same two rings, one with the legs and one without; 5 s at a settled
  velocity, 240 steps a second.
- The clips, as the analysis reads them: walk 1.52 m/s ahead, 1.16 backward, 1.09 to the left, 1.24 to the right; run 4.31, 4.32,
  3.30, 3.32.
- The slip: as in `2026-12-29-i9-14900k-gait-blend-foot-slip`, on the toes, the foot being down in every clip whose share is over
  15 %.

## Results

The slip of the toes, in % of the way of the body (joint by joint → with the legs):

| Direction | 0.6 m/s | 1.1 m/s | 1.5 m/s | 2.5 m/s | 3.3 m/s |
|---|---|---|---|---|---|
| ahead (0°) | 56 → 13 | 28 → 10 | 13 → 9 | 8 → 6 | 9 → 6 |
| ahead-left (45°) | 91 → 18 | 90 → 21 | 73 → 12 | 65 → 11 | 64 → 12 |
| left (90°) | 42 → 22 | 22 → 22 | 16 → 15 | 13 → 10 | 14 → 10 |
| back-left (135°) | 65 → 23 | 42 → 25 | 38 → 13 | 40 → 16 | 40 → 16 |
| backward (180°) | 58 → 21 | 20 → 19 | 19 → 18 | 12 → 10 | 11 → 10 |
| back-right (225°) | 83 → 30 | 74 → 24 | 56 → 9 | 49 → 7 | 49 → 8 |
| right (270°) | 39 → 25 | 26 → 24 | 21 → 20 | 8 → 6 | 7 → 9 |
| ahead-right (315°) | 64 → 22 | 45 → 19 | 41 → 11 | 43 → 12 | 43 → 14 |

How near each other the toes pass, in cm (joint by joint → with the legs):

| Direction | 0.6 m/s | 1.1 m/s | 1.5 m/s | 2.5 m/s | 3.3 m/s |
|---|---|---|---|---|---|
| ahead (0°) | 62 → 39 | 37 → 25 | 22 → 20 | 30 → 25 | 35 → 33 |
| ahead-left (45°) | 49 → 17 | 26 → 4 | 22 → 7 | 13 → 17 | 11 → 20 |
| left (90°) | 63 → 67 | 38 → 38 | 36 → 34 | 30 → 28 | 26 → 26 |
| back-left (135°) | 45 → 38 | 30 → 23 | 32 → 28 | 23 → 18 | 23 → 18 |
| backward (180°) | 55 → 32 | 24 → 22 | 23 → 23 | 22 → 19 | 20 → 17 |
| back-right (225°) | 46 → 16 | 21 → 5 | 13 → 6 | 4 → 7 | 5 → 8 |
| right (270°) | 70 → 71 | 44 → 45 | 35 → 35 | 24 → 23 | 18 → 18 |
| ahead-right (315°) | 57 → 55 | 31 → 24 | 29 → 21 | 27 → 20 | 27 → 20 |

## Observations

- Joint by joint, a diagonal does not walk: the hips are straight in the walk and turned by 60 to 80° in the step to the side, and
  the legs of the two cancel each other. The foot that is down slides by up to 91 % of the way.
- With the legs, a diagonal slides hardly more than the clips it is made of.
- Straight ahead gains too, under the walk, where the rest is mixed in: 56 → 13 % at 0.6 m/s.
- ⚠️ Going ahead to the left and back to the right, the feet pass 4 to 7 cm from each other at a walk (13 to 26 cm joint by
  joint): in these two diagonals the clips cross their legs in opposite ways. To look at on a character with wide boots.
- The shares are exact in velocity, not in pace: between two walks the mix goes along the CHORD, slower than either, so a diagonal
  at 1.5 m/s takes 32 % of the runs.

## References

- `docs/subsystems/source-tree/45-animation-gait-blend.md`, `46-animation-limb-reach.md`, `src/Testing/test_AnimationGait.cpp`.
