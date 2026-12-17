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
