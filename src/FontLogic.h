#pragma once
// FontLogic.h - the game's own UI font for ImGui. The game keeps its fonts as Flash fonts inside Interface\fonts_en.swf (DefineFont3
// tags, named by Interface\FontConfig.txt: "$MAIN_Font" is "Roboto Condensed"). Their outlines are quadratic curves, as TrueType's
// are, so each one is rebuilt here as a small TrueType font that ImGui loads from memory. Nothing is written to disk. Also the two
// readers that find the files: FontConfig.txt's map, and a general BA2 archive's index. No game or graphics types; the zlib inflater
// is passed in.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::font
{
    using Bytes = std::vector<std::uint8_t>;
    // zlib: a_in to exactly a_size bytes, or false.
    using Inflate = std::function<bool(std::span<const std::uint8_t> a_in, std::size_t a_size, Bytes& a_out)>;

    struct Point
    {
        std::int32_t x = 0, y = 0;   // font units, y up
        bool on = true;              // on the outline; false: a quadratic curve's control point
    };
    using Contour = std::vector<Point>;

    struct Glyph
    {
        std::uint16_t code = 0;
        std::vector<Contour> contours;
        std::int32_t advance = 0;
    };

    struct Font
    {
        std::string name;
        bool bold = false, italic = false;
        std::int32_t unitsPerEm = 1024;
        std::int32_t ascent = 0, descent = 0, leading = 0;   // descent counted down from the baseline, as Flash has it
        std::vector<Glyph> glyphs;
    };

    // ---- Reading a Flash movie ----

    // MSB-first bit fields, as Flash packs them. Reading past the end sets bad and gives 0.
    class Bits
    {
    public:
        Bits(std::span<const std::uint8_t> a_data, std::size_t a_byte) : m_data(a_data), m_pos(a_byte * 8) {}
        std::uint32_t U(int a_n)
        {
            std::uint32_t v = 0;
            for (int i = 0; i < a_n; ++i) {
                if (m_pos >= m_data.size() * 8) { bad = true; return 0; }
                v = (v << 1) | ((m_data[m_pos >> 3] >> (7 - (m_pos & 7))) & 1u);
                ++m_pos;
            }
            return v;
        }
        std::int32_t S(int a_n)
        {
            if (a_n <= 0) return 0;
            std::uint32_t v = U(a_n);
            if (a_n < 32 && (v & (1u << (a_n - 1)))) v |= ~0u << a_n;
            return static_cast<std::int32_t>(v);
        }
        std::size_t AlignedByte() const { return (m_pos + 7) / 8; }
        bool bad = false;

    private:
        std::span<const std::uint8_t> m_data;
        std::size_t m_pos;
    };

    inline std::uint16_t U16(std::span<const std::uint8_t> a_d, std::size_t a_at) { return a_at + 2 <= a_d.size() ? static_cast<std::uint16_t>(a_d[a_at] | (a_d[a_at + 1] << 8)) : 0; }
    inline std::uint32_t U32(std::span<const std::uint8_t> a_d, std::size_t a_at)
    {
        return a_at + 4 <= a_d.size() ? static_cast<std::uint32_t>(a_d[a_at] | (a_d[a_at + 1] << 8) | (a_d[a_at + 2] << 16) | (static_cast<std::uint32_t>(a_d[a_at + 3]) << 24)) : 0;
    }

    // The movie after its 8-byte header: as it is (FWS) or inflated (CWS). LZMA (ZWS) isn't read.
    inline std::optional<Bytes> MovieBody(std::span<const std::uint8_t> a_file, const Inflate& a_inflate)
    {
        if (a_file.size() < 8) return std::nullopt;
        const std::uint32_t length = U32(a_file, 4);
        if (length < 8 || length > (1u << 28)) return std::nullopt;
        if (a_file[0] == 'F' && a_file[1] == 'W' && a_file[2] == 'S') return Bytes(a_file.begin() + 8, a_file.end());
        if (a_file[0] == 'C' && a_file[1] == 'W' && a_file[2] == 'S' && a_inflate) {
            Bytes out;
            if (a_inflate(a_file.subspan(8), length - 8, out) && out.size() == length - 8) return out;
        }
        return std::nullopt;
    }

    // One glyph's shape: its edges, from Flash's coordinates (a_scale of them to a font unit, y down) to font units, y up. Each move
    // starts a contour. A contour's closing point, the same as its first, is dropped: TrueType closes contours itself.
    inline std::vector<Contour> ShapeContours(std::span<const std::uint8_t> a_tag, std::size_t a_at, std::int32_t a_scale, bool& a_bad)
    {
        std::vector<Contour> out;
        Bits b(a_tag, a_at);
        const int fillBits = static_cast<int>(b.U(4)), lineBits = static_cast<int>(b.U(4));
        std::int32_t x = 0, y = 0;
        Contour cur;
        auto unit = [a_scale](std::int32_t a_v) { return static_cast<std::int32_t>(std::lround(static_cast<double>(a_v) / a_scale)); };
        auto add = [&](std::int32_t a_x, std::int32_t a_y, bool a_on) {
            const Point p{ unit(a_x), -unit(a_y), a_on };
            if (!cur.empty() && cur.back().on && a_on && cur.back().x == p.x && cur.back().y == p.y) return;   // rounded onto the last
            cur.push_back(p);
        };
        auto close = [&] {
            if (cur.size() > 1 && cur.back().on && cur.front().on && cur.back().x == cur.front().x && cur.back().y == cur.front().y) cur.pop_back();
            if (cur.size() >= 3) out.push_back(std::move(cur));
            cur.clear();
        };
        for (int records = 0; records < 100000 && !b.bad; ++records) {
            if (!b.U(1)) {
                const std::uint32_t flags = b.U(5);
                if (flags == 0) break;   // the end of the shape
                if (flags & 0x10) { a_bad = true; break; }   // new styles: never in a font
                if (flags & 1) {
                    const int n = static_cast<int>(b.U(5));
                    x = b.S(n);
                    y = b.S(n);
                    close();
                    add(x, y, true);
                }
                if (flags & 2) b.U(fillBits);
                if (flags & 4) b.U(fillBits);
                if (flags & 8) b.U(lineBits);
            } else {
                if (cur.empty()) add(x, y, true);
                const bool straight = b.U(1) != 0;
                const int n = static_cast<int>(b.U(4)) + 2;
                if (straight) {
                    if (b.U(1)) { x += b.S(n); y += b.S(n); }
                    else if (b.U(1)) y += b.S(n);
                    else x += b.S(n);
                    add(x, y, true);
                } else {
                    const std::int32_t cx = x + b.S(n), cy = y + b.S(n);
                    x = cx + b.S(n);
                    y = cy + b.S(n);
                    add(cx, cy, false);
                    add(x, y, true);
                }
            }
        }
        if (b.bad) a_bad = true;
        close();
        return out;
    }

    // A DefineFont3 (tag 75, coordinates at 20 to a unit) or DefineFont2 (tag 48, at 1) tag's body, or nothing if it doesn't read.
    inline std::optional<Font> ReadDefineFont(std::span<const std::uint8_t> a_tag, int a_code)
    {
        const std::int32_t scale = a_code == 75 ? 20 : 1;
        if (a_tag.size() < 5) return std::nullopt;
        const std::uint8_t flags = a_tag[2];
        const std::size_t nameLength = a_tag[4];
        if (5 + nameLength + 2 > a_tag.size()) return std::nullopt;
        Font f;
        f.name.assign(reinterpret_cast<const char*>(a_tag.data() + 5), nameLength);
        while (!f.name.empty() && f.name.back() == '\0') f.name.pop_back();
        f.bold = (flags & 0x01) != 0;
        f.italic = (flags & 0x02) != 0;
        const bool wideOffsets = (flags & 0x08) != 0, wideCodes = (flags & 0x04) != 0, layout = (flags & 0x80) != 0;
        const std::size_t count = U16(a_tag, 5 + nameLength);
        const std::size_t table = 7 + nameLength, offsetSize = wideOffsets ? 4 : 2;
        if (table + (count + 1) * offsetSize > a_tag.size()) return std::nullopt;
        auto offsetAt = [&](std::size_t a_i) { return wideOffsets ? U32(a_tag, table + a_i * 4) : U16(a_tag, table + a_i * 2); };
        const std::size_t codes = table + offsetAt(count);
        const std::size_t codeSize = wideCodes ? 2 : 1;
        if (codes + count * codeSize > a_tag.size()) return std::nullopt;
        bool bad = false;
        f.glyphs.resize(count);
        for (std::size_t i = 0; i < count; ++i) {
            const std::size_t at = table + offsetAt(i);
            if (at >= a_tag.size()) return std::nullopt;
            f.glyphs[i].contours = ShapeContours(a_tag, at, scale, bad);
            f.glyphs[i].code = wideCodes ? U16(a_tag, codes + i * 2) : a_tag[codes + i];
        }
        if (bad) return std::nullopt;
        if (layout) {
            std::size_t at = codes + count * codeSize;
            if (at + 6 + count * 2 > a_tag.size()) return std::nullopt;
            auto unit = [scale](double a_v) { return static_cast<std::int32_t>(std::lround(a_v / scale)); };
            f.ascent = unit(U16(a_tag, at));
            f.descent = unit(U16(a_tag, at + 2));
            f.leading = unit(static_cast<std::int16_t>(U16(a_tag, at + 4)));
            at += 6;
            for (std::size_t i = 0; i < count; ++i) f.glyphs[i].advance = unit(static_cast<std::int16_t>(U16(a_tag, at + i * 2)));
        }
        return f;
    }

    // Every font a movie body holds, in order.
    inline std::vector<Font> FontsIn(std::span<const std::uint8_t> a_body)
    {
        std::vector<Font> out;
        if (a_body.empty()) return out;
        std::size_t pos = (5 + 4 * static_cast<std::size_t>(a_body[0] >> 3) + 7) / 8 + 4;   // the frame's rectangle, the rate and the count
        while (pos + 2 <= a_body.size()) {
            const std::uint16_t head = U16(a_body, pos);
            pos += 2;
            const int code = head >> 6;
            std::size_t length = head & 0x3f;
            if (length == 0x3f) {
                if (pos + 4 > a_body.size()) break;
                length = U32(a_body, pos);
                pos += 4;
            }
            if (length > a_body.size() - pos) break;
            if (code == 0) break;
            if (code == 75 || code == 48)
                if (auto f = ReadDefineFont(a_body.subspan(pos, length), code)) out.push_back(std::move(*f));
            pos += length;
        }
        return out;
    }

    // ---- Writing TrueType ----

    class Writer
    {
    public:
        void U8(std::uint32_t a_v) { bytes.push_back(static_cast<std::uint8_t>(a_v)); }
        void U16(std::uint32_t a_v) { U8(a_v >> 8); U8(a_v); }
        void S16(std::int32_t a_v) { U16(static_cast<std::uint32_t>(static_cast<std::uint16_t>(static_cast<std::int16_t>(std::clamp(a_v, -32768, 32767))))); }
        void U32(std::uint32_t a_v) { U16(a_v >> 16); U16(a_v & 0xffff); }
        void Pad4() { while (bytes.size() % 4) U8(0); }
        void Put16At(std::size_t a_at, std::uint32_t a_v) { bytes[a_at] = static_cast<std::uint8_t>(a_v >> 8); bytes[a_at + 1] = static_cast<std::uint8_t>(a_v); }
        Bytes bytes;
    };

    struct Box { std::int32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0; bool any = false; };
    inline Box BoundsOf(const std::vector<Contour>& a_contours)
    {
        Box b;
        for (const auto& c : a_contours)
            for (const auto& p : c) {
                if (!b.any) { b = { p.x, p.y, p.x, p.y, true }; continue; }
                b.x0 = std::min(b.x0, p.x); b.y0 = std::min(b.y0, p.y); b.x1 = std::max(b.x1, p.x); b.y1 = std::max(b.y1, p.y);
            }
        return b;
    }

    // A TrueType font of a_font's glyphs: glyph 0 empty (.notdef), then each glyph in code order, mapped from its code by a format 4
    // cmap. The tables are the ones stb_truetype, and so ImGui, reads: cmap, glyf, head, hhea, hmtx, loca, maxp; no hinting and no
    // checksums, which it doesn't check.
    inline Bytes BuildTrueType(const Font& a_font)
    {
        std::vector<const Glyph*> glyphs;
        for (const auto& g : a_font.glyphs)
            if (g.code != 0 && g.code != 0xffff) glyphs.push_back(&g);
        std::ranges::sort(glyphs, {}, [](const Glyph* a_g) { return a_g->code; });
        glyphs.erase(std::unique(glyphs.begin(), glyphs.end(), [](const Glyph* a_a, const Glyph* a_b) { return a_a->code == a_b->code; }), glyphs.end());
        const std::size_t count = glyphs.size() + 1;

        Writer glyf;
        std::vector<std::uint32_t> loca{ 0, 0 };   // where each glyph starts, and the end: glyph 0 is empty, so glyph 1 starts at 0 too
        Box all;
        std::int32_t maxAdvance = 0, minLeft = 0, minRight = 0, maxExtent = 0;
        std::uint32_t maxPoints = 0, maxContours = 0;
        std::vector<std::pair<std::int32_t, std::int32_t>> metrics{ { a_font.unitsPerEm / 2, 0 } };   // advance and left side bearing
        for (const Glyph* g : glyphs) {
            const Box b = BoundsOf(g->contours);
            metrics.emplace_back(std::max(g->advance, 0), b.any ? b.x0 : 0);
            maxAdvance = std::max(maxAdvance, g->advance);
            if (b.any) {
                std::uint32_t points = 0;
                glyf.S16(static_cast<std::int32_t>(g->contours.size()));
                glyf.S16(b.x0); glyf.S16(b.y0); glyf.S16(b.x1); glyf.S16(b.y1);
                for (const auto& c : g->contours) { points += static_cast<std::uint32_t>(c.size()); glyf.U16(points - 1); }
                glyf.U16(0);   // no instructions
                for (const auto& c : g->contours) for (const auto& p : c) glyf.U8(p.on ? 1 : 0);   // x and y each a 16-bit change
                std::int32_t last = 0;
                for (const auto& c : g->contours) for (const auto& p : c) { glyf.S16(p.x - last); last = p.x; }
                last = 0;
                for (const auto& c : g->contours) for (const auto& p : c) { glyf.S16(p.y - last); last = p.y; }
                glyf.Pad4();
                maxPoints = std::max(maxPoints, points);
                maxContours = std::max(maxContours, static_cast<std::uint32_t>(g->contours.size()));
                if (!all.any) all = b;
                all.x0 = std::min(all.x0, b.x0); all.y0 = std::min(all.y0, b.y0); all.x1 = std::max(all.x1, b.x1); all.y1 = std::max(all.y1, b.y1);
                all.any = true;
                minLeft = std::min(minLeft, b.x0);
                minRight = std::min(minRight, g->advance - b.x1);
                maxExtent = std::max(maxExtent, b.x1);
            }
            loca.push_back(static_cast<std::uint32_t>(glyf.bytes.size()));
        }

        struct Table { std::uint32_t tag; Bytes data; };
        std::vector<Table> tables;
        auto tagOf = [](const char* a_s) { return static_cast<std::uint32_t>(a_s[0]) << 24 | static_cast<std::uint32_t>(a_s[1]) << 16 | static_cast<std::uint32_t>(a_s[2]) << 8 | static_cast<std::uint32_t>(a_s[3]); };

        {   // cmap: one format 4 subtable, Windows Unicode BMP. Runs of codes whose glyphs follow on make one segment each, then 0xFFFF's.
            struct Segment { std::uint16_t start, end; std::uint16_t delta; };
            std::vector<Segment> segments;
            for (std::size_t i = 0; i < glyphs.size(); ++i) {
                const std::uint16_t code = glyphs[i]->code, glyph = static_cast<std::uint16_t>(i + 1);
                const std::uint16_t delta = static_cast<std::uint16_t>(glyph - code);
                if (!segments.empty() && segments.back().end + 1 == code && segments.back().delta == delta) segments.back().end = code;
                else segments.push_back({ code, code, delta });
            }
            segments.push_back({ 0xffff, 0xffff, 1 });
            const std::uint32_t n = static_cast<std::uint32_t>(segments.size());
            std::uint32_t power = 1, selector = 0;
            while (power * 2 <= n) { power *= 2; ++selector; }
            Writer w;
            w.U16(0); w.U16(1);           // version, one subtable
            w.U16(3); w.U16(1); w.U32(12);  // Windows, Unicode BMP, at 12
            const std::size_t start = w.bytes.size();
            w.U16(4); w.U16(0); w.U16(0);   // format 4, its length (below), language
            w.U16(n * 2); w.U16(power * 2); w.U16(selector); w.U16(n * 2 - power * 2);
            for (const auto& s : segments) w.U16(s.end);
            w.U16(0);
            for (const auto& s : segments) w.U16(s.start);
            for (const auto& s : segments) w.U16(s.delta);
            for (std::size_t i = 0; i < segments.size(); ++i) w.U16(0);
            w.Put16At(start + 2, static_cast<std::uint32_t>(w.bytes.size() - start));
            tables.push_back({ tagOf("cmap"), std::move(w.bytes) });
        }
        tables.push_back({ tagOf("glyf"), std::move(glyf.bytes) });
        {
            Writer w;
            w.U32(0x00010000); w.U32(0x00010000); w.U32(0); w.U32(0x5F0F3CF5);   // version, revision, checksum adjustment, magic
            w.U16(0x000B); w.U16(static_cast<std::uint32_t>(a_font.unitsPerEm));
            w.U32(0); w.U32(0); w.U32(0); w.U32(0);   // created, modified
            w.S16(all.x0); w.S16(all.y0); w.S16(all.x1); w.S16(all.y1);
            w.U16((a_font.bold ? 1u : 0u) | (a_font.italic ? 2u : 0u));
            w.U16(8); w.S16(2); w.S16(1); w.S16(0);   // smallest size, direction hint, long loca, glyph format
            tables.push_back({ tagOf("head"), std::move(w.bytes) });
        }
        {
            Writer w;
            w.U32(0x00010000);
            w.S16(a_font.ascent); w.S16(-a_font.descent); w.S16(a_font.leading);
            w.U16(static_cast<std::uint32_t>(std::max(maxAdvance, 0))); w.S16(minLeft); w.S16(minRight); w.S16(maxExtent);
            w.S16(1); w.S16(0); w.S16(0);   // caret upright
            for (int i = 0; i < 4; ++i) w.S16(0);
            w.S16(0); w.U16(static_cast<std::uint32_t>(count));
            tables.push_back({ tagOf("hhea"), std::move(w.bytes) });
        }
        {
            Writer w;
            for (const auto& [advance, left] : metrics) { w.U16(static_cast<std::uint32_t>(std::min(advance, 65535))); w.S16(left); }
            tables.push_back({ tagOf("hmtx"), std::move(w.bytes) });
        }
        {
            Writer w;
            for (const auto offset : loca) w.U32(offset);
            tables.push_back({ tagOf("loca"), std::move(w.bytes) });
        }
        {
            Writer w;
            w.U32(0x00010000); w.U16(static_cast<std::uint32_t>(count)); w.U16(maxPoints); w.U16(maxContours);
            w.U16(0); w.U16(0); w.U16(2);   // composites, zones
            for (int i = 0; i < 8; ++i) w.U16(0);
            tables.push_back({ tagOf("maxp"), std::move(w.bytes) });
        }

        Writer out;
        const std::uint32_t n = static_cast<std::uint32_t>(tables.size());
        std::uint32_t power = 1, selector = 0;
        while (power * 2 <= n) { power *= 2; ++selector; }
        out.U32(0x00010000); out.U16(n); out.U16(power * 16); out.U16(selector); out.U16(n * 16 - power * 16);
        std::uint32_t at = 12 + 16 * n;
        for (const auto& t : tables) {
            out.U32(t.tag); out.U32(0); out.U32(at); out.U32(static_cast<std::uint32_t>(t.data.size()));
            at += static_cast<std::uint32_t>((t.data.size() + 3) / 4 * 4);
        }
        for (const auto& t : tables) { out.bytes.insert(out.bytes.end(), t.data.begin(), t.data.end()); out.Pad4(); }
        return out.bytes;
    }

    // ---- Finding the files ----

    // FontConfig.txt: the font an alias such as "$MAIN_Font" maps to ("Roboto Condensed"), or the name itself if it isn't an alias. And
    // the movies the fonts come from, its fontlib lines, in order.
    struct FontConfig
    {
        std::vector<std::string> libraries;
        std::vector<std::pair<std::string, std::string>> map;   // alias, font
    };
    inline FontConfig ReadFontConfig(std::string_view a_text)
    {
        FontConfig out;
        auto quoted = [](std::string_view a_line, std::size_t a_from, std::size_t& a_end) -> std::optional<std::string> {
            const auto open = a_line.find('"', a_from);
            if (open == std::string_view::npos) return std::nullopt;
            const auto close = a_line.find('"', open + 1);
            if (close == std::string_view::npos) return std::nullopt;
            a_end = close + 1;
            return std::string(a_line.substr(open + 1, close - open - 1));
        };
        while (!a_text.empty()) {
            const auto nl = a_text.find('\n');
            std::string_view line = a_text.substr(0, nl);
            a_text.remove_prefix(nl == std::string_view::npos ? a_text.size() : nl + 1);
            while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.remove_prefix(1);
            std::size_t end = 0;
            if (line.starts_with("fontlib")) {
                if (auto lib = quoted(line, 7, end)) out.libraries.push_back(*lib);
            } else if (line.starts_with("map")) {
                auto alias = quoted(line, 3, end);
                std::size_t end2 = 0;
                auto font = alias ? quoted(line, end, end2) : std::nullopt;
                if (alias && font) out.map.emplace_back(*alias, *font);
            }
        }
        return out;
    }
    inline std::string FontFor(const FontConfig& a_config, std::string_view a_name)
    {
        for (const auto& [alias, font] : a_config.map)
            if (alias == a_name) return font;
        return std::string(a_name);
    }

    // A general BA2's entry: where its bytes are, packed (zlib) or not.
    struct ArchiveEntry
    {
        std::uint64_t offset = 0;
        std::uint32_t packed = 0, size = 0;
    };
    inline bool SameName(std::string_view a_a, std::string_view a_b)
    {
        if (a_a.size() != a_b.size()) return false;
        for (std::size_t i = 0; i < a_a.size(); ++i) {
            auto fold = [](char a_c) { return a_c == '/' ? '\\' : (a_c >= 'A' && a_c <= 'Z' ? static_cast<char>(a_c - 'A' + 'a') : a_c); };
            if (fold(a_a[i]) != fold(a_b[i])) return false;
        }
        return true;
    }
    // a_read(offset, count, out) reads the archive. The name compares without case, / as \.
    inline std::optional<ArchiveEntry> FindInArchive(const std::function<bool(std::uint64_t, std::size_t, std::uint8_t*)>& a_read, std::string_view a_name)
    {
        std::uint8_t head[24];
        if (!a_read(0, sizeof(head), head)) return std::nullopt;
        const std::span<const std::uint8_t> h(head);
        if (std::memcmp(head, "BTDX", 4) != 0 || std::memcmp(head + 8, "GNRL", 4) != 0) return std::nullopt;
        const std::uint32_t count = U32(h, 12);
        const std::uint64_t names = static_cast<std::uint64_t>(U32(h, 16)) | static_cast<std::uint64_t>(U32(h, 20)) << 32;
        if (count == 0 || count > 1000000) return std::nullopt;
        Bytes entries(static_cast<std::size_t>(count) * 36);
        if (!a_read(24, entries.size(), entries.data())) return std::nullopt;
        std::uint64_t at = names;
        for (std::uint32_t i = 0; i < count; ++i) {
            std::uint8_t lengthBytes[2];
            if (!a_read(at, 2, lengthBytes)) return std::nullopt;
            const std::size_t length = static_cast<std::size_t>(lengthBytes[0] | (lengthBytes[1] << 8));
            std::string name(length, '\0');
            if (length && !a_read(at + 2, length, reinterpret_cast<std::uint8_t*>(name.data()))) return std::nullopt;
            at += 2 + length;
            if (!SameName(name, a_name)) continue;
            const std::span<const std::uint8_t> e(entries.data() + static_cast<std::size_t>(i) * 36, 36);
            ArchiveEntry out;
            out.offset = static_cast<std::uint64_t>(U32(e, 16)) | static_cast<std::uint64_t>(U32(e, 20)) << 32;
            out.packed = U32(e, 24);
            out.size = U32(e, 28);
            return out;
        }
        return std::nullopt;
    }
}
