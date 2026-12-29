---
id: 2026-12-29-i9-14900k-directional-gait-blend-legs
title: How near each other the legs of a real character come in every direction, before and after the feet are moved apart
date: 2026-12-29
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB (no GPU involved)"
    os: "Debian 13, Linux 7.2.9"
    driver: "none"
build: g++ -O2, the headers of the lot, the library in Release (no duration is measured)
heads:
  emeraude-base: develop@c0fe35c + the working tree of the lot
idle: false (other programs running). No duration is measured here
supersedes: []
tags: [animation, skeletal, blend, locomotion, inverse-kinematics]
---

# How near each other the legs of a real character come in every direction, before and after the feet are moved apart

## Goal

`2026-12-29-i9-14900k-directional-gait-blend-foot-slip` saw the feet pass 4 to 7 cm from each other in two diagonals. Do the legs go
through each other there? Does moving the feet apart (`GaitState::spread`) settle it, without a slide, a jerk or a knee that jumps?

## Setup

- The paladin, its four walks, its four runs and its `GaitLegs`, as in the run named above.
- The legs: the least distance between the two bones of the left leg and the two of the right one, 20 points each. The clips
  themselves keep 16.6 to 19.6 cm; 14 cm is taken as the limit for a leg with its armour.
- Settled: every 5°, 2 s, 100 steps a second. Turning: one turn in 8 s, six turns, each way round. Sudden: from each of the eight ways to
  each other one, at eight places of the stride, 1.2 s after the change (448 cases).
- Before = the same code, its spread forced to 0.

## Results

Settled ways, before → after:

| | 0.6 m/s | 1.1 m/s | 1.5 m/s | 2.2 m/s | 3.0 m/s | 4.0 m/s |
|---|---|---|---|---|---|---|
| ways under 14 cm, of 72 | 18 → 0 | 24 → 0 | 24 → 0 | 25 → 2 | 33 → 2 | 34 → 2 |
| the worst way, cm | 1.3 → 17.9 | 0.2 → 16.7 | 0.2 → 15.6 | 0.2 → 12.0 | 0.1 → 11.3 | 0.3 → 11.3 |
| the largest spread, cm | 24 | 38 | 36 | 37 | 39 | 39 |

After, the two ways left under 14 cm are 55° (12 to 13 cm) and 235° (11 to 12 cm).

The way turning, both ways round, before → after:

| | 0.6 m/s | 1.1 m/s | 2.2 m/s | 3.0 m/s |
|---|---|---|---|---|
| time under 14 cm, % | 5.0 / 4.7 → 0.2 / 0.0 | 11.1 / 10.9 → 0.5 / 0.5 | 11.5 / 11.6 → 1.6 / 0.9 | 12.1 / 12.0 → 2.5 / 0.7 |
| ankle, at most m/s² | 64 / 58 → 86 / 80 | 96 / 95 → 142 / 134 | 130 / 131 → 162 / 218 | 213 / 228 → 213 / 272 |
| knee, at most m/s² | 84 / 84 → 107 / 88 | 111 / 93 → 207 / 231 | 137 / 138 → 262 / 282 | 380 / 599 → 319 / 599 |

Sudden changes, before → after: 1.1 m/s 10.3 → 0.8 % of the time under 14 cm, 161 → 55 cases of 448 under 10 cm; 3.0 m/s 10.9 → 1.0 %,
191 → 93 cases.

The slip of the toes is the one of the run named above, to 1 or 2 %: 22.6 % at 45° and 1.1 m/s, 22.7 % at 225°.

What was tried and dropped, at 45° / 225° or on the worst way:

| | the legs | the knee |
|---|---|---|
| the feet pushed only at the instant they pass | still through each other | - |
| the spread alone, the knees left to follow | 1.5 cm at 3 m/s | as before |
| the knees pushed with their feet | 9.4 cm at 3 m/s | **110 m/s, 27 000 m/s²**: thrown to the other side |
| the order of the legs changed only when they are clear | 3.9 % of the time under 14 cm after a sudden change (1.0) | - |
| the spread computed in the frame of the hips | 8.4 cm at 3 m/s, for 22 cm of spread | 564 to 777 m/s² while turning |

## Observations

- **Rejected on the screen by the owner, the same day**: the character walks with its legs bowed outward, a posture no human leg takes.
  The numbers above are right and measure the wrong thing. The code of "after" was removed, it is in no commit; "before" is what is kept.
- The legs did go through each other, over a third of all directions: the distance between the toes hid it.
- The clips are not at fault one by one: seen from the hips, the walk goes forward and the step to the left goes backward.
- ⚠️ The knee that jumped was invisible to the distance between the legs and to the ankles: only its own speed shows it.
- The knee at 4 m/s and 355° (1308 m/s²) is in the clips: the same before and after.

## References

- `docs/subsystems/source-tree/45-animation-gait-blend.md`, `46-animation-limb-reach.md`, `src/Testing/test_AnimationGait.cpp`.
