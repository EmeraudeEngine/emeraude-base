## Animation: the feet of a character put on the real ground (2026-12-30)

`Animation/SkeletonRig.hpp` (what the joints are), `Animation/FootPlacer.hpp` (the correction), `Animation/GroundPoint.hpp`. Header-only,
portable trigonometry, nothing allocated once the rig is built. Tests: `src/Testing/test_AnimationFeet.cpp`.

| Piece | What it does |
|---|---|
| `SkeletonDescription` | the pelvis and the legs, by the names of their joints; the first leg of each side is the one the gaits are read on (`feet()`, `firstLegs()`) |
| `SkeletonRig::build(skeleton, description, fault)` | the same joints found in a skeleton, eight legs at most; nothing, and `fault` naming the joint, when one does not exist or does not hang from the former |
| `FootPlacer::look()` | reads the feet of a pose, returns where the ground must be known: three places per leg (heel, ball, where the ball goes) |
| `FootPlacer::place()` | changes the pelvis and the legs of that pose, given the ground found there. One placer per character: it remembers its feet |
| `FootPlacementSettings` | the lengths are shares of the leg, so a giant and a fox take the same settings |
| `LimbFold` (`LimbReach.hpp`) | the least and the most a knee folds. It bounds the correction, never the clip |
| `SteadyFollower`, `SpringFollower` | two values that follow another one: below |

The caller finds the ground (the engine: `Scene::groundUnder()`): the base knows no scene.

### What a foot does

- **Its height and its slope** are those of the ground under it, plus what the clip does above the ground: a foot that lifts, lifts as much.
  It leans 40° at most. When the heel and the ball are over an edge, it stands on the higher one and does not lean.
- **Down or not** is read from the pose: its height and its speed over the ground. No curve in the clip, any mix of clips.
- **Down, it is held** where it landed until it lifts: it no longer slides when the body turns or brakes. More than a quarter of a leg away
  from its clip, it is let go without a jump. It keeps the heel offset it landed with, so its ground does not change when the heel lifts.
- **It looks 0.1 s ahead** while it swings, never further than 0.35 of a leg: it rises before the step.

### What the body does

It stays at the height of its base. It goes down only when a foot that is down, or on its way down, no longer reaches its ground with its
heel raised by 35°. A character that lies down (25° from upright) is left to its clip.

### ⚠️ Traps, each one with its test

- **The body never follows the lower foot at once**: held on a lower step, the foot pulled the body down at 4.4 m/s. The body and the feet
  follow by a spring whose SPEED does not jump (1.2 m/s now).
- **A filter without its target's speed lags** on a ramp: `SpringFollower` takes that speed (`SteadyTarget::speed`). `SteadyFollower` finds
  it alone, at the price of a 13 % overshoot after a jump: right for the height of the base, wrong for a foot.
- **A cross-fade throws a foot** faster than any step: a look ahead that was not capped went 1 m away and lifted it over nothing.
- **A front leg bends backward**: the way a knee points when the leg is straight is read in the bind pose, not assumed to be forward.
- **A depth into a step is the least of the vertical and the horizontal way out**: a toe 2 cm inside a riser is not 15 cm deep.

### Measured by the tests (a stair of 15 cm steps, a leg of 0.86 m)

| | body, fastest | foot, fastest | held foot, deepest | swinging foot, deepest |
|---|---|---|---|---|
| up | 0.96 m/s | 4.84 m/s | 3 cm | 8 cm |
| down | 1.17 m/s | 2.69 m/s | 0.1 cm | 0 |

### Limits

- Going up, the toe that swings may cross the front of a step for a moment (8 cm above): it is raised over what is 0.1 s ahead, its path does not go round.
- The scale of the body must be the same along its three axes. The up is +Y.
- The toes do not bend with the ground; the back and the arms do not answer the slope.

### Against Unreal Engine 5 and Unity

Unreal's *Foot Placement* node (Animation Warping) gives the same service: height, slope, a planted foot that is held, the pelvis on a spring.
Unity's humanoid IK gives a target per foot and leaves the rest to a script. Below Unreal: a planted foot can also turn around its ball when
the body turns; ours stays as it landed, then is let go.
