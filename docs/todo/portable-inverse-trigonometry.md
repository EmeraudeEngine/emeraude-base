---
id: portable-inverse-trigonometry
title: Correctly rounded acos, asin and atan behind the portable option, and the base's 18 calls migrated
status: open
priority: high
scope: src/Math/CorrectlyRounded.hpp, src/Math/Base.hpp (the wrappers), the 18 call sites (Math, VertexFactory)
opened: 2026-12-20
tags: [portable-floating-point, determinism, trigonometry, core-math]
---

# Correctly rounded acos, asin and atan behind the portable option, and the base's 18 calls migrated

## Why

With `EMERAUDE_PORTABLE_FLOATING_POINT` On, sine, cosine, tangent and arcTangent2 give a float the same bits on the
three OS (source-tree doc 32). `std::acos` / `asin` / `atan` are still direct: glibc 2.41's float versions are correctly
rounded, MSVC's are not. Measured on Windows (MSVC 19.44, 2026-12-20, base 5313b59): the decimator's geodesic golden
fingerprint is `2e2367ba9aa52a4f` there against `343770a0a439337b` on Linux x86-64 and arm64. A throwaway probe that
routed the `std::acos` calls of `Math/Vector.hpp` and `VertexFactory/` through a correctly rounded value (taken in double,
then rounded) gave Linux's value to the bit: the geodesic's UV (`ShapeGenerator::subdivide()`, `V = acos(Y) / π`) is the
site. Other float sites feed the physics and the animation: `Vector::angle()`, the cone test, `Quaternion` slerp and
`eulerAngles()`.

Owner decision 2026-12-20 ("Trigo inverse d'abord"): the inverse trigonometric functions now, as one lot; the
exponentials, logarithms and powers are item `portable-exp-log-pow`. Neither UE5 (Chaos) nor Unity guarantees the same
bits across platforms for these functions: this keeps the engine above them on determinism.

## What remains

- Port CORE-MATH's `acosf.c`, `asinf.c`, `atanf.c` (https://core-math.gitlabpages.inria.fr/, MIT) into
  `CorrectlyRounded.hpp`, with the same port rules as the four already there (doc 32 § The port: every floating-point
  expression kept in order and grouping, `std::bit_cast`, no `errno`, the NaN chosen explicitly). Cite the commit and the
  authors at the point of use.
- Wrappers `Math::arcCosine()`, `arcSine()`, `arcTangent()` in `Math/Base.hpp`, dispatching like the others: a `float`
  goes to `CorrectlyRounded` when the option is On, everything else to `std::`.
- The proof, as for the first four: golden values on the hard cases, and an exhaustive comparison of the port against
  the original C over every float of each function's domain (0 mismatch), with GCC and clang, contraction off.
- Migrate the 18 direct calls of `src/` (Astronomy, Base `Pi`, Quaternion, SolarSystem, Vector, ShapeGenerator,
  ShapeProcessor, TextureCoordinates, TreeParametricGrower; the tests keep theirs). A `double` site stays on `std::` by
  the wrappers' rule. Extend projet-alpha's gate step `portable-math` (`tools/gate/gate.py`, its allow-list) to refuse a
  new direct call of these three.
- The fingerprints under On equal on the three OS (the geodesic with them); the physics bench and the city's reference
  replay identical on the three OS; doc 32 updated; a rundb run.

## References

- Source-tree doc 32 (`32-math-correctly-rounded.md`); run `2026-12-19-rpi5-portable-trig-migration`.
- Item `portable-exp-log-pow` (the rest of the family).
