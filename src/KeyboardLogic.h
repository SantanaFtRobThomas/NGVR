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
}
