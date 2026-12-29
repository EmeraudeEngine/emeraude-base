# Base — Foundation Modules (`EmEn::Base`)


Context for developing the **emeraude-base** foundation library. This was the engine's
`src/Libs/` (`EmEn::Libs`), extracted into a standalone, independently-usable library.


## Where the content is (router)

> ⚠️ This file is a ROUTER since 2026-09-27: its sections were moved VERBATIM to
> `docs/subsystems/source-tree/`, one file per topic (a very large section is a folder, one file per
> sub-topic). **Read only the file(s) matching the task** — never the whole folder. A reference
> elsewhere to "`src/AGENTS.md` § <Section>" means the row of that title below.

| Section | File | Size |
|---|---|---|
| Module Overview | [`docs/subsystems/source-tree/01-module-overview.md`](../docs/subsystems/source-tree/01-module-overview.md) | 1 KB |
| Base-Specific Rules | [`docs/subsystems/source-tree/02-base-specific-rules.md`](../docs/subsystems/source-tree/02-base-specific-rules.md) | 11 KB |
| Development Commands | [`docs/subsystems/source-tree/03-development-commands.md`](../docs/subsystems/source-tree/03-development-commands.md) | 1 KB |
| Important Files | [`docs/subsystems/source-tree/04-important-files.md`](../docs/subsystems/source-tree/04-important-files.md) | 4 KB |
| Development Patterns | [`docs/subsystems/source-tree/05-development-patterns.md`](../docs/subsystems/source-tree/05-development-patterns.md) | 9 KB |
| Critical Attention Points | [`docs/subsystems/source-tree/06-critical-attention-points.md`](../docs/subsystems/source-tree/06-critical-attention-points.md) | 1 KB |
| Math/Space3D: Capsule Primitive | [`docs/subsystems/source-tree/07-math-space3d-capsule-primitive.md`](../docs/subsystems/source-tree/07-math-space3d-capsule-primitive.md) | 3 KB |
| PixelFactory: Thread Safety and Resize | [`docs/subsystems/source-tree/08-pixelfactory-thread-safety-and-resize.md`](../docs/subsystems/source-tree/08-pixelfactory-thread-safety-and-resize.md) | 1 KB |
| VertexFactory: Shape Vertex Computation (Adjacency Optimization) | [`docs/subsystems/source-tree/09-vertexfactory-shape-vertex-computation.md`](../docs/subsystems/source-tree/09-vertexfactory-shape-vertex-computation.md) | 2 KB |
| VertexFactory: Grid Terrain Queries (heights, the rendered triangles of a region, what surrounds one of them) | [`docs/subsystems/source-tree/10-vertexfactory-grid-terrain-queries.md`](../docs/subsystems/source-tree/10-vertexfactory-grid-terrain-queries.md) | 5 KB |
| Algorithms: DiamondSquare | [`docs/subsystems/source-tree/11-algorithms-diamondsquare.md`](../docs/subsystems/source-tree/11-algorithms-diamondsquare.md) | 5 KB |
| VertexFactory: Parametric Gem Generators | [`docs/subsystems/source-tree/12-vertexfactory-parametric-gem-generators.md`](../docs/subsystems/source-tree/12-vertexfactory-parametric-gem-generators.md) | 3 KB |
| Unified ByteStream I/O Architecture | [`docs/subsystems/source-tree/13-unified-bytestream-i-o-architecture.md`](../docs/subsystems/source-tree/13-unified-bytestream-i-o-architecture.md) | 2 KB |
| VertexFactory: Shape Splitting, Boundary Loops and Sealing | [`docs/subsystems/source-tree/14-vertexfactory-shape-splitting-boundary-loops-and-sealing.md`](../docs/subsystems/source-tree/14-vertexfactory-shape-splitting-boundary-loops-and-sealing.md) | 6 KB |
| Math: adaptive curve tessellation, arc-length subdivision, rotation minimizing frames, CurveShape (2026-09-29/30) | [`docs/subsystems/source-tree/16-math-curve-tessellation.md`](../docs/subsystems/source-tree/16-math-curve-tessellation.md) | 5 KB |
| Math/Space3D: OrientedBox and contact manifolds (physics overhaul P1) | [`docs/subsystems/source-tree/17-math-space3d-contacts.md`](../docs/subsystems/source-tree/17-math-space3d-contacts.md) | 4 KB |
| Math/Space3D: linear shape casts — ray, sphere, capsule vs box, triangle, sphere, capsule (physics overhaul P1) | [`docs/subsystems/source-tree/18-math-space3d-casts.md`](../docs/subsystems/source-tree/18-math-space3d-casts.md) | 3 KB |
| Math/Space3D: TriangleMesh — static collision meshes, SAH hierarchy, active edges, neighbours (physics overhaul P5) | [`docs/subsystems/source-tree/20-math-space3d-triangle-mesh.md`](../docs/subsystems/source-tree/20-math-space3d-triangle-mesh.md) | 3 KB |
| Math/Space3D: convex distance (GJK) and box casts (physics overhaul P5) | [`docs/subsystems/source-tree/21-math-space3d-convex-distance.md`](../docs/subsystems/source-tree/21-math-space3d-convex-distance.md) | 2 KB |
| Math: PiecewiseLinear — a curve given by points, clamped beyond its ends (the engine's wheeled vehicle) | [`docs/subsystems/source-tree/22-math-piecewise-linear.md`](../docs/subsystems/source-tree/22-math-piecewise-linear.md) | 1 KB |
| PortableRandom — seeded numbers the same on every platform (distributions, shuffle; Randomizer and the noises use it) | [`docs/subsystems/source-tree/23-portable-random.md`](../docs/subsystems/source-tree/23-portable-random.md) | 3 KB |
| Network::HTTPServer (the engine's MCP and resource-sharing servers) and the client's cleartext path to private addresses | [`docs/subsystems/source-tree/24-network-http-server.md`](../docs/subsystems/source-tree/24-network-http-server.md) | 4 KB |
| FlatHashMap — a hash map in one flat array, deterministic on every platform (the decimator's work mesh) | [`docs/subsystems/source-tree/25-flat-hash-map.md`](../docs/subsystems/source-tree/25-flat-hash-map.md) | 3 KB |
| Thread-safety annotations (D12): Base::Mutex / MutexLock, SharedMutex + read / write locks, ConditionVariable, the EMEN_GUARDED_BY / REQUIRES macros, the ThreadSanitizer build (EMERAUDE_ENABLE_TSAN) | [`docs/subsystems/source-tree/26-thread-safety-annotations.md`](../docs/subsystems/source-tree/26-thread-safety-annotations.md) | 5 KB |
| ExactKey — the exact identity of a cached object (the bytes of every input, compared exactly; the hash only places it) | [`docs/subsystems/source-tree/27-exact-key.md`](../docs/subsystems/source-tree/27-exact-key.md) | 3 KB |
| Math: halfToFloat() — an IEEE 754 binary16 decoded into a float, exact for the 65 536 patterns (the engine's read-backs of 16-bit float images) | [`docs/subsystems/source-tree/28-math-half-float.md`](../docs/subsystems/source-tree/28-math-half-float.md) | 2 KB |
| PixelFactory: FileFormatPFM — a float pixmap written value for value (.pfm; the engine's shadow-map dump), a writer only | [`docs/subsystems/source-tree/29-pixelfactory-pfm-writer.md`](../docs/subsystems/source-tree/29-pixelfactory-pfm-writer.md) | 2 KB |
| MonotonicArena — a memory arena that only grows: std::pmr::monotonic_buffer_resource where the system has it, the library's own block arena below macOS 14.0 (whose libc++ lacks std::pmr: the loader refuses the binary) | [`docs/subsystems/source-tree/30-monotonic-arena.md`](../docs/subsystems/source-tree/30-monotonic-arena.md) | 4 KB |
| Process — run a program to its end without a shell (posix_spawn / CreateProcessW), bounded by a timeout and a stop token, output captured and capped, always reaped; findExecutable() (the engine's MCP client install runs `claude mcp add`) | [`docs/subsystems/source-tree/31-process.md`](../docs/subsystems/source-tree/31-process.md) | 5 KB |
| Math: CorrectlyRounded — the float sine, cosine, tangent, atan2, acos, asin, atan, exp, exp2, log, log2, log10, pow and tanh correctly rounded (a port of CORE-MATH), the same bits on every OS; the Math::sine / cosine / tangent / arcTangent2 / arcCosine / arcSine / arcTangent / exponential / exponential2 / logarithm / logarithm2 / logarithm10 / power / hyperbolicTangent wrappers and the EMERAUDE_PORTABLE_FLOATING_POINT option that routes them (the engine's physics) | [`docs/subsystems/source-tree/32-math-correctly-rounded.md`](../docs/subsystems/source-tree/32-math-correctly-rounded.md) |
| Math/Space3D: internal edges — the normal a surface carries on an edge or a corner of a triangle (the cone rule, every shape) and the two-pass filter that judges a ROUND body's contacts with a surface together (2026-12-18) | [`docs/subsystems/source-tree/33-math-space3d-internal-edges.md`](../docs/subsystems/source-tree/33-math-space3d-internal-edges.md) | 6 KB |
| Math/Space3D: the merge of a body's manifolds with ONE surface — the manifolds within 5° become one, reduced to 4 points (Gregorius), the 64-bit ids a feature of the body alone keeps, the generators' classifiers, the projected-depth trap (2026-12-19) | [`docs/subsystems/source-tree/34-math-space3d-manifold-merge.md`](../docs/subsystems/source-tree/34-math-space3d-manifold-merge.md) | 8 KB |
| IO::FileLock — an exclusive, non-blocking file lock held as an object (flock / LockFileEx), dropped by the system when its process ends; lock a dedicated `.lock` file (the engine's journals, 2026-12-19) | [`docs/subsystems/source-tree/35-io-file-lock.md`](../docs/subsystems/source-tree/35-io-file-lock.md) | 3 KB |
| Orders the standard leaves open — ties of std::sort / nth_element / partial_sort / priority_queue and the walk of unordered containers: the rule (a total order ending on the index, sorted keys) and the sweep of the library, site by site (2026-12-20) | [`docs/subsystems/source-tree/36-orders-the-standard-leaves-open.md`](../docs/subsystems/source-tree/36-orders-the-standard-leaves-open.md) | 7 KB |
| IO cache directory — a schema stamp that clears a cache whose key scheme changed, a use stamp (the mtime), and the pruning of several directories by age and by ONE shared LRU budget, on a background thread with a stop token (2026-12-20) | [`docs/subsystems/source-tree/37-io-cache-directory.md`](../docs/subsystems/source-tree/37-io-cache-directory.md) | 4 KB |
| SourceIncludeResolver — one text from a source file (GLSL) and its includes: confined, guarded, bounded; `#line` numbers and the translation of the compiler's messages back to the file (2026-12-23) | [`docs/subsystems/source-tree/38-source-include-resolver.md`](../docs/subsystems/source-tree/38-source-include-resolver.md) | 3 KB |
| PixelFactory: the light of a black body (colour and luminance from 500 K) and `EmissionRamp`, the row of texels a fire's shader reads (black body or an artist's stops) (2026-12-25) | [`docs/subsystems/source-tree/39-pixelfactory-black-body-emission-ramp.md`](../docs/subsystems/source-tree/39-pixelfactory-black-body-emission-ramp.md) | 3 KB |
| Math: SIMD — eight floats read, repeated and compared at a time (SSE, NEON, and a plain version which is the reference of the tests) (2026-12-27) | [`docs/subsystems/source-tree/40-math-simd.md`](../docs/subsystems/source-tree/40-math-simd.md) | 3 KB |
| Algorithms: `KeyOrder` — ordering 64-bit keys at every frame, equal keys in the order they were added (2026-12-27) | [`docs/subsystems/source-tree/41-algorithms-key-order.md`](../docs/subsystems/source-tree/41-algorithms-key-order.md) | 2 KB |
| Algorithms: where the water of a relief goes — `ReliefView`, `DepressionFill` (priority-flood), `FlowAccumulation` (multiple flow, an exponent): the drained area of every cell of a grid of heights (2026-12-29) | [`docs/subsystems/source-tree/42-algorithms-relief-drainage.md`](../docs/subsystems/source-tree/42-algorithms-relief-drainage.md) | 6 KB |
| Math: rigid-body helpers — inertia tensors, parallel axis, skew matrix, world-space orientation integration (physics overhaul P1) | [`docs/subsystems/source-tree/19-math-rigid-body.md`](../docs/subsystems/source-tree/19-math-rigid-body.md) | 2 KB |
| Detailed Documentation | [`docs/subsystems/source-tree/15-detailed-documentation.md`](../docs/subsystems/source-tree/15-detailed-documentation.md) | 1 KB |
