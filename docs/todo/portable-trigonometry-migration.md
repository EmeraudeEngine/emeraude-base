---
id: portable-trigonometry-migration
title: Route the remaining direct trigonometric calls of emeraude-base through the Math wrappers
status: open
priority: unranked
scope: src/Math, src/VertexFactory, src/WaveFactory, src/PixelFactory
opened: 2026-12-18
tags: [determinism, floating-point, math, gate]
---

# Route the remaining direct trigonometric calls of emeraude-base through the Math wrappers

## Why

Owner, 2026-12-17: every trigonometric call goes through emeraude-base's `Math::sine()` / `cosine()` / `tangent()` /
`arcTangent2()` (`Math/Base.hpp`), never `std::sin` / `cos` / `tan` / `atan2` directly. With
`EMERAUDE_PORTABLE_FLOATING_POINT` a `float` then gets the same bits on Linux, Windows and macOS (the libm of each OS
rounds those functions differently: emeraude-base `docs/subsystems/source-tree/32-math-correctly-rounded.md`), which is
what a replay or a lockstep simulation needs. The physics, the city and the tile world were migrated first (they are what
the replay testbed proves); the files below were frozen as found, in projet-alpha's `tools/gate/portable-math-allowlist.txt`,
by the gate step `portable-math` (projet-alpha `tools/gate/gate.py`, in the `commit` profile): a new direct call fails the
gate, an entry's count only goes DOWN.

## What remains

Migrate each file (a `double` stays a `double`: the wrappers send it to the standard library), then lower or remove its
allow-list entry in projet-alpha's `tools/gate/portable-math-allowlist.txt` in the same change:

- `src/Math/Astronomy.hpp` — 23 line(s)
- `src/Math/Base.hpp` — 11 line(s)
- `src/Math/Quaternion.hpp` — 9 line(s)
- `src/Math/SolarSystem.hpp` — 35 line(s)
- `src/Math/Vector.hpp` — 2 line(s)
- `src/PixelFactory/Reduction.cpp` — 1 line(s)
- `src/VertexFactory/FileFormatMDx.hpp` — 3 line(s)
- `src/VertexFactory/ShapeGenerator.hpp` — 111 line(s)
- `src/VertexFactory/TextureCoordinates.hpp` — 1 line(s)
- `src/VertexFactory/TreeParameters.hpp` — 2 line(s)
- `src/VertexFactory/TreeSkinner.hpp` — 3 line(s)
- `src/WaveFactory/FileFormatMIDI.hpp` — 5 line(s)
- `src/WaveFactory/Synthesizer.hpp` — 3 line(s)

209 lines in 13 files on 2026-12-18.

`Math/Base.hpp`: only `cotangent()` and `cosineInterpolation()` (3 lines); its 8 other lines are the wrappers themselves and stay.

## ⚠️ Traps

- A local variable named `sine` / `cosine` hides the wrapper in its own initializer (`const auto sine = sine(x)`):
  rename the variable (emeraude-base source-tree doc 32).
- A migrated computation feeding the PHYSICS changes its bits with the option On: run the physics bench
  (`physics-bench.py --compare`) and say so; a rendering-only site changes nothing measurable.
- The gate counts LINES with a direct call (code only, comments and strings ignored).

## References

- emeraude-base `docs/subsystems/source-tree/32-math-correctly-rounded.md`, engine `docs/physics-system.md` § The same
  bits on every OS, engine `docs/subsystems/scenes/28-physics-digest-and-replay.md`.
- projet-alpha `.claude/skills/cascade-gate/SKILL.md` § 2 (`portable-math`).
