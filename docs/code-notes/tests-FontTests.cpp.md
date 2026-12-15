# Comments from tests/FontTests.cpp

Every comment taken out of `tests/FontTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "FontLogic.h"`:

FontTests.cpp - a Flash font made up here, read back and rebuilt as TrueType, then read by stb_truetype as ImGui reads it: each code
finds its own glyph, with its box, advance and hole. Also FontConfig.txt's map and a general BA2's index.

**Line 17**, before `struct BitWriter`:

MSB-first bit fields, as Flash packs them.

**Line 33**, before `struct Step { char kind; std::int32_t x, y, cx, cy; };   // 'M' move, 'L' line, 'Q' curve through (cx, cy)`:

A glyph's shape in font units, y up as TrueType has it; written in Flash's twentieths with y down.

**Line 66**, before `static Bytes DefineFont3(const std::string& a_name, const std::vector<TestGlyph>& a_glyphs, std::uint16_t a_ascent, std::uint16_t a_descent)`:

A DefineFont3 tag's body: wide offsets and codes, with layout.

**Line 90**, before `static Bytes Movie(const Bytes& a_tag)`:

A movie body: an empty frame rectangle, rate and count, the tag, the end.

**Line 103**, before `{`:

Bits: MSB first, signed fields sign-extended, past the end marked.

**Line 115**, before `{ 'O', 700, { { 'M', 0, 0, 0, 0 }, { 'L', 600, 0, 0, 0 }, { 'L', 600, 600, 0, 0 }, { 'L', 0, 600, 0, 0 }, { 'L', 0, 0, 0, 0 },`:

A square with a square hole, the hole drawn the other way round, as the game's fonts draw holes.

**Line 121**, before `const auto fonts = font::FontsIn(body);`:

Read back.

**Line 139**, before `{`:

A compressed movie: CWS, zlib after the header.

**Line 150**, before `const Bytes ttf = font::BuildTrueType(f);`:

Rebuilt as TrueType and read by stb_truetype.

**Line 161**, before `CHECK(stbtt_GetCodepointBox(&info, 'A', &x0, &y0, &x1, &y1) && x0 == 0 && y0 == 0 && x1 == 500 && y1 == 700);`:

Each code's own glyph: the first build put every glyph one along, so 'Q' drew 'R'.

**Line 169**, before `{`:

Drawn: the square solid, the O's middle empty and its ring solid.

**Line 178**, after `CHECK(o[(h / 2) * w + w / 2] == 0 && o[(h / 2) * w + 10] == 255 && o[10 * w + w / 2] == 255);`: the hole, and the ring round it

**Line 182**, before `{`:

FontConfig.txt: the alias's font, a name that isn't an alias as it is, and the movies.

**Line 191**, before `{`:

A general BA2: the header, 36-byte entries, then the names; found without case, / or \.
