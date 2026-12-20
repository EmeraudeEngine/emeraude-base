---
id: lightmap-uv-order-depends-on-the-standard-library
title: The lightmap UVs depend on the standard library's sort, and the base's other tie-dependent orders
status: open
priority: high
scope: src/VertexFactory/ShapeProcessor.hpp (generateLightmapUV), every std::sort / unordered iteration of src/ whose result depends on the order
opened: 2026-12-20
tags: [determinism, cross-platform, sort, vertex-factory]
---

# The lightmap UVs depend on the standard library's sort, and the base's other tie-dependent orders

## Why

`ShapeProcessor::generateLightmapUV()` (reached by `ShapeDecimator::decimate()` when a normal map is asked) sorts the
flattened triangles with `std::sort` on `a.height > b.height` before the shelf packing. The order of EQUAL elements is
left to the standard library: libstdc++ and MSVC's STL place them differently, so the packed UVs, and everything built
on them, differ per OS whatever the floating point. Measured 2026-12-20 (base 5313b59, PORTABLE On): the decimator's
`sphere48-normalmap` fingerprint is `adc1eeaf7761a280 nm 309dab5bb6746ed9` on Linux and `acc1eb9d8acf852f nm
c931022e27154289` with MSVC; 11 of its 594 triangles share a height. With `std::stable_sort` instead, both give
`542eada1dd431769 nm 2d68e5b7a00ba288`: the tie order is the whole difference (a probe on each OS, not kept).

Owner decision 2026-12-20 ("Ordre total par index"): keep `std::sort` with a TOTAL order (ties broken by the triangle's
original index: the same result as a stable sort, without the stable sort's temporary buffer), and sweep the base for the
other sorts and unordered iterations whose result depends on an order the standard leaves open. The engine has its own
item for its sweep (`results-that-depend-on-a-tie-order`).

## What remains

- `generateLightmapUV()`: the comparator breaks ties on the original index. The decimator's golden fingerprint moves
  once, to the same value on every OS (`542eada1dd431769 nm 2d68e5b7a00ba288` expected, the stable order).
- The sweep of `src/`: every `std::sort`, `std::nth_element`, `std::partial_sort` whose comparator is not a total order
  on the elements it can meet, and every walk of an `std::unordered_*` container whose order reaches an output (a file, a
  mesh, a hash, a log a test reads). Each one: total order, a sorted copy, or proven harmless (written in the topic doc).
- A unit test that pins the order where it matters (ties on purpose); `docs/caution-points.md` gets the trap (an
  unstable sort on a key with ties, a different result per standard library).
- The three OS give the same fingerprints under PORTABLE On (with item `portable-inverse-trigonometry` for the geodesic).

## References

- Source-tree doc 32 § What the base migration moved (the fingerprints); engine item `results-that-depend-on-a-tie-order`.
