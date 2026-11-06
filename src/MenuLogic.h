#pragma once
// MenuLogic.h - NGVR's own menu in the headset ([Menu]): the hold that opens it, which presses count while it's open, where the laser
// is on its picture, and what the Quick page lists. No game and no ImGui here: tests/MenuTests.cpp.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace ngvr::menu
{
    // A control held a_seconds: true once per hold, on the frame it gets there; let go, it can fire again. a_seconds <= 0: never.
    struct Hold
    {
        bool  down = false, fired = false;
        float held = 0;
    };
    inline bool StepHold(Hold& a_h, bool a_down, float a_dt, float a_seconds)
    {
        if (!a_down || a_seconds <= 0) { a_h = {}; return false; }
        a_h.held = a_h.down ? a_h.held + std::max(a_dt, 0.0f) : 0.0f;
        a_h.down = true;
        if (a_h.fired || a_h.held < a_seconds) return false;
        a_h.fired = true;
        return true;
    }

    // The buttons while the menu is open, a bit each as Headset.h has them. One already down as the menu opens (the stick clicks that
    // opened it, a trigger still held) counts for nothing until it's let go: the menu mustn't take the hand that opened it as a click.
    struct Buttons
    {
        std::uint32_t was[2]{}, live[2]{};
    };
    // As the menu opens, with what's held then.
    inline void Arm(Buttons& a_b, const std::uint32_t a_now[2])
    {
        for (int h = 0; h < 2; ++h) { a_b.was[h] = a_now[h]; a_b.live[h] = ~a_now[h]; }
    }
    struct Step
    {
        std::uint32_t pressed[2]{};   // down this frame, and not last
        std::uint32_t held[2]{};      // down, and pressed since the menu opened
    };
    inline Step StepButtons(Buttons& a_b, const std::uint32_t a_now[2])
    {
        Step s;
        for (int h = 0; h < 2; ++h) {
            a_b.live[h] |= ~a_now[h];
            s.held[h] = a_now[h] & a_b.live[h];
            s.pressed[h] = s.held[h] & ~a_b.was[h];
            a_b.was[h] = a_now[h];
        }
        return s;
    }

    // Where the laser's hit is in the menu's picture, in its pixels: u from the left, v from the top, both 0..1 on it.
    struct Pixel { float x = 0, y = 0; };
    inline Pixel ToPixels(float a_u, float a_v, int a_width, int a_height)
    {
        return { std::clamp(a_u, 0.0f, 1.0f) * static_cast<float>(a_width), std::clamp(a_v, 0.0f, 1.0f) * static_cast<float>(a_height) };
    }

    // The right stick's y as the mouse wheel, in notches this frame: up scrolls up. Inside a_deadzone, nothing. A long frame counts as
    // a tenth of a second, so a stall doesn't throw the page.
    inline float WheelNotches(float a_stickY, float a_deadzone, float a_notchesPerSecond, float a_dt)
    {
        if (std::abs(a_stickY) <= a_deadzone) return 0.0f;
        return a_stickY * a_notchesPerSecond * std::clamp(a_dt, 0.0f, 0.1f);
    }

    // A setting's text as a switch: 1, true, yes and on are on, as config::Reader reads a bool.
    inline bool IsOn(std::string_view a_text)
    {
        auto is = [&](std::string_view a_word) {
            return a_text.size() == a_word.size() && std::equal(a_text.begin(), a_text.end(), a_word.begin(), [](char a, char b) { return (a >= 'A' && a <= 'Z' ? a - 'A' + 'a' : a) == b; });
        };
        return is("1") || is("true") || is("yes") || is("on");
    }

    // The Quick page: the switches that change most how the game plays, each a [Section] key in NGVR.ini that can change while the game runs.
    struct Switch
    {
        std::string_view section, key, label, help;
    };
    inline constexpr Switch kQuick[]{
        { "Hands", "bFrikArms", "FRIK arms", "The shoulders reach after the hands, as FRIK solves an arm." },
        { "Hands", "bHandDamping", "Steady hands", "Takes the shake out of the hands, as FRIK does. Not through a scope." },
        { "Body", "bFrikPosture", "Bend at the hips", "As the head comes down the body leans and the hips go back, as FRIK does." },
        { "Hands", "bTwoHandAnimationGrip", "Off hand from the animation", "The other hand holds a two-handed gun where the game's animation has it." },
        { "Input", "bSmoothTurn", "Smooth turning", "The right stick turns you steadily instead of in snaps." },
    };
}
