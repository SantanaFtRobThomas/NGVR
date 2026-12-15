# Comments from src/GlyphLogic.h

Every comment taken out of `src/GlyphLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <algorithm>`:

Controller glyphs painted on the CPU into one atlas: the user's own design from NVVR (nvvr-hands/src/ButtonIconLogic.h, written
after its fork and theirs), brought across for NGVR (the play test of 2026-11-19, "Bring across the glyphs you made for NVVR").
Each glyph is coverage in alpha, white, tinted where it's drawn as text is: A B X Y as discs with the letter cut out, the
triggers as slabs with LT or RT cut out, the grips as a slab with a grip and L or R, the sticks as a ring with LS or RS.
Added for NGVR (the user, 2026-11-26: "Create glyphs for the Vive controllers and Steam Frame"): the wands' menu button as the grip's
slab with three bars and L or R, their pad as a ring round a disc with L or R cut out; the d-pad (the Steam Frame's left hand) as
a cross, the arm pressed filled.
Added for NGVR's [Input] sPadRegions (the user, 2026-12-07: split the wands' pads, as Fallout 4 VR does): the pad's rim with the region
pressed filled: its centre (L or R cut from it), the band round the centre (L or R in the middle), or one quarter of that band.
Pure logic, no game or D3D: tests/GlyphTests.cpp.

**Line 56**, before `inline Glyph TriggerOf(int a_hand) { return a_hand == 1 ? Glyph::RT : Glyph::LT; }`:

A hand's trigger: RT on the right (hand 1), LT on the left.

**Line 62**, before `inline void Cell(Glyph a_g, unsigned& a_x, unsigned& a_y)`:

A glyph's cell in the atlas, in pixels from its top left.

**Line 75**, before `template <class F>`:

A shape by its signed distance (negative inside), with a pixel of anti-aliasing at its edge; cut takes it out instead.

**Line 102**, before `struct Stroke { float ax, ay, bx, by; };`:

Letters as strokes in a box one high (y down), their width in that unit.

**Line 138**, before `inline void Text(Canvas& a_c, std::string_view a_text, float cx, float cy, float height, float weight, bool a_cut = false)`:

Up to four letters centred on (cx, cy), height high, strokes weight wide.

**Line 200**, after `case Glyph::RMenu: {`: the grip's slab, its grip three bars: the wands' (and Windows') menu button

**Line 213**, after `case Glyph::RPad:`: the stick's ring round a disc, L or R cut from it: the wands' pad, pressed

**Line 222**, after `case Glyph::DRight: {`: a d-pad's cross in outline, the arm pressed filled

**Line 229**, after `float x0 = a0, y0 = e0, x1 = a1, y1 = 29;`: up

**Line 243**, after `case Glyph::PadRight: {`: the pad's rim, the region pressed filled: the centre, the band round it, or a quarter of the band

**Line 244**, after `const float kIn = 15, kOut = m - 10;`: the band: the centre's half of the pad to just inside the rim

**Line 255**, before `c.Fill([&](float x, float y) {`:

The quarter's way out from the middle (v) and across it (u), y down: within 45 degrees of v, a 2 pixel gap each side.

**Line 258**, after `float u = dx, v = -dy;`: up

**Line 266**, after `c.Fill([&](float x, float y) { return std::abs(std::hypot(x - m, y - m) - kIn + 4) - 1.2f; });`: the centre's outline

**Line 274**, before `constexpr unsigned MipBytes()`:

One glyph alone, kPixels square, then each mip level after it down to 1x1 (a box filter): premultiplied RGBA, white times the
coverage, as Scaleform draws an image the game hands it (Prompts.cpp's hint images). kMipBytes long.

**Line 282**, after `constexpr unsigned kMipBytes = MipBytes(), kMipLevels = 7;`: 64 32 16 8 4 2 1

**Line 303**, before `inline void PaintAtlas(std::uint8_t* a_rgba)`:

The whole atlas, kWidth by kHeight, straight (not premultiplied) RGBA: white, the glyph's coverage in alpha.
