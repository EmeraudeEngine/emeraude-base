# SourceIncludeResolver — one text from a source file and its includes

`src/SourceIncludeResolver.{hpp,cpp}`, tests `src/Testing/test_SourceIncludeResolver.cpp`. Added 2026-12-23 for the
engine's shader files (engine `docs/subsystems/saphir/28-shader-sources-as-files.md`).

It works before the compiler, not inside it: one pass gives the text, the list of its files, and a stable thing to hash.
It does not read the disk: a `Reader` gives the content of a path.

| Function | What it does |
|---|---|
| `resolve(rootPath, reader, error, refusedWords)` | The assembled text and its files, or a refusal with the file, the line and the reason |
| `restoreGeneratedLines(code)` | After the text was embedded in a generated one: the lines that follow it get their real numbers back |
| `Translator{code}.translate(message)` | `ERROR: 1234:3: …` (glslang) → `ERROR: Common/Noise.glsl:3: …`, and the line in the whole text |

## The rules

- An include is `#include "path"` at the beginning of a line, outside a comment and a continued line. The path is relative
  to one root, whatever the including file; `IO::confinedPath()`, no backslash, no control character.
- **A repeated file is guarded, not dropped** (`#ifndef EMEN_FILE_<number>`): the resolver does not evaluate `#if`, so the
  first include may be in a branch the preprocessor removes. A cycle is refused, even in an inactive branch.
- **A file's number comes from its path** (FNV-1a), not from its order: the same input gives the same text at every launch,
  which a disk cache keyed by the text needs. Two paths with the same number are refused.
- **The macros of the files end with them**: an `#undef` for each name they define, once, sorted, before the generated text that
  follows. Without it, an author's `#define N 4` rewrote the engine's own `N` (2026-12-24). A name defined in an inactive branch
  is undefined too, which is harmless; a name starting with `GL_` is left to the compiler, which refuses it.
- **Refused words** (optional, none by default): `RefusedWord{word, reason}`, a whole identifier outside the comments, answered with
  `main.glsl:3: 'layout' is refused: <reason>`. It guards against a mistake, not against malice: the preprocessor is not run, two
  halves pasted by a macro are not seen.
- Limits, all refusals: 1 MiB a file, 4 MiB in all, 32 levels, 1024 emitted files, 512 bytes a path, a NUL byte, a
  comment left open, and what the macros make (below). The byte-order mark and the `\r` are removed.

## What the macros make (`SourceMacroMeter`)

`src/SourceMacroMeter.{hpp,cpp}`, 8 tests `SourceMacroMeter.*`. Added 2026-12-27 (owner decision: a limit counted before the compiler, not a
patch of glslang nor a compilation in another process, which is what Unreal and Unity do).

The limits above hold for the text, not for what the macros make of it. `#define A1 A0 A0`, `#define A2 A1 A1`… doubles at each line, and
so does `F(F(F(x)))` when `F` uses its argument twice. Measured on glslang 16.6 (i9-14900K, Release, preprocess + parse + SPIR-V):

| Words made | Time | Memory |
|---|---|---|
| 0.6 million (16 levels) | 0.3 s | 226 MiB |
| 2.4 million (18 levels) | 1.1 s | 827 MiB |
| 9.4 million (20 levels) | 4.3 s | 3.2 GiB |

At its end `resolve()` expands the macros the way glslang does, without keeping the text, and stops at **262 144 words** (`MaxExpandedWords`,
about 0.1 s and 100 MiB for the compiler) or at **128 nested calls** (`MaxNesting`; glslang stops at 200): `main.glsl:33: the macros make more than
262144 words at 'A30', the compiler would take all the memory`. The count itself takes at most a few milliseconds, nothing without macros.

- The conditions are not evaluated: a line of an inactive branch counts, a macro defined several times counts for the sum of its definitions. A
  file included twice counts once (its guard).
- **It follows glslang where glslang leaves the C standard**: a word taken as an argument may be expanded again. With the C rule the count was
  500 times too small on macros that name each other.
- Proof (2026-12-27): random macros given to both, some 18 000 texts glslang accepts, never fewer words counted than glslang wrote; of 72 refused
  texts tried, 64 took it over 1 s or 1 GiB.
- ⚠️ **Not covered**: a text glslang refuses can still make it loop in its own error recovery (one random text in 3300: macros that all name each
  other, with a misplaced `##`). Nor the macros of the generated text around the files.

## How a line is read

`CodeTracker` (in the `.cpp`) gives the code of a line without its comments, as a preprocessor sees it: a backslash or an open comment
continues it, also in the middle of a word or of a `/*`. The includes, the macros and the refused words all read that text. The words
are cut by `src/SourceText.hpp`, shared with `SourceMacroMeter`.

## ⚠️ Trap

The guard lines emitted before an included file are numbered as the next lines of the INCLUDING file. The first version of
`Translator::translate()` placed an error of line 3 on one of them; the lines between a file marker and its `#line` are skipped
now (test `MessagesNameTheFileAndItsLine`).
