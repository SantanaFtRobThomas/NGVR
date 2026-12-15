# Comments from src/FontLogic.h

Every comment taken out of `src/FontLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <algorithm>`:

FontLogic.h - the game's own UI font for ImGui. The game keeps its fonts as Flash fonts inside Interface\fonts_en.swf (DefineFont3
tags, named by Interface\FontConfig.txt: "$MAIN_Font" is "Roboto Condensed"). Their outlines are quadratic curves, as TrueType's
are, so each one is rebuilt here as a small TrueType font that ImGui loads from memory. Nothing is written to disk. Also the two
readers that find the files: FontConfig.txt's map, and a general BA2 archive's index. No game or graphics types; the zlib inflater
is passed in.

**Line 21**, before `using Inflate = std::function<bool(std::span<const std::uint8_t> a_in, std::size_t a_size, Bytes& a_out)>;`:

zlib: a_in to exactly a_size bytes, or false.

**Line 27**, after `bool on = true;`: on the outline; false: a quadratic curve's control point

**Line 43**, after `std::int32_t ascent = 0, descent = 0, leading = 0;`: descent counted down from the baseline, as Flash has it

**Line 47**, before `class Bits`:

---- Reading a Flash movie ----

**Line 49**, before `class Bits`:

MSB-first bit fields, as Flash packs them. Reading past the end sets bad and gives 0.

**Line 85**, before `inline std::optional<Bytes> MovieBody(std::span<const std::uint8_t> a_file, const Inflate& a_inflate)`:

The movie after its 8-byte header: as it is (FWS) or inflated (CWS). LZMA (ZWS) isn't read.

**Line 99**, before `inline std::vector<Contour> ShapeContours(std::span<const std::uint8_t> a_tag, std::size_t a_at, std::int32_t a_scale, bool& a_bad)`:

One glyph's shape: its edges, from Flash's coordinates (a_scale of them to a font unit, y down) to font units, y up. Each move
starts a contour. A contour's closing point, the same as its first, is dropped: TrueType closes contours itself.

**Line 157**, before `inline std::optional<Font> ReadDefineFont(std::span<const std::uint8_t> a_tag, int a_code)`:

A DefineFont3 (tag 75, coordinates at 20 to a unit) or DefineFont2 (tag 48, at 1) tag's body, or nothing if it doesn't read.

**Line 200**, before `inline std::vector<Font> FontsIn(std::span<const std::uint8_t> a_body)`:

Every font a movie body holds, in order.

**Line 225**, before `class Writer`:

---- Writing TrueType ----

**Line 251**, before `inline Bytes BuildTrueType(const Font& a_font)`:

A TrueType font of a_font's glyphs: glyph 0 empty (.notdef), then each glyph in code order, mapped from its code by a format 4
cmap. The tables are the ones stb_truetype, and so ImGui, reads: cmap, glyf, head, hhea, hmtx, loca, maxp; no hinting and no
checksums, which it doesn't check.

**Line 268**, after `std::vector<std::pair<std::int32_t, std::int32_t>> metrics{ { a_font.unitsPerEm / 2, 0 } };`: advance and left side bearing

**Line 301**, after `{`: cmap: one format 4 subtable, Windows Unicode BMP. Runs of codes whose glyphs follow on make one segment each, then 0xFFFF's.

**Line 316**, after `w.U16(3); w.U16(1); w.U32(12);`: Windows, Unicode BMP, at 12

**Line 381**, before `struct FontConfig`:

---- Finding the files ----

**Line 383**, before `struct FontConfig`:

FontConfig.txt: the font an alias such as "$MAIN_Font" maps to ("Roboto Condensed"), or the name itself if it isn't an alias. And
the movies the fonts come from, its fontlib lines, in order.

**Line 388**, after `std::vector<std::pair<std::string, std::string>> map;`: alias, font

**Line 425**, before `struct ArchiveEntry`:

A general BA2's entry: where its bytes are, packed (zlib) or not.

**Line 440**, before `inline std::optional<ArchiveEntry> FindInArchive(const std::function<bool(std::uint64_t, std::size_t, std::uint8_t*)>& a_read, std::string_view a_name`:

a_read(offset, count, out) reads the archive. The name compares without case, / as \.
