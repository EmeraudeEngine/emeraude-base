## Critical Attention Points

- **MDx is read-only by design** — do not add a write path; document the boundary instead.
- **StreamIO needs an explicit `FileFormatType`** — a memory buffer has no extension; never try to
  content-sniff text formats (OBJ/ASCII-STL have no reliable magic).
- **Untrusted counts**: any new parser MUST validate header-derived counts against the actual
  stream size before allocating (the Tier-1 vuln above). Add a fuzz target under `src/Fuzzing/`.
- **Never change `ShapeVertex` or `ShapeTriangle` without bumping `FileFormatNative`'s version.**
  The payload is a raw blob of `sizeof(...)`; the count validation can PASS on a wrong stride, so
  the corruption is silent. Version 2 (2026-08-28) is the tangent-handedness layout (84 bytes); there
  is deliberately no version-1 read path — the format had no users yet (owner decision), and a loud
  refusal beats a plausible misparse. **Version 3 (2026-10-03)** appends the secondary texture
  coordinates LAST (92 bytes, `Vector< 2 >`): a version-2 record is then the exact prefix of a
  version-3 one, so version 2 is still read (the secondary set at (0, 0)). **Version 4 (2026-11-26)** takes the
  skinning out of the vertex (92 → 60 bytes) and the color and edge indexes out of the triangle (64 → 40), into
  optional tables after the colors (02-architecture § FileFormatNative); versions 2 and 3 are read through their former
  records, kept in the reader (`LegacyVertex`, `LegacyTriangle`), so the prefix trick no longer constrains
  `ShapeVertex`. `FileFormatNative`'s `static_assert`s pin both the legacy prefix and the version-4 record sizes, the
  tests `VertexFactoryShapeVertex.sizeIsPinnedBecauseTheNativeFormatIsARawBlob` (60) and
  `VertexFactoryNative.triangleRecordSizeIsPinned` (40).
- **The secondary texture coordinates** (`ShapeVertex::secondaryTextureCoordinates()`, glTF's
  `TEXCOORD_1`, owner 2026-10-03: a field, not a side array — **confirmed 2026-11-26** when the skinning and the
  triangles' color and edge indexes became tables of the Shape: the second set stays in the vertex). Every vertex pays 8 bytes; every
  algorithm that copies a vertex carries them. `flipTextureV()` negates both sets (a file format's V
  convention applies to every set). `ShapeProcessor::deduplicateVertices()` keys on them: without
  that, it merged vertices differing only in their second unwrap (test
  `deduplicatingVerticesKeepsDistinctSecondaryTextureCoordinates`: 615 merged on a 16 × 8 sphere).
  `Shape::create(Indexed)VertexBuffer()` write them after the primary set when asked (the engine's
  vertex format order). `Shape::addVertex()` (manual building) does not take them: (0, 0).
- **`setTangent(Vector<4>)`'s W is the handedness, not a homogeneous coordinate.** Dropping it
  compiles, renders, and is wrong only on mirrored UVs — the worst kind of silent defect.
  ⚠️⚠️ The reverse is as silent: a matrix × `Vector<4>(t, 0)` product IS a `Vector<4>`, so it picks this
  overload and writes a handedness of **0** → `biNormal()` is the zero vector and the normal map falls flat
  onto the tangent axis. `Shape::transform()` did exactly that from 2026-08-28 (base `f2d4ba7`) to 2026-10-06:
  every TRANSFORMED shape lost its bitangent — the geodesic sphere (its generator ends on
  `transform(scaling(radius))`) rendered black under any normal-mapped material, 8.8 / 255 against 183 for the
  UV sphere. Pass a `Vector<3>{…}` built from the product. `transform()` also flips the handedness under a
  mirror (negative determinant): `cross(M·N, M·T) = det(M)·M·(N×T)` for an orthogonal M. Pinned by
  `VertexFactoryShapeGenerator.transformKeepsTheTangentHandedness` and
  `geodesicSphereKeepsItsBitangentUnderEngineOptions`.
- **`Shape::transform()` carries normals by the COFACTOR matrix of the 3×3 part** (`det(A)·A⁻ᵀ`, sign of
  `det(A)` put back), never by `A` itself: a normal is a covector, and `A` leans it toward a stretched axis
  (448 of 561 normals wrong on a sphere scaled (2, 1, 1) until 2026-10-06). The cofactor stays defined for a
  singular `A` (a flattened shape gets its plane's normal). The tangent goes through `A`, then Gram-Schmidt
  against the new normal. Pinned by `VertexFactoryShapeGenerator.transformCarriesNormalsByTheInverseTranspose`.
- **A vertex rebuilt with `saveVertex()` starts at handedness +1**: a processor that copies a source vertex must
  copy `tangentHandedness()` with the tangent (`ShapeDecimator`, `ShapeSplitter` — the interpolated cut vertex
  takes the nearer endpoint's, like the influences — fixed 2026-10-06, tests
  `VertexFactoryShapeDecimator.decimatedVerticesKeepTheTangentHandedness`,
  `VertexFactoryShapeSplitter.partsKeepTheTangentHandedness`). `ShapeProcessor`'s UV unwraps
  (`generateLightmapUV()`, `generateUVUnwrap()`) do NOT copy it on purpose: they rewrite the UVs and recompute
  the tangent frame — see the open item `computed-tangent-space-never-derives-the-handedness`.
- **`Math::Vector::tangent()` reads only the V component of the UV deltas**, and the computed path never sets a
  handedness, so `det[T B N] = +1` structurally: swapping U and V ROTATES the (T, B) pair a quarter turn about N,
  it does not reflect it, and reversing U is invisible to it.
- **The geodesic sphere is NON-indexed** (one vertex triple per triangle): that is what lets its seam fix lift a
  U past 1.0 on one side of the +Z seam only. A change that welds its vertices breaks the seam.
- **`sin(π)` and `cos(π/2)` are not 0 in float** (-8.74e-8 and -4.37e-8). A generator that computes
  its pole or equator ring by trigonometry puts the pole vertices on a ~1e-7 ring: a hole invisible in
  a render and to any exact-position weld. Set the extreme rings exactly (`generateSphere` -Y pole,
  `generateHemisphere` pole and equator, `generateCapsule` both poles, fixed 2026-09-28). Pinned by
  `VertexFactoryShapeGenerator.polesLieExactlyOnTheAxis`.
- **`Shape::memoryOccupied()` / `Grid::memoryOccupied()` count CAPACITIES, and `clear()` keeps them.**
  `clear()` empties the vectors and hash maps without giving their memory back: freeing a shape's
  memory takes a swap with empty containers (the engine's CPU-copy release, phase 1). Their bytes
  are an estimate for the hash indexes (one pointer per bucket, one node per element; libc++ and
  libstdc++ size them differently: macOS counted citadel's geometry 48 MiB lower while the indexes
  were kept, and exactly the same 998 MiB once they are released). Pinned by
  `VertexFactoryGrid.MemoryOccupiedCountsTheHeights` and
  `VertexFactoryShapeGenerator.memoryOccupiedCountsTheStorages`.
- **The construction-time indexes are released once the shape is final:
  `Shape::releaseConstructionIndexes()`** (the engine calls it after a geometry's GPU upload,
  2026-10-03). `m_unpairedEdges`, `m_vertexIndex` and `m_vertexColorIndex` only serve
  `addVertex()` / `addVertexColor()` / `addTriangle()` (its `addEdge()`) and `rebuildEdges()`, yet
  they lived as long as the shape: in the engine's citadel the unpaired-edge index alone weighed
  360 MiB of the 1359 MiB of its 339 geometries. Any of those calls after the release first
  rebuilds all three from the stored data (`restoreConstructionIndexes()`: edges replayed in
  insertion order, so each slot keeps its first half-edge and its paired flag). ⚠️ The rebuilt
  vertex index holds EVERY stored vertex, those `saveVertex()` stored without merging included, and
  uses the merge tolerance current at the rebuild: a later `addVertex()` may merge with a vertex the
  never-released shape would not have. `clear()` / `resizeData()` reset the state. Pinned by
  `VertexFactoryShapeBuilder.releasingTheConstructionIndexesFreesTheirMemory` and
  `.anEditAfterTheReleaseRebuildsTheConstructionIndexes` (fails with the rebuild disabled: 28
  vertices instead of 26).
- **`Shape::readIndexedVertexBuffer()` / `readVertexBuffer()` are the inverses of `createIndexedVertexBuffer()` /
  `createVertexBuffer()`** (2026-10-04, the engine's GPU readback of a released geometry). The contract is the
  BUFFER: read back then written again with the same formats, it is byte-identical (pinned for every format
  combination by `VertexFactoryShapeGenerator.readIndexedVertexBufferRoundTripsEveryFormat`, and checked at runtime
  on citadel's trees, up to 9.2 M floats). The shape is what the buffer holds, NOT the shape that wrote it: one colour
  per vertex (the buffer keeps the first triangle's), no attribute the formats left out (a `TangentNormal` buffer has
  no handedness, an `Average` skinning no weight, a UV buffer no W), no edge (`rebuildEdges()` on demand). The
  bitangent handedness comes back from the sign of the stored bitangent — except on a degenerate frame (a pole,
  `cross(normal, tangent)` = 0), where there is no sign to read. Inconsistent sizes (a partial vertex, an index count
  not a multiple of 3, an index or a group out of range) are refused and leave the shape empty.
- **An OBJ vertex is the whole `(v, vt, vn)` triple** (2026-10-05). `FileFormatOBJ` used to key its vertices by
  the most numerous attribute alone and to append a vertex only when the POSITION differed, so a face sharing a
  position with another normal or texture coordinates inherited the first face's. On projet-alpha's
  basic-scenery temple (`Structures/Temple.obj`: 4706 v, 2983 vt, 667 vn, keyed by position) that gave 381
  triangles a ZERO normal — the file's single `vn 0 0 0`, used only by 228 zero-area triangles — rendered as large
  pure-black triangles, 4880 corners a foreign normal and 3976 a foreign UV. Tests
  `VertexFactoryOBJ.sharedPositionKeeps*` (the three face formats) and `repeatedTripleSharesOneVertex` (sharing
  is kept). Measured: the temple's black pixels 16.7 % → 7.0 % of its box (the rest is the night through the
  arches). Every OBJ of the data stores with hard edges or seams now loads its own normals and UVs: a look change
  for the better, and slightly more vertices (the seams are duplicated, as the GPU needs them).
- **An unused influence slot is `-1` in the Shape's skinning table (in a `ShapeVertex` until 2026-11-26), and matrix 0 in a vertex buffer** (2026-11-16, owner
  decision). `Shape::writeInfluenceToVertexBuffer()` writes `max(influence, 0)`. A vertex buffer is read by shaders,
  which index the skinning matrices with EVERY slot, used or not: the `-1` it used to write made a consumer read
  before its matrices — a storage buffer read out of bounds, reported on a hardware device by the GPU-assisted
  validation, and invisible in the picture because the slot's weight is zero. That zero weight is what keeps matrix 0
  out of the blend: whoever fills the vertices leaves a zero weight on an unused slot. The `-1` stays the convention
  of the CPU side (the shape is not modified); `readVertexBuffer()` gives back 0 for such a slot, the same skinning.
  ⚠️ The unweighted layouts (`SkeletalAnimationType::Average3` / `Average4`) have no weight to neutralize an unused
  slot: they expect every slot in use. Test `VertexFactoryShape.anUnusedInfluenceSlotIsWrittenAsMatrixZero` (the four
  layouts, indexed or not; it read `-1` before the fix).

### Orders the standard leaves open (2026-12-20)

`std::sort` leaves equal elements, and a hash table's walk its elements, in an order of the STANDARD LIBRARY's choosing:
the lightmap UVs of `ShapeProcessor::generateLightmapUV()` differed between libstdc++ and MSVC's STL (11 of the 594
triangles of the decimator's `sphere48-normalmap` share a height). Every sort of the module now ends on a unique key (the
index) and every walk that reaches the mesh goes through a sorted copy: the table of sites is
`docs/subsystems/source-tree/36-orders-the-standard-leaves-open.md`. The decimator's golden `sphere48-normalmap` moved
once, to `542eada1dd431769 nm 2d68e5b7a00ba288` (the stable order), the same with every standard library. Two of the
module's decisions:
- **MD5 skinning weights (owner decision, 2026-12-20)**: a vertex with more than four weights keeps the four strongest
  (`FileFormatMDx`, `std::partial_sort` by bias); of two weights as strong, the LOWER joint index wins. Hand-authored
  MD5 meshes do carry equal biases, and the tie decided which joints survived per OS. Set aside: the weight's position in
  the file (as deterministic; the two differ only on equal biases).
- **The decimator's collapse queue**: `CollapseCandidate` was ordered by cost, then by a 64-bit hash of the edge and its
  generations, and the note on it left two candidates with one hash (a collision) to the library's heap. It now ends on
  the hashed fields themselves (v0, v1, generations): the order is total; two candidates equal on all of them carry the
  same collapse.

### A reference into the vertices across `saveVertex()` (2026-12-20)

`saveVertex()` may reallocate the vertex vector: copy what you read from a vertex before it (a use-after-free in
`generateLightmapUV()` and `duplicateSharedVertices()`, fixed): `docs/caution-points.md` § *a reference into a Shape's
vertices dies at the next `saveVertex()`*.
