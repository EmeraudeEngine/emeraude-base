---
id: 2027-01-02-i9-14900k-composed-text-cost
title: What joining a letter to its mark and keeping a fallback character inside its line cost a text
date: 2027-01-02
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, one thread pinned to a performance core"
    os: "Debian 13, Linux 7.2.9"
    driver: "none (no GPU involved)"
build: Release (GCC 14.2.0, -O3 -DNDEBUG, the include paths and definitions of the base's own Release tree)
heads:
  emeraude-base: develop@3afa85c (before), the same + the working tree of the lot (after, not committed when run)
idle: false (load average 1 to 2, no build, no test; two other graphical applications open)
supersedes: []
tags: [pixelfactory, text, font, unicode, cost]
---

# What joining a letter to its mark and keeping a fallback character inside its line cost a text

## Goal

`TextProcessor` now looks at the character after each one (does it compose?), and measures the consecutive characters of a
fallback font before it draws them. What does a text pay that needs neither?

## Setup

- One program built twice, against the former `TextProcessor.hpp` and the new one, the same library.
- `Joystick.Bold.ttf` at 16 pixels, GNU Unifont as the fallback font; a text of about 1000 bytes on a picture of 640 x 480, RGBA.
- Plain ASCII; French, accented; Japanese, every character from the fallback font and nothing to compose.
- 200 drawings a pass, the median of 15 passes; three launches of each side, in turn.

## Results

Nanoseconds per character, the medians of the three launches:

| | Before | After | Difference |
|---|---|---|---|
| ASCII | 922.4 / 920.9 / 919.7 | 929.7 / 930.1 / 930.6 | +1.0 % |
| French | 957.4 / 957.8 / 953.7 | 967.5 / 970.9 / 971.8 | +1.4 % |
| Japanese | 2291.5 / 2278.2 / 2283.3 | 2342.3 / 2346.0 / 2348.4 | +2.8 % |

## Observations

- 10 ns for a plain character, 62 ns for one of a fallback font (asked twice: once measured, once drawn), beside 0.9 to 2.3 µs
  of blending. Nothing to gain there.
- Measured again on the final form of `Unicode::compose()` (one search of the table rewritten; three launches, load average 5.6
  still falling after a build): ASCII 930.0 / 929.7 / 928.9, French 971.9 / 969.7 / 965.1, Japanese 2340.2 / 2343.2 / 2340.8. The same.

## References

- `docs/subsystems/source-tree/55-pixelfactory-unicode-text.md`; the run `2027-01-02-i9-14900k-unicode-text-cost` (another program:
  its numbers are not comparable with these).
