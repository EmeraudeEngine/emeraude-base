# SourceIncludeResolver — one text from a source file and its includes

`src/SourceIncludeResolver.{hpp,cpp}`, tests `src/Testing/test_SourceIncludeResolver.cpp`. Added 2026-12-23 for the
engine's shader files (engine `docs/subsystems/saphir/28-shader-sources-as-files.md`).

It works before the compiler, not inside it: one pass gives the text, the list of its files, and a stable thing to hash.
It does not read the disk: a `Reader` gives the content of a path.

| Function | What it does |
|---|---|
| `resolve(rootPath, reader, error)` | The assembled text and its files, or a refusal with the file, the line and the reason |
| `restoreGeneratedLines(code)` | After the text was embedded in a generated one: the lines that follow it get their real numbers back |
| `Translator{code}.translate(message)` | `ERROR: 1234:3: …` (glslang) → `ERROR: Common/Noise.glsl:3: …`, and the line in the whole text |

## The rules

- An include is `#include "path"` at the beginning of a line, outside a comment and a continued line. The path is relative
  to one root, whatever the including file; `IO::confinedPath()`, no backslash, no control character.
- **A repeated file is guarded, not dropped** (`#ifndef EMEN_FILE_<number>`): the resolver does not evaluate `#if`, so the
  first include may be in a branch the preprocessor removes. A cycle is refused, even in an inactive branch.
- **A file's number comes from its path** (FNV-1a), not from its order: the same input gives the same text at every launch,
  which a disk cache keyed by the text needs. Two paths with the same number are refused.
- Limits, all refusals: 1 MiB a file, 4 MiB in all, 32 levels, 1024 emitted files, 512 bytes a path, a NUL byte, a
  comment left open. The byte-order mark and the `\r` are removed.

## ⚠️ Trap

The guard lines emitted before an included file are numbered as the next lines of the INCLUDING file. The first version of
`Translator::translate()` placed an error of line 3 on one of them; the lines between a file marker and its `#line` are skipped
now (test `MessagesNameTheFileAndItsLine`).
