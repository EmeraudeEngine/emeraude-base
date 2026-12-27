## Algorithms: KeyOrder — ordering 64-bit keys at every frame (2026-12-27)

`src/Algorithms/KeyOrder.hpp` (header-only, `EmEn::Base::Algorithms::KeyOrder`): the caller adds 64-bit keys, `sort()` gives them back ascending, each
with the rank it was added at. The objects stay where they are; the caller gathers them. First user: the engine's render lists (`Scenes::RenderBatch::List`,
engine scenes doc 15), a `std::multimap` before.

| Method | What it does |
|---|---|
| `add(key)` | keeps the key; its index is the number of keys added before it since `clear()` |
| `sort()` | the entries by ascending key, then by ascending index; valid until the next call that is not const |
| `clear()` | forgets the keys, keeps the memory: nothing is allocated any more once the largest list was seen |
| `keyOf(float)` (static) | the key that orders a number as its value does, 32 bits: the upper half is free for another criterion |

- **Equal keys keep the order they were added in**, on every compiler and OS: the answer is the one of `std::ranges::stable_sort`, whatever the method below.
- **Two methods, one result.** Up to `ComparisonLimit` (1024) keys, `std::ranges::sort` with the index as the second criterion. Past it, a radix sort from the
  least significant byte (Seward 1954; Knuth, volume 3, section 5.2.5), which skips the bytes that are the same in every key.
- **The measurement behind the limit** (i9-14900K, GCC 14, Release, a key of the opaque lists, microseconds to build and order one list):

| Keys | `std::multimap` | `std::sort` | `std::stable_sort` | radix |
|---|---|---|---|---|
| 1 000 | 45 | 8.6 | 9.8 | 8.3 |
| 10 000 | 928 | 403 | 364 | 91 |

- **`keyOf(float)`** (2026-12-27): `a < b` gives `keyOf(a) < keyOf(b)`, infinities and denormals included; −0 and +0 have one key; a NaN is outside of the
  numbers, on the side of its sign, so the order stays total. First user: the obstacles of the engine's continuous collision, ordered along X
  (engine physics doc 02, step 4b). ⚠️ `std::ranges::sort` on the numbers themselves has no order to follow once a NaN is among them.
- Fewer than 2^32 keys, one thread at a time.
- ⚠️ `sort()` returns a view in the object: `add()` or another `sort()` ends it.

Tests: `src/Testing/test_AlgorithmsKeyOrder.cpp` (7): no key, one key, both sides of the limit against `std::ranges::stable_sort`, equal keys, the extreme keys, keys added
after a sort, a smaller then a larger list in the same object, the key of a number against the comparison of the numbers.
