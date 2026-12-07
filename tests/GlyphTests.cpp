// GlyphLogic.h: the controllers' glyphs, NVVR's atlas brought across.
#include "GlyphLogic.h"

#include <cstdio>
#include <vector>

#define CHECK(c) do { if (!(c)) { std::printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

using namespace ngvr::glyphs;

namespace
{
    float At(const std::vector<std::uint8_t>& a, Glyph g, unsigned x, unsigned y)
    {
        unsigned cx = 0, cy = 0;
        Cell(g, cx, cy);
        return a[((cy + y) * kWidth + cx + x) * 4 + 3] / 255.0f;
    }
    float Cover(const std::vector<std::uint8_t>& a, Glyph g)
    {
        float sum = 0;
        for (unsigned y = 0; y < kPixels; ++y)
            for (unsigned x = 0; x < kPixels; ++x) sum += At(a, g, x, y);
        return sum / (kPixels * kPixels);
    }
}

int main()
{
    CHECK(TriggerOf(1) == Glyph::RT && TriggerOf(0) == Glyph::LT);
    CHECK(Name(Glyph::RT) == "RT" && Name(Glyph::None) == "none");
    // Each glyph its own name: the game's image loader knows each by it (HintImages.cpp, NGVR_Glyph_<name>).
    for (unsigned i = 1; i < static_cast<unsigned>(Glyph::Count); ++i) {
        CHECK(Name(static_cast<Glyph>(i)) != "none");
        for (unsigned j = 1; j < i; ++j) CHECK(Name(static_cast<Glyph>(i)) != Name(static_cast<Glyph>(j)));
    }
    // Each glyph its own cell, inside the atlas.
    for (unsigned i = 1; i < static_cast<unsigned>(Glyph::Count); ++i) {
        unsigned x = 0, y = 0;
        Cell(static_cast<Glyph>(i), x, y);
        CHECK(x + kPixels <= kWidth && y + kPixels <= kHeight);
        for (unsigned j = 1; j < i; ++j) {
            unsigned x2 = 0, y2 = 0;
            Cell(static_cast<Glyph>(j), x2, y2);
            CHECK(x != x2 || y != y2);
        }
    }
    std::vector<std::uint8_t> a(kWidth * kHeight * 4);
    PaintAtlas(a.data());
    // White everywhere, the shape in alpha.
    CHECK(a[0] == 255 && a[1] == 255 && a[2] == 255);
    // A disc: solid near its rim, clear in the corners, the letter cut from its middle.
    CHECK(At(a, Glyph::A, 32, 4) > 0.9f && At(a, Glyph::A, 1, 1) < 0.05f);
    CHECK(At(a, Glyph::X, 32, 32) < 0.1f);   // the X's crossing, cut out
    // The trigger's slab: solid at its ends, clear above and below it, the letters cut.
    CHECK(At(a, Glyph::RT, 6, 32) > 0.9f && At(a, Glyph::RT, 32, 4) < 0.05f && At(a, Glyph::RT, 32, 60) < 0.05f);
    CHECK(Cover(a, Glyph::RT) > 0.35f && Cover(a, Glyph::RT) < 0.75f);
    CHECK(Cover(a, Glyph::LT) > 0.35f && Cover(a, Glyph::LT) < 0.75f);
    // The wands' pad: a ring, a gap, a disc with its letter cut; the menu button: the slab's outline with bars on the hand's side.
    CHECK(At(a, Glyph::RPad, 32, 3) > 0.9f && At(a, Glyph::RPad, 32, 9) < 0.1f && At(a, Glyph::RPad, 32, 15) > 0.9f);
    CHECK(At(a, Glyph::LPad, 27, 32) < 0.1f && At(a, Glyph::LPad, 44, 32) > 0.9f);   // the L's stem cut, the disc beside it
    CHECK(At(a, Glyph::LMenu, 18, 23) > 0.9f && At(a, Glyph::LMenu, 18, 27) < 0.1f && At(a, Glyph::LMenu, 29, 32) < 0.1f);   // a bar, between two, past them
    CHECK(At(a, Glyph::RMenu, 45, 32) > 0.9f && At(a, Glyph::RMenu, 34, 32) < 0.1f && At(a, Glyph::RMenu, 4, 32) > 0.9f);    // a bar, before them, the outline
    // The d-pad: the pressed arm filled, the others outlined, clear in their middles.
    CHECK(At(a, Glyph::DUp, 32, 10) > 0.9f && At(a, Glyph::DUp, 32, 54) < 0.1f && At(a, Glyph::DUp, 10, 32) < 0.1f);
    CHECK(At(a, Glyph::DDown, 32, 54) > 0.9f && At(a, Glyph::DDown, 32, 10) < 0.1f);
    CHECK(At(a, Glyph::DLeft, 10, 32) > 0.9f && At(a, Glyph::DLeft, 54, 32) < 0.1f && At(a, Glyph::DRight, 54, 32) > 0.9f && At(a, Glyph::DRight, 10, 32) < 0.1f);
    CHECK(At(a, Glyph::DUp, 23, 54) > 0.9f && At(a, Glyph::DUp, 1, 1) < 0.05f);   // the down arm's outline; clear outside the cross
    // The pad's regions: the rim; the centre filled with its letter cut; the band filled round an empty middle; one quarter of the band.
    for (const Glyph g : { Glyph::LPadCentre, Glyph::RPadCentre, Glyph::LPadEdge, Glyph::RPadEdge, Glyph::PadUp, Glyph::PadDown, Glyph::PadLeft, Glyph::PadRight })
        CHECK(At(a, g, 32, 2) > 0.9f && At(a, g, 32, 8) < 0.1f && At(a, g, 1, 1) < 0.05f);
    CHECK(At(a, Glyph::RPadCentre, 32, 18) > 0.9f && At(a, Glyph::RPadCentre, 22, 24) > 0.9f && At(a, Glyph::RPadCentre, 32, 12) < 0.1f && At(a, Glyph::RPadCentre, 12, 32) < 0.1f);
    CHECK(At(a, Glyph::LPadEdge, 32, 13) > 0.9f && At(a, Glyph::LPadEdge, 51, 32) > 0.9f && At(a, Glyph::LPadEdge, 44, 44) > 0.9f && At(a, Glyph::LPadEdge, 40, 32) < 0.1f);
    CHECK(At(a, Glyph::PadUp, 32, 13) > 0.9f && At(a, Glyph::PadUp, 32, 51) < 0.1f && At(a, Glyph::PadUp, 51, 32) < 0.1f);
    CHECK(At(a, Glyph::PadDown, 32, 51) > 0.9f && At(a, Glyph::PadDown, 32, 13) < 0.1f);
    CHECK(At(a, Glyph::PadLeft, 13, 32) > 0.9f && At(a, Glyph::PadLeft, 51, 32) < 0.1f && At(a, Glyph::PadRight, 51, 32) > 0.9f && At(a, Glyph::PadRight, 13, 32) < 0.1f);
    CHECK(At(a, Glyph::PadUp, 42, 42) < 0.1f);   // no corner of the band but its own quarter's
    // Every glyph has something in it, and none fills its cell.
    for (unsigned i = 1; i < static_cast<unsigned>(Glyph::Count); ++i) {
        const float c = Cover(a, static_cast<Glyph>(i));
        CHECK(c > 0.15f && c < 0.9f);
    }
    // One glyph's premultiplied mips: the top level the atlas's cell, its colour its alpha; the 1x1 the cell's mean coverage.
    {
        static std::uint8_t mips[kMipBytes];
        static_assert(kMipBytes == (64 * 64 + 32 * 32 + 16 * 16 + 8 * 8 + 4 * 4 + 2 * 2 + 1) * 4);
        PaintMips(Glyph::A, mips);
        unsigned cx = 0, cy = 0;
        Cell(Glyph::A, cx, cy);
        bool same = true, premultiplied = true;
        for (unsigned y = 0; y < kPixels; ++y)
            for (unsigned x = 0; x < kPixels; ++x) {
                const std::uint8_t* m = mips + (y * kPixels + x) * 4;
                same = same && m[3] == a[((cy + y) * kWidth + cx + x) * 4 + 3];
                premultiplied = premultiplied && m[0] == m[3] && m[1] == m[3] && m[2] == m[3];
            }
        CHECK(same && premultiplied);
        const float last = mips[kMipBytes - 1] / 255.0f;
        CHECK(std::fabs(last - Cover(a, Glyph::A)) < 0.03f);
    }
    std::printf("GlyphTests: all passed\n");
    return 0;
}
