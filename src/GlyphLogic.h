#pragma once
// Controller glyphs painted on the CPU into one atlas: the user's own design from NVVR (nvvr-hands/src/ButtonIconLogic.h, written
// after its fork and theirs), brought across for NGVR (the play test of 2026-11-19, "Bring across the glyphs you made for NVVR").
// Each glyph is coverage in alpha, white, tinted where it's drawn as text is: A B X Y as discs with the letter cut out, the
// triggers as slabs with LT or RT cut out, the grips as a slab with a grip and L or R, the sticks as a ring with LS or RS.
// Pure logic, no game or D3D: tests/GlyphTests.cpp.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace ngvr::glyphs
{
    enum class Glyph : std::uint8_t { None, A, B, X, Y, LT, RT, LGrip, RGrip, LS, RS, Count };

    inline std::string_view Name(Glyph a_g)
    {
        switch (a_g) {
        case Glyph::A: return "A";
        case Glyph::B: return "B";
        case Glyph::X: return "X";
        case Glyph::Y: return "Y";
        case Glyph::LT: return "LT";
        case Glyph::RT: return "RT";
        case Glyph::LGrip: return "LGrip";
        case Glyph::RGrip: return "RGrip";
        case Glyph::LS: return "LS";
        case Glyph::RS: return "RS";
        default: return "none";
        }
    }

    // A hand's trigger: RT on the right (hand 1), LT on the left.
    inline Glyph TriggerOf(int a_hand) { return a_hand == 1 ? Glyph::RT : Glyph::LT; }

    constexpr unsigned kPixels = 64, kColumns = 4, kRows = 3, kWidth = kPixels * kColumns, kHeight = kPixels * kRows;
    static_assert(static_cast<unsigned>(Glyph::Count) - 1 <= kColumns * kRows, "every glyph a cell of the atlas");

    // A glyph's cell in the atlas, in pixels from its top left.
    inline void Cell(Glyph a_g, unsigned& a_x, unsigned& a_y)
    {
        const unsigned n = static_cast<unsigned>(a_g) - 1;
        a_x = (n % kColumns) * kPixels;
        a_y = (n / kColumns) * kPixels;
    }

    namespace paint
    {
        struct Canvas
        {
            float alpha[kPixels * kPixels]{};
            // A shape by its signed distance (negative inside), with a pixel of anti-aliasing at its edge; cut takes it out instead.
            template <class F>
            void Fill(F a_distance, bool a_cut = false)
            {
                for (unsigned y = 0; y < kPixels; ++y)
                    for (unsigned x = 0; x < kPixels; ++x) {
                        const float cover = std::clamp(0.5f - a_distance(x + 0.5f, y + 0.5f), 0.0f, 1.0f);
                        float& a = alpha[y * kPixels + x];
                        a = a_cut ? a * (1 - cover) : a + cover * (1 - a);
                    }
            }
        };

        inline float Disc(float x, float y, float cx, float cy, float r) { return std::hypot(x - cx, y - cy) - r; }
        inline float RoundRect(float x, float y, float x0, float y0, float x1, float y1, float r)
        {
            const float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, hx = (x1 - x0) / 2 - r, hy = (y1 - y0) / 2 - r;
            const float qx = std::fabs(x - cx) - hx, qy = std::fabs(y - cy) - hy;
            return std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - r;
        }
        inline float Segment(float x, float y, float ax, float ay, float bx, float by)
        {
            const float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
            const float t = l2 > 0 ? std::clamp(((x - ax) * dx + (y - ay) * dy) / l2, 0.0f, 1.0f) : 0.0f;
            return std::hypot(x - (ax + t * dx), y - (ay + t * dy));
        }

        // Letters as strokes in a box one high (y down), their width in that unit.
        struct Stroke { float ax, ay, bx, by; };
        constexpr unsigned kMaxStrokes = 16;
        struct Letter
        {
            float    width = 0;
            Stroke   s[kMaxStrokes]{};
            unsigned n = 0;
            void     Add(float ax, float ay, float bx, float by) { if (n < kMaxStrokes) s[n++] = { ax, ay, bx, by }; }
            void     Arc(float cx, float cy, float rx, float ry, float from, float to, unsigned steps)
            {
                const float k = 3.14159265f / 180.0f;
                for (unsigned i = 0; i < steps; ++i) {
                    const float a0 = (from + (to - from) * i / steps) * k, a1 = (from + (to - from) * (i + 1) / steps) * k;
                    Add(cx + rx * std::cos(a0), cy + ry * std::sin(a0), cx + rx * std::cos(a1), cy + ry * std::sin(a1));
                }
            }
        };
        inline Letter LetterOf(char c)
        {
            Letter g;
            switch (c) {
            case 'A': g.width = 0.8f; g.Add(0, 1, 0.4f, 0); g.Add(0.4f, 0, 0.8f, 1); g.Add(0.16f, 0.64f, 0.64f, 0.64f); break;
            case 'B': g.width = 0.62f; g.Add(0, 0, 0, 1); g.Add(0, 0, 0.34f, 0); g.Arc(0.34f, 0.24f, 0.24f, 0.24f, -90, 90, 5);
                      g.Add(0.34f, 0.48f, 0, 0.48f); g.Arc(0.36f, 0.74f, 0.26f, 0.26f, -90, 90, 5); g.Add(0.36f, 1, 0, 1); break;
            case 'X': g.width = 0.72f; g.Add(0, 0, 0.72f, 1); g.Add(0.72f, 0, 0, 1); break;
            case 'Y': g.width = 0.76f; g.Add(0, 0, 0.38f, 0.5f); g.Add(0.76f, 0, 0.38f, 0.5f); g.Add(0.38f, 0.5f, 0.38f, 1); break;
            case 'L': g.width = 0.56f; g.Add(0, 0, 0, 1); g.Add(0, 1, 0.56f, 1); break;
            case 'R': g.width = 0.62f; g.Add(0, 0, 0, 1); g.Add(0, 0, 0.34f, 0); g.Arc(0.34f, 0.25f, 0.25f, 0.25f, -90, 90, 5);
                      g.Add(0.34f, 0.5f, 0, 0.5f); g.Add(0.26f, 0.5f, 0.62f, 1); break;
            case 'T': g.width = 0.72f; g.Add(0, 0, 0.72f, 0); g.Add(0.36f, 0, 0.36f, 1); break;
            case 'S': g.width = 0.6f; g.Arc(0.3f, 0.25f, 0.3f, 0.25f, -15, -270, 7); g.Arc(0.3f, 0.75f, 0.3f, 0.25f, -90, 165, 7); break;
            default: break;
            }
            return g;
        }
        // Up to four letters centred on (cx, cy), height high, strokes weight wide.
        inline void Text(Canvas& a_c, std::string_view a_text, float cx, float cy, float height, float weight, bool a_cut = false)
        {
            Letter   letters[4]{};
            unsigned count = 0;
            float    width = 0;
            const float gap = 0.22f;
            for (const char ch : a_text) {
                if (count == 4) break;
                letters[count] = LetterOf(ch);
                width += letters[count].width + (count ? gap : 0);
                ++count;
            }
            const float x0 = cx - width * height / 2, y0 = cy - height / 2;
            a_c.Fill([&](float x, float y) {
                float best = 1e9f, at = x0;
                for (unsigned i = 0; i < count; ++i) {
                    for (unsigned k = 0; k < letters[i].n; ++k) {
                        const Stroke& s = letters[i].s[k];
                        best = std::min(best, Segment(x, y, at + s.ax * height, y0 + s.ay * height, at + s.bx * height, y0 + s.by * height));
                    }
                    at += (letters[i].width + gap) * height;
                }
                return best - weight / 2;
            }, a_cut);
        }
    }

    inline void Paint(Glyph a_g, paint::Canvas& c)
    {
        using namespace paint;
        const float m = kPixels / 2.0f;
        auto disc = [&](float r) { c.Fill([&](float x, float y) { return Disc(x, y, m, m, r); }); };
        auto slab = [&]() { c.Fill([&](float x, float y) { return RoundRect(x, y, 3, 10, 61, 54, 12); }); };
        switch (a_g) {
        case Glyph::A: disc(m - 2); Text(c, "A", m, m, 30, 6, true); break;
        case Glyph::B: disc(m - 2); Text(c, "B", m, m, 30, 6, true); break;
        case Glyph::X: disc(m - 2); Text(c, "X", m, m, 30, 6, true); break;
        case Glyph::Y: disc(m - 2); Text(c, "Y", m, m, 30, 6, true); break;
        case Glyph::LT: slab(); Text(c, "LT", m, m, 24, 5, true); break;
        case Glyph::RT: slab(); Text(c, "RT", m, m, 24, 5, true); break;
        case Glyph::LS:
        case Glyph::RS:
            disc(m - 2);
            c.Fill([&](float x, float y) { return Disc(x, y, m, m, m - 7); }, true);
            Text(c, a_g == Glyph::LS ? "LS" : "RS", m, m, 22, 4.5f);
            break;
        case Glyph::LGrip:
        case Glyph::RGrip: {
            const bool left = a_g == Glyph::LGrip;
            slab();
            c.Fill([&](float x, float y) { return RoundRect(x, y, 7.5f, 14.5f, 56.5f, 49.5f, 8); }, true);
            const float gx0 = left ? 12.0f : 40.0f, gx1 = gx0 + 12;
            c.Fill([&](float x, float y) { return RoundRect(x, y, gx0, 18, gx1, 46, 6); });
            for (int k = 0; k < 3; ++k) {
                const float ry = 25.0f + k * 7;
                c.Fill([&](float x, float y) { return Segment(x, y, gx0 + 3, ry, gx1 - 3, ry) - 1.1f; }, true);
            }
            Text(c, left ? "L" : "R", left ? 40.0f : 24.0f, m, 24, 5);
            break;
        }
        default: break;
        }
    }

    // One glyph alone, kPixels square, then each mip level after it down to 1x1 (a box filter): premultiplied RGBA, white times the
    // coverage, as Scaleform draws an image the game hands it (Prompts.cpp's hint images). kMipBytes long.
    constexpr unsigned MipBytes()
    {
        unsigned n = 0;
        for (unsigned w = kPixels; w >= 1; w /= 2) n += w * w * 4;
        return n;
    }
    constexpr unsigned kMipBytes = MipBytes(), kMipLevels = 7;   // 64 32 16 8 4 2 1
    static_assert((1u << (kMipLevels - 1)) == kPixels, "the mips go down to one pixel");
    inline void PaintMips(Glyph a_g, std::uint8_t* a_out)
    {
        paint::Canvas canvas{};
        Paint(a_g, canvas);
        std::uint8_t* d = a_out;
        for (unsigned i = 0; i < kPixels * kPixels; ++i, d += 4) d[0] = d[1] = d[2] = d[3] = static_cast<std::uint8_t>(std::clamp(canvas.alpha[i], 0.0f, 1.0f) * 255.0f + 0.5f);
        const std::uint8_t* src = a_out;
        for (unsigned w = kPixels / 2; w >= 1; w /= 2) {
            const unsigned sw = w * 2;
            for (unsigned y = 0; y < w; ++y)
                for (unsigned x = 0; x < w; ++x, d += 4)
                    for (unsigned k = 0; k < 4; ++k) {
                        const auto at = [&](unsigned xx, unsigned yy) { return static_cast<unsigned>(src[(yy * sw + xx) * 4 + k]); };
                        d[k] = static_cast<std::uint8_t>((at(2 * x, 2 * y) + at(2 * x + 1, 2 * y) + at(2 * x, 2 * y + 1) + at(2 * x + 1, 2 * y + 1) + 2) / 4);
                    }
            src += sw * sw * 4;
        }
    }

    // The whole atlas, kWidth by kHeight, straight (not premultiplied) RGBA: white, the glyph's coverage in alpha.
    inline void PaintAtlas(std::uint8_t* a_rgba)
    {
        std::memset(a_rgba, 0, kWidth * kHeight * 4);
        for (unsigned i = 1; i < static_cast<unsigned>(Glyph::Count); ++i) {
            paint::Canvas canvas{};
            Paint(static_cast<Glyph>(i), canvas);
            unsigned cx = 0, cy = 0;
            Cell(static_cast<Glyph>(i), cx, cy);
            for (unsigned y = 0; y < kPixels; ++y)
                for (unsigned x = 0; x < kPixels; ++x) {
                    std::uint8_t* d = a_rgba + ((cy + y) * kWidth + cx + x) * 4;
                    d[0] = d[1] = d[2] = 255;
                    d[3] = static_cast<std::uint8_t>(std::clamp(canvas.alpha[y * kPixels + x], 0.0f, 1.0f) * 255.0f + 0.5f);
                }
        }
    }
}
