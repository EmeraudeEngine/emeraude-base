---
id: text-shaping-and-right-to-left
title: A text is drawn character after character — Arabic is not joined and runs from left to right, Indic syllables are not composed
status: open
priority: unranked
scope: src/PixelFactory (TextProcessor, TrueTypeFace)
opened: 2027-01-02
tags: [text, font, unicode, parity]
---

# A text is drawn character after character — no shaping, no right-to-left order

## Why

`TextProcessor` draws the whole of Unicode since 2027-01-02, one character after another from left to right. Three families
of scripts need more:

- Arabic, Hebrew, Syriac: written from right to left, and mixed with numbers and Latin words that are not (UAX #9);
- Arabic, Syriac, Mongolian: the form of a letter depends on its neighbours;
- Devanagari, Bengali, Tamil, Khmer and their family: the signs of a syllable are reordered and merged.

Unreal Engine's Slate shapes such a text ("Full Shaping", chosen by the reading direction of the text). Unity 6 has it in its
Advanced Text Generator (HarfBuzz, ICU, FreeType), an option of UI Toolkit. The cascade is BELOW both.

## What remains

1. The owner's go, and which scripts.
2. Shaping: HarfBuzz is already in the ext-deps archive (`libharfbuzz.a`), linked by nothing yet. It gives positioned glyph
   INDICES for a run of characters: `TrueTypeFace::render()` takes an index already, `GlyphCache` is keyed by character and would
   need a key by index.
3. The order: the bidirectional algorithm (UAX #9), from a library (SheenBidi, FriBidi: read the licence) or ICU.
4. It would also give the pair adjustments of the OpenType GPOS table, and the exact place of the combining marks.

## ⚠️ Traps

- A run is shaped with ONE font: the fallback fonts split the text into runs before the shaping.
- The row breaks are decided on the shaped widths, in the logical order, and the order of display is applied to each row.
- HarfBuzz's symbols must not leave the binary (`docs/agents/05-3b-third-party-symbols-must-never-leave-the-binary-that-link.md`).

## References

- `docs/subsystems/source-tree/55-pixelfactory-unicode-text.md`; HarfBuzz, https://harfbuzz.github.io/.
- https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/SlateCore/ETextShapingMethod ;
  https://docs.unity3d.com/6/Documentation/Manual/UIE-advanced-text-generator.html .
