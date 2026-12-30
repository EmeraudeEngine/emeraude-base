## Animation: a clip that ends where it starts (2026-12-30)

`Animation/LoopClosing.hpp`. A clip played in a loop whose last key is not its first one makes the character jump at every turn. Header-only. Tests:
`src/Testing/test_AnimationLoopClosing.cpp`.

| Piece | What it does |
|---|---|
| `loopGapOf(clip)` | the widest angle between the last key and the first one, over the joints that turn, and which joint it is |
| `closeLoop(clip)` | the same clip, its last key equal to its first one: what separates them is spread over the clip, in proportion to the time |

- The difference is spread, never put at one end: a clip of 3.7 s that ends 6° away turns by 1.7° per second more than it did.
- The rotations go by the shortest way, in the frame of the parent. Translations and scales are spread as well, the tangents of a cubic track follow.
- Nothing is changed in a track of steps, of one key, or whose keys all have the same time. A gap that is no number is not spread: it would be over the whole track.

### ⚠️ Traps

- **It cannot tell a defect from a purpose**: a clip that turns the character round, or that travels, comes back to its start. The one who calls it knows that the clip is a loop; the
  caller also puts a limit on `loopGapOf()` (the engine's: 45°).
- `loopGapOf()` measures the rotations alone: a clip that only slides has a gap of 0, and is closed all the same.

Unity has it at the import, clip by clip (*Loop Pose*). What Unreal Engine 5 does was not looked up.
