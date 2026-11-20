#pragma once
// KeyboardLogic.h - [Input] bKeyboard's pure parts: the controllers held from the game while the keyboard is up, and [Debug]
// sFakeKeyboard's answer. Keyboard.cpp has the hook and the runtime; tests/KeyboardTests.cpp these.
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>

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
}
