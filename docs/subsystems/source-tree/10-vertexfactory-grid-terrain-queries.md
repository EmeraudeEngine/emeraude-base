## VertexFactory: Grid Terrain Queries

### Edge Clamping Behavior

`Grid::getHeightAt()` and `Grid::getNormalAt()` clamp out-of-bounds coordinates to the terrain edge instead of returning default values. This ensures smooth physics behavior at terrain boundaries.

**Why this matters:**
- Physics queries at scene boundaries (outside terrain grid) now return the nearest edge height/normal
- Prevents entities from falling through "phantom ground" at Y=0 outside terrain
- Ensures consistent terrain behavior for collision detection

**Code references:**
- `VertexFactory/Grid.hpp:getHeightAt()` - Clamps coordinates with epsilon margin before interpolation
- `VertexFactory/Grid.hpp:getNormalAt()` - Same clamping behavior for normal queries

**Implementation detail:**
```cpp
constexpr auto epsilon = static_cast<vertex_data_t>(0.0001);
const auto clampedX = std::clamp(positionX, -m_halfSquaredSize + epsilon, m_halfSquaredSize - epsilon);
const auto clampedY = std::clamp(positionY, -m_halfSquaredSize + epsilon, m_halfSquaredSize - epsilon);
```

### The rendered triangles of a region (`Grid::forEachTriangleInRegion()`, 2026-10-01)

What the physics collides with (engine physics overhaul P2): each cell overlapped by an XZ region gives two triangles,
split along its bottom-left → top-right diagonal — exactly `VertexGridResource`'s triangle strip (TL, BL, TR) + (BL, BR,
TR) — in `position()`'s frame (the world offset included), each wound with an UPWARD normal. The callback receives
(a, b, c, cellX, cellZ, half) and is taken by const reference (called once per triangle).
- ⚠️ Not the surface `getHeightAt()` answers: that one interpolates the cell bilinearly (a curved patch).
- ⚠️ `getHeightAt()` / `getNormalAt()` ignore `m_worldOffset` while `position()` adds it: equal for every grid
  with a zero offset (the grounds today), to reconcile before an offset grid is used for physics.
- A region outside the grid, inverted or non-finite visits nothing — no flat extension beyond the edge (unlike
  `getHeightAt()`'s clamp). Tests: `VertexFactoryGrid.Triangles*` (3).
- The corners come in that documented order, ALWAYS (2026-12-18): the triangle is upward by construction — the Y of
  (B − A) × (C − A) is the product of the cell's two sides, (BL.z − TL.z) × (TR.x − TL.x), whatever the heights — so
  the swap that "made it upward" was dead code and was removed. The two queries below number the edges and the corners
  from that order (test `TrianglesGiveTheirCornersInTheDocumentedOrder`, a relief of 30 for cells of 1).

### What surrounds a triangle of the grid (`triangleApexAcross()`, `triangleFanAround()`, 2026-12-18)

What the judgement of a contact normal on an edge or a corner reads (doc
[`33-math-space3d-internal-edges.md`](33-math-space3d-internal-edges.md); the engine's ground wraps them). The cell
(cellX, cellZ) has TL = point (cellX, cellZ), BL = (cellX, cellZ + 1), TR = (cellX + 1, cellZ), BR = (cellX + 1,
cellZ + 1); half 0 is (TL, BL, TR), half 1 is (BL, BR, TR); edges 0 / 1 / 2 start at A / B / C.
- `triangleApexAcross(cellX, cellZ, half, edge, apex)`: the far corner of the triangle sharing that edge, in
  `position()`'s frame. The diagonal (edge 1 of half 0, edge 2 of half 1) always has one; a cell side has one unless it
  is the grid's border (false). False too for a cell, a half or an edge out of range.
- `triangleFanAround(cellX, cellZ, half, corner, fan)`: every vertex an edge of the triangulation joins to that corner —
  SIX inside the grid (its two neighbours on each axis and the two ends of the diagonals through it, bottom-left and
  top-right), fewer on the border. The output is a `StaticVector` of capacity ≥ 6 (a `requires`).
- No activity flag is stored: whether an edge is active is computed from the two triangles when asked
  (`InternalEdge::isSharedEdgeActive()`), with the caller's threshold.
- Tests: `TheApexAcrossAnEdgeIsTheFarCornerOfTheTriangleThatSharesIt` (every edge of every triangle: the border
  ones refused, the others answered with the corner the neighbour really holds),
  `TheFanAroundACornerHoldsEveryPointAnEdgeJoinsToIt` (the exact number of corners with 2, 3, 4 and 6 joined
  points), `TriangleNeighbourQueriesRefuseWhatIsOutOfRange` — on a grid WITH relief — and
  `ASingleCellSharesItsDiagonalOnly` (a grid of one cell: one shared edge per triangle, fans of 2, 3, 3 and 3, 2, 3
  points).

### Fractal noise and edge falloff — an archipelago (2026-10-26)

`Grid::applyFractalNoise(FractalNoiseParams)` sums `octaves` of Perlin noise, each `lacunarity` times finer and `gain`
times weaker (fBm — F. K. Musgrave, "Texturing & Modeling: A Procedural Approach", 3rd ed., 2003, ch. 16), sampled at
each point's WORLD position (`wavelength` = the first octave's, in world units): a feature keeps its size whatever the
grid's size and division. Seeded (`seed` → `PerlinNoise(seed)`, the same relief on every platform); each octave reads
its own z slice (octave + 0.5), so the octaves are uncorrelated and the origin is not a zero of all of them. The sum
is divided by the octaves' total amplitude, then × `factor` + `offset` (a negative offset sinks it: only the highest
features emerge).
`Grid::applyEdgeFalloff(EdgeFalloffParams)` blends every height toward `edgeHeight` with smoothstep(`start`, 1, d), d
the "square bump" 1 − (1 − nx²)(1 − nz²) (A. Patel, Red Blob Games, "Making maps with noise functions" § Islands): 0 at
the centre, 1 on the WHOLE square border (a radial distance leaves the corners up) — the border is `edgeHeight`
exactly, the centre untouched.
Both refuse (false, heights untouched) a non-finite or out-of-range parameter and an empty grid, and leave the bounding
box tight (`updateBoundingBox()`). Tests: `VertexFactoryGrid.AFractalNoise*` (3), `*InvalidFractalNoise*`,
`*EdgeFalloff*` (2).
- ⚠️ **The normalised fBm is far from filling [-1, 1]**: Perlin noise rarely approaches its bounds and the octaves
  average out — WaterWorld's archipelago measured a maximum of about 0.39 × factor in the interior (factor 60 / offset
  −15 peaked at 8 m). Tune `factor` against the measured range, never against ±factor.
- ⚠️ `PerlinNoise::generate()` answers in **[0, 1]** (`(result + 1) / 2`), not [-1, 1]: `applyFractalNoise()` recentres
  it; the older `applyPerlinNoise()` does NOT (its doc said [-1, 1]) — a Perlin ground made with it never goes below
  0 × factor. Left as is: changing it would reshape every existing Perlin ground.
