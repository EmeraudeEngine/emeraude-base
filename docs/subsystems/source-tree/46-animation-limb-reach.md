## Animation: a limb of two bones folded to reach a place (2026-12-29)

`Animation/LimbReach.hpp`. Header-only, nothing allocated. Tests: `src/Testing/test_AnimationLimb.cpp`. Used by the gait blend to put the feet
back in place ([`45-animation-gait-blend.md`](45-animation-gait-blend.md)) and to put them on the ground
([`48-animation-feet-on-the-ground.md`](48-animation-feet-on-the-ground.md)); any arm or leg may use it.

| Piece | What it does |
|---|---|
| `Limb::find(skeleton, {upper, middle, end})` | the three joints, by name: thigh, shin, foot, or arm, forearm, hand. Nothing when they do not hang from one another. Joints between them (a twist bone) are accepted |
| `reachWithLimb(skeleton, pose, limb, target)` | changes those three joints of the pose so that the end is at `target.position`, turned as `target.rotation`, both in the space of the character |
| `LimbFold::fromDegrees(least, most)` | how far the middle joint may fold, 0 being the straight limb (2026-12-30). A limit of what is asked: a pose that folds further already is left at that |
| `LimbTarget::bend` | where the knee or the elbow points when the limb is straight and the pose does not tell |
| `jointInCharacter(skeleton, pose, index)` (`JointPose.hpp`) | where a joint of a pose is in the character |

### How

The whole limb turns toward the target by the shortest way, then its middle joint folds or unfolds in the plane it already bends in:
a knee keeps pointing where the clip puts it. Closed form by the law of cosines (D. Holden, "Simple Two Joint IK",
theorangeduck.com, 2017), without a trigonometric call: the same bits on every platform.

### Guarantees and limits

- A target out of reach is approached, the limb at 99.9 % of its length: beyond, the knee snaps from a frame to the next. A target
  nearer than the fold allows is pushed away to the nearest place.
- A limb without a bone, folded onto itself, or asked to reach its own root: only its end is turned.
- The knee cannot be pushed out of the plane it bends in. ⚠️ Whoever adds it: a push added as it is to the way the knee bends can cancel it, and
  the knee jumps to the other side from a frame to the next (110 m/s, met on 2026-12-29); only its part across the plane is safe.
- No weight: whoever wants a part of the correction mixes the target. Longer chains (a spine):
  not covered.
- ⚠️ `Quaternion::rotationFromTo()` gives up under 0.3°: 4 mm at the end of a leg, a step one would see. `LimbReach::shortestRotation()`
  is exact down to the smallest angles.

### Against Unreal Engine 5 and Unity

Unreal's *Two Bone IK* node and Unity's *Two Bone IK Constraint* solve the same triangle and take the
place the knee points to from their user (joint target, hint); here the plane is the one of the clip, `bend` a fallback.
