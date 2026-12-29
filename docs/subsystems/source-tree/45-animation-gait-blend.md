## Animation: the gaits of a character, mixed by its velocity (2026-12-29)

`Animation/GaitAnalysis.hpp`, `Animation/GaitBlend.hpp`. Header-only, no thread, nothing allocated per step. Tests:
`src/Testing/test_AnimationGait.cpp`. A blend plays on a layer of the `ClipCrossFader`, like a clip:
[`43-animation-cross-fade.md`](43-animation-cross-fade.md).

| Piece | What it does |
|---|---|
| `analyzeGait(clip, skeleton, feet)` | `GaitCycle`: when each of the two named joints lands, as a phase of the clip, and the velocity the body must have for them not to slide. Nothing for a rest, an unknown joint, a clip without a duration. Once per clip, at load |
| `Gait`, `Pace` | a clip with its two contacts and its velocity (direction included); the gaits of one pace, the walks or the runs: ONE, played whatever the direction, or a RING of 3 to 8 all around the character |
| `GaitLegs::find(skeleton, {left, right})` | the two legs (thigh, shin, foot), for the feet to be put back in place after a mix |
| `GaitBlend::build(name, rest, paces, legs)` | the clip at rest and 1 to 4 paces, from the slowest to the fastest. A span of `Gait` instead of paces: one gait each. Refuses what cannot be mixed. Immutable: shared by every character of a kind |
| `GaitState` | everything the pose depends on: the velocity the legs show, the place in the stride, the time of the rest |
| `ClipCrossFader::playBlend()`, `setGaitVelocity()` | a layer that plays a blend, and the velocity of the body in the frame of the character (it faces +Z, its left is +X), which every blend follows |

### The mix (owner, 2026-12-29)

- **No threshold.** Between two paces, a mix of both; under the slowest, a mix of it and of the rest: the stride shrinks to
  nothing. The shares are linear in the speed.
- **The direction, pace by pace** (owner: "par allure"): in each ring the two gaits beside the direction, in the shares that make
  the velocities add up exactly that way; then the two paces, or the rest, by the speed. Four clips at most. ⚠️ Between two gaits
  the mix goes along the CHORD, so a pace is slower in a diagonal than along its clips: at 1.5 m/s and 45° the paladin takes 32 %
  of its runs. The velocity stays exact, the feet do not slide.
- **The way back goes through the rest** (owner: "passer par l'arrêt"): the velocity shown follows the one of the body as a VECTOR.
  A walk forward and a walk backward are never mixed with each other.
- **One stride for all the gaits**, counted from one landing to the next: 0 when the left foot lands, 0.5 when the right one
  does. The time of each clip is read from it, step by step, so the same foot is down in every clip, whatever their lengths, the
  instant their feet land, or an uneven step (Park, Shin, Shin 2002; Unreal's sync markers).
- **A step lasts what the body takes to cover its ground**: the foot that is down goes back as fast as the body goes forward.
  Exact for feet moved by translations; joints that rotate make the mix of two poses a little shorter than the mix of their
  strides. A gait is accelerated 1.5 times at most (`MaxRate`): beyond, the feet slide.
- **The feet are mixed, then the legs** (owner: "pieds replacés"), when the blend has its `GaitLegs`: the place and the orientation
  of each foot are mixed in the space of the CHARACTER, the rest of the body joint by joint, and each leg is folded to reach its
  foot ([`46-animation-limb-reach.md`](46-animation-limb-reach.md)). A clip that plays alone is left as it is.
- **The legs follow a sudden change of velocity in 0.2 s** (`ResponseTime`, an exponential: 95 % by then), the cadence follows at
  once. An unsteady speed never shakes the pose.
- A body that stops freezes its stride while the rest comes in: a foot never walks under a body that does not move.

### The analysis

- The way the ground goes is the one the feet follow when they are LOW: over a cycle their velocities add up to nothing, so what
  is left once each is weighted by how low the foot is, is what they do near the ground. No axis is assumed: a strafe or a walk
  backwards gives its own direction.
- The speed is the MEDIAN of the feet while they are flat (the lowest tenth of their lift).
- A foot is down while it goes back faster than half that speed; it lands when the longest of those times begins.
- The clip must be IN PLACE: a root motion hides the way the feet go back.
- **Name the joints of the TOES, not the ankles**: a foot that rolls over its toes moves its ankle while it is down. Against the
  real travel of four clips: 2.6 % off at most on the toes; on the ankles 5 to 10 % too slow for three of them.

### Guarantees

- The pose is a function of the `GaitState` alone: a copy is a complete saved state.
- At a settled velocity the result does not depend on how the time is cut into steps.
- A blend started again while it is still leaving goes on from where it is: a blow interrupted by the walk gives it back in step.

### Why the legs: hips turned differently

A mix joint by joint, on rotations, holds as long as the clips have their hips alike: 7 % of slip at half the walk for a character
whose rest stands as it walks. It does not for a guard, legs bent and hips turned away (56 % at half the walk), nor between a walk
and a step to the side, whose hips are 60 to 80° apart: the two legs cancel each other and a foot that is down slides by up to
91 % of the way. With `GaitLegs`, 13 % and 9 to 30 %
([the run](../../rundb/2026-12-29-i9-14900k-directional-gait-blend-foot-slip.md); without the legs, also
[this one](../../rundb/2026-12-29-i9-14900k-gait-blend-foot-slip.md)).

### Known gap: two diagonals where the legs go through each other

Seen from above, follow the left ankle around the right one. In a walk each foot stays on its side. In the paladin's steps to the
side the hips are turned by 70° and the left foot stays 30 cm in front. Seen from its HIPS, one of the two gaits beside a diagonal
goes forward, the other backward: half-way, ahead to the left and back to the right, the mean of the two paths goes THROUGH the
other foot. The clips keep 17 to 20 cm between the bones of the two legs; their mix comes under 14 cm in 24 directions of 72 at
1.1 m/s, 33 at 3 m/s, down to nothing ([the run](../../rundb/2026-12-29-i9-14900k-directional-gait-blend-legs.md)).

⚠️ **Do not keep the feet apart to hide it: tried, seen by the owner on 2026-12-29, removed the same day** ("les jambes sont complètement
explosée[s]", "une jambe humaine ne peut pas avoir cette posture"; they prefer the knees that overlap). The two feet were moved apart by the same length all along the
stride, up to 38 cm at a walk, and the knees pushed outward by 1.5 times that. Every number was good (no leg under 14 cm at a walk, no slide, no jerk);
the character walked with bowed legs. The distance between two legs says nothing of a posture: a correction of the legs needs a limit on what
a knee and a hip can do, and an eye on the screen BEFORE its tests are written.

What would settle it is a pose that exists: clips whose feet pass the same way in neighbouring directions (a ring takes up to eight), or the
hips turned toward the way (Unreal's *Orientation Warping*). Unreal and Unity mix the same four clips the same way.
