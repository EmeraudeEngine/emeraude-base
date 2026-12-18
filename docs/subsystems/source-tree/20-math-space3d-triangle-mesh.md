## Math/Space3D: TriangleMesh — static triangle meshes for collision (physics overhaul P5, 2026-10-02)

`src/Math/Space3D/TriangleMesh.hpp` (header-only, `TriangleMesh< T >`): the triangles of a static mesh, their unit
winding normals, the ACTIVE EDGES of each one, its NEIGHBOURS, and a bounding-volume hierarchy built once. The engine's
`Physics::TriangleMeshCollisionModel` wraps it (engine `docs/subsystems/physics/18-triangle-mesh-statics.md`).

### `build(vertices, indices, activeEdgeCosine)`
- Refuses (false, the mesh left empty): no index, a count not a multiple of 3, an index out of the vertices, a
  non-finite vertex, a cosine outside [-1, 1] or not finite, or no triangle left once the degenerate ones are skipped.
- **Welds** the vertices of the same position first (exact components — `Vector::operator==` has a tolerance): an
  exported mesh splits a vertex by normal or by texture coordinate, and its shared edges would otherwise look like
  borders.
- The front face is the winding normal `(B - A) × (C - A)` (counter-clockwise).

### The hierarchy
- A binary AABB tree, the surface area heuristic over 12 bins of the centroids on the longest centroid axis (I. Wald,
  "On fast Construction of SAH-based Bounding Volume Hierarchies", 2007); the median when no bin boundary separates
  the range (all centroids in one point) or when no split is cheaper; at most `MaxLeafTriangles` = 4 per leaf, a leaf
  forced at `MaxDepth` = 48.
- Built iteratively (a right range waits on a stack while the left one is built next), stored depth first: a node's
  left child FOLLOWS it, `right` names the other. The triangles are stored in the leaves' order (`first`, `count`).
- `visit(minimum, maximum, function)`: every triangle whose bounds overlap the box (borders included), from a fixed
  stack of `MaxDepth + 2` (no allocation). Its own bounds are min / max vectors, not `AACuboid`: a flat mesh has a box of
  zero thickness, which `AACuboid::isValid()` refuses.

### Active edges (the idea of Jolt's `MeshShape`, J. Rouwé, MIT — no code taken)
- Bits `EdgeABActive` (1), `EdgeBCActive` (2), `EdgeCAActive` (4); `activeEdges(index)`, `isEdgeActive(index, edge)`.
  An edge shared by EXACTLY two triangles is INACTIVE when flat (the normals' cosine ≥ the threshold — cos 5° is
  Jolt's default) or CONCAVE (the far vertex of the other triangle stands in front of this one's plane); ACTIVE when
  convex beyond the threshold or a knife edge (opposite normals, cosine ≤ −0.999) —
  `InternalEdge::isSharedEdgeActive()`, the one definition a ground grid shares. A border is active.
  ⚠️ An edge of THREE triangles or more is INACTIVE since 2026-12-18 (it was active): there is no pair of faces to
  judge a normal between, so a contact on it takes the face normal (test `AnEdgeOfThreeTrianglesIsNeverActive`).
- What judges a contact with those flags is no longer here: `Contacts/InternalEdge.hpp`, doc
  [`33-math-space3d-internal-edges.md`](33-math-space3d-internal-edges.md) (the cone rule; the two-pass filter for
  round bodies). The mesh keeps ONE entry, `correctInternalEdgeNormal(triangleIndex, tolerances, manifold)`, the cone
  rule on a triangle of the mesh in its own space.
  HISTORY (removed 2026-12-18, no caller left in the cascade): the member without tolerances and the two static
  overloads taking the `activeEdges` bits, which classified the manifold's HALFWAY point (`isActiveAt()`): a normal was
  replaced when every point lay on an inactive feature, the face included — and a leaning normal's halfway point
  always projects into the face (doc 33, first trap).

### Neighbours (2026-12-18)
- Built with the active edges, by welded vertex: per triangle and per edge, the triangle across and its corner away
  from the shared edge, packed in 32 bits (the index in the low 30, the corner above) — hence `MaxTriangles` = 2³⁰,
  which `build()` refuses beyond. `NoNeighbour` on a border, `SeveralNeighbours` on an edge of three triangles or more.
  Stored flat, three slots per triangle (edges AB, BC, CA): slot `index × 3 + edge`, reordered with the triangles
  when the hierarchy is built.
- `neighbourAcross(index, edge)` answers a `std::optional< TriangleMesh::Neighbour >` (`{triangle, apexCorner}`),
  empty on a border and on an edge of three triangles or more; `apexAcross(index, edge, apex)` answers false there.
- `fanAround(index, corner, fan)`: every vertex an edge of the mesh joins to that corner, walked from triangle to
  triangle over the shared edges, both ways up to a border. False — the fan is not whole — beyond
  `InternalEdge::MaxFanVertices` (32) vertices, when the triangles around the corner do not agree on it, or when the
  walk meets an edge of three triangles or more.
- `TriangleMesh::Surroundings{mesh, triangleIndex}`: those three answers as the `TriangleSurroundings` concept of
  doc 33, in the mesh's own space. It holds a pointer to the mesh: the mesh outlives it.
- ⚠️ Neighbours follow the WELDED vertices (exact components): two meshes merged with a ridge whose vertices differ by
  one ulp share no edge there — both sides are borders, hence active.

### Tests (`src/Testing/test_MathSpace3DTriangleMesh.cpp`, 30, Release green)
Refusals; degenerate triangles skipped; `visit()` = brute force on 600 random triangles × 300 random boxes; hierarchy
invariants on 1000 triangles (every triangle in exactly one leaf, leaves ≤ 4, children inside their parent); 200
identical triangles stay bounded; a flat quad's diagonal inactive and its borders active; split vertices welded;
convex edge active, concave inactive; knife edge active; an edge of three triangles never active. The neighbours: the
diagonal joins the two triangles of a quad, they follow the hierarchy's order, the fan around a grid point is whole,
a fan wider than its bound is not. The cone rule on real meshes with the real generators (2026-12-18): a sphere, a
box face and a lying capsule on a convex ridge keep their normal; a sphere leaning over a ridge stays in the cone of
its faces; a ghost normal before and along a ridge, a ridge met from behind, a box face past a flat edge and a corner
of a flat grid get the face normal; a sphere above a pyramid tip keeps its normal on the four sides, and the tip
keeps a normal inside its cone only; a border takes a normal that leaves its triangle; the sweep's hit form.
The tests that walk a whole mesh assert on the counts a census helper returns (`edgeCensus()`, `fanCensus()`,
`sharedEdgeCensus()`); the mutation table of doc 33 proves each census catches its regression.

### Trap
- `far` / `near` are EMPTY macros of `windef.h`: a local named `far` broke every projet-alpha TU that includes
  `<windows.h>` before this header (`error C3329`, Windows peer 2026-10-02; GCC and clang cannot see it). Renamed
  `farVertex` (and `test_MathMatrix.cpp`'s `far` → `farOffset`, the same trap waiting).
