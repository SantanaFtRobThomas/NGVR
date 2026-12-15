#pragma once
#include "Headset.h"
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::keyboard
{
    struct Pad
    {
        std::uint32_t buttons = 0;
        float         trigger = 0, grip = 0, stickX = 0, stickY = 0;
    };

    // the trigger typing on SteamVR's keyboard would click the bench; Done's press would reach the game as a fresh one
    struct Hold
    {
        std::uint32_t latched[2]{};
        bool          stick[2]{};
        bool          trigger[2]{}, grip[2]{};
    };
    inline constexpr float kStickRest = 0.3f, kAnalogRest = 0.1f;

    inline void Filter(Hold& a_hold, Pad& a_pad, int a_hand, bool a_up)
    {
        const bool stickOut = std::fabs(a_pad.stickX) > kStickRest || std::fabs(a_pad.stickY) > kStickRest;
        if (a_up) {
            a_hold.latched[a_hand] |= a_pad.buttons & kPressBits;
            a_hold.stick[a_hand] = a_hold.stick[a_hand] || stickOut;
            a_hold.trigger[a_hand] = a_hold.trigger[a_hand] || a_pad.trigger > kAnalogRest;
            a_hold.grip[a_hand] = a_hold.grip[a_hand] || a_pad.grip > kAnalogRest;
            a_pad.buttons &= ~kPressBits;
            a_pad.trigger = a_pad.grip = a_pad.stickX = a_pad.stickY = 0;
            return;
        }
        a_hold.latched[a_hand] &= a_pad.buttons;
        a_pad.buttons &= ~a_hold.latched[a_hand];
        if (a_hold.stick[a_hand] && !stickOut) a_hold.stick[a_hand] = false;
        if (a_hold.stick[a_hand]) a_pad.stickX = a_pad.stickY = 0;
        if (a_hold.trigger[a_hand] && a_pad.trigger <= kAnalogRest) a_hold.trigger[a_hand] = false;
        if (a_hold.trigger[a_hand]) a_pad.trigger = 0;
        if (a_hold.grip[a_hand] && a_pad.grip <= kAnalogRest) a_hold.grip[a_hand] = false;
        if (a_hold.grip[a_hand]) a_pad.grip = 0;
    }

    inline bool Holding(const Hold& a_hold)
    {
        return a_hold.latched[0] || a_hold.latched[1] || a_hold.stick[0] || a_hold.stick[1] || a_hold.trigger[0] || a_hold.trigger[1] ||
               a_hold.grip[0] || a_hold.grip[1];
    }

    struct FakeAnswer
    {
        bool        on = false;
        float       seconds = 0;
        bool        done = false;
        std::string text;
    };
    inline FakeAnswer ParseFake(std::string_view a_spec)
    {
        FakeAnswer f;
        if (a_spec.empty()) return f;
        const auto colon = a_spec.find(':');
        const std::string number{ a_spec.substr(0, colon) };
        char* end = nullptr;
        const float t = std::strtof(number.c_str(), &end);
        if (number.empty() || end != number.c_str() + number.size() || !(t >= 0)) return f;
        f.on = true;
        f.seconds = t;
        if (colon != std::string_view::npos) { f.done = true; f.text = std::string{ a_spec.substr(colon + 1) }; }
        return f;
    }

    // row-major like OpenVR's HmdMatrix34_t; a head looking straight down has no heading, so its top stands in
    inline bool KeyboardPlace(const float a_head[3][4], float a_distance, float a_drop, float a_out[3][4])
    {
        if (!(a_distance > 0)) return false;
        float fx = -a_head[0][2], fz = -a_head[2][2];
        float len = std::sqrt(fx * fx + fz * fz);
        if (len < 1e-3f) { fx = -a_head[0][1] * (a_head[1][2] > 0 ? -1.0f : 1.0f); fz = -a_head[2][1] * (a_head[1][2] > 0 ? -1.0f : 1.0f); len = std::sqrt(fx * fx + fz * fz); }
        if (len < 1e-6f) { fx = 0; fz = -1; len = 1; }
        fx /= len; fz /= len;
        const float x[3]{ -fz, 0, fx }, y[3]{ 0, 1, 0 }, z[3]{ -fx, 0, -fz };
        const float t[3]{ a_head[0][3] + fx * a_distance, a_head[1][3] - a_drop, a_head[2][3] + fz * a_distance };
        for (int r = 0; r < 3; ++r) { a_out[r][0] = x[r]; a_out[r][1] = y[r]; a_out[r][2] = z[r]; a_out[r][3] = t[r]; }
        return true;
    }

    // for PCs where SteamVR's keyboard never draws, logging "render layout==null, bailing"
    enum class KeyKind : std::uint8_t { Char, Back, Shift, Caps, Space, Clear, Done, Cancel };
    struct KeyDef
    {
        const char* lower;
        const char* upper;
        KeyKind     kind = KeyKind::Char;
        float       width = 1;
    };
    inline const std::vector<std::vector<KeyDef>>& Layout()
    {
        using K = KeyKind;
        static const std::vector<std::vector<KeyDef>> rows{
            { { "1", "!" }, { "2", "@" }, { "3", "#" }, { "4", "$" }, { "5", "%" }, { "6", "^" }, { "7", "&" }, { "8", "*" }, { "9", "(" },
              { "0", ")" }, { "-", "_" }, { "=", "+" }, { "Back", "Back", K::Back, 1.6f } },
            { { "q", "Q" }, { "w", "W" }, { "e", "E" }, { "r", "R" }, { "t", "T" }, { "y", "Y" }, { "u", "U" }, { "i", "I" }, { "o", "O" },
              { "p", "P" }, { "[", "{" }, { "]", "}" }, { "Clear", "Clear", K::Clear, 1.6f } },
            { { "Caps", "Caps", K::Caps, 1.3f }, { "a", "A" }, { "s", "S" }, { "d", "D" }, { "f", "F" }, { "g", "G" }, { "h", "H" }, { "j", "J" },
              { "k", "K" }, { "l", "L" }, { ";", ":" }, { "'", "\"" }, { "Done", "Done", K::Done, 1.3f } },
            { { "Shift", "Shift", K::Shift, 1.8f }, { "z", "Z" }, { "x", "X" }, { "c", "C" }, { "v", "V" }, { "b", "B" }, { "n", "N" }, { "m", "M" },
              { ",", "<" }, { ".", ">" }, { "/", "?" }, { "Shift", "Shift", K::Shift, 1.8f } },
            { { "Cancel", "Cancel", K::Cancel, 2.5f }, { "Space", "Space", K::Space, 8.6f }, { "Done", "Done", K::Done, 2.5f } },
        };
        return rows;
    }

    // the limit counts code points, not bytes; 0 for none
    struct Typing
    {
        std::string   text;
        std::uint32_t limit = 0;
        bool          shift = false, caps = false;
    };

    inline std::size_t Chars(std::string_view a_utf8)
    {
        std::size_t n = 0;
        for (const char c : a_utf8) if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) ++n;
        return n;
    }

    inline bool IsLetter(const KeyDef& a_k) { return a_k.kind == KeyKind::Char && a_k.lower[0] >= 'a' && a_k.lower[0] <= 'z' && a_k.lower[1] == 0; }

    inline std::string_view Face(const KeyDef& a_k, const Typing& a_t)
    {
        if (a_k.kind != KeyKind::Char) return a_k.lower;
        const bool up = IsLetter(a_k) ? a_t.shift != a_t.caps : a_t.shift;
        return up ? a_k.upper : a_k.lower;
    }

    inline int Press(Typing& a_t, const KeyDef& a_k)
    {
        const auto add = [&](std::string_view a_s) {
            if (a_t.limit == 0 || Chars(a_t.text) + Chars(a_s) <= a_t.limit) a_t.text += a_s;
        };
        switch (a_k.kind) {
        case KeyKind::Char:
            add(Face(a_k, a_t));
            a_t.shift = false;
            return 0;
        case KeyKind::Space: add(" "); a_t.shift = false; return 0;
        case KeyKind::Back:
            while (!a_t.text.empty() && (static_cast<unsigned char>(a_t.text.back()) & 0xC0) == 0x80) a_t.text.pop_back();
            if (!a_t.text.empty()) a_t.text.pop_back();
            return 0;
        case KeyKind::Shift: a_t.shift = !a_t.shift; return 0;
        case KeyKind::Caps: a_t.caps = !a_t.caps; return 0;
        case KeyKind::Clear: a_t.text.clear(); return 0;
        case KeyKind::Done: return 1;
        case KeyKind::Cancel: return 2;
        }
        return 0;
    }

    // for the harness's RM aim and the log
    inline std::string KeyLabel(std::size_t a_row, std::size_t a_col) { return "key " + std::to_string(a_row) + "." + std::to_string(a_col); }
}
