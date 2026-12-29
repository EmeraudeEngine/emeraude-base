---
id: text-processor-reads-utf-8-as-latin-1
title: TextProcessor draws a UTF-8 text byte by byte — "é" comes out as two wrong characters
status: open
priority: high
scope: src/PixelFactory (TextProcessor, Font)
opened: 2026-12-29
tags: [text, font, utf-8, defect, mobile-duel]
---

# TextProcessor draws a UTF-8 text byte by byte — "é" comes out as two wrong characters

## Why

Every `std::string` of the cascade is UTF-8. `PixelFactory::TextProcessor::write()` walks the text one `char` at a time
(`src/PixelFactory/TextProcessor.hpp:220`) and uses each byte as an index in the font's 256 cells, which hold the Latin-1 codes
(`Font.hpp`, `readTrueTypeFile()`). "é" is the bytes C3 A9: it is drawn "Ã©", and the word is measured one character too wide, so
the line breaks are wrong too. Any character beyond Latin-1 (œ, €, Greek, Cyrillic, Japanese) cannot be drawn at all.

The engine's on-screen notifications use this class. Unreal Engine 5 (Slate) and Unity (TextMesh Pro) both draw Unicode text.
The cascade is BELOW them.

Found by reading the code (2026-12-29), not by a run.

## What remains

1. A failing test first (`src/Testing/test_PixelFactoryTextPixmap.cpp`): "é" given in UTF-8 draws the cell E9, advances once, and
   wraps as one character.
2. Decode the text into code points, in the drawing AND in the measures (`wordWidth()`, `advance()`, `kernedPen()`,
   `blitCharacter()` all take a `char`). A code point under 256 uses today's cells; one beyond shows the font's missing-glyph box.
3. The characters beyond Latin-1: glyphs rendered on demand instead of a fixed table. It may become an item of its own.

To decide with the owner: what a malformed UTF-8 sequence shows (proposal: one missing-glyph box, then resume at the next valid
byte), and whether step 3 is wanted here.

## ⚠️ Traps

- `\n` and the space are tested on the byte today: keep them on the code point.
- An application that passes Latin-1 bytes on purpose would change: search for one before the change.
- Right-to-left and joined scripts need a shaping library: out of scope.

## References

- `docs/caution-points.md` (the TrueType cells: Latin-1 codes, missing-glyph box, sizes); `src/String.hpp` (`utf8ToUTF16()`,
  `isValidUTF8()`).
