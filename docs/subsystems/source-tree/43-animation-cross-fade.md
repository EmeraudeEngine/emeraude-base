## Animation: the cross-fade between two clips (2026-12-29)

`Animation/PlaybackWrap.hpp`, `Animation/JointPose.hpp`, `Animation/ClipCrossFader.hpp`. Header-only, no allocation, no
thread: the caller owns the object and the pose buffers. Tests: `src/Testing/test_AnimationCrossFade.cpp`.

| Piece | What it does |
|---|---|
| `wrapPlaybackTime(time, duration, wrap)` | brings a time back inside a clip (`Once`, `Loop`, `PingPong`) and says when a `Once` ended. Total: a negative time reads a loop backwards; a clip without a duration is its only frame, already ended for `Once` (a caller that waits for the end never waits for ever) |
| `JointPose`, `mixJointPose()`, `mixPose()` | the local translation / rotation / scale of a joint, and the mix of two of them: linear, shortest arc, linear |
| `sampleBindPose()`, `sampleClipPose()` | the pose of a skeleton at rest, or under a clip at a time; what the clip does not drive keeps the bind pose, so two poses always mix whole |
| `ClipCrossFader` | the clips being played, from the oldest to the newest, their clocks and their weights |

### The stack of layers

Each layer covers everything under it by its OWN weight, which goes from 0 to 1 over its fade (Hermite cubic, 3x² − 2x³). The
pose is folded from the oldest to the newest; the share of a layer is its own weight times what the ones above leave visible,
so the shares add up to 1 by construction. Interrupting a fade adds a layer and changes nothing under it: the pose cannot jump.

- A layer whose own weight reaches 1 hides the ones under it: they are dropped.
- A layer never seen yet (own weight 0) is dropped when another clip starts: three orders in one cycle leave one.
- **At most 4 layers. The fifth drops the one with the smallest SHARE, not the oldest** (owner, 2026-12-29, on these
  figures). Measured on a joint sent back and
  forth, a new clip every n cycles at 60 Hz, never a finished fade; the largest jump in % of the distance between the clips:

  | Fade | n | Smallest share dropped | Oldest dropped |
  |---|---|---|---|
  | 0.1 s | 1 | 5.1 | 34.3 |
  | 0.2 s | 1 / 2 / 3 | 2.0 / 5.1 / 6.6 | 76.6 / 34.3 / 6.6 |
  | 0.4 s | 1 / 3 / 5 | 0.5 / 3.5 / 6.4 | 93.4 / 55.2 / 17.5 |

  Further apart, the oldest IS the smallest and nothing shows. When the orders come fast, the oldest still holds most of the
  pose: dropping it is the very jump the fade is there to remove.
- **In phase** (`ClipStart::InPhase`, two loops): the new clip starts at the phase of the one it replaces, which then takes its
  time from the phase of the layer above. The new clip leads, at its own rate.

### A saved state

The pose depends on the layers alone. Copying a `ClipCrossFader` saves everything; the same steps from the copy give the same
pose to the last bit (`aCopyIsACompleteSavedState`).

### ⚠️ A rotation track was not of unit length between its keys (fixed the same day)

`Quaternion::slerp()` with a threshold answers a plain linear mix when the two rotations are close (under about 36 degrees with
the 0.05 used here): its length is 0.991 half-way between two keys 30 degrees apart. `toRotationMatrix4()` expects a unit
quaternion, so the joint was slightly distorted between two such keys. `AnimationChannel::sampleQuaternion()` and
`mixJointPose()` normalize since. ⚠️ A new caller of that overload has to do it too.
