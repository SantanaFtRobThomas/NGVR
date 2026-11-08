// FontTests.cpp - a Flash font made up here, read back and rebuilt as TrueType, then read by stb_truetype as ImGui reads it: each code
// finds its own glyph, with its box, advance and hole. Also FontConfig.txt's map and a general BA2's index.
#include "FontLogic.h"
#include "InflateLogic.h"
#pragma warning(push, 0)
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "imstb_truetype.h"
#pragma warning(pop)
#include <cstdio>
#include <cstdlib>
#include <map>
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
using namespace ngvr;
using font::Bytes;

// MSB-first bit fields, as Flash packs them.
struct BitWriter
{
    Bytes bytes;
    int used = 8;
    void U(std::uint32_t a_v, int a_n)
    {
        for (int i = a_n - 1; i >= 0; --i) {
            if (used == 8) { bytes.push_back(0); used = 0; }
            if ((a_v >> i) & 1) bytes.back() |= static_cast<std::uint8_t>(0x80 >> used);
            ++used;
        }
    }
    void S(std::int32_t a_v, int a_n) { U(static_cast<std::uint32_t>(a_v) & ((1u << a_n) - 1), a_n); }
};

// A glyph's shape in font units, y up as TrueType has it; written in Flash's twentieths with y down.
struct Step { char kind; std::int32_t x, y, cx, cy; };   // 'M' move, 'L' line, 'Q' curve through (cx, cy)
static Bytes Shape(const std::vector<Step>& a_steps)
{
    constexpr int n = 16;   // bits for every value: plenty for these
    BitWriter w;
    w.U(1, 4); w.U(0, 4);   // one fill bit, no line bits
    std::int32_t x = 0, y = 0;
    bool first = true;
    for (const auto& s : a_steps) {
        const std::int32_t fx = s.x * 20, fy = -s.y * 20;
        if (s.kind == 'M') {
            w.U(0, 1); w.U(first ? 5u : 1u, 5);   // a style change: move, and fill style 1 on the first
            w.U(n, 5); w.S(fx, n); w.S(fy, n);
            if (first) w.U(1, 1);
            first = false;
        } else if (s.kind == 'L') {
            w.U(1, 1); w.U(1, 1); w.U(n - 2, 4); w.U(1, 1); w.S(fx - x, n); w.S(fy - y, n);
        } else {
            const std::int32_t fcx = s.cx * 20, fcy = -s.cy * 20;
            w.U(1, 1); w.U(0, 1); w.U(n - 2, 4); w.S(fcx - x, n); w.S(fcy - y, n); w.S(fx - fcx, n); w.S(fy - fcy, n);
        }
        x = fx; y = fy;
    }
    w.U(0, 1); w.U(0, 5);   // the end
    return w.bytes;
}

static void Put16(Bytes& a_b, std::uint32_t a_v) { a_b.push_back(static_cast<std::uint8_t>(a_v)); a_b.push_back(static_cast<std::uint8_t>(a_v >> 8)); }
static void Put32(Bytes& a_b, std::uint32_t a_v) { Put16(a_b, a_v & 0xffff); Put16(a_b, a_v >> 16); }

struct TestGlyph { std::uint16_t code; std::int16_t advance; std::vector<Step> steps; };

// A DefineFont3 tag's body: wide offsets and codes, with layout.
static Bytes DefineFont3(const std::string& a_name, const std::vector<TestGlyph>& a_glyphs, std::uint16_t a_ascent, std::uint16_t a_descent)
{
    Bytes t;
    Put16(t, 1);         // font id
    t.push_back(0x80 | 0x08 | 0x04 | 0x01);   // layout, wide offsets, wide codes, bold
    t.push_back(1);      // language
    t.push_back(static_cast<std::uint8_t>(a_name.size()));
    t.insert(t.end(), a_name.begin(), a_name.end());
    Put16(t, static_cast<std::uint32_t>(a_glyphs.size()));
    std::vector<Bytes> shapes;
    for (const auto& g : a_glyphs) shapes.push_back(Shape(g.steps));
    std::uint32_t at = static_cast<std::uint32_t>((a_glyphs.size() + 1) * 4);
    for (const auto& s : shapes) { Put32(t, at); at += static_cast<std::uint32_t>(s.size()); }
    Put32(t, at);        // the code table's offset
    for (const auto& s : shapes) t.insert(t.end(), s.begin(), s.end());
    for (const auto& g : a_glyphs) Put16(t, g.code);
    Put16(t, a_ascent * 20u); Put16(t, a_descent * 20u); Put16(t, 0);
    for (const auto& g : a_glyphs) Put16(t, static_cast<std::uint16_t>(g.advance * 20));
    for (std::size_t i = 0; i < a_glyphs.size(); ++i) t.push_back(0);   // empty bounds, as the game's fonts have
    Put16(t, 0);         // no kerning
    return t;
}

// A movie body: an empty frame rectangle, rate and count, the tag, the end.
static Bytes Movie(const Bytes& a_tag)
{
    Bytes b{ 0 };
    Put16(b, 30 << 8); Put16(b, 1);
    Put16(b, (75u << 6) | 0x3f); Put32(b, static_cast<std::uint32_t>(a_tag.size()));
    b.insert(b.end(), a_tag.begin(), a_tag.end());
    Put16(b, 0);
    return b;
}

int main()
{
    // Bits: MSB first, signed fields sign-extended, past the end marked.
    {
        const std::uint8_t d[]{ 0b10110000, 0xff };
        font::Bits b(d, 0);
        CHECK(b.U(1) == 1 && b.U(3) == 0b011 && b.S(4) == 0 && b.S(8) == -1 && !b.bad);
        CHECK(b.U(1) == 0 && b.bad);
    }

    const std::vector<TestGlyph> glyphs{
        { 'B', 550, { { 'M', 100, -200, 0, 0 }, { 'L', 400, -200, 0, 0 }, { 'Q', 100, 300, 400, 300 }, { 'L', 100, -200, 0, 0 } } },
        { 'A', 600, { { 'M', 0, 0, 0, 0 }, { 'L', 500, 0, 0, 0 }, { 'L', 500, 700, 0, 0 }, { 'L', 0, 700, 0, 0 }, { 'L', 0, 0, 0, 0 } } },
        { ' ', 250, {} },
        // A square with a square hole, the hole drawn the other way round, as the game's fonts draw holes.
        { 'O', 700, { { 'M', 0, 0, 0, 0 }, { 'L', 600, 0, 0, 0 }, { 'L', 600, 600, 0, 0 }, { 'L', 0, 600, 0, 0 }, { 'L', 0, 0, 0, 0 },
                      { 'M', 200, 200, 0, 0 }, { 'L', 200, 400, 0, 0 }, { 'L', 400, 400, 0, 0 }, { 'L', 400, 200, 0, 0 }, { 'L', 200, 200, 0, 0 } } },
    };
    const Bytes body = Movie(DefineFont3("Test Sans", glyphs, 800, 200));

    // Read back.
    const auto fonts = font::FontsIn(body);
    CHECK(fonts.size() == 1);
    const auto& f = fonts[0];
    CHECK(f.name == "Test Sans" && f.bold && !f.italic && f.ascent == 800 && f.descent == 200 && f.glyphs.size() == 4);
    CHECK(f.glyphs[1].code == 'A' && f.glyphs[1].advance == 600 && f.glyphs[1].contours.size() == 1);
    {
        const auto& c = f.glyphs[1].contours[0];   // the closing point, back at the start, is dropped
        CHECK(c.size() == 4 && c[0].x == 0 && c[0].y == 0 && c[1].x == 500 && c[1].y == 0 && c[2].x == 500 && c[2].y == 700 && c[3].x == 0 && c[3].y == 700);
        for (const auto& p : c) CHECK(p.on);
    }
    {
        const auto& c = f.glyphs[0].contours[0];
        CHECK(c.size() == 4 && !c[2].on && c[2].x == 400 && c[2].y == 300 && c[3].on && c[3].x == 100 && c[3].y == 300);
    }
    CHECK(f.glyphs[2].contours.empty() && f.glyphs[2].advance == 250);
    CHECK(f.glyphs[3].contours.size() == 2);

    // A compressed movie: CWS, zlib after the header.
    {
        Bytes swf{ 'F', 'W', 'S', 10 };
        Put32(swf, static_cast<std::uint32_t>(body.size() + 8));
        swf.insert(swf.end(), body.begin(), body.end());
        const auto plain = font::MovieBody(swf, inflate::Zlib);
        CHECK(plain && *plain == body);
        swf[0] = 'C';   // claims compression, but the body isn't zlib
        CHECK(!font::MovieBody(swf, inflate::Zlib));
    }

    // Rebuilt as TrueType and read by stb_truetype.
    const Bytes ttf = font::BuildTrueType(f);
    stbtt_fontinfo info;
    CHECK(stbtt_InitFont(&info, ttf.data(), 0) != 0);
    CHECK(info.numGlyphs == 5);   // .notdef and four
    CHECK(stbtt_FindGlyphIndex(&info, ' ') == 1 && stbtt_FindGlyphIndex(&info, 'A') == 2 && stbtt_FindGlyphIndex(&info, 'B') == 3 && stbtt_FindGlyphIndex(&info, 'O') == 4);
    CHECK(stbtt_FindGlyphIndex(&info, 'C') == 0 && stbtt_FindGlyphIndex(&info, 0x263a) == 0);
    int ascent = 0, descent = 0, gap = 0;
    stbtt_GetFontVMetrics(&info, &ascent, &descent, &gap);
    CHECK(ascent == 800 && descent == -200);
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    // Each code's own glyph: the first build put every glyph one along, so 'Q' drew 'R'.
    CHECK(stbtt_GetCodepointBox(&info, 'A', &x0, &y0, &x1, &y1) && x0 == 0 && y0 == 0 && x1 == 500 && y1 == 700);
    CHECK(stbtt_GetCodepointBox(&info, 'B', &x0, &y0, &x1, &y1) && x0 == 100 && y0 == -200 && x1 == 400 && y1 == 300);
    CHECK(stbtt_GetCodepointBox(&info, 'O', &x0, &y0, &x1, &y1) && x0 == 0 && y0 == 0 && x1 == 600 && y1 == 600);
    CHECK(!stbtt_GetCodepointBox(&info, ' ', &x0, &y0, &x1, &y1));
    std::map<int, int> advance;
    for (const int c : { ' ', 'A', 'B', 'O' }) { int a = 0, l = 0; stbtt_GetCodepointHMetrics(&info, c, &a, &l); advance[c] = a; }
    CHECK(advance[' '] == 250 && advance['A'] == 600 && advance['B'] == 550 && advance['O'] == 700);
    // Drawn: the square solid, the O's middle empty and its ring solid.
    {
        const float scale = 0.1f;   // 600 units to about 60 pixels
        int w = 0, h = 0, xo = 0, yo = 0;
        unsigned char* a = stbtt_GetCodepointBitmap(&info, scale, scale, 'A', &w, &h, &xo, &yo);
        CHECK(a && w >= 50 && w <= 51 && h >= 70 && h <= 71 && a[(h / 2) * w + w / 2] == 255);
        stbtt_FreeBitmap(a, nullptr);
        unsigned char* o = stbtt_GetCodepointBitmap(&info, scale, scale, 'O', &w, &h, &xo, &yo);
        CHECK(o && w >= 60 && w <= 61 && h >= 60 && h <= 61);
        CHECK(o[(h / 2) * w + w / 2] == 0 && o[(h / 2) * w + 10] == 255 && o[10 * w + w / 2] == 255);   // the hole, and the ring round it
        stbtt_FreeBitmap(o, nullptr);
    }

    // FontConfig.txt: the alias's font, a name that isn't an alias as it is, and the movies.
    {
        const auto config = font::ReadFontConfig("fontlib \"Interface\\fonts_console.swf\"\r\nfontlib \"Interface\\fonts_en.swf\"\n"
                                                 "map \"$MAIN_Font\" = \"Roboto Condensed\" Normal\n  map \"$MAIN_Font_Bold\" = \"Roboto Condensed Bold\" Bold\n");
        CHECK(config.libraries.size() == 2 && config.libraries[1] == "Interface\\fonts_en.swf");
        CHECK(font::FontFor(config, "$MAIN_Font") == "Roboto Condensed" && font::FontFor(config, "$MAIN_Font_Bold") == "Roboto Condensed Bold");
        CHECK(font::FontFor(config, "Roboto Condensed") == "Roboto Condensed");
    }

    // A general BA2: the header, 36-byte entries, then the names; found without case, / or \.
    {
        Bytes a{ 'B', 'T', 'D', 'X' };
        Put32(a, 1); a.insert(a.end(), { 'G', 'N', 'R', 'L' }); Put32(a, 2);
        const std::uint32_t names = 24 + 2 * 36;
        Put32(a, names); Put32(a, 0);
        for (int i = 0; i < 2; ++i) {
            Put32(a, 0); a.insert(a.end(), { 's', 'w', 'f', 0 }); Put32(a, 0); Put32(a, 0);
            Put32(a, 1000u + static_cast<std::uint32_t>(i)); Put32(a, 0);   // offset
            Put32(a, i ? 77u : 0u); Put32(a, 100u + static_cast<std::uint32_t>(i)); Put32(a, 0xBAADF00Du);
        }
        for (const std::string n : { "Interface\\HUDMenu.swf", "Interface\\fonts_en.swf" }) { Put16(a, static_cast<std::uint32_t>(n.size())); a.insert(a.end(), n.begin(), n.end()); }
        auto read = [&](std::uint64_t a_at, std::size_t a_n, std::uint8_t* a_out) {
            if (a_at + a_n > a.size()) return false;
            std::memcpy(a_out, a.data() + a_at, a_n);
            return true;
        };
        const auto e = font::FindInArchive(read, "interface/FONTS_EN.swf");
        CHECK(e && e->offset == 1001 && e->packed == 77 && e->size == 101);
        CHECK(!font::FindInArchive(read, "Interface\\fonts_ru.swf"));
        a[8] = 'X';
        CHECK(!font::FindInArchive(read, "Interface\\fonts_en.swf"));
    }
    std::printf("FontTests passed\n");
    return 0;
}
