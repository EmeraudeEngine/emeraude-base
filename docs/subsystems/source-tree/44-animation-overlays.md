## Animation: clips over a part of the body (2026-12-29)

`Animation/JointMask.hpp`, `Animation/LayeredClipPlayer.hpp`, `Animation/PoseDifference.hpp`. Header-only, no thread; the caller owns the object and the pose
buffers (`LayeredPoseBuffers`, sized once with the skeleton), nothing is allocated per step. Tests:
`src/Testing/test_AnimationLayers.cpp`, `test_AnimationAdditive.cpp`. The mix of two clips and the stack of a cross-fade:
[`43-animation-cross-fade.md`](43-animation-cross-fade.md).

| Piece | What it does |
|---|---|
| `JointMask::fromBranch(skeleton, joint, transition)` | the weight of an overlay on each joint: 0 outside the branch, then `rank / transition` down it, up to 1. 3 gives a third, two thirds, all: the twist is shared by the spine. Nothing for an unknown joint, a transition of 0, an empty or disordered skeleton |
| `LayeredClipPlayer` | a BODY (a `ClipCrossFader`, every joint) and up to 3 OVERLAYS, each with its own `ClipCrossFader`, its mask, and an envelope: how much of its joints it takes now. An overlay covers those before it, or adds to them (`OverlayMode`) |
| `JointDifference`, `differenceOf()`, `addDifference()`, `mixDifferences()` | what a joint did since a reference pose, its own type: added, mixed, never drawn as a pose |

### The two rotations (owner, 2026-12-29: the choice of each overlay)

- **`OverlayRotation::Model`** (default): the ORIENTATION of the joint in the character is mixed, then written back relative to
  its mixed parent. The torso keeps the orientation its clip was made with, whatever the hips do under it. Unreal's *Mesh Space
  Rotation Blend* of *Layered blend per bone*. For a blow: it lands where it was animated.
- **`OverlayRotation::Parent`**: the rotation relative to the parent is mixed. The torso leans and turns with the hips. For a
  reaction whose clip turns its own hips by a right angle: in model space the torso of a runner would face sideways.
- Translations and scales are always mixed relative to the parent.

### An overlay that adds (owner, 2026-12-29: "Un mode de la couche")

`setOverlay(index, mask, rotation, OverlayMode::Add)`: its clips no longer replace what the joints were doing, what they DO is added
to it. A blow shakes a torso that goes on walking, a breath lifts one that holds a guard.

- **What a clip does = its pose against a REFERENCE**: its own first frame by default, another instant of it, or an instant of
  another clip (`OverlayPlayback::reference`, a `ClipInstant`). A clip that stands still adds nothing, however far its pose is from
  the body's. An aim is a still clip: it needs a reference of another clip.
- **The rotation of the difference is made in the frame of the parent** (`OverlayRotation::Parent`) **or of the character**
  (`Model`), never in the joint's own: `(clip × reference⁻¹) × body`. An arm that swings forward in the clip swings forward,
  whatever the way the body holds it. With `Model` each joint turns in the character by as much as in the clip, the hips of the
  clip included; with `Parent` what those hips did is left out. The translations are added, the scales multiplied.
- **`OverlayPlayback::amount`**, over 0 and up to 1, is the weight the overlay comes to: half a blow. It holds for an overlay that
  replaces as well.
- **During a fade the DIFFERENCES are mixed, never the poses they come from.** Two poses near half a turn apart are mixed one way
  round or the other for a hair's breadth: taken from a mix of the poses, the difference would throw the arm half a turn away
  (`twoClipsMadeFromFarPosesAreMixedByWhatTheyDo`).
- Everything of § The envelope holds, the return above all: a reaction rarely ends where it began, its return hides it.
- An overlay that adds goes AFTER those that replace: before them it would be covered.
- A mirrored joint (a negative scale) is not supported, as with `Model`.

### The envelope

- `playOverlay(index, clip, wrap, {.fadeSeconds, .returnSeconds})` (`OverlayPlayback`): the overlay comes in over the fade (the same Hermite cubic as the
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
- Cost per character and per step (Release, 65 joints of 40 keys, i9-14900K at rest,
  [the run](../../rundb/2026-12-30-i9-14900k-overlay-cost.md)): body alone 0.6 µs, one overlay that replaces 1.4 µs (`Parent`) or
  2.7 µs (`Model`), one that adds 2.7 µs or 3.6 µs, three overlays (one replaces, two add) 6.9 µs, a full-body cross-fade 4.2 µs.

### ⚠️ Trap: rotations around one axis commute

The first tests turned every joint around Y, so that each expected value was a sum of angles. They passed with two of the three
quaternion products taken in the WRONG order. `inModelSpaceTheOrientationIsTheClipsWhateverTheAxes` turns each joint around an
axis of its own and reads the orientations on the matrices a renderer skins with, at full and at half weight.
