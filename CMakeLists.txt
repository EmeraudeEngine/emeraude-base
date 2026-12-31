#######################################################################
## CMake configuration
cmake_minimum_required(VERSION 3.25.1)
cmake_policy(SET CMP0042 NEW)
cmake_policy(SET CMP0091 NEW)

list(INSERT CMAKE_MODULE_PATH 0 ${CMAKE_CURRENT_SOURCE_DIR}/cmake)

# NOTE: An explicit macOS SDK, set before project(). Without -isysroot (CMake 4 no longer sets one), Apple clang adds a
# USER -I/usr/local/include, searched before every -isystem: an installed Vulkan SDK's or Homebrew's headers there won
# over the external dependencies' (measured 2026-10-11: glslang and vulkan headers of a 1.4.357 SDK in /usr/local).
# Only as the TOP-LEVEL project: it must precede the first project(), which resolves it. A consumer that adds this
# project after its own project() sets it itself before that call (an unresolved "macosx" reached clang verbatim:
# "no such sysroot directory", every standard header missing — macOS peer, 2026-10-11).
if ( CMAKE_HOST_APPLE AND NOT CMAKE_OSX_SYSROOT AND CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR )
	set(CMAKE_OSX_SYSROOT "macosx" CACHE STRING "The macOS SDK (resolved by xcrun)." FORCE)
endif ()

#######################################################################
## Declare project
# Foundation library for Emeraude-Engine: base utilities + platform/config headers,
# plus resolution of the ext-deps-generator output. Consumable whole (emeraude::base)
# or per-module (emeraude::base::math, …) by tools that don't need the full engine.
project(EmeraudeBase
	VERSION 1.7.1
	DESCRIPTION "Foundation library for Emeraude-Engine."
	HOMEPAGE_URL "https://github.com/EmeraudeEngine/emeraude-base"
	LANGUAGES C CXX
)

set_property(GLOBAL PROPERTY USE_FOLDERS On)

#######################################################################
## Options
set(EMERAUDE_BASE_LIBRARY_TYPE "STATIC" CACHE STRING "Umbrella library type (STATIC or SHARED).")
set_property(CACHE EMERAUDE_BASE_LIBRARY_TYPE PROPERTY STRINGS STATIC SHARED)

# Language standards — emeraude-base is an incentive toward modern C++: strict and
# forward-looking by default, but a consumer can raise them. Lowering below the floor
# is refused (C++20 / C17 are the minimums the codebase relies on).
set(EMERAUDE_CXX_VERSION "20" CACHE STRING "C++ standard to compile with (minimum 20).")
set(EMERAUDE_C_VERSION   "17" CACHE STRING "C standard to compile with (minimum 17).")

if ( EMERAUDE_CXX_VERSION LESS 20 )
	message(FATAL_ERROR "[EmeraudeBase] EMERAUDE_CXX_VERSION must be >= 20 (got ${EMERAUDE_CXX_VERSION}).")
endif ()
if ( EMERAUDE_C_VERSION LESS 17 )
	message(FATAL_ERROR "[EmeraudeBase] EMERAUDE_C_VERSION must be >= 17 (got ${EMERAUDE_C_VERSION}).")
endif ()

# Idealist by default, relaxable: warnings-as-errors ON unless explicitly disabled.
option(EMERAUDE_DISABLE_EXCEPTIONS "Disable C++ exceptions (Default On)." On)
option(EMERAUDE_DISABLE_RTTI "Disable RTTI (Default On)." On)
option(EMERAUDE_DISABLE_PARANOID_COMPILATION "Disable the paranoid compilation: the full warning set and warnings-as-errors (Default Off)." Off)
option(EMERAUDE_ENABLE_FP_OPTIMIZATION "Enable fast (non-strict) floating-point (Default Off)." Off)
option(EMERAUDE_PORTABLE_FLOATING_POINT "The same floating-point results on every platform for the trigonometry: the correctly rounded float sine, cosine, tangent and atan2 of Math/CorrectlyRounded.hpp in place of the C library's (Default Off). The other half, no a * b + c fused into one FMA (-ffp-contract=off, GCC/Clang), is unconditional since 2026-12-19." Off)
option(EMERAUDE_ENABLE_AGGRESSIVE_OPTIMIZATION "Raise the Release optimisation one notch: -O3 instead of -O2 (GCC/Clang), /Ob3 instead of /Ob2 (MSVC) (Default Off)." Off)
option(EMERAUDE_ENABLE_PCH "Enable the precompiled headers, useful for Visual Studio (Default Off)." Off)
option(EMERAUDE_ENABLE_TESTS "Build the GoogleTest suites (Default Off)." Off)
# Sanitizers: development tools, never in a release. Each one instruments the WHOLE cascade (base, the engine, the
# application: emeraude_base_flags carries the flags). One the toolchain lacks is skipped with a warning; two that
# cannot share a process stop the configure step. Availability:
#                 Linux GCC   Linux Clang   macOS AppleClang   Windows MSVC
#   ASan          yes         yes           yes                yes
#   LSan          yes         yes           no                 no
#   TSan          yes         yes           yes                no
#   UBSan         yes         yes           yes                no
#   MSan          no          yes           no                 no
# - ASan (AddressSanitizer): out-of-bounds reads / writes (heap, stack, globals), use-after-free, use-after-return,
#   double free, and (Linux) the leaks at exit. About 2x slower. On Linux it also turns on the libstdc++ checks
#   (_GLIBCXX_ASSERTIONS: operator[], front(), back() on an empty container, which ASan cannot see).
# - LSan (LeakSanitizer): the leaks at exit only, almost no slowdown. Already inside ASan on Linux.
# - TSan (ThreadSanitizer): data races and lock-order inversions. 5-15x slower, built -O1 -g. Alone: it cannot share
#   a process with ASan, LSan or MSan.
# - UBSan (UndefinedBehaviorSanitizer): signed overflow, invalid shift, misaligned or null access, an out-of-range
#   enum or bool, a division by zero, an unreachable reached, a floating-point value converted to an integer type that
#   cannot hold it (added explicitly on GCC, whose "undefined" group leaves it out)... The first one aborts
#   (-fno-sanitize-recover=all). Combines with ASan (the usual unit test build) or TSan.
# - MSan (MemorySanitizer): reads of uninitialised memory. Clang on Linux only, and every linked library must be
#   instrumented too (libc++ / the prebuilt ext-deps are not: expect false reports there). Exclusive with ASan, LSan
#   and TSan.
option(EMERAUDE_ENABLE_ASAN "Build with AddressSanitizer: memory errors, use-after-free, leaks on Linux. GCC, Clang, AppleClang, MSVC (Default Off)." Off)
option(EMERAUDE_ENABLE_LSAN "Build with LeakSanitizer alone: the leaks at exit. Linux GCC / Clang (Default Off)." Off)
option(EMERAUDE_ENABLE_TSAN "Build with ThreadSanitizer: data races. GCC, Clang, AppleClang; exclusive with ASan, LSan, MSan (Default Off)." Off)
option(EMERAUDE_ENABLE_UBSAN "Build with UndefinedBehaviorSanitizer: undefined behaviour at run time. GCC, Clang, AppleClang (Default Off)." Off)
option(EMERAUDE_ENABLE_MSAN "Build with MemorySanitizer: uninitialised reads. Clang on Linux only; exclusive with ASan, LSan, TSan (Default Off)." Off)
option(EMERAUDE_ENABLE_BENCHMARKS "Build the Google Benchmark suite(s) (Default Off)." Off)
# Windows MSVC runtime selection (/MT vs /MD). Drives the runtime, the ext-deps dirname
# (windows.x86_64-*-MT/MD) and gtest's CRT. When consumed by emeraude-engine the value is
# inherited (cache); declared here so a standalone Windows build of base works too.
option(EMERAUDE_USE_STATIC_RUNTIME "Build with the static MSVC runtime (Windows only)." Off)

# EMERAUDE_ENABLE_SANITIZERS (ASan + UBSan) was replaced on 2026-10-17: a build directory that still carries it ON would
# silently lose its sanitizers.
if ( EMERAUDE_ENABLE_SANITIZERS )
	message(FATAL_ERROR "[EmeraudeBase] EMERAUDE_ENABLE_SANITIZERS was removed: use -DEMERAUDE_ENABLE_ASAN=On -DEMERAUDE_ENABLE_UBSAN=On, and -UEMERAUDE_ENABLE_SANITIZERS to drop the old cache entry.")
endif ()

unset(EMERAUDE_ENABLE_SANITIZERS CACHE)

# Consumed by emeraude_base_config.hpp.in
option(EMERAUDE_DEBUG_OBSERVER_PATTERN "Debug output for the observer pattern." Off)
option(EMERAUDE_DEBUG_PIXEL_FACTORY "Debug output for PixelFactory." Off)
option(EMERAUDE_DEBUG_VERTEX_FACTORY "Debug output for VertexFactory." Off)
option(EMERAUDE_DEBUG_WAVE_FACTORY "Debug output for WaveFactory." Off)
option(EMERAUDE_DEBUG_THREAD_POOL "Debug output for ThreadPool." Off)
set(EMERAUDE_DEBUG_THREAD_POOL_N "1" CACHE STRING "Forced thread count when debugging ThreadPool.")
option(EMERAUDE_DISABLE_PARALLEL_COLLISION "Disable parallel collision detection." Off)

#######################################################################
## Build type
set(CMAKE_CONFIGURATION_TYPES Debug Release RelWithDebInfo MinSizeRel)

if ( MSVC )
	if ( MSVC_BUILD_TYPE )
		set(CMAKE_BUILD_TYPE ${MSVC_BUILD_TYPE})
	elseif ( NOT CMAKE_BUILD_TYPE )
		message(FATAL_ERROR "[EmeraudeBase] Set -DMSVC_BUILD_TYPE=Debug|Release|RelWithDebInfo|MinSizeRel on Windows.")
	endif ()

	# ⚠️ MSVC reports __cplusplus as 199711L regardless of CXX_STANDARD unless told otherwise, so
	# every `#if __cplusplus >= ...` in the tree silently takes the pre-C++11 branch on Windows and
	# on Windows only — product code included. A downstream test harness found it through the one test it makes
	# visible (emeraude-base's String.startsOrEndsWith, which registers on Windows alone and made
	# ctest report 2712 there against 2711 on the two POSIX platforms).
	add_compile_options(/Zc:__cplusplus)

	# Remove default MSVC flags added by CMake to avoid D9025 warnings (EMERAUDE_COMPILE_OPTIONS sets its own)
	string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
	string(REPLACE "/Ob2" "" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
elseif ( NOT CMAKE_BUILD_TYPE )
	set(CMAKE_BUILD_TYPE Release)
endif ()

message("[EmeraudeBase] Build type : ${CMAKE_BUILD_TYPE}")

if ( PROJECT_IS_TOP_LEVEL )
	set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>")
	set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>")
	set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/$<CONFIG>")
	set(CMAKE_EXPORT_COMPILE_COMMANDS On)
endif ()

#######################################################################
## External dependencies (ext-deps-generator output)
# Single source of truth: consumers read EMERAUDE_EXT_LIBS_PATH (+ _INCLUDE_DIR /
# _LIB_DIR) after add_subdirectory(); they never recompute the path themselves.
# The architecture token of the archive folder (ext-deps-generator publishes x86_64 and arm64) is DERIVED from the
# target, never assumed: a hard-coded "x86_64" made a Linux arm64 configure download and extract the x86_64 archive
# (2026-12-19), which only failed at link time. MSVC reports its target in CMAKE_CXX_COMPILER_ARCHITECTURE_ID (x64,
# ARM64), which follows a Visual Studio -A platform and a cross vcvars environment; everywhere else the target is
# CMAKE_SYSTEM_PROCESSOR (x86_64, aarch64, arm64; a toolchain file sets it for a cross build). An unknown
# architecture is refused, a value passed with -DAPP_ARCH included.
if ( NOT DEFINED APP_ARCH )
	if ( APPLE )
		# Native build: CMAKE_OSX_ARCHITECTURES is usually empty (CLion, plain cmake),
		# the effective arch is the host one.
		set(APP_ARCH ${CMAKE_SYSTEM_PROCESSOR})
	else ()
		if ( MSVC AND CMAKE_CXX_COMPILER_ARCHITECTURE_ID )
			set(_emeraude_target_processor "${CMAKE_CXX_COMPILER_ARCHITECTURE_ID}")
		else ()
			set(_emeraude_target_processor "${CMAKE_SYSTEM_PROCESSOR}")
		endif ()
		string(TOLOWER "${_emeraude_target_processor}" _emeraude_target_processor_lower)
		if ( _emeraude_target_processor_lower MATCHES "^(x86_64|amd64|x64)$" )
			set(APP_ARCH "x86_64")
		elseif ( _emeraude_target_processor_lower MATCHES "^(aarch64|arm64)$" )
			set(APP_ARCH "arm64")
		else ()
			message(FATAL_ERROR "[EmeraudeBase] Unsupported target architecture '${_emeraude_target_processor}' (CMAKE_SYSTEM_PROCESSOR '${CMAKE_SYSTEM_PROCESSOR}'): the external dependencies are published for x86_64 and arm64 only.")
		endif ()
	endif ()
endif ()
if ( NOT APP_ARCH MATCHES "^(x86_64|arm64)$" )
	message(FATAL_ERROR "[EmeraudeBase] APP_ARCH '${APP_ARCH}' is not an architecture of the external dependencies (x86_64, arm64).")
endif ()
message(STATUS "[EmeraudeBase] Target architecture: ${APP_ARCH}")

# ext-deps-generator only ships two configurations (Release / Debug).
# Map CMake's optimized build types to "Release" so RelWithDebInfo and
# MinSizeRel reuse the Release binaries. Must stay in sync with the same
# mapping in cmake/InstallDependencies.cmake.
if ( CMAKE_BUILD_TYPE MATCHES "Release|RelWithDebInfo|MinSizeRel" )
	set(EMERAUDE_EXT_LIBS_BUILD_TYPE Release)
else ()
	set(EMERAUDE_EXT_LIBS_BUILD_TYPE Debug)
endif ()

# ext-deps-generator v013 folder grammar (mirrors BuildConfig.build_suffix):
#   {os}.{arch}-{build_type}[-{os_tag}]  with os in linux/macos/windows.
# The os_tag encodes whatever else changes the produced static libs' ABI, so
# ABI-incompatible builds never collide and the folder matches the published
# archive: Linux -> host glibc floor, macOS -> deployment target, Windows -> CRT.
if ( UNIX AND NOT APPLE )
	# Floor glibc tag the published archives are actually built against. A static
	# lib linked against this floor runs on any newer host glibc (glibc symbol
	# versioning is forward-compatible), so this tag doubles as (a) the download
	# fallback when no archive matches the exact host tag and (b) the direct
	# target when the host glibc cannot be detected. Overridable when the
	# published floor moves.
	set(EMERAUDE_EXT_LIBS_LINUX_LIBC_FALLBACK_TAG "glibc2.35" CACHE STRING "Floor glibc tag of the published external-dependencies archives (download fallback + detection-failure target).")

	# Linux: tag with the *host* glibc floor (mirror of ext-deps-generator's
	# detect_libc_tag() / its CMakeLists getconf branch). Overridable for a
	# build host whose glibc differs from the published release floor, e.g.
	# -DEMERAUDE_EXT_LIBS_LINUX_LIBC_TAG=glibc2.35 (token without leading dash).
	if ( NOT DEFINED EMERAUDE_EXT_LIBS_LINUX_LIBC_TAG )
		set(EMERAUDE_EXT_LIBS_LINUX_LIBC_TAG "")
		execute_process(
			COMMAND getconf GNU_LIBC_VERSION
			OUTPUT_VARIABLE _emeraude_libc_raw
			OUTPUT_STRIP_TRAILING_WHITESPACE
			ERROR_QUIET
		)
		# _emeraude_libc_raw looks like "glibc 2.41"; normalise "gnu" -> "glibc".
		if ( _emeraude_libc_raw MATCHES "([A-Za-z]+)[ \t]+([0-9][0-9.]*)" )
			string(TOLOWER "${CMAKE_MATCH_1}" _emeraude_libc_name)
			if ( _emeraude_libc_name STREQUAL "gnu" )
				set(_emeraude_libc_name "glibc")
			endif ()
			set(EMERAUDE_EXT_LIBS_LINUX_LIBC_TAG "${_emeraude_libc_name}${CMAKE_MATCH_2}")
		endif ()
	endif ()

	# Always-available download fallback: the published floor archive. Consumed
	# by InstallDependencies, which tries the primary dirname first, then this
	# one, then repoints EMERAUDE_EXT_LIBS_PATH at whichever archive resolved.
	set(EMERAUDE_EXT_LIBS_DIRNAME_FALLBACK "linux.${APP_ARCH}-${EMERAUDE_EXT_LIBS_BUILD_TYPE}-${EMERAUDE_EXT_LIBS_LINUX_LIBC_FALLBACK_TAG}")

	if ( EMERAUDE_EXT_LIBS_LINUX_LIBC_TAG STREQUAL "" )
		# Host glibc undetectable: aim straight at the published floor instead of a
		# tag-less name that cannot resolve. InstallDependencies still validates
		# that the archive really exists before the build proceeds.
		message(STATUS "[EmeraudeBase] Host glibc version undetectable; targeting the published floor '${EMERAUDE_EXT_LIBS_LINUX_LIBC_FALLBACK_TAG}' external-dependencies archive. Override with -DEMERAUDE_EXT_LIBS_LINUX_LIBC_TAG=glibc<ver> if needed.")
		set(EMERAUDE_EXT_LIBS_DIRNAME "${EMERAUDE_EXT_LIBS_DIRNAME_FALLBACK}")
	else ()
		set(EMERAUDE_EXT_LIBS_DIRNAME "linux.${APP_ARCH}-${EMERAUDE_EXT_LIBS_BUILD_TYPE}-${EMERAUDE_EXT_LIBS_LINUX_LIBC_TAG}")
	endif ()
elseif ( APPLE )
	if ( CMAKE_OSX_ARCHITECTURES )
		set(APP_ARCH ${CMAKE_OSX_ARCHITECTURES})
	endif ()
	# The deployment target: 13.0 by default, the consumer's when it set one first (APP_OSX_DEPLOYMENT_TARGET); the
	# archive folder carries it (sdk13.0, sdk12.0 — both published).
	set(APP_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum SDK for macOS.")
	set(CMAKE_OSX_DEPLOYMENT_TARGET ${APP_OSX_DEPLOYMENT_TARGET})
	# macOS: os prefix is now "macos" (was "mac"), tagged with the deployment target.
	set(EMERAUDE_EXT_LIBS_DIRNAME "macos.${APP_ARCH}-${EMERAUDE_EXT_LIBS_BUILD_TYPE}-sdk${CMAKE_OSX_DEPLOYMENT_TARGET}")
elseif ( MSVC )
	if ( EMERAUDE_USE_STATIC_RUNTIME )
		set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
		set(EMERAUDE_EXT_LIBS_DIRNAME "windows.${APP_ARCH}-${EMERAUDE_EXT_LIBS_BUILD_TYPE}-MT")
	else ()
		set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
		set(EMERAUDE_EXT_LIBS_DIRNAME "windows.${APP_ARCH}-${EMERAUDE_EXT_LIBS_BUILD_TYPE}-MD")
	endif ()
else ()
	message(FATAL_ERROR "[EmeraudeBase] Unsupported platform. If you were on Windows, please be sure to use MSVC compiler.")
endif ()

set(EMERAUDE_EXT_LIBS_PATH        "${CMAKE_CURRENT_SOURCE_DIR}/dependencies/${EMERAUDE_EXT_LIBS_DIRNAME}" CACHE PATH "ext-deps-generator output root." FORCE)
set(EMERAUDE_EXT_LIBS_INCLUDE_DIR "${EMERAUDE_EXT_LIBS_PATH}/include" CACHE PATH "External dependencies include dir." FORCE)
set(EMERAUDE_EXT_LIBS_LIB_DIR     "${EMERAUDE_EXT_LIBS_PATH}/lib"     CACHE PATH "External dependencies library dir." FORCE)

# emeraude-base owns ALL the Setup*.cmake for ext-deps-generator libraries (even those it
# does not use itself, e.g. ufbx/fastgltf/taglib). Consumers add this dir to their
# CMAKE_MODULE_PATH and include(Setup<Lib>) from here — single source of truth, reusable
# by the engine and any other project.
set(EMERAUDE_BASE_CMAKE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/cmake" CACHE PATH "emeraude-base CMake helpers (Setup*.cmake for external deps)." FORCE)

# Script to enable PCH conditionally.
include(EnablePrecompiledHeaders)

# Script to keep the vendored third-party archives out of a shared library's export table.
include(HideThirdPartyExports)

# Download + extract the prebuilt archive when EMERAUDE_EXT_LIBS_PATH is absent.
# Skipped automatically when it is a symlink (developer pointing at a local build).
include(InstallDependencies)

if ( NOT EXISTS "${EMERAUDE_EXT_LIBS_PATH}" )
	message(FATAL_ERROR "[EmeraudeBase] Missing external dependencies for this config: ${EMERAUDE_EXT_LIBS_PATH}")
endif ()

#######################################################################
## Compile configuration
# emeraude-base owns the project-wide compile definitions/options, published as cache
# variables. Consumers (emeraude-engine, …) apply EMERAUDE_COMPILE_DEFINITIONS /
# EMERAUDE_COMPILE_OPTIONS to their own targets; to diverge, override them in CMake.

# The sanitizers (the options above): which ones this toolchain has, then their flags. The compile flags and definitions
# join EMERAUDE_COMPILE_OPTIONS / EMERAUDE_COMPILE_DEFINITIONS, the link flags emeraude_base_flags.
set(_emeraudeIsGCCOrClang Off)
set(_emeraudeIsLinux Off)

if ( CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID MATCHES "Clang" )
	if ( NOT MSVC )
		set(_emeraudeIsGCCOrClang On)
	endif ()
endif ()

if ( UNIX AND NOT APPLE )
	set(_emeraudeIsLinux On)
endif ()

set(_emeraudeAvailableASAN Off)
set(_emeraudeAvailableLSAN Off)
set(_emeraudeAvailableTSAN Off)
set(_emeraudeAvailableUBSAN Off)
set(_emeraudeAvailableMSAN Off)

if ( MSVC OR _emeraudeIsGCCOrClang )
	set(_emeraudeAvailableASAN On)
endif ()

if ( _emeraudeIsGCCOrClang )
	set(_emeraudeAvailableTSAN On)
	set(_emeraudeAvailableUBSAN On)

	if ( _emeraudeIsLinux )
		set(_emeraudeAvailableLSAN On)
	endif ()

	if ( _emeraudeIsLinux AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang" )
		set(_emeraudeAvailableMSAN On)
	endif ()
endif ()

foreach ( _emeraudeSanitizer ASAN LSAN TSAN UBSAN MSAN )
	set(_emeraudeUse${_emeraudeSanitizer} Off)

	if ( EMERAUDE_ENABLE_${_emeraudeSanitizer} )
		if ( _emeraudeAvailable${_emeraudeSanitizer} )
			set(_emeraudeUse${_emeraudeSanitizer} On)
		else ()
			message(WARNING "[EmeraudeBase] EMERAUDE_ENABLE_${_emeraudeSanitizer} skipped: not available with ${CMAKE_CXX_COMPILER_ID} on ${CMAKE_SYSTEM_NAME}.")
		endif ()
	endif ()
endforeach ()

if ( _emeraudeUseTSAN AND ( _emeraudeUseASAN OR _emeraudeUseLSAN OR _emeraudeUseMSAN ) )
	message(FATAL_ERROR "[EmeraudeBase] EMERAUDE_ENABLE_TSAN cannot share a process with ASan, LSan or MSan: enable it alone (UBSan may join).")
endif ()

if ( _emeraudeUseMSAN AND ( _emeraudeUseASAN OR _emeraudeUseLSAN ) )
	message(FATAL_ERROR "[EmeraudeBase] EMERAUDE_ENABLE_MSAN cannot share a process with ASan or LSan.")
endif ()

# ASan already detects the leaks on Linux: -fsanitize=leak beside it is redundant.
if ( _emeraudeUseASAN AND _emeraudeUseLSAN )
	set(_emeraudeUseLSAN Off)
	message(STATUS "[EmeraudeBase] EMERAUDE_ENABLE_LSAN: already inside AddressSanitizer.")
endif ()

set(_emeraudeSanitizerList "")
set(_emeraudeSanitizerCompileOptions "")
set(_emeraudeSanitizerCompileDefinitions "")
set(_emeraudeSanitizerLinkOptions "")

if ( MSVC )
	if ( _emeraudeUseASAN )
		# /Z7: without debug information MSVC warns C5072, fatal under /WX. The two defines: the prebuilt static
		# libraries are not instrumented, their container annotations would not match.
		list(APPEND _emeraudeSanitizerCompileOptions /fsanitize=address /Z7)
		list(APPEND _emeraudeSanitizerCompileDefinitions _DISABLE_VECTOR_ANNOTATION _DISABLE_STRING_ANNOTATION)
		list(APPEND _emeraudeSanitizerLinkOptions /DEBUG /INCREMENTAL:NO)
		# CMake gives every target a debug format of its own (policy CMP0141; ProgramDatabase by default: -Zi), and -Zi
		# beside /Z7 is warning D9025 on each file. Read when a target is created: it stays before the first one.
		set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "Embedded")
		message(STATUS "[EmeraudeBase] AddressSanitizer ENABLED (MSVC: clang_rt.asan_dynamic-x86_64.dll on PATH at run time).")
	endif ()
else ()
	if ( _emeraudeUseASAN )
		list(APPEND _emeraudeSanitizerList address)
		list(APPEND _emeraudeSanitizerCompileOptions -fstack-protector-strong)

		if ( _emeraudeIsLinux )
			list(APPEND _emeraudeSanitizerCompileDefinitions _GLIBCXX_ASSERTIONS)
		endif ()

		if ( APPLE )
			message(STATUS "[EmeraudeBase] AddressSanitizer ENABLED (no leak detection with AppleClang: ASAN_OPTIONS=detect_leaks=0).")
		else ()
			message(STATUS "[EmeraudeBase] AddressSanitizer ENABLED (leak detection included).")
		endif ()
	endif ()

	if ( _emeraudeUseLSAN )
		list(APPEND _emeraudeSanitizerList leak)
		message(STATUS "[EmeraudeBase] LeakSanitizer ENABLED.")
	endif ()

	if ( _emeraudeUseTSAN )
		list(APPEND _emeraudeSanitizerList thread)
		list(APPEND _emeraudeSanitizerCompileOptions -O1)
		message(STATUS "[EmeraudeBase] ThreadSanitizer ENABLED (-O1 -g). Run with TSAN_OPTIONS=halt_on_error=1 for a hard verdict.")
	endif ()

	if ( _emeraudeUseUBSAN )
		list(APPEND _emeraudeSanitizerList undefined)

		# GCC leaves float-cast-overflow out of "undefined" (Clang includes it).
		if ( CMAKE_CXX_COMPILER_ID STREQUAL "GNU" )
			list(APPEND _emeraudeSanitizerList float-cast-overflow)
		endif ()
		list(APPEND _emeraudeSanitizerCompileOptions -fno-sanitize-recover=all)

		# The vptr check reads the type_info of an object's vtable: it needs RTTI on BOTH sides. Without RTTI (the
		# default since 2026-12-15), a TU compiled with RTTI (googletest, a consumer's file that keeps -frtti for a
		# third-party header) reports "invalid vptr" on every polymorphic object an RTTI-free TU built: a false positive.
		# The RTTI-free TUs have no vptr check anyway (owner decision, 2026-12-15).
		if ( EMERAUDE_DISABLE_RTTI )
			list(APPEND _emeraudeSanitizerCompileOptions -fno-sanitize=vptr)
		endif ()
		message(STATUS "[EmeraudeBase] UndefinedBehaviorSanitizer ENABLED (the first report aborts).")
	endif ()

	if ( _emeraudeUseMSAN )
		list(APPEND _emeraudeSanitizerList memory)
		list(APPEND _emeraudeSanitizerCompileOptions -fsanitize-memory-track-origins)
		message(STATUS "[EmeraudeBase] MemorySanitizer ENABLED (every linked library must be instrumented: the prebuilt ext-deps and the standard library are not).")
	endif ()

	if ( _emeraudeSanitizerList )
		list(JOIN _emeraudeSanitizerList "," _emeraudeSanitizers)
		list(PREPEND _emeraudeSanitizerCompileOptions -fsanitize=${_emeraudeSanitizers} -fno-omit-frame-pointer -g)
		list(APPEND _emeraudeSanitizerLinkOptions -fsanitize=${_emeraudeSanitizers})
	endif ()
endif ()

# _FORTIFY_SOURCE replaces the C string / memory functions with checked copies that bypass the sanitizers' interceptors.
set(_emeraudeFortifySource On)

if ( _emeraudeUseASAN OR _emeraudeUseTSAN OR _emeraudeUseMSAN )
	set(_emeraudeFortifySource Off)
endif ()

# The paranoid warning set (Ave Robustus II, owner decision 2026-10-08: "every adequate flag under the PARANOID
# option"). Every configuration, both GCC and Clang; a finding is FIXED, never silenced. The flags left out on
# purpose, and why, are listed in projet-alpha docs/plans/ave-robustus-ii.md § 6.1 (e.g. -Wuseless-cast: a cast that
# is needed on macOS / Windows type sizes is "useless" on Linux; -Wswitch-enum: it demands every VkFormat).
if ( NOT EMERAUDE_DISABLE_PARANOID_COMPILATION AND NOT MSVC )
	set(EMERAUDE_PARANOID_WARNINGS
		-Wall																		# Common warnings
		-Wextra																		# Extra warnings (unused parameters included: [[maybe_unused]] per site)
		-Wpedantic																	# Strict ISO C++
		-Wconversion																# Implicit conversions that may change a value
		-Wsign-conversion															# Implicit signed <-> unsigned conversions
		-Wdouble-promotion															# float silently promoted to double
		-Wshadow																	# A declaration hides another one
		-Wold-style-cast															# C-style casts
		-Wcast-align																# Casts that increase the required alignment
		-Wcast-qual																	# Casts that drop const / volatile
		-Wformat=2																	# Format strings, non-literal ones included
		-Wimplicit-fallthrough														# A switch case falling through without [[fallthrough]]
		-Wnon-virtual-dtor															# A polymorphic class without a virtual destructor
		-Woverloaded-virtual														# A function hiding a base virtual
		-Wsuggest-override															# An override without the keyword
		-Wundef																		# An undefined macro evaluated in #if
		-Wextra-semi																# Stray semicolons
		-Wzero-as-null-pointer-constant												# 0 / NULL as a null pointer
		-Wmissing-declarations														# A global function without a previous declaration (internal linkage forgotten)
		-Wredundant-decls															# A declaration repeated in the same scope
		-Wdeprecated																# Deprecated C++ constructs
		$<$<CXX_COMPILER_ID:GNU>:-Wduplicated-cond>									# GCC: the same condition twice in an if / else-if chain
		$<$<CXX_COMPILER_ID:GNU>:-Wduplicated-branches>								# GCC: two identical branches
		$<$<CXX_COMPILER_ID:GNU>:-Wlogical-op>										# GCC: suspicious logical operators
		$<$<CXX_COMPILER_ID:GNU>:-Wdangling-reference>								# GCC: a reference bound to a temporary that dies
		$<$<CXX_COMPILER_ID:GNU>:-Wmismatched-tags>									# GCC: struct / class key mismatch (MSVC mangles them differently)
		$<$<CXX_COMPILER_ID:GNU>:-Wsuggest-attribute=noreturn>						# GCC: a function that never returns without [[noreturn]]
		$<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wnull-dereference>					# Clang: a null pointer dereference (GCC's -O2 version reports libstdc++ / asio inlined code: left out)
		$<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wthread-safety>						# Clang: thread-safety analysis (GUARDED_BY / REQUIRES)
		$<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wcomma>								# Clang: a misused comma operator
		$<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wunreachable-code-aggressive>		# Clang: unreachable code
		$<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wshadow-all>							# Clang: every form of shadowing
		$<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wloop-analysis>						# Clang: suspicious loops
		$<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wmissing-noreturn>					# Clang: a function that never returns without [[noreturn]]
		$<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wnewline-eof>						# Clang: a file without a final newline
		$<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wdocumentation>						# Clang: Doxygen comments that contradict the declaration
		$<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wunused-member-function>				# Clang: an unused private / local member function
		$<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wunused-template>					# Clang: an unused internal template
		$<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wmissing-prototypes>					# Clang: a global function without a previous declaration
		$<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wcovered-switch-default>				# Clang: a default in a switch that lists every enumerator (decision D14)
		-Werror																		# Treat warnings as errors
	)
elseif ( NOT EMERAUDE_DISABLE_PARANOID_COMPILATION AND MSVC )
	# MSVC counterpart (on top of /W4): standards conformance, and the off-by-default warnings that match the
	# GCC / Clang set (list after the cpp-best-practices compiler-warnings guide). The four silencers of the relaxed
	# mode (/wd4100, /wd4127, /wd4702, /wd4996) are NOT applied in paranoid mode — see EMERAUDE_RELAXED_MSVC_SILENCERS.
	set(EMERAUDE_PARANOID_WARNINGS
		/permissive-																# Standards conformance (two-phase lookup, no non-standard extensions)
		/w14242																		# 'identifier': conversion, possible loss of data
		/w14254																		# 'operator': conversion, possible loss of data (bit fields)
		/w14263																		# A member function does not override any base virtual
		/w14265																		# A class with virtual functions has a non-virtual destructor
		/w14287																		# Unsigned / negative constant mismatch
		/we4289																		# A loop control variable used outside the loop
		/w14296																		# An expression that is always true / false
		/w14311																		# Pointer truncation
		/w14545																		# Expression before comma evaluates to a function missing an argument list
		/w14546																		# Function call before comma missing an argument list
		/w14547																		# Operator before comma has no effect
		/w14549																		# Operator before comma has no effect (did you intend…)
		/w14555																		# An expression with no effect
		/w14619																		# #pragma warning: an unknown warning number
		/w14640																		# A thread-unsafe local static initialization
		/w14826																		# A sign-extending conversion
		/w14905																		# A wide string literal cast to LPSTR
		/w14906																		# A string literal cast to LPWSTR
		/w14928																		# An illegal copy-initialization
		/WX																			# Treat warnings as errors
	)
	set(EMERAUDE_RELAXED_MSVC_SILENCERS "")
else ()
	set(EMERAUDE_PARANOID_WARNINGS
		$<$<AND:$<CONFIG:Debug>,$<NOT:$<CXX_COMPILER_ID:MSVC>>>:-Wall>				# Enable all common warnings
		$<$<AND:$<CONFIG:Debug>,$<NOT:$<CXX_COMPILER_ID:MSVC>>>:-Wextra>			# Enable extra warnings
		$<$<AND:$<CONFIG:Debug>,$<NOT:$<CXX_COMPILER_ID:MSVC>>>:-Wpedantic>			# Enforce strict ISO C++ compliance
	)
	# The relaxed mode keeps the historical MSVC silencers.
	set(EMERAUDE_RELAXED_MSVC_SILENCERS
		/wd4100																		# Ignore "unreferenced formal parameter"
		/wd4127																		# Ignore "conditional expression is constant"
		/wd4702																		# Ignore "unreachable code"
		/wd4996																		# Ignore "function or variable may be unsafe"
	)
endif ()

if ( MSVC )
	set(EMERAUDE_COMPILE_DEFINITIONS
		$<$<CONFIG:Debug>:DEBUG>											# Declares DEBUG macro
		$<$<CONFIG:Release>:NDEBUG>											# Declares NDEBUG macro
		$<$<BOOL:${EMERAUDE_DISABLE_EXCEPTIONS}>:_HAS_EXCEPTIONS=0>			# MSVC STL: stop expanding try/catch inside the standard headers (the real counterpart of -fno-exceptions; /EHs- alone leaves _HAS_EXCEPTIONS=1 and every std::vector instantiation raises C4530). See docs/error-handling.md § 1.
		_WIN32_WINNT=0x0A00													# Target Windows 10/11 (0x0601=Win7, 0x0602=Win8, 0x0603=Win8.1)
		NOMINMAX															# Prevent <windows.h> from defining min/max macros (breaks Math/Vector.h and every std::min/std::max)
		WIN32_LEAN_AND_MEAN													# Trim rarely-used headers pulled by <windows.h> (faster compilation, fewer macro conflicts)
		$<$<BOOL:${EMERAUDE_PORTABLE_FLOATING_POINT}>:EMERAUDE_PORTABLE_FLOATING_POINT>	# Opt-in: Math::sine() / cosine() / tangent() / arcTangent2() of a float are the correctly rounded ones (docs/integration.md)
		${_emeraudeSanitizerCompileDefinitions}								# The sanitizers (see above)
		CACHE STRING "Project-wide compile definitions (Windows)." FORCE
	)
	set(EMERAUDE_COMPILE_OPTIONS
		/utf-8																# Treat source files as UTF-8 and emit UTF-8 narrow execution strings (required for u8"..." literals containing non-ASCII to round-trip correctly; without this MSVC interprets sources via the system codepage)
		$<IF:$<BOOL:${EMERAUDE_DISABLE_RTTI}>,/GR-,/GR>						# Run-time type information
		$<$<BOOL:${EMERAUDE_DISABLE_EXCEPTIONS}>:/EHs->						# Disable C++ exception handling (no unwind semantics)
		$<$<BOOL:${EMERAUDE_DISABLE_EXCEPTIONS}>:/EHc->						# Disable C++ exception handling (extern "C" may throw assumption off)
		$<$<NOT:$<BOOL:${EMERAUDE_DISABLE_EXCEPTIONS}>>:/EHsc>				# Enable C++ exception handling
		$<$<CONFIG:Debug>:/RTC1>											# Enable basic run-time checks
		$<$<CONFIG:Debug>:/Od>												# Disable optimizations
		$<$<AND:$<CONFIG:Debug>,$<NOT:$<BOOL:${_emeraudeUseASAN}>>>:/Zi>	# Generate debug information (PDB); AddressSanitizer brings its own /Z7, and both on one command line is warning D9025 per file
		$<$<CONFIG:Release>:/O2>											# Optimize for maximum speed
		$<$<CONFIG:Release>:$<IF:$<BOOL:${EMERAUDE_ENABLE_FP_OPTIMIZATION}>,/fp:fast,/fp:precise>> # Enable fast floating-point optimizations
		$<$<CONFIG:Release>:$<IF:$<BOOL:${EMERAUDE_ENABLE_AGGRESSIVE_OPTIMIZATION}>,/Ob3,/Ob2>> # Inline expansion level: /Ob2 inlines any suitable function, /Ob3 uses the same inliner more aggressively. MSVC has no /O3, so this is the WHOLE aggressive lever on Windows. MUST stay BELOW /O2, which silently resets the level to /Ob2 (options are processed left to right).
		$<$<CONFIG:Release>:/GF>											# Enable string pooling
		/MP 																# Multi-processor compilation
		/Gy 																# Enable function-level linking
		/W4																	# Warning level 4 (high)
		${EMERAUDE_PARANOID_WARNINGS}										# The paranoid warning set (see above), /WX included
		${EMERAUDE_RELAXED_MSVC_SILENCERS}									# Relaxed mode only (see above)
		/wd4251																# Ignore "class member needs dll-interface" — the whole cascade (DLL + consumers) is built with the same toolchain/CRT, and emeraude-base is deliberately duplicated (static copy in the DLL and in the executables), so std:: members crossing the EMEN_API boundary are safe by construction. See emeraude-engine/docs/windows-export-api.md.
		/wd4275																# Ignore "non dll-interface base for dll-interface class" — same rationale: EMEN_API classes may derive from emeraude-base traits that stay unexported by design (decision "2b": no EMERAUDE_BASE_API, consumers keep their static base copy). See emeraude-engine/docs/windows-export-api.md.
		/wd4324 															# Ignore "structure was padded due to alignment specifier"
		/wd4481 															# Ignore "nonstandard extension used: override"
		/wd4512																# Ignore "assignment operator could not be generated"
		/bigobj																# Remove the COFF object format limitation
		${_emeraudeSanitizerCompileOptions}									# The sanitizers (see above)
		CACHE STRING "Project-wide compile options (Windows)." FORCE
	)
elseif ( APPLE )
	set(EMERAUDE_COMPILE_DEFINITIONS
		$<$<CONFIG:Debug>:DEBUG>													# Declares DEBUG macro
		$<$<CONFIG:Release>:NDEBUG>													# Declares NDEBUG macro
		$<$<BOOL:${EMERAUDE_PORTABLE_FLOATING_POINT}>:EMERAUDE_PORTABLE_FLOATING_POINT>	# Opt-in: Math::sine() / cosine() / tangent() / arcTangent2() of a float are the correctly rounded ones (docs/integration.md)
		${_emeraudeSanitizerCompileDefinitions}										# The sanitizers (see above)
		CACHE STRING "Project-wide compile definitions (macOS)." FORCE
	)
	set(EMERAUDE_COMPILE_OPTIONS
		$<IF:$<BOOL:${EMERAUDE_DISABLE_RTTI}>,-fno-rtti,-frtti>						# Run-time type information
		$<IF:$<BOOL:${EMERAUDE_DISABLE_EXCEPTIONS}>,-fno-exceptions,-fexceptions>	# C++ exception handling
		$<$<CONFIG:Debug>:-O0>														# No optimization
		$<$<CONFIG:Debug>:-g>														# Generate debug information
		$<$<CONFIG:Debug>:-fno-omit-frame-pointer>									# Keep frame pointer for better stack traces
		$<$<CONFIG:Release>:$<IF:$<BOOL:${EMERAUDE_ENABLE_AGGRESSIVE_OPTIMIZATION}>,-O3,-O2>> # Optimize for speed (-O3 adds vectorisation and loop unrolling, at the cost of code size)
		$<$<CONFIG:Release>:$<IF:$<BOOL:${EMERAUDE_ENABLE_FP_OPTIMIZATION}>,-ffast-math,-fno-fast-math>> # Enable fast floating-point optimizations # FIXME: This flag makes unit tests fail.
		-ffp-contract=off														# Never fuse a * b + c into one FMA, in every configuration: arm64 computes like baseline x86-64 (owner, 2026-12-17; unconditional since 2026-12-19; docs/integration.md)
		$<$<CONFIG:Release>:-fdata-sections>										# Place each data item in its own section
		$<$<CONFIG:Release>:-ffunction-sections>									# Place each function in its own section
		$<$<CONFIG:Release>:-fstack-protector-strong>								# Stack buffer overflow protection
		${EMERAUDE_PARANOID_WARNINGS}												# The paranoid warning set (see above)
		-Wformat 																	# Check format string arguments
		-Wformat-security															# Warn about format string vulnerabilities
		${_emeraudeSanitizerCompileOptions}											# The sanitizers (see above)
		CACHE STRING "Project-wide compile options (macOS)." FORCE
	)
elseif ( UNIX )
	set(EMERAUDE_COMPILE_DEFINITIONS
		$<$<CONFIG:Debug>:DEBUG>													# Declares DEBUG macro
		$<$<CONFIG:Release>:NDEBUG>													# Declares NDEBUG macro
		$<$<AND:$<CONFIG:Release>,$<BOOL:${_emeraudeFortifySource}>>:_FORTIFY_SOURCE=2> # Runtime buffer overflow detection (off under ASan / TSan / MSan, see above)
		$<$<BOOL:${EMERAUDE_PORTABLE_FLOATING_POINT}>:EMERAUDE_PORTABLE_FLOATING_POINT>	# Opt-in: Math::sine() / cosine() / tangent() / arcTangent2() of a float are the correctly rounded ones (docs/integration.md)
		${_emeraudeSanitizerCompileDefinitions}										# The sanitizers (see above)
		CACHE STRING "Project-wide compile definitions (Linux)." FORCE
	)
	set(EMERAUDE_COMPILE_OPTIONS
		$<IF:$<BOOL:${EMERAUDE_DISABLE_RTTI}>,-fno-rtti,-frtti> 					# Run-time type information
		$<IF:$<BOOL:${EMERAUDE_DISABLE_EXCEPTIONS}>,-fno-exceptions,-fexceptions> 	# C++ exception handling
		$<$<CONFIG:Debug>:-O0> 														# No optimization
		$<$<CONFIG:Debug>:-g> 														# Generate debug information
		$<$<CONFIG:Debug>:-fno-omit-frame-pointer> 									# Keep frame pointer for better stack traces
		$<$<CONFIG:Release>:$<IF:$<BOOL:${EMERAUDE_ENABLE_AGGRESSIVE_OPTIMIZATION}>,-O3,-O2>> # Optimize for speed (-O3 adds vectorisation and loop unrolling, at the cost of code size)
		$<$<CONFIG:Release>:$<IF:$<BOOL:${EMERAUDE_ENABLE_FP_OPTIMIZATION}>,-ffast-math,-fno-fast-math>> # Enable fast floating-point optimizations # FIXME: This flag makes unit tests fail.
		-ffp-contract=off														# Never fuse a * b + c into one FMA, in every configuration: arm64 computes like baseline x86-64 (owner, 2026-12-17; unconditional since 2026-12-19; docs/integration.md)
		$<$<CONFIG:Release>:-fdata-sections> 										# Place each data item in its own section
		$<$<CONFIG:Release>:-ffunction-sections> 									# Place each function in its own section
		$<$<CONFIG:Release>:-fstack-protector-strong> 								# Stack buffer overflow protection
		${EMERAUDE_PARANOID_WARNINGS} 												# The paranoid warning set (see above)
		-Wformat 																	# Check format string arguments
		-Wformat-security 															# Warn about format string vulnerabilities
		${_emeraudeSanitizerCompileOptions}											# The sanitizers (see above)
		CACHE STRING "Project-wide compile options (Linux)." FORCE
	)
endif ()

# Third-party sources compiled inside a cascade target (Dear ImGui in the engine): the same code generation, no warning
# set. A per-source /w or -w on top of the target's /W4 made MSVC print D9025 for every such file.
set(_emeraude_third_party_options ${EMERAUDE_COMPILE_OPTIONS})
list(REMOVE_ITEM _emeraude_third_party_options ${EMERAUDE_PARANOID_WARNINGS} ${EMERAUDE_RELAXED_MSVC_SILENCERS} /W4 -Wformat -Wformat-security)

if ( MSVC )
	list(APPEND _emeraude_third_party_options /w)
else ()
	list(APPEND _emeraude_third_party_options -w)
endif ()

set(EMERAUDE_THIRD_PARTY_COMPILE_OPTIONS ${_emeraude_third_party_options} CACHE STRING "Compile options for third-party sources built inside a cascade target." FORCE)

#######################################################################
## Modules
# Per-module targets ("Ave robustus!" gap #1): every src/ subsystem is its own CMake target,
# aliased emeraude::base::<name> — header-only modules are INTERFACE libraries, compiled modules
# are OBJECT libraries aggregated into the emeraude::base umbrella. Consumers link the whole
# umbrella OR an individual module. See docs/module-map.md.
# platform (header-only, also usable standalone)
add_library(emeraude_base_platform INTERFACE)
target_include_directories(emeraude_base_platform INTERFACE
	$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
	$<INSTALL_INTERFACE:include>
)
add_library(emeraude::base::platform ALIAS emeraude_base_platform)

# Shared compile requirements for every base module AND the umbrella: how to compile a base
# translation unit — own headers, the generated config header, the ext-deps system includes,
# the C++ standard, the compile definitions/options, the ext lib link directory and the
# sanitizer link options. Per-module OBJECT libraries link this to compile; the umbrella links
# it PUBLIC so consumers inherit the include/definition/option usage requirements.
add_library(emeraude_base_flags INTERFACE)
target_include_directories(emeraude_base_flags INTERFACE
	$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
	$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>
	$<INSTALL_INTERFACE:include>
)
target_include_directories(emeraude_base_flags SYSTEM INTERFACE
	${EMERAUDE_EXT_LIBS_INCLUDE_DIR}
	${CMAKE_CURRENT_SOURCE_DIR}/dependencies/asio/include
	${CMAKE_CURRENT_SOURCE_DIR}/dependencies/tinysoundfont
)
target_link_directories(emeraude_base_flags INTERFACE ${EMERAUDE_EXT_LIBS_LIB_DIR})
target_compile_features(emeraude_base_flags INTERFACE cxx_std_${EMERAUDE_CXX_VERSION})
target_compile_definitions(emeraude_base_flags INTERFACE ${EMERAUDE_COMPILE_DEFINITIONS})
target_compile_options(emeraude_base_flags INTERFACE ${EMERAUDE_COMPILE_OPTIONS})
target_link_options(emeraude_base_flags INTERFACE ${_emeraudeSanitizerLinkOptions})
add_library(emeraude::base::flags ALIAS emeraude_base_flags)

# Per-module sources (no globbing); see cmake/PrepareBaseSourceFiles.cmake
include(PrepareBaseSourceFiles)

# A compiled module: an OBJECT library built with the shared flags, PIC (so it can be aggregated
# into a SHARED umbrella), aliased emeraude::base::<name>. Inter-module symbol references resolve
# when the objects are aggregated into the umbrella below; linking a single module OBJECT target
# standalone may also require its sibling modules.
function(emeraude_base_object_module name)
	add_library(emeraude_base_${name} OBJECT ${ARGN})
	target_link_libraries(emeraude_base_${name} PUBLIC emeraude_base_flags)
	# The ISO dialect, as the umbrella and the tests: CMake's default (EXTENSIONS ON) would compile every library
	# source with -std=gnu++20, where a GNU extension used by mistake compiles on GCC / Clang and fails on MSVC only.
	set_target_properties(emeraude_base_${name} PROPERTIES
		C_EXTENSIONS Off
		CXX_EXTENSIONS Off
		POSITION_INDEPENDENT_CODE ON
	)
	emeraude_base_target_enable_pch(emeraude_base_${name} "${EMERAUDE_BASE_STL_PCH_HEADERS}")
	add_library(emeraude::base::${name} ALIAS emeraude_base_${name})
endfunction()

emeraude_base_object_module(core ${EMERAUDE_BASE_CORE_SOURCES})
emeraude_base_object_module(hash ${EMERAUDE_BASE_HASH_SOURCES})
emeraude_base_object_module(gametools ${EMERAUDE_BASE_GAMETOOLS_SOURCES})
emeraude_base_object_module(time ${EMERAUDE_BASE_TIME_SOURCES})
emeraude_base_object_module(debug ${EMERAUDE_BASE_DEBUG_SOURCES})
emeraude_base_object_module(compression ${EMERAUDE_BASE_COMPRESSION_SOURCES})
emeraude_base_object_module(io ${EMERAUDE_BASE_IO_SOURCES})
emeraude_base_object_module(network ${EMERAUDE_BASE_NETWORK_SOURCES})
emeraude_base_object_module(pixel ${EMERAUDE_BASE_PIXEL_SOURCES})
emeraude_base_object_module(vertex ${EMERAUDE_BASE_VERTEX_SOURCES})
emeraude_base_object_module(wave ${EMERAUDE_BASE_WAVE_SOURCES})

# A header-only module: an INTERFACE library inheriting the shared include paths + standard.
function(emeraude_base_interface_module name)
	add_library(emeraude_base_${name} INTERFACE)
	target_link_libraries(emeraude_base_${name} INTERFACE emeraude_base_flags)
	add_library(emeraude::base::${name} ALIAS emeraude_base_${name})
endfunction()

emeraude_base_interface_module(math)
emeraude_base_interface_module(algorithms)
emeraude_base_interface_module(animation)

# umbrella — aggregates every module's compiled objects (consumers may also link any
# emeraude::base::<module> directly). flags + platform are PUBLIC so consumers inherit the
# include/definition/option usage requirements; the ext libraries are linked below (Setup scripts).
add_library(emeraude_base ${EMERAUDE_BASE_LIBRARY_TYPE} ${EMERAUDE_BASE_SOURCES}
	$<TARGET_OBJECTS:emeraude_base_core>
	$<TARGET_OBJECTS:emeraude_base_hash>
	$<TARGET_OBJECTS:emeraude_base_gametools>
	$<TARGET_OBJECTS:emeraude_base_time>
	$<TARGET_OBJECTS:emeraude_base_debug>
	$<TARGET_OBJECTS:emeraude_base_compression>
	$<TARGET_OBJECTS:emeraude_base_io>
	$<TARGET_OBJECTS:emeraude_base_network>
	$<TARGET_OBJECTS:emeraude_base_pixel>
	$<TARGET_OBJECTS:emeraude_base_vertex>
	$<TARGET_OBJECTS:emeraude_base_wave>
)
add_library(emeraude::base ALIAS emeraude_base)

set_target_properties(emeraude_base PROPERTIES
	OUTPUT_NAME EmeraudeBase
	C_STANDARD ${EMERAUDE_C_VERSION} C_STANDARD_REQUIRED On C_EXTENSIONS Off
	CXX_STANDARD ${EMERAUDE_CXX_VERSION} CXX_STANDARD_REQUIRED On CXX_EXTENSIONS Off
	POSITION_INDEPENDENT_CODE ON
	VERSION ${PROJECT_VERSION}
)

# Umbrella's own loose sources (${EMERAUDE_BASE_SOURCES}) get the PCH too.
emeraude_base_target_enable_pch(emeraude_base "${EMERAUDE_BASE_STL_PCH_HEADERS}")

target_link_libraries(emeraude_base PUBLIC emeraude_base_flags emeraude::base::platform)

# External dependencies — reuse the engine Setup scripts, retargeted to emeraude_base.
set(TARGET_BINARY_FOR_SETUP emeraude_base)

include(SetupJsonCpp)
include(SetupFreetype)
include(SetupZIP)
include(SetupPNG)
include(SetupJPEG)
include(SetupTIFF)
include(SetupWebP) # Image codec (PixelFactory::FileFormatWebP, glTF EXT_texture_webp)
include(SetupZLIB)
include(SetupBZIP2)
include(SetupLZMA)
include(SetupZSTD)
include(SetupBrotli)
include(SetupHarfbuzz)
include(SetupSndFile)
include(SetupSampleRate)
include(SetupASIO)
include(SetupLibreSSL)
include(SetupThreads)
include(SetupMeshOptimizer) # Mesh simplification (VertexFactory::simplifyShape); the engine also decodes EXT_meshopt_compression with it

unset(TARGET_BINARY_FOR_SETUP)

# Every third-party archive is attached at this point: keep them out of the export table when the
# umbrella is built SHARED, so its static copies never interpose the system libraries used by any
# plugin the host process loads (the STATIC default has no export table at all — nothing to do).
# jsoncpp is the documented exception: Json::Value is part of the surface a consumer resolves from
# the binary, and jsoncpp has no system twin, so there is nothing it could interpose.
# See cmake/HideThirdPartyExports.cmake.
if ( EMERAUDE_BASE_LIBRARY_TYPE STREQUAL "SHARED" )
	emeraude_base_target_hide_third_party_exports(emeraude_base EXCEPT jsoncpp)
endif ()

# The Setup*.cmake scripts attach each dependency's compile definitions (LZMA_API_STATIC,
# ASIO_STANDALONE, JSON_USE_EXCEPTION, …) to the umbrella as PUBLIC usage requirements. But every
# subsystem is compiled in its own OBJECT library that inherits compile flags from
# emeraude_base_flags only (see emeraude_base_object_module above) — the umbrella's PUBLIC
# definitions reach consumers that LINK it, never the objects aggregated via $<TARGET_OBJECTS:>.
# Mirror those definitions onto the shared flags interface so each module is compiled with them.
# LZMA_API_STATIC in particular MUST be present when compiling against liblzma's headers: without
# it lzma.h declares the API __declspec(dllimport), producing __imp_lzma_* symbols that fail to
# link against the static lzma.lib.
get_target_property(_EMERAUDE_BASE_DEP_DEFS emeraude_base INTERFACE_COMPILE_DEFINITIONS)
if ( _EMERAUDE_BASE_DEP_DEFS )
	target_compile_definitions(emeraude_base_flags INTERFACE ${_EMERAUDE_BASE_DEP_DEFS})
endif ()
unset(_EMERAUDE_BASE_DEP_DEFS)

# Same reasoning for the compile OPTIONS a Setup script attaches to the umbrella: they must reach the modules (the
# former SetupOpenMP's -fopenmp never did, found by -Wunknown-pragmas on 2026-10-08; OpenMP left the base 2026-10-29).
get_target_property(_EMERAUDE_BASE_DEP_OPTIONS emeraude_base INTERFACE_COMPILE_OPTIONS)
if ( _EMERAUDE_BASE_DEP_OPTIONS )
	target_compile_options(emeraude_base_flags INTERFACE ${_EMERAUDE_BASE_DEP_OPTIONS})
endif ()
unset(_EMERAUDE_BASE_DEP_OPTIONS)

# Same reasoning for the include directories a Setup script attaches to the umbrella: a module that
# needs a third-party header must see it while it COMPILES, and a module inherits from
# emeraude_base_flags only. SetupFreetype's "include/freetype2" is the case that matters (the pixel
# module compiles Font.cpp against ft2build.h); mirroring generically also covers whatever a future
# Setup script adds — nothing has to be listed here twice.
get_target_property(_EMERAUDE_BASE_DEP_INCLUDES emeraude_base INTERFACE_INCLUDE_DIRECTORIES)
if ( _EMERAUDE_BASE_DEP_INCLUDES )
	target_include_directories(emeraude_base_flags SYSTEM INTERFACE ${_EMERAUDE_BASE_DEP_INCLUDES})
endif ()
unset(_EMERAUDE_BASE_DEP_INCLUDES)

# emeraude_base_config.hpp — generated after SetupSndFile so LIBSNDFILE_ENABLED is resolved.
configure_file(
	${CMAKE_CURRENT_SOURCE_DIR}/src/emeraude_base_config.hpp.in
	${CMAKE_CURRENT_BINARY_DIR}/include/emeraude_base_config.hpp
)

message(STATUS "[EmeraudeBase] ${CMAKE_BUILD_TYPE} | ${EMERAUDE_BASE_LIBRARY_TYPE} | ext-libs: ${EMERAUDE_EXT_LIBS_PATH}")

#######################################################################
## Tests
# base owns the GoogleTest infrastructure and its own suite (EmeraudeBaseUnitTests).
# Consumers reuse the fetched gtest for their own suites; `ctest` aggregates them all.
if ( EMERAUDE_ENABLE_TESTS )
	message(STATUS "[EmeraudeBase] GoogleTest suite enabled (EmeraudeBaseUnitTests).")

	include(FetchContent)
	include(GoogleTest)

	FetchContent_Declare(googletest GIT_REPOSITORY https://github.com/google/googletest.git GIT_TAG v1.17.0)

	if ( NOT EMERAUDE_USE_STATIC_RUNTIME )
		set(gtest_force_shared_crt On CACHE BOOL "" FORCE)
	endif ()

	FetchContent_MakeAvailable(googletest)

	# gtest is instrumented like the tests. ASan: gtest shares std::vector instances with them, and libc++'s container
	# annotations need both sides instrumented, or its registry reads as a heap-buffer-overflow at static initialisation
	# (macOS). TSan and MSan must see every memory access of the process: gtest's own locks and buffers included.
	if ( _emeraudeSanitizerList )
		foreach ( gtestTarget IN ITEMS gtest gtest_main gmock gmock_main )
			if ( TARGET ${gtestTarget} )
				target_compile_options(${gtestTarget} PRIVATE ${_emeraudeSanitizerCompileOptions})
			endif ()
		endforeach ()
	endif ()

	add_executable(EmeraudeBaseUnitTests ${EMERAUDE_BASE_TEST_SOURCES})

	# The system libc++ is not instrumented: its half-seen container annotations are false positives (macOS).
	if ( _emeraudeUseASAN AND APPLE )
		target_sources(EmeraudeBaseUnitTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/Testing/AsanDefaultOptions.cpp)
	endif ()

	emeraude_base_target_enable_pch(EmeraudeBaseUnitTests "${EMERAUDE_BASE_STL_PCH_HEADERS}")

	set_target_properties(EmeraudeBaseUnitTests PROPERTIES
		C_STANDARD ${EMERAUDE_C_VERSION} C_STANDARD_REQUIRED On C_EXTENSIONS Off
		CXX_STANDARD ${EMERAUDE_CXX_VERSION} CXX_STANDARD_REQUIRED On CXX_EXTENSIONS Off
	)

	target_compile_definitions(EmeraudeBaseUnitTests PRIVATE ${EMERAUDE_COMPILE_DEFINITIONS})
	# Bake the fixture directory so the test binary is working-directory independent
	# (ctest, IDE run configs and direct runs all behave the same). Constants.hpp
	# consumes it to build every asset path; tmp_* outputs land there too (gitignored).
	target_compile_definitions(EmeraudeBaseUnitTests PRIVATE EMERAUDE_TESTS_ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/resources/assets")
	target_compile_definitions(EmeraudeBaseUnitTests PRIVATE EMERAUDE_TESTS_SOUNDFONT="${CMAKE_CURRENT_SOURCE_DIR}/dependencies/tinysoundfont/examples/florestan-subset.sf2")
	target_compile_options(EmeraudeBaseUnitTests PRIVATE ${EMERAUDE_COMPILE_OPTIONS})
	target_link_libraries(EmeraudeBaseUnitTests PRIVATE emeraude::base gtest_main)

	# Heavy PixelFactory tests can run against a much larger source image (8160x6144
	# instead of the default 1200x800). Off by default to keep the suite fast; the
	# switch (path + expected dimensions) lives in src/Testing/Constants.hpp.
	option(EMERAUDE_TESTS_USE_EXTRA_LARGE_RGB "Use the 8160x6144 image for heavy PixelFactory tests (default 1200x800)." Off)

	if ( EMERAUDE_TESTS_USE_EXTRA_LARGE_RGB )
		target_compile_definitions(EmeraudeBaseUnitTests PRIVATE EMERAUDE_TESTS_USE_EXTRA_LARGE_RGB)
	endif ()

	enable_testing()
	# No WORKING_DIRECTORY needed: fixture paths are absolute via EMERAUDE_TESTS_ASSETS_DIR.
	gtest_discover_tests(EmeraudeBaseUnitTests)
endif ()

#######################################################################
## Benchmarks
# "Ave robustus!" A.5 — performance is benchmark-gated: no optimization lands without a
# before/after measurement proving the gain. Google Benchmark is a test-only dependency
# (like gtest), built into a separate EmeraudeBaseBenchmarks target. OFF by default and
# NEVER part of the ctest correctness pass (benchmarks are slow and run on demand).
# Build it in Release for trustworthy numbers (a Debug build of the benchmark lib warns).
if ( EMERAUDE_ENABLE_BENCHMARKS )
	message(STATUS "[EmeraudeBase] Google Benchmark suite enabled (EmeraudeBaseBenchmarks).")

	include(FetchContent)

	# Pull only the library — skip its own tests, install rules and gtest dependency.
	set(BENCHMARK_ENABLE_TESTING Off CACHE BOOL "" FORCE)
	set(BENCHMARK_ENABLE_GTEST_TESTS Off CACHE BOOL "" FORCE)
	set(BENCHMARK_ENABLE_INSTALL Off CACHE BOOL "" FORCE)
	set(BENCHMARK_INSTALL_DOCS Off CACHE BOOL "" FORCE)

	FetchContent_Declare(googlebenchmark GIT_REPOSITORY https://github.com/google/benchmark.git GIT_TAG v1.9.1)
	FetchContent_MakeAvailable(googlebenchmark)

	add_executable(EmeraudeBaseBenchmarks ${EMERAUDE_BASE_BENCHMARK_SOURCES})
	emeraude_base_target_enable_pch(EmeraudeBaseBenchmarks "${EMERAUDE_BASE_STL_PCH_HEADERS}")

	set_target_properties(EmeraudeBaseBenchmarks PROPERTIES
		C_STANDARD ${EMERAUDE_C_VERSION} C_STANDARD_REQUIRED On C_EXTENSIONS Off
		CXX_STANDARD ${EMERAUDE_CXX_VERSION} CXX_STANDARD_REQUIRED On CXX_EXTENSIONS Off
	)

	target_compile_definitions(EmeraudeBaseBenchmarks PRIVATE ${EMERAUDE_COMPILE_DEFINITIONS})
	target_compile_options(EmeraudeBaseBenchmarks PRIVATE ${EMERAUDE_COMPILE_OPTIONS})
	target_link_libraries(EmeraudeBaseBenchmarks PRIVATE emeraude::base benchmark::benchmark benchmark::benchmark_main)
endif ()
