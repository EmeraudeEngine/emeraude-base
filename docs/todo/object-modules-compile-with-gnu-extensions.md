---
id: object-modules-compile-with-gnu-extensions
title: The base's object modules compile with -std=gnu++20, the rest of the base with -std=c++20
status: open
priority: unranked
scope: CMakeLists.txt
opened: 2026-12-19
tags: [cmake, build]
---

# The base's object modules compile with -std=gnu++20, the rest of the base with -std=c++20

## Why

The base compiles its sources through OBJECT libraries made by `emeraude_base_object_module()` (`CMakeLists.txt`,
the function above `emeraude_base_object_module(core …)`): `emeraude_base_core`, `_hash`, `_gametools`, `_time`,
`_debug`, `_compression`, `_io`, `_network`, `_pixel`, `_vertex`, `_wave`. They take the C++ standard from
`emeraude_base_flags` (`target_compile_features(… cxx_std_${EMERAUDE_CXX_VERSION})`) and set no
`CXX_EXTENSIONS`, so CMake's default (`ON`) applies and they compile with `-std=gnu++20`. The umbrella
`emeraude_base`, `EmeraudeBaseUnitTests` and `EmeraudeBaseBenchmarks` set `CXX_EXTENSIONS Off` and compile with
`-std=c++20`.

Found in `compile_commands.json` of a Linux arm64 Release build (GCC 14.2, base develop 140ef88, 2026-12-19): 63 TUs with
`-std=gnu++20` (every `src/**/*.cpp` of the library), 102 with `-std=c++20` (`src/Testing/`).

So the library is not built under the ISO dialect the project declares: a GNU extension used by mistake in a library
`.cpp` compiles on GCC / Clang and only fails on MSVC. The floating-point default does not differ between the two
modes in C++ (GCC's `-ffp-contract=fast` either way; the base sets `-ffp-contract=off` explicitly).

## What remains

- Set `CXX_EXTENSIONS Off` (and `C_EXTENSIONS Off`) on the object modules, e.g. in `emeraude_base_object_module()`, or
  once on `emeraude_base_flags` if every consumer accepts it (the engine already sets `CXX_EXTENSIONS Off` on its
  targets).
- Rebuild on Linux, macOS and Windows: every library TU must compile with `-std=c++20`; run the base suite.

## References

- Found by the Linux arm64 (Raspberry Pi 5) run of the base suite, 2026-12-19.
