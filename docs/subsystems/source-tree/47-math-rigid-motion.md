## Math: how a rigid thing moves between two places, and an angle that is set (2026-12-30)

`Math/RigidMotion.hpp` (`motionBetween()`, `afterMotion()`), `Math/TransformUtils.hpp` (`withAngleAbout()`) and `Math/HeldAxis.hpp`. Header-only, nothing
allocated, portable trigonometry. Tests: `src/Testing/test_MathRigidMotion.cpp`, `test_MathTransformConversions.cpp`.

| Piece | What it does |
|---|---|
| `RigidMotion` | the velocity of ONE point of the thing (`linear`), and the axis it turns about, as long as the radians per second (`angular`, along the axes of the space, not its own) |
| `RigidTravel` | two places of the thing, `from` and `to`; their scales are not read |
| `motionBetween(travel, point, seconds)` | the motion that takes it from a place to the other: a sword let go keeps the speed of the hand. `point` is the one whose velocity is asked, usually the centre of mass |
| `afterMotion(place, motion, point, seconds)` | where it is after it went on moving; the scale is kept. `afterMotion(from, motionBetween({from, to}, …), …)` gives `to` back |
| `withAngleAbout(orientation, axis, radians)` | the orientation turned about one of its OWN axes until it makes that angle: the angle is set, not added |
| `HeldAxis` | the same, cycle after cycle, for an object whose orientation is read back: the axis is the one it began with |

### An angle that is set

A quaternion cannot tell 0° from 360°: between two such keys nothing turns. The angle of a windmill, of a clock's hand or of a door is
therefore a number about a fixed axis, and any number of turns can be asked. The axis keeps its direction, and nothing is remembered: the
same axis and the same angle give the same orientation, so a scene can be put at any time.

- Angle 0 is the orientation nearest to upright: +Y goes as near +Y as the axis allows (+Z near +Z when the axis is Y).
- ⚠️ An axis that points along that direction (sails lying flat, facing the sky) has no upright: another direction stands for it. The object still turns by the right
  difference, but its zero jumps if the axis passes through the vertical. The same limit as Euler angles.
- ⚠️ **Never feed `withAngleAbout()` with its own result**: it reads the axis on the orientation, and the rounding of every step adds up. Through a
  `CartesianFrame` in single precision, worst of 64 orientations about the 3 axes: 0.025° in a minute at 60 Hz, 1.6° in an hour, 25° in a day. `HeldAxis` keeps the
  orientation of the beginning and sets every angle from it: within 2e-6 at every cycle. Something else that turns the object becomes the new reference; it is
  recognised to the bit (`turnedTo()` compares with what `leftAs()` was told), a tolerance would swallow whoever turns it slowly.
- Until 2026-12-30 this page said "read back 216 000 times, it is within 1e-3": measured on ONE orientation, which happened to pass on Linux. macOS failed
  the test. Most of what it hid was the conversion of a matrix near half a turn (`docs/caution-points.md` § Math — the axis of a rotation near half a turn).

### Limits

- `motionBetween()` turns the shortest way: more than half a turn between the two places reads as the rest of the turn, backward.
- No time, or a time that is not finite: no motion.

Used by the engine: `Scenes::Node::detachFromJoint()` (the speed of what is let go), the angle identifiers of `Node` and `StaticEntity`.
