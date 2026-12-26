## Math/Space3D: linear shape casts (physics overhaul P1, 2026-10-01)

`src/Math/Space3D/Casts/ShapeCast.hpp` — the first contact of a ray, a sphere or a capsule moved by a displacement
against an `OrientedBox`, a `Triangle`, a `Sphere` or a `Capsule`. What the engine's kinematic character controller
sweeps its capsule with (collide and slide) and what a ground probe casts (engine item `kinematic-character-controller`).

### API
- `castRay(origin, motion, target, hit)`, `castSphere(sphere, motion, target, hit)`, `castCapsule(capsule, motion,
  target, hit)` → `bool` (a contact within the motion) and a `CastHit`:
  - `fraction()` in [0, 1] of the motion travelled (the ray covers origin → origin + motion);
  - `point()` on the TARGET's surface;
  - `normal()` the target's surface normal there, pointing BACK TOWARDS THE CASTER (unit);
  - `startedInside()` the caster already penetrated (or, for a ray, started in a box / on a triangle) — fraction 0,
    the normal then separates it (back along the motion when the cores overlap).
- A capsule is cast without rotation.

### Method — a ray against a box or a triangle is solved directly (2026-12-26)
`rayOnBox()`: the method of the slabs (T. L. Kay, J. T. Kajiya, "Ray Tracing Complex Scenes", SIGGRAPH 1986) along the box's own axes, from its
centre. `rayOnTriangle()`: the plane, then the edges, from the first corner. No iteration, no direction to normalise near the contact. ⚠️ Until then
rays advanced like every other cast, and grazing ones went through (`docs/caution-points.md`, the table).
- The tolerance of the casts (0.1 mm) stays: a ray that starts or ends that near touches; the sides of a box and the edges of a triangle are that much
  wider, so that a ray through the edge two triangles share always meets one of them (0 lost of a million; the plain test of
  `Intersections/SegmentTriangle.hpp` loses up to 6 % of the rays aimed exactly at it).
- Edge-on, a triangle has no thickness: a ray in its plane meets nothing, unless it starts on it.
- A value that is not finite meets nothing (the advancement answered a contact on a triangle for a NaN).

### Method — conservative advancement on the exact closest points, for every other cast
The caster is a point (ray against a round target, sphere) or a segment (capsule) with a radius; each step computes the EXACT core distance to
the target (`CapsuleBoxDetail::closestOfSegmentAndBox()`, `CapsuleTriangleDetail::closestOfSegmentAndTriangle()`,
segment ↔ point, segment ↔ segment), the unit direction n towards the target, and advances by d / (motion · n). For a
translating convex shape this NEVER overshoots — the target lies beyond the separating plane of normal n — and converges
on the first contact (G. van den Bergen 2004, "Ray Casting against General Convex Objects…"; E. Catto, "Continuous
Collision", GDC 2013). A contact is declared within 0.1 mm; 64 steps at most (a grazing pass that does not converge is
a miss). No third-party code.

### Rules worth knowing
- Touching at the start and moving AWAY (a character leaving the ground) is NOT a contact; touching and moving into the
  surface is a contact at fraction 0; penetrating at the start is always reported (`startedInside()`).
- ⚠️ **A ray's normal is the FACE it enters by, never read from the last gap** (2026-12-26). A point has no radius: at the contact, what is left
  between it and a box or a triangle is rounding noise, or nothing. Until then the normal was that noise, or the way back along the ray: a
  ray level with the ground, on the wall of a tower, answered "down"; an oblique one, 45°. The fraction and the point were right, so nothing
  showed until something read the normal (an impact mark, an explosion against a wall). It is now the face of the slab entered last; a round caster
  or target is not concerned.
- ⚠️ **A ray that starts inside a box is told so by the box's own axes** (2026-12-26). The distance between the point and the point
  rebuilt from the box's centre is a few millionths, not 0, as soon as the two are far apart (a tower 100 m high): the ray answered a contact at
  once instead of `startedInside()`. The same rule gives the face of a ray that starts within the contact tolerance of a wall.
- A degenerate (collinear) triangle is never hit. Triangles are two-sided (as the contacts).
- Not covered yet: casting a box (a moving box), rotating casts.

### Tests (`src/Testing/test_MathSpace3DCasts.cpp`, 21)
Ray down onto the ground (fraction 0.5, point, normal), misses (parallel, too short, away), started inside; sphere
down onto the ground; touching-and-leaving vs touching-and-pushing; a standing capsule down; a walking capsule into a
citadel step (0.29 m) hitting the step's TOP EDGE at the analytic fraction with the edge-to-centre normal; a sphere onto a
30° triangle (the normal points back up although the winding normal points down); sphere vs sphere / capsule; capsule
vs capsule; a degenerate triangle. Randomised (local LCG, 1000 draws each): sphere casts vs boxes and capsule casts vs
triangles are CONSERVATIVE (no contact sampled before the reported fraction) and EXACT (the gap at the fraction under
1 mm). Release and ASan/UBSan green. Since 2026-12-26, each seen failing first: the normal of a ray on a tower's wall and on both sides of a
triangle; 20 000 rays against turned boxes, compared with the slab they enter last; 5 000 rays starting inside a large box (⚠️ the point
drawn on its own: built from the box's centre, its rounding cancels out and the test proves nothing). And, never seen failing, a ray that starts
0.05 mm from a wall, toward it and away from it. For the direct ray (2026-12-26, each seen failing first): 80 000 rays at a few degrees from a triangle, 1 to
3000 m from the origin, against the same computation in double precision (left out: 1 cm from an edge, and less than 0.02 degree from the plane, where
the ray lies within the tolerance over metres); 20 000 rays aimed at the edge two triangles share; a ray that ends or starts on a surface; NaN and
infinities. ⚠️ A draw of the generator stands ALONE in its expression: the compilers do not evaluate operands in the same order.

### Box casts (physics overhaul P5, 2026-10-02, decision 14)
- `castBox(box, motion, target, hit)`: an `OrientedBox` TRANSLATED (not turned) against a box, a triangle, a sphere or a
  capsule — the same conservative advancement on the closest points `closestPoints()` gives (GJK,
  `21-math-space3d-convex-distance.md`) between the moved box and the target's core; exact for its faces, edges and
  corners. The same `CastHit` contract.
- Within 1 mm of contact, approached to 0.5 mm: the direction between two closest points a few hundredths of a
  millimetre apart is noise in float. GJK runs about the box's start (coordinates of the order of the shapes).
- A normal within 0.01 rad of a face normal — the target's, else the box's own facing it — becomes that normal EXACTLY:
  face against face has no unique pair of closest points, the GJK normal leaned 3e-4 rad (0.0024 before the recentring)
  and a box bounced off a wall drifted over it.
- In exact contact at the start GJK has no direction: a box that 1 mm along its motion is apart is leaving (no contact).
- Tests in `test_MathSpace3DConvexDistance.cpp`: onto the ground (fraction 0.5), a box turned 45° meets with its edge
  (fraction (2 − √2 / 2) / 3), onto a triangle, a sphere and a capsule, started inside, leaving, the face normal EXACT 89 m
  from the origin, and 120 random turned boxes against a 1/2000 march (2e-3).
- A cast that STARTS touching (fraction 0) is the normal case of a character standing on the ground: it must answer a
  usable normal, never a degenerate one; and no float division by a possibly-zero length.
- `Space3D/Intersections/` `Line*` tests take an INFINITE line: they may answer a hit behind its origin, which is right
  for a line. A caller that means a RAY (forward only) uses `castRay` (owner, 2026-10-07).
- Casting a moving `OrientedBox`: `castBox()` above (it existed before the 2026-10-07 list that still asked for it).
