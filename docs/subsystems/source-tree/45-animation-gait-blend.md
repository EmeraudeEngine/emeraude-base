## Animation: the gaits of a character, mixed by its speed (2026-12-29)

`Animation/GaitAnalysis.hpp`, `Animation/GaitBlend.hpp`. Header-only, no thread, nothing allocated per step. Tests:
`src/Testing/test_AnimationGait.cpp`. A blend plays on a layer of the `ClipCrossFader`, like a clip:
[`43-animation-cross-fade.md`](43-animation-cross-fade.md).

| Piece | What it does |
|---|---|
| `analyzeGait(clip, skeleton, feet)` | `GaitCycle`: when each of the two named joints lands, as a phase of the clip, and the velocity the body must have for them not to slide. Nothing for a rest, an unknown joint, a clip without a duration. Once per clip, at load |
| `GaitBlend::build(name, rest, gaits)` | the clip at rest and 1 to 4 gaits (`Gait`: clip, two contacts, speed), from the slowest to the fastest. Refuses what cannot be mixed. Immutable: shared by every character of a kind |
| `GaitState` | everything the pose depends on: the speed the legs show, the place in the stride, the time of the rest |
| `ClipCrossFader::playBlend()`, `setGaitSpeed()` | a layer that plays a blend, and the speed of the body, which every blend follows |

### The mix (owner, 2026-12-29)

- **No threshold.** Between two gaits, a mix of both; under the slowest, a mix of it and of the rest: the stride shrinks to
  nothing. The shares are linear in the speed.
- **One stride for all the gaits**, counted from one landing to the next: 0 when the left foot lands, 0.5 when the right one
  does. The time of each clip is read from it, step by step, so the same foot is down in every clip, whatever their lengths, the
  instant their feet land, or an uneven step (Park, Shin, Shin 2002; Unreal's sync markers).
- **A step lasts what the body takes to cover its ground**: the foot that is down goes back as fast as the body goes forward.
  Exact for feet moved by translations; joints that rotate make the mix of two poses a little shorter than the mix of their
  strides. A gait is accelerated 1.5 times at most (`MaxRate`): beyond, the feet slide.
- **The legs follow a sudden change of speed in 0.2 s** (`ResponseTime`, an exponential: 95 % by then), the cadence follows at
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
- At a settled speed the result does not depend on how the time is cut into steps.
- A blend started again while it is still leaving goes on from where it is: a blow interrupted by the walk gives it back in step.

### Known gap: a rest far from the walk

The mix is made joint by joint, on rotations. When the rest has the character's legs as the walk has them, a small step holds on
the ground as well as a full one (7 % of slip at half the walk). When the rest is a guard, legs bent and hips turned away, the
halfway pose is neither: 50 % at half the walk, and the toes go up to 7 cm under the ground
([the run](../../rundb/2026-12-29-i9-14900k-gait-blend-foot-slip.md)). Unreal and Unity mix the same way, and correct it afterwards
by inverse kinematics on the legs, which the engine does not have (its item `inverse-kinematics`).
