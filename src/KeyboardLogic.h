#pragma once
// KeyboardLogic.h - [Input] bKeyboard's pure parts: the controllers held from the game while the keyboard is up, and [Debug]
// sFakeKeyboard's answer. Keyboard.cpp has the hook and the runtime; tests/KeyboardTests.cpp these.
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::keyboard
{
    // One controller as the hold sees it: Headset.h's VrButton bits, its analog trigger and grip, and its stick.
    struct Pad
    {
        std::uint32_t buttons = 0;
        float         trigger = 0, grip = 0, stickX = 0, stickY = 0;
    };

    // While the keyboard is up the game gets nothing from either controller: the trigger that types on SteamVR's keyboard would
    // also click the bench, and B would leave it. Once the keyboard is gone, each control still held from then (the trigger that
    // pressed Done) stays held back till it's let go, so it doesn't reach the game as a fresh press; a stick, till it's back near the
    // middle.
    struct Hold
    {
        std::uint32_t latched[2]{};    // buttons held back since the keyboard was up, till each is let go
        bool          stick[2]{};      // the stick held back till it's near the middle
        bool          trigger[2]{}, grip[2]{};
    };
    inline constexpr std::uint32_t kHeldBits = (1u << 0) | (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 5);   // the press bits
    inline constexpr float kStickRest = 0.3f, kAnalogRest = 0.1f;

    inline void Filter(Hold& a_hold, Pad& a_pad, int a_hand, bool a_up)
    {
        const bool stickOut = std::fabs(a_pad.stickX) > kStickRest || std::fabs(a_pad.stickY) > kStickRest;
        if (a_up) {
            a_hold.latched[a_hand] |= a_pad.buttons & kHeldBits;
            a_hold.stick[a_hand] = a_hold.stick[a_hand] || stickOut;
            a_hold.trigger[a_hand] = a_hold.trigger[a_hand] || a_pad.trigger > kAnalogRest;
            a_hold.grip[a_hand] = a_hold.grip[a_hand] || a_pad.grip > kAnalogRest;
            a_pad.buttons &= ~kHeldBits;
            a_pad.trigger = a_pad.grip = a_pad.stickX = a_pad.stickY = 0;
            return;
        }
        a_hold.latched[a_hand] &= a_pad.buttons;           // let go: no longer held back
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

    // [Debug] sFakeKeyboard: "seconds:text" answers Done with text that long after the keyboard came up; "seconds" alone closes it
    // without. Empty or unreadable: no fake keyboard.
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

    // [Input] fKeyboardDistance, fKeyboardDrop: where SteamVR's keyboard goes, as a 3x4 row-major matrix in the head's tracking space
    // (OpenVR's HmdMatrix34_t), from the head's own. a_distance metres ahead of the head along its heading (level), a_drop metres
    // below it, upright and facing it: the keyboard's -Z along the heading, its +Y up. A head looking straight down has no
    // heading: its top's direction stands in (looking straight up, the opposite). False for a distance of 0 or less (SteamVR's own place).
    inline bool KeyboardPlace(const float a_head[3][4], float a_distance, float a_drop, float a_out[3][4])
    {
        if (!(a_distance > 0)) return false;
        float fx = -a_head[0][2], fz = -a_head[2][2];   // the head's -Z, levelled
        float len = std::sqrt(fx * fx + fz * fz);
        if (len < 1e-3f) { fx = -a_head[0][1] * (a_head[1][2] > 0 ? -1.0f : 1.0f); fz = -a_head[2][1] * (a_head[1][2] > 0 ? -1.0f : 1.0f); len = std::sqrt(fx * fx + fz * fz); }
        if (len < 1e-6f) { fx = 0; fz = -1; len = 1; }
        fx /= len; fz /= len;
        // Columns: X right (-fz, 0, fx), Y up, Z back toward the head (-fx, 0, -fz).
        const float x[3]{ -fz, 0, fx }, y[3]{ 0, 1, 0 }, z[3]{ -fx, 0, -fz };
        const float t[3]{ a_head[0][3] + fx * a_distance, a_head[1][3] - a_drop, a_head[2][3] + fz * a_distance };
        for (int r = 0; r < 3; ++r) { a_out[r][0] = x[r]; a_out[r][1] = y[r]; a_out[r][2] = z[r]; a_out[r][3] = t[r]; }
        return true;
    }

    // [Input] bOwnKeyboard: NGVR's own keyboard, drawn in its menu's picture and typed on with the laser, for where SteamVR's never
    // draws (the user's PC: every one since 3 November logged "render layout==null, bailing", the rename of 2026-11-20 23:44 too).
    enum class KeyKind : std::uint8_t { Char, Back, Shift, Caps, Space, Clear, Done, Cancel };
    struct KeyDef
    {
        const char* lower;   // what it types, or its label
        const char* upper;   // with shift (or caps, for a letter)
        KeyKind     kind = KeyKind::Char;
        float       width = 1;   // in keys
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

    // What's typed: the text, at most a_limit characters (code points, not bytes; 0 for no limit), shift for the next key, caps.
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

    // What a key shows and types now: a letter's capital with shift or caps (not both), another character's other with shift.
    inline std::string_view Face(const KeyDef& a_k, const Typing& a_t)
    {
        if (a_k.kind != KeyKind::Char) return a_k.lower;
        const bool up = IsLetter(a_k) ? a_t.shift != a_t.caps : a_t.shift;
        return up ? a_k.upper : a_k.lower;
    }

    // A key pressed: 0 typing on, 1 Done, 2 Cancel. A character past the limit isn't typed; Back takes the last whole character.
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

    // A key's name for the harness's RM aim and the log: "key " and its row and place ("key 2.5" is the third row's sixth, 'g').
    inline std::string KeyLabel(std::size_t a_row, std::size_t a_col) { return "key " + std::to_string(a_row) + "." + std::to_string(a_col); }
}
