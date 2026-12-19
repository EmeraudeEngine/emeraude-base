# Integration Guide

How to consume **emeraude-base** in your own CMake project.

## 1. External dependencies

emeraude-base relies on prebuilt static libraries produced by
[`ext-deps-generator`](https://github.com/EmeraudeEngine/ext-deps-generator), one tree per
build configuration:

```
<ext-deps-generator>/output/linux.x86_64-Release/{include,lib}
<ext-deps-generator>/output/mac.arm64-Release/{include,lib}
<ext-deps-generator>/output/windows.x86_64-Release-MD/{include,lib}
```

Make that output visible to emeraude-base under `dependencies/<config>` (a symlink is the
usual approach). emeraude-base resolves it automatically and exposes:

| Variable | Meaning |
|----------|---------|
| `EMERAUDE_EXT_LIBS_PATH` | Root of the resolved output for the current config. |
| `EMERAUDE_EXT_LIBS_INCLUDE_DIR` | `…/include` |
| `EMERAUDE_EXT_LIBS_LIB_DIR` | `…/lib` |

emeraude-base is the **single source of truth** for this path — your project reads these
variables, it never recomputes them.

The `<config>` architecture comes from `APP_ARCH`. If not passed on the command line, it is
derived from the target: on Linux from `CMAKE_SYSTEM_PROCESSOR` (`x86_64` → `x86_64`, `aarch64` → `arm64`), with MSVC
from `CMAKE_CXX_COMPILER_ARCHITECTURE_ID` (`x64` → `x86_64`, `ARM64` → `arm64`, which follows a Visual Studio `-A`
platform); on macOS it follows `CMAKE_OSX_ARCHITECTURES` when set, otherwise the host architecture
(`CMAKE_SYSTEM_PROCESSOR`) — so a native build on Apple Silicon or Linux arm64 picks the `arm64` archive
automatically. Any other architecture, or an `APP_ARCH` other than `x86_64` / `arm64`, stops the configure: those
are the only two the archives are published for. (Until 2026-12-19 Linux and Windows assumed `x86_64`: a Linux arm64
configure downloaded the x86_64 archive.) A mismatch here is silent at compile time
and only surfaces at link time (`ld: ignoring file … found architecture 'x86_64', required
architecture 'arm64'` followed by a wall of undefined symbols).

### Linux glibc tag & download fallback

On Linux the resolved folder/archive also carries a glibc floor tag (e.g.
`linux.x86_64-Release-glibc2.41`): the ext-deps archives are ABI-tagged by the glibc they
were built against. emeraude-base detects the host glibc (`getconf GNU_LIBC_VERSION`) and
first tries the archive for that exact tag; when none is published it falls back to the
**floor tag** (`EMERAUDE_EXT_LIBS_LINUX_LIBC_FALLBACK_TAG`, default `glibc2.35`) and repoints
`EMERAUDE_EXT_LIBS_*` at whichever archive actually resolved. This is safe because a static
lib linked against an older glibc runs on any newer host (symbol versioning is
forward-compatible). When the host glibc cannot be detected at all, the floor tag is
targeted directly. A missing GitHub asset (HTTP 404) is caught by validating the downloaded
payload's ZIP magic, not merely the transport status — so a stale/absent exact-tag asset
falls through to the floor instead of being extracted as garbage.

⚠️ A release that lacks the floor archive breaks every host whose glibc is not exactly the published tag. **v019**
(2026-10-20, bc7enc_rdo with rgbcx — BC4 / BC5) ships `glibc2.35` (the floor), `glibc2.41` and `glibc2.43`, Release and
Debug, with macOS arm64 / x86_64 and Windows MD / MT.

### The version stamp (2026-10-20)

The extracted folder's name carries no release (`dependencies/linux.x86_64-Release-glibc2.41`), so after an extraction
`InstallDependencies.cmake` writes `dependencies/<folder>.version` (the `EXTERNAL_DEPENDENCIES_VERSION` it came from).
At configure time a folder whose stamp is missing or names another release is fetched again: the cached
`<folder>.<version>.zip` when present, else a download; the old folder is removed and the archive re-extracted.
Before the stamp, an extraction from an older release was kept forever after a version bump — a peer configuring the
v018 → v019 bump would have linked the engine against v018 and failed on the `rgbcx::` symbols v019 added. A local
symlink to an ext-deps-generator output (`dependencies/<folder>` → `output/<folder>`) is never stamped nor fetched.
Proven with `cmake -P` on a scratch tree: an unstamped folder → the v019 archive downloaded and extracted (stamp v019,
16 `rgbcx::` symbols); a second run → no download; a stamp set to `v018` → the cached v019 zip re-extracted. The same
three runs on Windows (CMake 4.4, `windows.x86_64-Release-MD`: the downloaded zip's sha256 equal to the published asset),
and on macOS a real v018 extraction (`macos.x86_64-Release-sdk12.0`) fetched v019 by itself at configure time. The same
three runs on Windows (CMake 4.4, `windows.x86_64-Release-MD`: the downloaded zip's sha256 equal to the published asset),
and on macOS a real v018 extraction (`macos.x86_64-Release-sdk12.0`) fetched v019 by itself at configure time.

## 2. Add it to your build

```cmake
add_subdirectory(path/to/emeraude-base)
```

Options:

| Option | Default | Effect |
|--------|---------|--------|
| `EMERAUDE_BASE_LIBRARY_TYPE` | `STATIC` | Umbrella library type (`STATIC` or `SHARED`). |
| `EMERAUDE_CXX_VERSION` | `20` | C++ standard (floor 20), in its ISO dialect on every base target (`CXX_EXTENSIONS Off`: `-std=c++20`, never `-std=gnu++20`). |
| `EMERAUDE_C_VERSION` | `17` | C standard (floor 17), ISO dialect too (`C_EXTENSIONS Off`). |
| `EMERAUDE_DISABLE_EXCEPTIONS` | `On` | Build with `-fno-exceptions` (MSVC: `/EHs- /EHc-` **and** `_HAS_EXCEPTIONS=0`, C4530 not suppressed — see `docs/error-handling.md` § 1). |
| `EMERAUDE_DISABLE_RTTI` | `On` | Build with `-fno-rtti` (MSVC `/GR-`). `On` by default since 2026-12-15 (owner decision): the base, the engine and their testbed are RTTI-free on the three OS (`docs/error-handling.md` § RTTI). ⚠️ An EXISTING build tree keeps the value of its cache: reconfigure it with `-U EMERAUDE_DISABLE_RTTI` (or from scratch) to take the new default. A consumer that passes `${EMERAUDE_COMPILE_OPTIONS}` to its own targets gets `-fno-rtti` too: its own `dynamic_cast` / `typeid` stop compiling (MSVC: C4541 under `/WX`). Either it is RTTI-free as well, or it pins `-DEMERAUDE_DISABLE_RTTI=Off` on purpose; a file that includes a third-party header needing RTTI (an API passing `std::type_info`) takes a per-file `-frtti` on GCC / Clang (`set_source_files_properties(… COMPILE_OPTIONS -frtti)`, the last flag wins). ⚠️ MSVC compiles the `typeid` of a static type under `/GR-`, but that proves nothing at run time: a file that instantiates a polymorphic class template of a library built WITH RTTI (Crypto++'s `AlgorithmParametersTemplate`) emits its vtable without RTTI, and the library's `dynamic_cast` then throws `std::__non_rtti_object` → `abort()`, `0xC0000409`. Such a file takes `/GR` on MSVC as well (the last flag wins; MSVC warns D9025 about the override) — `docs/error-handling.md` § RTTI. With UBSan, the base adds `-fno-sanitize=vptr` when RTTI is off: the vptr check reads type_info and reports false positives in a binary that mixes RTTI and RTTI-free TUs (`docs/error-handling.md` § RTTI). |
| `EMERAUDE_DISABLE_PARANOID_COMPILATION` | `Off` | Relax warnings-as-errors (`-Werror`). |
| `EMERAUDE_ENABLE_AGGRESSIVE_OPTIMIZATION` | `Off` | Raise the **Release** optimisation one notch: `-O3` instead of `-O2` (GCC/Clang), `/Ob3` instead of `/Ob2` (MSVC — there is no `/O3`, so the inline expansion level is the whole lever there). `Off` — **owner decision 2026-10-07: stay at -O2** (the CEF level), after the Linux measurement (RTX 3070 Ti workstation, one frozen source snapshot, clean builds, base 3c16641 / engine 0b112e32): build 92.8 s → 97.1 s (+4.7 %); code size `libEmeraude` +2.1 %, `projet-alpha` +5.7 %; frame time, median of 5 alternated launches, `tree-generator` 212 → 212 FPS, `forest` 31 → 32 FPS (runs 29–34: noise, under the 5 % gate); `EmeraudeBaseUnitTests` green both ways; and `-O3` BREAKS the Linux build: GCC 14 `-Werror=free-nonheap-object` false positive in engine `TextureCompressor.cpp` (a `vector::resize` inlined from `Pixmap::initialize()`). MSVC `/Ob3` was not measured (the decision covers it). macOS keeps its projet-alpha `On`. ⚠️ MSVC processes options left to right and `/O2` *resets* the level to `/Ob2`, so the `/Ob` entry must stay **after** `/O2` in `EMERAUDE_COMPILE_OPTIONS` — reordering disables it in silence. |
| `EMERAUDE_ENABLE_PCH` | `On` | Precompiled headers. Pass `${EMERAUDE_BASE_STL_PCH_HEADERS}` to `emeraude_base_target_enable_pch()`; `.m`/`.mm` sources are auto-skipped. |
| `EMERAUDE_ENABLE_TESTS` | `Off` | Build the GoogleTest suite. |
| `EMERAUDE_EXT_LIBS_LINUX_LIBC_TAG` | *(auto)* | Linux only. Host glibc tag (e.g. `glibc2.41`) selecting the exact ext-deps archive; auto-detected via `getconf GNU_LIBC_VERSION`. Override to force a specific published tag. |
| `EMERAUDE_EXT_LIBS_LINUX_LIBC_FALLBACK_TAG` | `glibc2.35` | Linux only. Floor tag tried when no archive matches the host tag, and the direct target when the host glibc is undetectable. |

**Portable floating point** (`EMERAUDE_PORTABLE_FLOATING_POINT`, default **Off**; owner decisions, 2026-12-17 and
2026-12-19; it was `EMERAUDE_DISABLE_FP_CONTRACTION` for one day, renamed when it grew its second half): the same
floating-point results on Linux, macOS and Windows for the computations that ask for it (the engine's physics). Two halves:
1. **No floating-point contraction — ALWAYS, whatever the option (owner, 2026-12-19)**: `EMERAUDE_COMPILE_OPTIONS`
   carries `-ffp-contract=off` on GCC and Clang in every configuration (MSVC: nothing to do). Without it Clang fuses
   `a * b + c` written in one expression into a fused multiply-add wherever the target has one (arm64: always), and GCC,
   whose C++ default is `-ffp-contract=fast`, fuses ACROSS statements too, while the cascade's baseline x86-64 (no
   `-march`) and MSVC x64 (no `/arch`) have no FMA instruction: the same source gave arm64 other roundings (42 of the
   engine's 53 physics bench stations differing from x86-64 at the bit level on an Apple M6; 13 without contraction).
   Cost on the Apple M6: none measurable (logic and render threads within 1.6 %); x86-64: bit-identical.
   From 2026-12-17 to 2026-12-19 this half was opt-in, under the option. On Linux arm64 (GCC 14) the base's own suite
   then FAILED with the option Off: `CorrectlyRounded::sin()` / `cos()` one ulp off on ±π, ±2π, ±π/2 (CORE-MATH
   supports `-ffp-contract=off` or `on`, never GCC's `fast`: its README § FMA contraction) and
   `PortableRandom::uniformReal< double >()` different in its last bits. The flag therefore left the option: those
   two contracts hold by construction for every consumer of the flags.
2. **Correctly rounded trigonometry — the option**: `EMERAUDE_COMPILE_DEFINITIONS` carries the define
   `EMERAUDE_PORTABLE_FLOATING_POINT` (all three platforms), and `Math::sine()`, `cosine()`, `tangent()`,
   `arcTangent2()` of a float then call `Math/CorrectlyRounded.hpp` (a port of CORE-MATH) instead of the C library,
   whose `sinf` / `cosf` / `tanf` / `atan2f` differ between glibc, Apple and the MSVC UCRT. With both halves the
   engine's physics bench is bit-identical on the three OS (53 of 53 stations). Source-tree doc 32.

The trigonometry half is opt-in so that a downstream application which passes `${EMERAUDE_COMPILE_OPTIONS}` /
`${EMERAUDE_COMPILE_DEFINITIONS}` to its own targets keeps its C library's results (Off: no define, `Math/Base.hpp`
does not even include the port); the testbed turns it On. The contraction half reaches that application too: its
x86-64 and MSVC builds are bit-identical (no FMA there), its arm64 builds stop fusing. Set the option as a normal
variable before `add_subdirectory()` (CMP0077) or with `-D`. Every target that includes the base's headers must see the
same define (the wrappers are inline): take it from `EMERAUDE_COMPILE_DEFINITIONS` or from the engine's PUBLIC
definitions, never by hand on one target.
Combined with `EMERAUDE_ENABLE_FP_OPTIMIZATION` the explicit `-ffp-contract=off` comes after `-ffast-math` and wins, but
`-ffast-math` may still reassociate the port's expressions: the two do not go together. Runs in emeraude-engine's
`docs/rundb/` (`2026-12-17-apple-m6-fp-contract-off-bench`, `…-apple-m6-fp-contract-off-cpu-cost`,
`…-rtx-3070-ti-fp-contract-off-bench`, `…-multi-libm-float-trig-cross-os-drift`, and the port's run). ⚠️ A target that
does not take `${EMERAUDE_COMPILE_OPTIONS}` keeps its compiler's default: GCC's is `-ffp-contract=fast` wherever the
target has FMA (arm64, x86-64 with `-march=x86-64-v3` / `native`), and it then breaks the two contracts above in the
base's inline headers it compiles. ⚠️ An Objective-C file gets only `CMAKE_C_FLAGS` / its target's options, not this list's C++
consumers (glfw's `.m` files are built without it; no math there).

> Note: only `EMERAUDE_BASE_LIBRARY_TYPE` keeps the `_BASE_` prefix (native to this repo).
> The compile-policy options are project-wide (`EMERAUDE_*`) — emeraude-base owns them and
> propagates them to consumers (engine, projet-alpha).

Two cache variables carry the resulting compiler policy for a consumer's own targets:

| Variable | Meaning |
|----------|---------|
| `EMERAUDE_COMPILE_OPTIONS` | The cascade's options: code generation (exceptions, RTTI, optimisation, …) AND the warning set (paranoid by default, `-Werror` / `/WX`). |
| `EMERAUDE_THIRD_PARTY_COMPILE_OPTIONS` | The same code generation WITHOUT any warning option, plus `-w` (`/w` on MSVC). For vendored sources compiled into a cascade binary: give them their own OBJECT library with these options and link its `$<TARGET_OBJECTS:…>` — never a per-source `-w` / `/w` on top of `/W4` (MSVC D9025 on every file). The engine's Dear ImGui is the reference use (`EmeraudeImGui`). |

## 3. Link what you need

Two targets exist today:

```cmake
target_link_libraries(my_app  PRIVATE emeraude::base)            # the whole foundation
target_link_libraries(my_tool PRIVATE emeraude::base::platform)  # header-only platform detection
```

> **Planned (not yet available):** per-module targets such as `emeraude::base::math` or
> `emeraude::base::io`, so a consumer could pull only what it needs without the rest.
> Until that split lands, link the umbrella `emeraude::base`. See
> [`module-map.md`](module-map.md) for the module → target plan and status.

Includes use the module path without a root prefix (the `Base` namespace lives in C++,
not in the include path):

```cpp
#include "Math/Vector.hpp"        // namespace EmEn::Base::Math
#include "emeraude_platform.hpp"  // root config header, namespace EmEn
```

See [`module-map.md`](module-map.md) for every target and its external dependencies.

### A consumer that also links one of the foundation's external libraries

`emeraude::base` is a static library: its `PRIVATE` external dependencies still reach the consumer's
link line (`$<LINK_ONLY:…>`). When the consumer uses the same library directly (the engine includes
`meshoptimizer.h` to decode `EXT_meshopt_compression`), it must link the SAME imported target. A
non-`GLOBAL` imported target exists only in the directory that ran `find_package()`, so a second
`find_package()` in the consumer's directory creates a second target. CMake cannot merge two
distinct targets naming one archive, and the library is emitted twice. Apple's ld then reports
`ld: warning: ignoring duplicate libraries: '…/libmeshoptimizer.a'`. CMake policy `CMP0156` does
not help, because it de-duplicates link items, not paths.

The rule: a `cmake/Setup*.cmake` script that the consumer runs too imports its targets `GLOBAL`
(`find_package(… CONFIG REQUIRED GLOBAL …)`, CMake 3.24). The consumer's `find_package()` then
returns early on the existing target. Applied to `SetupMeshOptimizer.cmake` (2026-10-09, macOS
arm64 / Xcode 27: the warning gone, one `libmeshoptimizer.a` on the `Emeraude.framework` link
line). Detector: list the `LINK_LIBRARIES` of a target in `build.ninja` and count the repeated
`.a` files.

## 4. find_package (planned)

An installable `EmeraudeBaseConfig.cmake` for `find_package(EmeraudeBase CONFIG)` is
planned but not yet available; use `add_subdirectory` for now.
