## Animation: clips over a part of the body (2026-12-29)

`Animation/JointMask.hpp`, `Animation/LayeredClipPlayer.hpp`. Header-only, no thread; the caller owns the object and the pose
buffers (`LayeredPoseBuffers`, sized once with the skeleton), nothing is allocated per step. Tests:
`src/Testing/test_AnimationLayers.cpp`. The mix of two clips and the stack of a cross-fade:
[`43-animation-cross-fade.md`](43-animation-cross-fade.md).

| Piece | What it does |
|---|---|
| `JointMask::fromBranch(skeleton, joint, transition)` | the weight of an overlay on each joint: 0 outside the branch, then `rank / transition` down it, up to 1. 3 gives a third, two thirds, all: the twist is shared by the spine. Nothing for an unknown joint, a transition of 0, an empty or disordered skeleton |
| `LayeredClipPlayer` | a BODY (a `ClipCrossFader`, every joint) and up to 3 OVERLAYS, each with its own `ClipCrossFader`, its mask, and an envelope: how much of its joints it takes now. An overlay covers those before it |

### The two rotations (owner, 2026-12-29: the choice of each overlay)

- **`OverlayRotation::Model`** (default): the ORIENTATION of the joint in the character is mixed, then written back relative to
  its mixed parent. The torso keeps the orientation its clip was made with, whatever the hips do under it. Unreal's *Mesh Space
  Rotation Blend* of *Layered blend per bone*. For a blow: it lands where it was animated.
- **`OverlayRotation::Parent`**: the rotation relative to the parent is mixed. The torso leans and turns with the hips. For a
  reaction whose clip turns its own hips by a right angle: in model space the torso of a runner would face sideways.
- Translations and scales are always mixed relative to the parent.

### The envelope

- `playOverlay(index, clip, wrap, {.fadeSeconds, .returnSeconds})` (`OverlayTiming`): the overlay comes in over the fade (the same Hermite cubic as the
  cross-fade). A `Once` clip starts its return when `return` seconds of it are left, so **the return ends with the clip** and no
  pose is held (Unreal's montage default). Any other clip stays until `releaseOverlay()`.
- The instant the return starts is computed INSIDE the step: 0.9 s in 1, 10 or 90 steps give the same weight.
- A fade, a return or an interruption always starts from the weight of the moment: the pose cannot jump. A clip shorter than its
  fades goes back before it ever fully came.
- `isOverlayPlaying()` turns false as soon as the overlay GIVES ITS JOINTS BACK, not when its weight reaches 0: from there on
  another clip can start.

### Guarantees

- **A joint outside the masks is left to the bit** where the body puts it: the legs never feel the overlay. The weight never
  decreases down a branch, so no such joint has a masked ancestor.
- A mask made for another skeleton (another number of joints) is not drawn.
- A copy is a complete saved state, as for the `ClipCrossFader`: a rollback recomputes the pose to the last bit.
- Order of cost (Release, 65 joints of 40 keys, i9-14900K, machine NOT at rest): body alone 0.6 µs, one overlay 1.5 µs (`Parent`)
  or 3.1 µs (`Model`), two overlays 3.9 µs, a full-body cross-fade 4.5 µs per character and per step.

### ⚠️ Trap: rotations around one axis commute

The first tests turned every joint around Y, so that each expected value was a sum of angles. They passed with two of the three
quaternion products taken in the WRONG order. `inModelSpaceTheOrientationIsTheClipsWhateverTheAxes` turns each joint around an
axis of its own and reads the orientations on the matrices a renderer skins with, at full and at half weight.
