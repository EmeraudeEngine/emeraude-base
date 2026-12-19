## Math/Space3D: internal edges — the normal a surface carries on an edge or a corner, and the filter for round bodies (2026-12-18)

A body is met triangle by triangle, and each triangle answers as if it stood ALONE: the closest feature of the triangle
AHEAD of a rolling or sliding body is its near edge, and the normal it gives leans back against the motion. On a flat
surface that contact is a "ghost" (it kicks or brakes the body where nothing stands); on a real convex edge the same
kind of normal is the true one. Two headers answer it, both header-only, neither knows what a ground or a mesh is:

| Header | What it judges | For |
|---|---|---|
| `src/Math/Space3D/Contacts/InternalEdge.hpp` | ONE contact against the triangle it was generated with and what surrounds that triangle | every shape |
| `src/Math/Space3D/Contacts/InternalEdgeFilter.hpp` | the contacts of ONE body with ALL the triangles of one surface, together | ROUND bodies only (sphere, capsule) |

The engine wires them in `Physics::NarrowPhase` (engine `docs/subsystems/physics/21-internal-edges.md`, which also
holds the measurements and the comparison with other engines).

### The surroundings of a triangle (the `TriangleSurroundings` concept)

What a surface must answer about ONE of its triangles, in the triangle's own space. Edges are numbered by their start
(0 for A → B, 1 for B → C, 2 for C → A), corners 0 / 1 / 2 for A / B / C (`InternalEdge::cornerOf(triangle, index)`).
- `isEdgeActive(edge)`: convex beyond a threshold, a knife edge, or a border. Flat or concave = inactive.
  `InternalEdge::isSharedEdgeActive(sharedEdge, activeEdgeCosine)` is THE definition, shared by a mesh (flags stored at
  build time) and a grid (computed when asked). Its first argument is the aggregate
  `InternalEdge::SharedEdge{normal, normalAcross, onEdge, apexAcross}` — two unit normals and two points of one type,
  so they are given BY NAME (designated initializers), never by position.
- `apexAcross(edge, apex)`: the far corner of the triangle sharing that edge; false on a border.
- `fanAround(corner, fan)`: EVERY vertex an edge of the surface joins to that corner (`InternalEdge::Fan`, at most
  `MaxFanVertices` = 32); false when they cannot all be given — the corner is then not judged.

Providers: `TriangleMesh< T >::Surroundings` (doc 20) and, through the engine, `VertexFactory::Grid` (doc 10).

### The cone rule (`correctInternalEdgeNormal()`, `InternalEdge::isNormalSupported()`)

The polar cone of the surface at the contact point: a normal is SUPPORTED when no direction of the surface leaving that
point has a component along it.
- On an EDGE: the edge is active, and the normal leans neither along the edge (either way), nor into this triangle, nor
  into the one across. On a convex edge that is the cone between its two face normals.
- On a CORNER: one of the triangle's two edges meeting there is active, and the normal leans along no edge of the fan.
- On the FACE: never — only the face normal is the surface's there.
- An inactive edge answers "not supported" WITHOUT reading the triangle across (the fast path; the active-edge bits
  stay for it — their removal is engine item `remove-active-edge-flags-from-triangle-mesh`, unranked).

`InternalEdge::isNormalSupported(triangle, surroundings, candidate, tolerances)` judges one
`InternalEdge::NormalAtPoint{point, outward}` (a point of the triangle and a unit normal pointing away from the
surface — again two vectors of one type, given by name).

`correctInternalEdgeNormal(triangle, faceNormal, surroundings, tolerances, manifold)` leaves a manifold alone when its
normal is the face normal (within `InternalEdge::AlignedCosine` = 1 − 1e-6, 0.08°) or when ONE of its points is
supported; otherwise the normal becomes the face normal on the body's side, the positions are kept and each depth is
multiplied by `max(cosine, 0)` (never increased). The second overload judges ONE surface normal at a point (the hit of a
sweep): it replaces the normal only.

`InternalEdge::Tolerances{featureDistance, leaning}`: a contact point within `featureDistance` of an edge or a corner
lies on it; a normal may lean by `leaning` (a sine) along a direction of the surface and still be supported.

⚠️ **The point judged is the triangle's OWN point**, half a depth back from the manifold's point (which lies halfway
between the two surfaces): `position − normal × depth / 2`. Until 2026-12-18 the halfway point itself was classified
(`TriangleDetail::closestPointOnTriangle()`, the exact Voronoi region): as soon as the normal leans, that point
projects INTO the face, so a box whose face rested on a real convex edge was read "on the face" and given a facet
normal — the defect of engine item `mesh-convex-edge-contact-normal`. `InternalEdge::featureAt()` matches a point to a
corner or an edge within a distance instead (a point that sits ON an edge up to the rounding of its coordinates is on
that edge).

⚠️ **A replaced contact keeps its POINT.** For a ball that rests on the face beside, the contact answered by the next
triangle's edge stays up to √(2 r m + m²) ahead of the ball's centre (r the radius, m the margin the shape was
inflated by: 14 cm for 0.5 m and 2 cm) even with the right normal: a solver reads the ball's SPIN at that point
(ω × lever) as an approach speed. Measured in the engine: +0.5 m/s at every cell side for a ball rolling at 5 m/s, a
braking and a drift of metres. The cone rule alone does not fix a rolling ball: the filter below does.

⚠️ A contact normal outside the cone of an ACTIVE edge takes the face normal of the triangle that REPORTED it, not the
nearest face of the cone: for a box face pushed 3 cm past a convex edge of an 8-sided post, the next edge around
answers the post's second facet, 57.5° off the box's course, where the first facet is 12.5° off (engine item
`mesh-convex-edge-contact-normal`, what remains).

### The two-pass filter (`InternalEdge::Filter< precision, payload, deferredCapacity = 16, coveredCapacity = 96 >`)

`add(triangle, faceNormal, surroundings, manifold, payload)` for each triangle met, `flush(sink)` at the end; the sink
is taken by const reference and called as `sink(const ContactManifold &, const payload_t &)`, once per contact that
remains.
1. **First pass** (in `add()`): a FACE contact — its normal is the face normal within `AlignedCosine` — is final at
   once (true) and COVERS the three vertices of its triangle. Any other contact gets the cone rule at once (the
   surroundings are read now, not kept) and is kept aside with the feature each of its points lies on (false).
2. **Second pass** (in `flush()`): the contacts kept aside are judged one per turn, the deepest of those not judged
   yet first — a selection scan with a STRICT comparison: of two as deep the first met goes first, and the scan stays
   sound whatever the depths hold (a non-finite depth breaks a sort's ordering contract, not this). One whose points
   ALL lie on covered features — a corner whose vertex is covered, an edge whose two ends are, never a face — is
   dropped. Each one, dropped or not, then covers its own triangle. The survivors are handed out in the order they
   were met; the filter is empty again.
- Vertices are matched by POSITION within `featureDistance` (no index: a grid and a mesh give positions).
- The covering SPREADS through a dropped contact on purpose: around a vertex a ball rolls by, a third triangle answers
  an edge whose far end is not a vertex of the carrying face; only the contact dropped in between covers it. Proven by
  the test `TheFilterLeavesOneContactToABallBesideAGridPoint` (it fails when only the kept contacts cover).
- At least one contact always remains when one was given: the deepest of those kept aside is only dropped under a face
  contact.
- Bounded, never a contact lost: with `deferredCapacity` contacts already aside, a further one is judged alone and
  taken at once; with `coveredCapacity` vertices covered, a further one is not recorded (fewer drops). One contact kept
  aside holds its triangle, its manifold, one feature per point (`ContactManifold::MaxPoints` of them at most) and two
  flags; nothing is allocated.

⚠️ **For a ROUND body only.** A sphere or a capsule touches a surface where its centre or its axis projects, and its
generators answer a face contact for every triangle that really carries it. A POLYHEDRON does not: the box ↔ triangle
generator picks the axis of least overlap of the PAIR alone, so a triangle a box overlaps by a corner answers a single
point on its edge with a normal leaning by 0.8° to 5°, and that point is a real support no other triangle repeats.
Measured (engine, the pose of a 1 m box landing on four triangles of a 1 m grid): 2 face contacts taken, 5 kept aside,
1 kept — two unique supports dropped, 4.2 cm and 2.7 cm deep — and the box tumbled further (lateral drift × 3.8). A
lying capsule is right: each triangle under its axis answers a face contact with two points, only the cap's contacts
(leaning ≈ 9°) are dropped. A polyhedron's manifolds are judged triangle by triangle with the cone rule, then those
of one surface within 5° are MERGED into one (2026-12-19, `ManifoldMerge.hpp`:
[`34-math-space3d-manifold-merge.md`](34-math-space3d-manifold-merge.md)). ⚠️ A box's contact whose normal the cone
rule replaced keeps its positions and projected depths: before the merge, the engine generates it again along the face
(`computeContactManifoldAlongFace()`, doc 17) — doc 34 § Traps.

### References (ideas only, no code; each one read at its source on 2026-12-18)

| Reference | What it does | Where this code differs |
|---|---|---|
| P. Terdiman, "Contact generation for meshes" (v1.2, undated; codercorner.com/MeshContacts.pdf) | THE algorithm of the filter, shown on a sphere: a face contact is registered at once and its triangle recorded as "voided"; the delayed edge and vertex contacts are sorted by distance and taken in that order, each triangle voiding its features whether or not a contact came out of it; vertex positions replace indices for meshes that share none. | An edge is voided there by a triangle that HOLDS it; here, as in Jolt, by its two ends, whoever covered them. A contact that remains is also judged by the cone rule. |
| J. Rouwé, Jolt Physics, `InternalEdgeRemovingCollector.h` (MIT) | The same for a convex shape against polygons: a hit whose normal is within 1° of the triangle's is taken at once and voids its face; the others are delayed, sorted deepest first, and dropped when every vertex of their closest feature is voided; a dropped hit still voids its triangle. Its hits carry the supporting faces of both shapes (it requires them to be collected). | The face test is stricter here (`AlignedCosine`, 0.08°). The contacts here are point manifolds per triangle, whose points are the supports themselves: hence round bodies only (above). |
| J. Rouwé, Jolt Physics, `ActiveEdges.h` (MIT) | `IsEdgeActive()`: a concave edge never, a convex one beyond a cosine (cos 5° by default in `MeshShapeSettings`), back-to-back faces always. `FixNormal()` finds the edge from the collision point on the triangle (barycentric coordinates) and answers the triangle normal on an inactive one, the given normal on an active one. | On an ACTIVE edge the cone rule still refuses a normal that leaves the cone of the two faces. |
| NVIDIA PhysX, `GuPCMContactSphereMesh.cpp` (public source) | Sphere ↔ mesh: a face contact at once, its edges and vertices cached; an edge or vertex contact delayed, then kept only on a feature not cached yet. The capsule path (`GuPCMContactCapsuleMesh.cpp`) has no such pass: it picks a normal per triangle from convex-edge flags. | A capsule goes through the filter here too. |
| Epic Games, Chaos `FMeshContactGenerator`, `FMeshContactGeneratorSettings`, `FContactTriangleCollector` (public API reference) | Collects the triangles a shape may overlap and their connectivity, then generates and processes the contacts: `bFixNormals` ("auto-correct normals"), `FaceNormalDotThreshold`, `EdgeNormalDotRejectTolerance` (an edge or vertex contact too far from a valid normal is rejected rather than corrected), `bUseTwoPassLoop`, `bSortByPhi`. The collector of a convex shape against a mesh prunes the edge contacts with the edges of the face contacts, the vertex contacts with the vertices of the face and edge contacts, then reduces the set "to a minimum manifold". | The cone rule rejects nothing: a refused normal becomes the face normal, its depth projected. A polyhedron's contacts with a surface are merged within 5° and reduced to 4 since 2026-12-19 (doc 34). |

### Tests (`src/Testing/test_MathSpace3DInternalEdge.cpp`, 18; `test_MathSpace3DTriangleMesh.cpp`, 30; `test_VertexFactoryGrid.cpp`; Release green)

`featureAt()` (a degenerate triangle too), `isSharedEdgeActive()`, `leansAlong()`; what an edge, an inactive edge, a
border, the face and a corner support; the manifold form and the hit form; the filter: drops the edge contact beside a
face contact, keeps a contact no face contact covers, keeps a supported edge contact once, only drops what
lies wholly on covered features, hands out in the order met and starts again empty, judges a triangle alone when full,
leaves one contact to a ball beside a grid point (the real sphere generator, six triangles), takes a lying capsule by
its face contacts (the real capsule generator). Against the code of before (the halfway point classified), 8 of the
mesh tests fail, among them `ABoxFaceOnAConvexRidgeKeepsItsNormal`.
`Filter` is instantiated in `test_TemplateInstantiation.cpp` (`< double, uint64_t >`, `< float, uint32_t, 1, 3 >`,
`< float, uint64_t >`).

**Mutation proof (2026-12-18, on a private copy of the tree: 22 regressions injected one at a time, the three suites
run — 78 tests; every one is caught, none survives).** The number is the count of failing tests.

| Injected regression | Fails | Caught by (among others) |
|---|---|---|
| The filter drops nothing | 5 | `TheFilterDropsTheEdgeContactBesideAFaceContact` |
| Only a kept contact covers its triangle | 1 | `TheFilterLeavesOneContactToABallBesideAGridPoint` |
| The shallowest contact is judged first | 2 | `TheFilterKeepsAContactNoFaceContactCovers` |
| Of two as deep, the last met is judged first | 3 | `TheFilterKeepsASupportedEdgeContactOnce` |
| A face contact covers nothing | 4 | `TheFilterOnlyDropsWhatLiesWhollyOnCoveredFeatures` |
| `flush()` does not empty the filter | 1 | `TheFilterHandsOutInTheOrderMetAndStartsAgainEmpty` |
| A full filter takes the contact as it is | 1 | `AFullFilterJudgesATriangleAlone` |
| A contact kept aside keeps the generator's normal | 2 | `TheFilterKeepsAContactNoFaceContactCovers` |
| One covered point is enough to drop | 1 | `TheFilterOnlyDropsWhatLiesWhollyOnCoveredFeatures` |
| The halfway point is judged, not the triangle's own | 10 | `ABoxFaceOnAConvexRidgeKeepsItsNormal` |
| No normal is ever supported | 16 | `ASphereOnAConvexRidgeKeepsItsNormal` |
| Every normal is supported | 22 | `AGhostNormalBeforeARidgeBecomesTheFaceNormal` |
| A replaced normal keeps the whole depth | 5 | `InternalEdgeNormalBecomesTheFaceNormal` |
| A neighbour names corner 0 as its apex | 8 | `TheDiagonalJoinsTheTwoTrianglesOfAQuad` |
| The neighbour slots are shifted by one edge | 7 | `NeighboursFollowTheHierarchyOrder` |
| The hierarchy order does not rename the neighbours | 3 | `NeighboursFollowTheHierarchyOrder` |
| An edge of three triangles stays active | 1 | `AnEdgeOfThreeTrianglesIsNeverActive` |
| An edge of three triangles is read as a border | 1 | `AnEdgeOfThreeTrianglesIsNeverActive` |
| The fan walk forgets its first vertex | 3 | `TheFanAroundAGridPointIsWhole` |
| A shared edge is described with its two points swapped | 9 | `ConvexEdgeActiveConcaveInactive` |
| The apex across the left side of a grid cell is one point off | 1 | `VertexFactoryGrid.TheApexAcrossAnEdgeIsTheFarCornerOfTheTriangleThatSharesIt` |
| The fan around a grid point forgets one diagonal | 2 | `VertexFactoryGrid.ASingleCellSharesItsDiagonalOnly` |

The tests that walk a whole surface are written as CENSUS helpers (a helper walks and returns counts — `edgeCensus()`,
`fanCensus()`, `sharedEdgeCensus()`, the grid's `apexCensus()` — and the body asserts on the counts): the static
analysis ledger says why (§ *How clang-tidy counts a GoogleTest assertion*). A census that counted wrong would hide a
regression: the table above is what proves each one bites.
