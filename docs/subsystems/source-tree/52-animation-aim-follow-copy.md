## Animation: what aims, what follows, what copies an angle (2026-12-30)

`Animation/AimTurner.hpp`, `PlaceFollower.hpp`, `AngleCopier.hpp`, on `Math/TwistAngle.hpp` (`twistAbout()`), `RangedAngle.hpp`, `LevelHeading.hpp` and `Follower.hpp`. Header-only, portable trigonometry, nothing
allocated, one object per thing that moves. They know neither a scene nor a skeleton: orientations in, orientations out. Tests: `src/Testing/test_AnimationAim.cpp`,
`test_AnimationPlaces.cpp`, `test_AnimationAngleCopy.cpp`.

| Piece | What it does |
|---|---|
| `AimTurner` | turns something toward a target by two angles, as a turret does: about its top, then up and down. It never rolls |
| `RangedAngle`, `AngleRange` | an angle that goes to a direction within a range and at a pace |
| `LevelHeading` | the way something faces once its pitch and its roll are left out |
| `PlaceFollower`, `placeBetween()` | a place that goes to another one at a pace; the place between several, each with its weight |
| `AngleCopier`, `twistAbout()` | the angle of something that turns, times a ratio, its turns counted |
| `FollowPace`, `shareCovered()` | a lag (the time constant of an exponential) and a highest speed. Both 0: at once, to the bit |
| `EasedWeight` | a weight sent to another one in a given time, slow at both ends |

### Conventions

- **Ahead is -Z, the top is +Y**, unless `AimSettings` says otherwise. A positive turn goes to the left, a positive lift goes up. Radians.
- **The angles are counted from a rest** the caller gives at every cycle. `AimTurner::levelled()` gives a rest that is upright in the world.
- **A pace is exact in time**: the same lag at 30 or at 240 cycles a second gives the same path (`shareCovered()` takes the elapsed time).
  For a rotation, within 0.04°: under 36° apart, two orientations are mixed linearly (`mixJointPose()`).

### What it does at the edges

- **A range is never crossed**: with ±170° a turret goes from 160° to -160° the long way round, 320°. A direction out of the range leaves it at the nearest end, and it changes ends
  only once the other one is nearer by 10°: a target that goes round behind does not throw it from an end to the other.
- **A target straight above has no side**: the turn is kept, only the lift goes on.
- **A thing nearly upright on its nose faces nowhere** (78° from the level): `LevelHeading` keeps the last way.
- **The turns are counted** by `AngleCopier`: at a ratio of -0.5, ten turns make five, not what is left of the last one. A whole number and an angle read again, so nothing adds up.
  ⚠️ More than half a turn between two readings is read as turning backward.

### ⚠️ Traps

- **`FollowPace`, not `Pace`**: `GaitBlend.hpp` has a `Pace` in the same namespace, a gait and its speed.
- **`placeBetween()` depends on the order** of three places or more, for their rotation: keep it from a cycle to the next.
- **`EasedWeight` is a function of the time since it left**, never an accumulation: a weight that goes to 1 ends exactly at 1.

### Against Unreal Engine 5 and Unity

*Aim* and *Look At Constraint* (Unity), the *Aim* node of Control Rig: the same direction, without a range nor a speed. *Parent Constraint*: `placeBetween()`. The camera lag of the *Spring
Arm*: `PlaceFollower`. *Rotation Constraint* copies an orientation; neither has a ratio with the turns counted.
