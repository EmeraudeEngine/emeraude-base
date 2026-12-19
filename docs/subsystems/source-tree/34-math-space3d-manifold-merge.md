## Math/Space3D: the merge of a body's manifolds with one surface (2026-12-19)

The generators of doc 17 answer for ONE triangle at a time. A body that overlaps several triangles of one surface (a
ground, a static mesh) gets one manifold per triangle: a 1 m box resting on a 1 m grid got 7 manifolds and 25 points
for a contact its 4 corners describe, most of them duplicates on the shared edges and corners, and a solver whose
answer depended on those redundant rows (engine item `per-triangle-manifolds-not-reduced-per-pair`, closed on
2026-12-19; engine `docs/subsystems/physics/23-manifold-merge.md`). `src/Math/Space3D/Contacts/ManifoldMerge.hpp`
merges them. It is header-only and knows nothing of a ground or a mesh: it takes manifolds tagged with their
triangle's index.

Owner decisions (2026-12-18): the merge angle is 5° ("Normale à 5°", Jolt's and PhysX's value), the reduction is the
one the box generators already used, made public ("Gregorius de la base"), every shape is merged ("Toutes formes"),
the algorithm lives here with its tests ("Base + tests"); the minor defaults: 64-bit point ids, at most 8 groups (a
ninth direction passes unmerged), an incremental 4 + 4 → 4 reduction, depths not projected on the group's normal.

### The reduction (`ContactManifold.hpp`, beside `ContactManifold`)

- `spanningContactPoints(candidates, normal)` → the indices (at most 4, a `StaticVector`) of the candidates that span
  the contact best (D. Gregorius, GDC 2015): the deepest, the farthest from it, then the two that make the largest
  triangles with that segment, one on each side of it as seen along the normal. 4 candidates or fewer are all kept,
  in their order; ties break on the feature id, so the answer does not depend on the order of the candidates.
- `reduceContactPoints(candidates, normal, manifold)` adds those to a manifold. Until 2026-12-19 it was
  `BoxBoxDetail::reduceToFour()`, moved VERBATIM (the box ↔ box and box ↔ triangle tests unchanged, green).
- A candidate is anything with `position()`, `depth()` and an unsigned `featureId()` (the `ContactCandidate` concept):
  `ContactPoint` (32-bit id) and `MergedContactPoint` (64-bit id).

### The merge (`mergeSurfaceContacts(contacts, minimumCosine, shapeFeature, sink)`)

1. The contacts (`SurfaceContact{manifold, triangle}`, normal from the body A to the triangle B) are sorted DEEPEST
   FIRST (a manifold's `maximumDepth()`; of two as deep, the lower triangle): a total order, so the result does not
   depend on the order the surface gave them in (test `theResultDoesNotDependOnTheOrderOfTheContacts`).
2. Each joins the group whose normal is the CLOSEST within the angle (cosine ≥ `minimumCosine`; of two as close, the
   first started). None → it starts a group, whose normal and name (its triangle) are its own — a group's normal is
   its DEEPEST member's. With `MaxMergedGroups` (8) groups already, it passes ALONE (`grouped()` false), as it came.
3. `MergedManifold::gather()` adds a member: its points get a 64-bit id (below); a point whose id is already there is
   ONE point, the deeper kept (the one there on a tie); the 8 candidates at most (4 kept + 4 new) are reduced to 4
   by `spanningContactPoints()` along the group's normal. Bounded, no allocation.
4. The sink gets the manifolds that passed alone (as they came), then the groups in the order they were started.

A body across a real ridge keeps one manifold per side (`theMergeAngleSeparatesTheGroups`); a body on one flat
surface gets one manifold.

### The ids — a feature of the body ALONE keeps its id

`mergedFeatureId(featureId, triangle, shapeFeature)`: when the generator's classifier says the id names a feature of
the BODY alone, the point keeps that id (high word 0); otherwise the triangle goes in the high word. A box's corner
reported by two triangles is then one point with one id, whatever triangle reports it — a solver's warm start
survives the change of triangle.

| Generator | Classifier | A feature of the shape alone |
|---|---|---|
| Box ↔ triangle | `boxTriangleShapeFeature()` | a CORNER of the box's incident face the triangle's face clipped (`0x10000000`, key < 4) — the id itself |
| Sphere ↔ triangle | `sphereTriangleShapeFeature()` | always: the sphere's one point (`SphereShapeFeature`, 0) |
| Capsule ↔ triangle | `capsuleTriangleShapeFeature()` | never (its two points move along its axis: no feature of its own) |

Each classifier's contract: a shape id is never the id of a point the triangle made (a crossing of the incident
face with a triangle edge, a triangle's own corner), so two points of one merge share an id only when they are the
same feature.

### ⚠️ Traps

- **A contact whose normal was CORRECTED is not a contact along that normal.** `correctInternalEdgeNormal()` (doc 33)
  turns a normal to the face normal, keeps the POSITIONS and projects each depth. A box's SIDE face that answered a
  triangle beside it, turned upward, keeps about none of its depth, at a place off the box's bottom; merged, the area
  rule of the reduction chose it over a real corner the box rested on (the engine's bench: a box dropped on its edge
  came to rest tilted by 0.25°, 2026-12-19). The engine regenerates such a box contact along the face first
  (`computeContactManifoldAlongFace()`, doc 17). Jolt never alters a hit (its `InternalEdgeRemovingCollector` drops a
  voided hit or passes it unchanged), so it does not meet this.
- **The depths are not projected on the group's normal**: within 5°, at most 0.4 %.
- A box contact that a triangle answers on an EDGE axis (a corner barely touching a triangle beside) is merged like
  any other when its normal is within the angle; outside it, it is its own group.

### Tests (`src/Testing/test_MathSpace3DManifoldMerge.cpp`, 12; and 5 in `test_MathSpace3DContacts.cpp`)

The ids (`mergedFeatureIdCarriesTheTriangleUnlessTheShapeOwnsTheFeature`, `theClassifiersNameTheFeaturesOfTheShapeAlone`,
`aTriangleThatHoldsACornerOfTheBoxNamesThatCornerAlone`);
the real generators on a grid of triangles (`flatGrid< firstX, lastX, firstZ, lastZ >`, each cell split along its
diagonal): a box flat on the grid is one manifold of its four corners; a box centred over a grid vertex keeps its
four corners (the two triangles its corners only touch answer an edge axis, Y ≈ 0, depth ≈ 0: separate groups); an
inflated box overhanging a cell keeps its four corners once its side contacts are regenerated along the face; a
sphere over a grid vertex is one point; the angle separates the groups; a shape feature is one point, the deeper
kept; the order of the contacts does not matter; beyond 8 groups a manifold passes alone; nothing in, nothing out.
Beside them: `spanningContactPointsKeepsFourOrFewerInTheirOrder`,
`spanningContactPointsTakesTheDeepestTheFarthestThenTheLargestAreas`, and the three `boxTriangleAlongTheFace…` tests
(doc 17). The tests that walk a manifold are CENSUS helpers (`censusOf()`, `largestGap()`, `everyOrderOf()` …: the
static analysis ledger, § How clang-tidy counts a GoogleTest assertion). `MergedContactPoint` and `MergedManifold` are
instantiated in `test_TemplateInstantiation.cpp` (`float`, `double`). Release green.

### References (ideas only, no code)

| Reference | What it does | Where this code differs |
|---|---|---|
| J. Rouwé, Jolt Physics (MIT): `PhysicsSettings::mUseManifoldReduction`, `PruneContactPoints` | The manifolds of a body PAIR whose normals are within 5° are combined, then pruned to 4 points: the first two scored by distance² × depth² (each at least 1e-6), the last two by signed area alone. | Per (body, surface) rather than per body pair; the first point is the deepest outright. Jolt prunes beyond 32 points, here every member is reduced as it comes (4 + 4 → 4). |
| NVIDIA PhysX, `GuPersistentContactManifold.h` (public source) | Patches of a mesh's triangles whose normals are within 5° are linked, a patch reduced; at most 6 manifolds of 6 points per pair. | 8 groups of 4 points. |
| Epic Games, Chaos `FContactTriangleCollector` (public API reference) | The edge contacts pruned with the face contacts' edges, the vertex contacts with their vertices, then the set reduced "to a minimum manifold". | Nothing is pruned by feature: a duplicate is one point by its id, the rest is the reduction. |
| D. Gregorius, "Robust Contact Creation for Physics Simulations", GDC 2015 | The deepest point, the farthest, the largest areas. | — |
