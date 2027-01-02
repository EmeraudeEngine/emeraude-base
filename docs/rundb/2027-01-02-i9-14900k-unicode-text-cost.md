---
id: 2027-01-02-i9-14900k-unicode-text-cost
title: What a plain text costs once it is read as Unicode, beside the former code
date: 2027-01-02
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, one thread pinned to a performance core"
    os: "Debian 13, Linux 7.2.9"
    driver: "none (no GPU involved)"
build: Release (GCC 14.2.0, the options of the base's own Release tree)
heads:
  emeraude-base: develop@67cebea (before), the same + the working tree of the lot (after, not committed when run)
idle: true (load average 1.20, no build, no test, no other instance)
supersedes: []
tags: [pixelfactory, text, font, unicode, cost]
---

# What a plain text costs once it is read as Unicode, beside the former code

## Goal

`TextProcessor` decodes its text, asks the font for each character and keeps what a font file renders, where it read a byte and a
cell. What does a text in plain ASCII, which gains nothing from it, pay?

## Setup

- One program built twice, on the sources before and after the lot: the former `Font.cpp` and headers against the former code.
- The engine's default font (a chars map, 16 pixels); a text of 496 characters in four rows on a picture of 1280 x 72, RGBA.
- "Written": drawn 200 times. "Laid out": the same with the area outside the picture, so that every pixel is clipped.
- "Loaded": `Font::readFile(Joystick.Bold.ttf, 32, false)`, the file read and the 256 cells rendered.
- The median of 15 passes, their extremes in brackets; five launches of each side, in turn.

## Results

Microseconds, the median of the five launches:

| | Before | After | Difference |
|---|---|---|---|
| The text written | 609.6 (launches: 597.4 - 611.4) | 626.6 (launches: 626.6 - 626.8) | +2.8 % |
| The text laid out, no pixel drawn | 36.5 (36.1 - 37.0) | 40.8 (40.7 - 40.9) | +12 % |
| A font file loaded at one size | 1334 (1320 - 1343) | 1729 (1725 - 1744) | +30 % |

A text beyond the cells, with a fallback font (one launch, GNU Unifont 17.0.04, 5.3 MB): the file opened in 2.8 ms; five blocks of
Latin, Greek, Cyrillic, Japanese, Chinese, Korean and Thai at 16 and 24 pixels drawn in 1.8 ms, each character rendered once.

## Observations

- The cost is in the pixels: a character of plain text costs about 1.3 µs to blend, 0.04 µs more to be found than before. The
  engine draws its notifications twice a second at most: nothing to gain there.
- The 0.4 ms more of a font file are paid once, at its load: each character is rendered apart, then copied in its cell.
- Measured again once `readTrueTypeFile()` was split, its final form (three launches, no build running, load average 5 still
  falling): the font file 1671 to 1673 µs, the text written 625, laid out 40.8.
- The former code is not a reference of quality: it drew a wrong picture of any text out of ASCII.

## References

- `docs/subsystems/source-tree/55-pixelfactory-unicode-text.md`.
