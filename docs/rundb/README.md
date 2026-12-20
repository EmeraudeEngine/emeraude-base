# docs/rundb/ — one file, one run

emeraude-base's run database: one Markdown file per measurement or validation run of this library's code (a
benchmark, a peer's verification on another machine, a comparison against a reference implementation), re-readable
months later — which build, which machine, which compiler, which numbers. A run grows obsolete as the code changes;
the drift between runs is what reveals the points of attention. A run that exercises the engine's code (a physics
bench, a rendering measurement) belongs to emeraude-engine's `docs/rundb/`, even when the change was made here.

## The rule

- **One file = one run.** Name: `YYYY-MM-DD-<platform>-<subject>.md`, lowercase kebab-case. `<platform>` is the
  hardware under test (`i9-14900k`, `apple-m6`, `rtx-3500-ada`, `rpi5`), or `multi` for a run across several.
- **Machines are described by their hardware only**: CPU, RAM, GPU, OS, compiler, driver. Never a host name, a login,
  a person's name, a LAN address or a user path. This repository is public: never a downstream application's name
  either.
- **Frozen once written**: never edited, never deleted. A newer run on the same subject names the old one in
  `supersedes:`; a mistake found later is a NEW run file that says so.
- **A measurement is a Release build**, on every OS. A routine green test suite or a plain build gets no file.
- **The rundb is history, not knowledge**: a trap or a decision a run reveals is ALSO written into the topic document
  or `docs/caution-points.md`, which link back to the run file.
- English only.

## Front-matter (mandatory)

```yaml
---
id: 2026-12-17-multi-correctly-rounded-trig-refactor-check   # == file name
title: What the run answers, in one line
date: 2026-12-17
kind: validation             # measurement | validation | ab | test-series
machines:                    # one entry per machine, hardware only
  - hardware: "Intel Core i9-14900K, 128 GB"
    os: "Debian 13, GCC 14"
    driver: "-"
build: Release
heads:                       # every repository involved, read from git log -1
  emeraude-base: develop@<sha>
idle: true
supersedes: []
tags: []
---
```

Body: `# <title>`, then **Goal**, **Setup** (exact commands, options, inputs), **Results** (the raw numbers, exact
output lines), **Observations**, **References** (items, commits, topic documents, earlier runs).

## The runs

| Run | Subject |
|---|---|
| [`2026-12-17-multi-correctly-rounded-trig-refactor-check.md`](2026-12-17-multi-correctly-rounded-trig-refactor-check.md) | The correctly rounded float trigonometry after its clang-tidy refactor: still identical to CORE-MATH's C on every float, the same hash on Linux, macOS and Windows |
| [`2026-12-19-rpi5-base-suite-linux-arm64.md`](2026-12-19-rpi5-base-suite-linux-arm64.md) | The base suite on Linux arm64 (GCC 14), first run: four failures, three of them from GCC's default FP contraction |
| [`2026-12-19-rpi5-base-suite-static-analysis-fixes.md`](2026-12-19-rpi5-base-suite-static-analysis-fixes.md) | The base suite on Linux arm64 after the two static-analysis fixes (5fa51ae): green |
| [`2026-12-19-rpi5-portable-trig-migration.md`](2026-12-19-rpi5-portable-trig-migration.md) | The base's trigonometry through the portable wrappers: what moves, option Off and On (Linux arm64) |
| [`2026-12-20-i7-13850hx-msvc-ucrt-exp-log-pow.md`](2026-12-20-i7-13850hx-msvc-ucrt-exp-log-pow.md) | MSVC's exp / log / pow / tanh against the correctly rounded value: the float domain and the base's real inputs |
| [`2026-12-20-multi-correctly-rounded-inverse-trig.md`](2026-12-20-multi-correctly-rounded-inverse-trig.md) | The CORE-MATH acos / asin / atan port against the original on every float, GCC (arm64) and Clang (x86-64) |
| [`2026-12-20-multi-portable-trig-three-os.md`](2026-12-20-multi-portable-trig-three-os.md) | The trigonometry migration on Linux, Windows and macOS: the golden fingerprints and the city replay |
| [`2026-12-20-rpi5-threadpool-speedup-floor.md`](2026-12-20-rpi5-threadpool-speedup-floor.md) | ThreadPool.ParallelPixmapDrawing against its 1.10 floor, idle and under load (Raspberry Pi 5) |
| [`2026-12-20-multi-correctly-rounded-exp-log-pow.md`](2026-12-20-multi-correctly-rounded-exp-log-pow.md) | Correctly rounded exponentials, logarithms, powers and tanh — the CORE-MATH port against the original on every float, GCC arm64 and Clang x86-64 |
| [`2026-12-20-i7-13850hx-msvc-correctly-rounded-exp-log-pow.md`](2026-12-20-i7-13850hx-msvc-correctly-rounded-exp-log-pow.md) | The exponentials' port on Windows (MSVC 19.44): the goldens bit for bit, and a float-domain sweep with an exact check, 0 result not correctly rounded |
