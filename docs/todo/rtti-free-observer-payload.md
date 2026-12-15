---
id: rtti-free-observer-payload
title: RTTI-free foundation — replace the std::any Observer payload, arm ASIO_NO_TYPEID
status: blocked
priority: low
scope: src/Observer*, cmake/SetupASIO.cmake, compile policy (EMERAUDE_DISABLE_RTTI)
opened: 2026-09-08
blocked-by: [rtti-removal, actor-trait-queries-without-rtti]
tags: [architecture, cpp, rtti, cascade-wide]
---

# RTTI-free foundation — replace the std::any Observer payload, arm ASIO_NO_TYPEID

## Why

**Owner goal (2026-09-08):** build the whole cascade without RTTI, the way it already builds
without exceptions. The knob exists (`EMERAUDE_DISABLE_RTTI`, `CMakeLists.txt:53`, default
`Off` ⇒ `-frtti` / `/GR`) but flipping it does not compile the whole cascade yet.

History: emeraude-base was the first layer to fix, because its Observer contract carried a `std::any` payload (which
MSVC refuses under `/GR-`, STL1003) and asio used `typeid` without `ASIO_NO_TYPEID`. Both are fixed (below); the
decision and its traps live in `docs/error-handling.md` § The Observer payload is a `Base::Any`.

## What remains

⚠️ **Blocked, and the blockers are in other repositories:** engine `rtti-removal` and projet-alpha
`actor-trait-queries-without-rtti`. The remaining task below (the flip) waits on them. The payload part is done (see below).

**Owner decision (2026-10-07): option A.** Done the same day on Linux: `src/Any.hpp` (`Base::Any`, `typeHashOf< T >()`,
`anyCast< T >()`), `AnyValue.hpp` / `ObservableTrait` / `ObserverTrait` / `test_ObserverPattern.cpp` migrated, new
`test_Any.cpp`, `ASIO_NO_TYPEID` in `cmake/SetupASIO.cmake`; the engine (~38 files) and projet-alpha (11) migrated in
the same change (signatures only: every read already went through `anyValue< T >()`). Now
`ObservableTrait::notify()` and `ObserverTrait::onNotification()` (`src/ObserverTrait.hpp:140`) take a `const Any &`.
Doctrine and traps (cv/ref normalisation, compiler-family-local hash, collision risk): `docs/error-handling.md`
§ The Observer payload is a `Base::Any`.

Base alone without RTTI ACCEPTED on three OS (2026-10-07, base `92ab1fd`): Linux `-fno-rtti` + `ASIO_NO_TYPEID`, macOS
142/142 steps, Windows MSVC `/GR-` 145/145 steps with no STL1003 and nothing from `Any.hpp` under `/W4 /WX` — ctest
2435 run / 2432 passed / 3 skipped on each.
- [ ] Flip the default of `EMERAUDE_DISABLE_RTTI` to `On` **only after** the engine and projet-alpha items are closed
      (`rtti-removal` in emeraude-engine, `actor-trait-queries-without-rtti` in projet-alpha); document the flip in
      `docs/integration.md` and `docs/error-handling.md`.
- Done 2026-11-06: `docs/error-handling.md` § RTTI (the forbidden constructs and what replaces each) and the option-B
  sentence moved to § The Observer payload. What remains is ONLY the flip above.

## ⚠️ Before the flip: the consumers that compile with the base's options (2026-12-15)

A consumer that passes `${EMERAUDE_COMPILE_OPTIONS}` to its OWN targets gets `-fno-rtti` / `/GR-` with the flip, and
every `dynamic_cast` / `typeid` of its own code stops compiling (MSVC: C4541 under `/WX`). A downstream application
does exactly that (two `dynamic_pointer_cast` in its own code, found 2026-12-15); its adaptation is prepared on a
branch of its own. Flip the default only once each such consumer is ready, or has pinned
`EMERAUDE_DISABLE_RTTI=Off` on purpose; say so in `docs/integration.md` with the flip.

## References

- Engine item: `emeraude-engine/docs/todo/rtti-removal.md` (consumer of this payload type).
- projet-alpha item: `projet-alpha/docs/todo/actor-trait-queries-without-rtti.md`.
- asio typeid guards: `dependencies/asio/asio/include/asio/executor.hpp:298`,
  `asio/detail/handler_work.hpp:213`.
- EnTT `type_hash` (MIT) — https://github.com/skypjack/entt — reference for the compile-time
  type-name hash; cite it at the point of use if the technique is reproduced.
