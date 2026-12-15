# Comments from tests/GlyphTests.cpp

Every comment taken out of `tests/GlyphTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "GlyphLogic.h"`:

GlyphLogic.h: the controllers' glyphs, NVVR's atlas brought across.

**Line 32**, before `for (unsigned i = 1; i < static_cast<unsigned>(Glyph::Count); ++i) {`:

Each glyph its own name: the game's image loader knows each by it (HintImages.cpp, NGVR_Glyph_<name>).

**Line 37**, before `for (unsigned i = 1; i < static_cast<unsigned>(Glyph::Count); ++i) {`:

Each glyph its own cell, inside the atlas.

**Line 50**, before `CHECK(a[0] == 255 && a[1] == 255 && a[2] == 255);`:

White everywhere, the shape in alpha.

**Line 52**, before `CHECK(At(a, Glyph::A, 32, 4) > 0.9f && At(a, Glyph::A, 1, 1) < 0.05f);`:

A disc: solid near its rim, clear in the corners, the letter cut from its middle.

**Line 54**, after `CHECK(At(a, Glyph::X, 32, 32) < 0.1f);`: the X's crossing, cut out

**Line 55**, before `CHECK(At(a, Glyph::RT, 6, 32) > 0.9f && At(a, Glyph::RT, 32, 4) < 0.05f && At(a, Glyph::RT, 32, 60) < 0.05f);`:

The trigger's slab: solid at its ends, clear above and below it, the letters cut.

**Line 59**, before `CHECK(At(a, Glyph::RPad, 32, 3) > 0.9f && At(a, Glyph::RPad, 32, 9) < 0.1f && At(a, Glyph::RPad, 32, 15) > 0.9f);`:

The wands' pad: a ring, a gap, a disc with its letter cut; the menu button: the slab's outline with bars on the hand's side.

**Line 61**, after `CHECK(At(a, Glyph::LPad, 27, 32) < 0.1f && At(a, Glyph::LPad, 44, 32) > 0.9f);`: the L's stem cut, the disc beside it

**Line 62**, after `CHECK(At(a, Glyph::LMenu, 18, 23) > 0.9f && At(a, Glyph::LMenu, 18, 27) < 0.1f && At(a, Glyph::LMenu, 29, 32) < 0.1f);`: a bar, between two, past them

**Line 63**, after `CHECK(At(a, Glyph::RMenu, 45, 32) > 0.9f && At(a, Glyph::RMenu, 34, 32) < 0.1f && At(a, Glyph::RMenu, 4, 32) > 0.9f);`: a bar, before them, the outline

**Line 64**, before `CHECK(At(a, Glyph::DUp, 32, 10) > 0.9f && At(a, Glyph::DUp, 32, 54) < 0.1f && At(a, Glyph::DUp, 10, 32) < 0.1f);`:

The d-pad: the pressed arm filled, the others outlined, clear in their middles.

**Line 68**, after `CHECK(At(a, Glyph::DUp, 23, 54) > 0.9f && At(a, Glyph::DUp, 1, 1) < 0.05f);`: the down arm's outline; clear outside the cross

**Line 69**, before `for (const Glyph g : { Glyph::LPadCentre, Glyph::RPadCentre, Glyph::LPadEdge, Glyph::RPadEdge, Glyph::PadUp, Glyph::PadDown, Glyph::PadLeft, Glyph::Pa`:

The pad's regions: the rim; the centre filled with its letter cut; the band filled round an empty middle; one quarter of the band.

**Line 77**, after `CHECK(At(a, Glyph::PadUp, 42, 42) < 0.1f);`: no corner of the band but its own quarter's

**Line 78**, before `for (unsigned i = 1; i < static_cast<unsigned>(Glyph::Count); ++i) {`:

Every glyph has something in it, and none fills its cell.

**Line 83**, before `{`:

One glyph's premultiplied mips: the top level the atlas's cell, its colour its alpha; the 1x1 the cell's mean coverage.
