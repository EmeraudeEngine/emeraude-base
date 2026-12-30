## Animation: a character looks at something (2026-12-30)

`Animation/GazeTurner.hpp` (the correction), `Animation/SkeletonRig.hpp` (`GazeDescription`, `RigGaze`), `Animation/Follower.hpp` (the values that follow another one,
shared with the feet, [`48-animation-feet-on-the-ground.md`](48-animation-feet-on-the-ground.md)). Header-only, portable trigonometry, nothing allocated. Tests:
`src/Testing/test_AnimationGaze.cpp`.

| Piece | What it does |
|---|---|
| `SkeletonDescription::gaze` | the joints that turn, from the back to the head, each with how far it turns and tilts, in degrees |
| `SkeletonRig::gaze()` | the same joints found: eight at most, each hanging from the one before, none carrying a leg; the limits of all together: 140° and 70° at most |
| `GazeTurner::turn()` | turns them in a pose toward a place of the world. One per character: it remembers where it was looking |
| `GazeTurner::correction()`, `weight()`, `isWatching()` | how far the head is turned from its clip, how much of it is applied, whether the target is watched |

### What it does

- **The head points at the target**, whatever the clip does under it: it is not an angle added to the clip. Each joint takes a share of the way in
  proportion to its own limit, so the back turns a little and the head a lot.
- **The limits are those of the joints together**, from the joint the first one hangs from. They bound the correction, never the clip.
- **A target out of reach** is watched at the limit up to 20° beyond, then given up without a jump; it is watched again once 10° within. So what goes round the
  back never throws the head from a shoulder to the other.
- **The reach is judged from the way the CHARACTER faces, the limits from what carries the first joint** (its hips, its spine). A clip may turn these away: a guard
  who stands sideways has the hips 50 to 90° off. A target he sees at his side is then behind his hips, and the head stays at its limit on the side HE sees it on.
  Until 2026-12-30 the correction faded there and the head dived to the clip.
- **The eyes stay on the world** while the character turns under them, and a target that moves is followed without lag (`SpringFollower`, its speed given). Faster than 6 rad/s it has
  jumped: it is another target, reached in 0.2 s.
- Straight up and straight down, a direction has no side: the correction fades there, the head would spin. So do hips that turned their back to where the character
  faces.

### ⚠️ Traps

- **After the feet, never before**: `FootPlacer` lowers the pelvis, and the height of the head is only right then. The two never share a joint.
- **At its limit the head goes with the back that carries it**: it hides none of the jolts of a clip. Seen on a clip whose end is 6° away from its start.
- A head the clip throws back beyond the vertical looks behind: its left and its right are exchanged. The correction is 0 there.

### Against Unreal Engine 5 and Unity

*Look At* / Control Rig and `Animator.SetLookAtPosition()` / Multi-Aim give the same service, shared along a chain in Control Rig and by the body and head weights in Unity. Both keep the
head at its limit when the target goes behind, and it whips to the other shoulder; here it is given up. Below Unity: the eyes do not turn.
