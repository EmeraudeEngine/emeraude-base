## Orders the standard leaves open — the sweep of the library (2026-12-20)

The standard fixes WHAT `std::sort`, `std::nth_element`, `std::partial_sort`, `std::priority_queue` and the walk of an
`std::unordered_*` container produce, never the order of the elements they consider equal (or of a hash table's
buckets): that order belongs to the standard library. libstdc++, libc++ and MSVC's STL differ, so a result built on such
an order differs per OS whatever the floating point. Found on the decimator's `sphere48-normalmap` golden (11 of its 594
triangles share a height: `adc1eeaf7761a280` on Linux, `acc1eb9d8acf852f` with MSVC, `542eada1dd431769` for both once the
ties are broken).

**The rule (owner decision 2026-12-20, "Ordre total par index").** A sort whose result reaches an output uses a TOTAL
order: the key, then the element's original index (or another field that is unique), which gives the result of a stable
sort without its temporary buffer. A walk of an unordered container whose order reaches an output goes through a sorted
copy of the keys, or the container becomes an ordered one. Anything else is written below with the reason it is
harmless. Floats are compared with `>` / `<` in both directions, never `!=` (the cascade's warnings).

### The sweep of `src/` (base 5de98f9)

Fixed:

| Site | Order that leaked | Fix |
|---|---|---|
| `ShapeProcessor::generateLightmapUV()`, the triangles by decreasing height | equal heights: the shelf packing, so every lightmap UV | ties on the triangle index |
| `ShapeProcessor::generateUVUnwrap()`, the chart rectangles by decreasing height | equal heights: the chart packing | ties on the chart index |
| `ShapeProcessor` triangulation, the holes by decreasing maximum X (Eberly § 5) | two holes as far right: the order of the bridges | ties on the ring index |
| `ShapeProcessor` boundary loops: the walk of the edge table, then of the adjacency | the order of each adjacency list, the first loop, each loop's start | boundary edges sorted by key; starts in increasing vertex order |
| `ShapeSplitter` boundary loops, the walk of the adjacency | same | starts in increasing vertex order |
| `ShapeProcessor` UV unwrap, the farthest vertex pair of a chart (the LSCM pins) | equal distances (a symmetric chart) and a strict `>`: the first pair walked | candidates as a sorted vector |
| `TreeSkinner`, a branch's segments by arc length | equal lengths: the chain of the tube | ties on the segment index |
| `Silhouette`, the sides by welded edge | a shared edge is emitted from the FIRST side of its group facing the viewer | total order on the five fields |
| `TriangleMesh` hierarchy, the median fallback of the surface area heuristic (`std::nth_element`) | equal centroids, AND the order inside each half (left open even with a total comparator); the mesh keeps its triangles in leaf order | `std::sort` of the range on (centroid, triangle index). Reached only when no bin boundary has a finite cost (an overflowing extent): no test of the suite reaches it (probe, 2026-12-20) |
| `ShapeDecimator::CollapseCandidate` (the collapse queue) | cost, then a 64-bit hash: two candidates with one hash (a collision) were the only order left to the library | then (v0, v1, generations): the collision case the earlier note left to the library is closed |
| `FileFormatMDx`, a vertex's weights by bias, the four strongest kept (`std::partial_sort`) | equal biases: which joints survive | ties on the joint index, ascending (owner decision, `vertexfactory/07`) |
| `FileFormatMIDI`, the tempo and control events by tick | same tick: the final tempo, the controller value | file order (a parse sequence number) (owner decision, `wavefactory/07`) |
| `FileFormatMIDI`, the rendering timeline by tick | same tick: a retrigger, a controller and its note | explicit priority; the controls in file order, the notes by channel, note, position (owner decision, amended 2026-12-30, `wavefactory/07`) |
| `FileFormatMIDI`, the notes still active at the end of a track (a hash map walked) | their order in the note list, kept by the stable sort after it | an ordered map (`std::map`): closed by channel, then note |
| `HTTPRequest::toString()` / `HTTPResponse::toString()`, the fields (a hash map walked) | the bytes on the wire | sorted by lowercase name (owner decision, `source-tree/24`) |

Proven harmless:

| Site | Why |
|---|---|
| `ShapeSplitter`, a component's triangle indices (`std::ranges::sort`) | plain distinct integers: a total order |
| `ShapeDecimator`, the surviving triangles (`std::ranges::stable_sort`) | stable |
| `FileFormatMIDI`, the notes by start (`std::stable_sort`) | stable, over an input that is now deterministic |
| `Contacts/HalfSpace`, `ManifoldMerge`, `TriangleMesh` vertex weld and edge sorts | already total (index or triangle as the last key), each one commented |
| `XRayAnalyzer`, a pixel's depths; `Contacts/CapsuleBox`, the break parameters | plain float sorts: two equal floats are the same value (±0 aside, and what follows only counts `d <= z` or evaluates at the break, the same for both) |
| `TreeSkinner`, the walk of the crowding counts | a maximum: order-free (commented) |
| `ShapeProcessor`, the walk of the smoothing groups | each vertex belongs to one group, each group writes only its own vertices |
| `ShapeProcessor`, the walk of the triangle adjacency (chart segmentation) | the charts are seeded in increasing triangle order and a chart is a connected component: the neighbour order changes only the flood's path; a chart lists its triangles in increasing order |
| Every other `std::unordered_*` of the library (Shape's three indexes, TreeColonizationGrower's cells, ShapeSplitter's ten caches, Silhouette, FileFormatOBJ, ShapeProcessor's other maps, Skeleton's names) | lookups only, never walked |
| `FlatHashMap` / `FlatHashSet` | `PortableHash` by default: its walk is the same on every platform (`source-tree/25`) |
| `SourceCodeParser`, its `std::multimap` | equal keys keep their insertion order (guaranteed by the standard) |

### When you write a new one

- A comparator on a key that can tie ends on a unique field (the index). Ask yourself the question for floats too: equal
  heights, lengths and depths are common on generated or symmetric meshes.
- `std::nth_element` and `std::partial_sort` leave the rest of the range in an unspecified order even with a total
  comparator: if that order is used afterwards, sort.
- A walk of an `std::unordered_*` whose order reaches a mesh, a file, a hash, a log or the wire: walk a sorted copy, or
  use `FlatHashMap` (portable order) or an ordered container.
- The unit tests `VertexFactoryShapeProcessor.lightmapPackingBreaksHeightTiesOnTheTriangleIndex` /
  `uvUnwrapPackingBreaksHeightTiesOnTheChartIndex` (64 congruent triangles: above the 16 elements under which libstdc++
  falls back on an insertion sort, which keeps ties in order and hides the defect) failed before the fix on libstdc++
  (`triangle 1 packed before triangle 0`) and pass after; `NetworkHTTPRequest/Response.fieldsAreSerializedSortedByLowercaseName`
  pin the HTTP bytes.

The engine has its own sweep (its item `results-that-depend-on-a-tie-order`).
