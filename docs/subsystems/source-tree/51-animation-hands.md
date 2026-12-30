## Animation: the hands of a character on what they hold (2026-12-30)

`Animation/HandPlacer.hpp` (the correction), `Animation/SkeletonRig.hpp` (`ArmDescription`, `RigArm`), on the two-bone solution of
[`46-animation-limb-reach.md`](46-animation-limb-reach.md). Header-only, portable trigonometry, nothing allocated. Tests: `src/Testing/test_AnimationHands.cpp`.

| Piece | What it does |
|---|---|
| `SkeletonDescription::arms` | the arms, one a side: the three joints, a joint of the fingers, where the thumb side is, the limits of the elbow and of the wrist |
| `SkeletonRig::arms()` | the same arms found, with the centre and the orientation of each palm |
| `HandPlacer::Grip` | what a palm is put on: on a joint of the character (what it carries), or in the world (a lever) |
| `HandPlacer::place()` | puts the hands of a pose on their grips. One per character: it remembers what they hold |
| `HandPlacer::weight()`, `isHolding()`, `gap()` | how much of a grip is applied, whether the hand holds, how far its palm is from it |

### The palm

+Z along the fingers, +Y to the thumb side: the way a handle goes through the hand. A left palm then faces -X, a right one +X. Its centre is half-way from the hand to the joint of the
fingers. `Grip::depth` is how far in front of the bones the held place is: the flesh, and the radius of a handle whose AXIS is given. With `isRound`, the hand is anywhere around that axis,
the nearest to the clip.

### What it does

- **The palm is on the grip**, whatever the clip does: it is not an offset added to the clip. The shoulder and the elbow follow, the elbow in the plane the clip bends it in.
- **A fade of a given time**, slow at both ends, which ends exactly on the grip, then exactly on the clip. Another grip, or one that leaps by more than a quarter of the arm, is
  travelled to over the same time.
- **Out of reach** (98.5 % of the arm) the hand lets go in 0.25 s, and comes back once the grip is within 93 %: at the limit it does not take and let go in turns.
- **The wrist bends within its limit**: beyond, the palm stays in its place and is turned less. The limit bounds the correction, never the clip.
- **The forearm takes half of the roll** of the hand: the two bones of a forearm turn, a wrist does not. Without it, the skin is wrung at the wrist.
- Two hands, one of which has its grip on what the other one carries: that other one is placed first, whatever the order of the file.

### ⚠️ Traps

- **After everything that moves the shoulders**: the feet lower the pelvis, the gaze turns the back.
- **The thumb does not tell the thumb side**: SOMA's rests across the palm, 42° away. Hence a direction in the file, and no joint.
- A grip on a joint of the arm of that same hand has no answer (`@pre`; the engine refuses it, and two hands that would each hold the other).

### Against Unreal Engine 5 and Unity

*Two Bone IK* with an effector on a weapon socket, *Two Bone IK Constraint* with *Twist Correction*: the same service. Both leave to the application what happens out of reach, where the arm
stays straight and pulls; here the hand lets go. Below Unreal's Full-Body IK: the back does not lean to reach further (owner, 2026-12-30).
