## Math: the joints that hold two bodies together (2026-12-30)

`Math/Joints/`, namespace `EmEn::Base::Math::Joints`: what a solver of rigid bodies calls at every sub-step so that a door stays on its hinges. Header-only, portable trigonometry,
nothing allocated. They know neither a solver nor a scene: a body is anything that has the fields of the concept `MovingBody` (`Placement.hpp`): its velocities, its inverse mass and
inertia, how far it moved and turned since the step began. Tests: `src/Testing/test_MathJoints.cpp`.

| Joint | What is left free | Its settings |
|---|---|---|
| `Fixed` | nothing | none |
| `Hinge` | a rotation about the axis, its turns counted | `AxisSettings`, in radians and newton metres |
| `Slider` | a slide along the axis | `AxisSettings`, in metres and newtons |
| `Ball` | the three rotations | `BallSettings`: a cone, a range of twist, friction, a spring to an orientation |

`AxisSettings`: limits, a spring (frequency in hertz, damping ratio, rest), friction, a motor (a speed, or a goal and the fastest way there; the most it gives).

### How one is used

1. `begin(start)` once a step: where the joint is on each body (`Side`: the lever from the centre of mass, the frame) and the gap between its two points.
2. `warmStart(bodyA, bodyB)`, then `solve(bodyA, bodyB, settings, subStep)` with `isCorrecting`, the positions, then `solve()` without it: the model of Box2D v3 (soft step).
3. `load()`: what the joint gave in this sub-step to hold the bodies. The springs, the motor and the friction are left out: a joint breaks under what it bears, not under what it does.

### Conventions

- **The axis of a joint is the X of its frame.** An impulse pushes B, and A the other way. The gap goes from the point of A to the one of B.
- **0 is where the two frames are the same.** Who makes a joint chooses the frames, so chooses where its angles start.
- **What nothing moves has an inverse mass and an inverse inertia of 0**; its velocity is read all the same: a door on a ship.
- **The impulses are kept** in the object between two steps: they are the warm start. A new object starts from nothing.

### What acts and what holds: one block

A door on its hinge is four times as hard to turn as the same door about its middle. A joint that solves its spring, its motor or its limit with the inertia of the bodies alone, then holds
the point, gives back a part of what it just gave: measured here on 2026-12-30, a spring of 0.5 Hz on a door swung at 0.25 Hz, and a lift pushed 2 m away from its middle never settled.
Box2D v3 and Jolt solve it that way, one row after the other.

Here the impulse of what acts carries, computed beforehand, the one that keeps held what is held (a block elimination: `K` the answer of the point, `C` the crossed one, the turn alone
answers by `turn - C^T K^-1 C`):

- `TurnAboutPoint` (hinge, ball, fixed): an angular impulse with the impulse at the point it takes with it. `SlideWithoutTurn` (slider): the reverse.
- What it takes along is counted where it belongs (`HeldPoint::take()`, `HeldTurn::take()`, `HeldRows::take()`): the warm start and `load()` stay true.
- A frequency, a speed, a force given in the settings are therefore the ones measured, whatever the lever and the two masses.

### What the pieces are

- `Answers`: how two bodies answer an impulse, `massesOf()` its inverse, zero when nothing can move.
- `Row`: one direction in which two bodies are held: its speed, its effective mass, an impulse. `HeldRows`: two at once (a 2 x 2 block).
- `HeldPoint`: a point of one stays on a point of the other, three directions solved together (a 3 x 3 block): a chain solved one direction at a time stretches.
- `HeldTurn`: an orientation held, or rubbed; `HeldSwing`: a cone; `DrivenAxis`: the limits, spring, motor and friction of one axis; `CountedAngle`: an angle that goes past half a turn.
- `Softness`: a spring that no time step makes explode, from a frequency and a damping ratio (E. Catto, *Soft Constraints*, GDC 2011).

### ⚠️ Traps

- **A spring acts in both passes** (`isCorrecting` or not): the relaxation alone takes its damping away.
- **A motor replaces the friction**: both are the same row, bounded by what each gives.
- **A limit is a contact**: it pushes, never pulls, and a body past it comes back at 3 rad/s (or m/s) at most: `DrivenAxis::ReturnSpeed`.
- **A light link that bears a heavy body stretches**: see § Measured. The give of the soft step is what keeps a chain standing: without it (`impulseScale` 0), or above 75 Hz at 240 sub-steps
  a second, a chain of ten links blows up, tried on 2026-12-30.

### Measured

A step of 1/60 s in 4 sub-steps, held at 60 Hz with a damping ratio of 2, no contact (2026-12-30; the tests keep these values within bounds):

| What | Measured |
|---|---|
| An arm that a motor holds against its weight | 0.0000° of sag; the motor gives 24.525 N.m for 24.525 computed; the point bears 49.050 N for 49.050 |
| A motor asked for 1 rad/s | 1.0100 for the first step, 1.0000 after |
| A chain of ten links of 1 kg, 2.2 m, a load of 1 / 10 / 100 kg at its end | widest gap 1.4 / 2.6 / 15.9 mm, stretch 8.4 / 20.8 / 154.0 mm |
| The same chain thrown at 4 m/s | its energy never grows |

A joint at 75 Hz stretches 36 % less and still stands, with little left; at 90 Hz the chain blows up. So Box2D's 60 Hz is kept. The cost of a joint is not measured yet: it takes a machine at
rest.

### Against Unreal Engine 5 and Unity

*Physics Constraint* (Chaos) and *Hinge / Character / Fixed / Configurable Joint* (PhysX): the same joints, limits, springs, motors, breaking. Theirs has two swings with their own limit (an
ellipse); here one cone. References: Box2D v3 (E. Catto, MIT) for the soft step, Jolt Physics (J. Rouwé, MIT) for the three dimensions; no code taken.
