## PixelFactory: a text in Unicode (2027-01-02)

Every `std::string` of the cascade is UTF-8. `TextProcessor::write()` used each BYTE as the index of a cell: "é" came out as
two wrong characters, a word was measured too wide, and nothing beyond Latin-1 could be drawn. It now draws characters.

Owner decisions, 2027-01-02: the whole of Unicode, rendered on demand from a font file; an empty box for a missing
character and for each damaged sequence, then the text goes on; the fallback fonts belong to the application, the engine
gives the mechanism.

### The path of a character

`String::decodeUTF8(text, offset)` gives one character and moves the offset. It is the cascade's ONE decoder (`utf8ToUTF16()`
is built on it): strict (RFC 3629), one U+FFFD for each maximal damaged part, as the Unicode Standard recommends (§ 3.9,
"U+FFFD Substitution of Maximal Subparts"). `TextProcessor::findGlyph()` then asks, in order:

1. the 256 cells of the font at this size (`ASCIIGlyphArray::find()`), rendered once at the load: no lock, no allocation;
2. the font's own file, for a character without a cell (`Font::findGlyph()`, which renders it at its first use);
3. a typographic space no font has: the font's space (U+3000: a blank as wide as the line is high);
4. the fallback fonts, in their order (`TextProcessor::setFallbackFonts()`), at the size and on the baseline of the font;
5. nothing: the box of a missing character (`ASCIIGlyphArray::missingGlyph()`), the engine's own, the same for every font.

| Piece | Role |
|---|---|
| `Unicode.hpp` | `isControl()`, `isSpace()`, `isDefaultIgnorable()`, `isCombiningMark()`, `ReplacementCharacter` |
| `PixelFactory/TrueTypeFace` | an open font file, kept in memory: renders any character at any size in [1, 256]; its own lock |
| `PixelFactory/GlyphCache` | the characters already rendered, by size and character; its own lock |
| `PixelFactory/Glyph` | a character ready to be drawn: shared pixels, place from the pen and the baseline, advance |
| `PixelFactory/Font` | the cells of each size read, and the file behind them |

### The rules of the layout

- **The cells are Windows-1252**, not Latin-1: 80 to 9F hold œ, €, the curved quotes, the long dashes. The engine's default
  font is drawn that way. Five cells are undefined; a C1 control code never shows the cell of its number.
- **A cell the font file lacks is declared absent** (`setAbsentCells()`), so that the fallback fonts are asked. Before, it held
  the font's own box. A space is never absent.
- **A combining mark** is drawn over the character before it and takes no width. One that no font has is a box of its own:
  over its letter, it would hide it.
- **What leaves no trace**: the ignorable characters (joiners, soft hyphen, byte order mark, variation selectors) and `\r`.
- **A fixed-width font keeps its grid**: a character wider than a cell takes two, centred (an ideograph, as in a terminal).
  The cell is as wide as the widest ASCII or Latin-1 letter; a wider punctuation mark takes two cells.
- **Pair adjustments** are those of the font itself, never between two fonts.

### Threads and memory

- Several threads may draw with one font: the cells are immutable once read, the face and the cache have a lock each. A
  character missed by two threads at once is rendered twice, and one of the two is kept.
- The cache holds 4 MiB at most (`GlyphCache::MaxBytes`, about 11 000 ideographs of 16 pixels), then starts again empty. A
  `Glyph` already given stays valid: it shares its pixels. A missing character is kept too, so that it is searched once.
- The file stays in memory as long as the font (5.3 MB for GNU Unifont); `Font::bytes()` counts both.

### The tables

`Unicode.cpp` holds 17 ranges of ignorable characters and 339 of combining marks, from the Unicode Character Database 15.1.0:
`DerivedCoreProperties.txt` (`Default_Ignorable_Code_Point`) and the categories Mn and Me, without the ignorable ones. A
`static_assert` proves them sorted, a binary search reads them. To update them: the categories come from Python's
`unicodedata` (its `unidata_version` is the version of the table), the ignorable ranges from the file above; merge the
neighbours, sort, paste.

### Known gaps, against Unreal Engine 5 (Slate) and Unity (TextMesh Pro)

Equal: fonts rendered on demand, an ordered fallback list, a box for a missing character, a bounded cache. Below:

- **No shaping and no right-to-left order**: Arabic letters are not joined and run from left to right, an Indic syllable is
  not composed. Slate and Unity 6's Advanced Text Generator do both. Item `text-shaping-and-right-to-left`.
- No colour emoji: a font file is read as outlines, in one colour.
- The lines break at spaces only: a Japanese or Chinese text is cut where the row ends (it has no space), which ignores the
  characters that may not start a line (UAX #14).
- A letter followed by its mark is not replaced by the composed letter (no NFC): the mark is drawn at the font's own place,
  which may touch a capital.
- Kerning reads the legacy 'kern' table only (`docs/caution-points.md` § *a TrueType font kerns its pairs*).
- A chars map must follow the layout above. One laid out in CP437 shows wrong accents, one in pure Latin-1 shows whatever its
  cells 80 to 9F hold in place of œ or €: nothing in the picture tells them apart.

### Proof

- `String.decodeUTF8EveryLength` and `decodeUTF8DamagedSequence`; `Unicode.*`; `PixelFactoryFont.everyCellKnowsItsCharacter`, `aCharacterIsRenderedOnce`,
  `theKeptCharactersAreBounded`, `severalThreadsShareAFont` (ThreadSanitizer); `PixelFactoryTextProcessor.anAccentedLetterIsOneCharacter`
  and `accentedWordsWrapByTheirCharacters` (both failed on the former code), `aMissingOrDamagedCharacterIsOneBox`,
  `aCharsMapIsReadAsWindows1252`, `aFallbackFontGivesTheMissingCharacter`, `aFixedWidthFontGivesAnIdeographTwoCells`, `aCombiningMarkIsDrawnOverItsLetter`,
  `invisibleCharactersLeaveNoTrace`, `anyBytesAreAText` (500 random byte strings, ASan / UBSan).
- The cost beside the former code: run `2027-01-02-i9-14900k-unicode-text-cost`.
- The test font `resources/assets/Unifont.Subset.otf` holds nine characters of GNU Unifont 17.0.04 (SIL OFL 1.1, its licence
  beside it): a mark, a Thai vowel, an ideograph, which the other test font lacks.
