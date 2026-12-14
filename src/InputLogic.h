#pragma once
// InputLogic.h - the two stick clicks. Alone, each is the game's (sprint and sneak on the pad); both together are NGVR's hold (recentre,
// the menu, grip adjust mode). Hands can't press both on the same frame, so the first one down waits a moment before the game sees it.
// And what each stick is for ([Input] sLeftStick, sRightStick): one moves; the other turns, and a flick of it up or down presses a button.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ngvr::input
{
    // What a stick does. Move: the player walks and strafes by it. Turn: its x turns the player, snapping or smooth, and in play a flick
    // up or down presses [Input] sTurnStickUp or sTurnStickDown; in a menu that pauses the game its y goes to the pad, to scroll.
    enum class StickRole { None, Move, Turn };

    inline StickRole StickRoleOf(std::string_view a_text)
    {
        auto is = [&](std::string_view a_word) {
            if (a_text.size() != a_word.size()) return false;
            for (std::size_t i = 0; i < a_word.size(); ++i) {
                const char c = a_text[i];
                if ((c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c) != a_word[i]) return false;
            }
            return true;
        };
        if (is("move")) return StickRole::Move;
        if (is("turn")) return StickRole::Turn;
        return StickRole::None;
    }

    // A flick up or down, held: on once the stick's y is past a_threshold and more than its x, so a turn pushed a little up isn't one;
    // off again once it's back under half that.
    struct Flick
    {
        bool up = false, down = false;
    };
    inline void StepFlick(Flick& a_f, float a_x, float a_y, float a_threshold)
    {
        const float release = a_threshold * 0.5f;
        const bool leads = std::fabs(a_y) > std::fabs(a_x);
        a_f.up = a_f.up ? a_y > release : (!a_f.down && leads && a_y >= a_threshold);
        a_f.down = a_f.down ? a_y < -release : (!a_f.up && leads && a_y <= -a_threshold);
    }

    // [Reload] bHammerFlickMoveStick: the gun hand's stick as the hammer's thumb when it's the moving stick, as left-handed. a_grip: the gun
    // hand's grip is the hammer's. The stick's the thumb's, and walks nowhere (ours), from when it's near the middle with the grip held,
    // so a walk already going goes on, till it's back there with the grip let go. True on the poll a flick back begins.
    struct ThumbStick
    {
        bool  ours = false;
        Flick flick;
    };
    inline bool StepThumbStick(ThumbStick& a_t, bool a_grip, float a_x, float a_y, float a_threshold)
    {
        const bool middle = std::sqrt(a_x * a_x + a_y * a_y) < a_threshold * 0.5f;
        a_t.ours = a_grip ? a_t.ours || middle : a_t.ours && !middle;
        const bool was = a_t.flick.down;
        if (a_grip && a_t.ours) StepFlick(a_t.flick, a_x, a_y, a_threshold);
        else a_t.flick = {};
        return a_t.flick.down && !was;
    }

    // A snap turn: +1 right or -1 left once the stick's x is past a_threshold and more than its y, so a flick up doesn't turn; then
    // nothing until it's back under the threshold.
    inline int StepSnap(bool& a_armed, float a_x, float a_y, float a_threshold)
    {
        if (std::fabs(a_x) < a_threshold) { a_armed = true; return 0; }
        if (!a_armed || std::fabs(a_x) <= std::fabs(a_y)) return 0;
        a_armed = false;
        return a_x > 0 ? 1 : -1;
    }

    struct Sticks
    {
        float down[2]{};      // seconds each has been down, while the other hasn't joined
        float pulse[2]{};     // seconds left of a tap that ended before the wait, still being shown to the game
        bool  passing[2]{};   // reached the game this press
        bool  together = false;   // both went down: neither reaches the game until both are up
    };

    struct SticksOut
    {
        bool pass[2]{};
    };

    // One poll. a_wait: how long a click alone waits before the game sees it; 0 = at once. A click let go before the wait is shown to the
    // game for a_wait after, so a quick tap still sprints or sneaks. The other click joining within the wait makes them the hold, and
    // nothing of either reaches the game until both are up.
    inline SticksOut StepSticks(Sticks& a_s, bool a_left, bool a_right, float a_dt, float a_wait)
    {
        const bool now[2]{ a_left, a_right };
        SticksOut out;
        if (now[0] && now[1]) {
            a_s.together = true;
            for (int h = 0; h < 2; ++h) { a_s.down[h] = 0; a_s.pulse[h] = 0; a_s.passing[h] = false; }
        }
        if (!now[0] && !now[1]) a_s.together = false;
        for (int h = 0; h < 2; ++h) {
            if (now[h]) {
                if (a_s.together) continue;
                a_s.pulse[h] = 0;
                a_s.down[h] += a_dt;
                if (a_s.down[h] >= a_wait) a_s.passing[h] = true;
                out.pass[h] = a_s.passing[h];
            } else {
                if (a_s.down[h] > 0 && !a_s.passing[h] && !a_s.together && a_wait > 0) a_s.pulse[h] = a_wait;   // a tap: show it now
                a_s.down[h] = 0;
                a_s.passing[h] = false;
                if (a_s.pulse[h] > 1e-4f) {   // what rounding leaves of the last step isn't a poll's worth
                    out.pass[h] = true;
                    a_s.pulse[h] -= a_dt;
                }
            }
        }
        return out;
    }

    // A press that counts once it's been held a_hold seconds; a_held carries how long so far. 0 counts it at once.
    inline bool HeldFor(float& a_held, bool a_down, float a_dt, float a_hold)
    {
        a_held = a_down ? a_held + a_dt : 0;
        return a_down && a_held >= a_hold - 1e-5f;
    }

    // [Quick] sOpen: the hand whose stick click opens the quick menu (0 left, 1 right); -1 with [Quick] bEnabled off.
    inline int QuickClickHand(bool a_quickEnabled, int a_openHand) { return a_quickEnabled ? a_openHand : -1; }

    // Whether control a_control (Settings::map's order: 8 and 9 the stick clicks), on hand a_hand now, can reach the game at all: the
    // quick menu's stick click never does. Input.cpp decides the press by this, and [Prompts] bTrueHints puts no hint on a control
    // that can't (PromptsLogic.h WantedMark's a_taken), so the two can't disagree.
    inline bool ReachesGame(int a_control, int a_hand, int a_quickHand) { return !((a_control == 8 || a_control == 9) && a_hand == a_quickHand); }

    // [Laser] bHandStickSteps: the hand whose stick does a_role while the laser on a_laserHand works a menu: the laser's moves (it steps
    // the menu, as the pad's left stick), the other turns (the pad's right stick). -1 when there's no such hand (a_laserHand -1, or None).
    inline int MenuStickHand(StickRole a_role, int a_laserHand)
    {
        if (a_laserHand < 0 || a_laserHand > 1 || a_role == StickRole::None) return -1;
        return a_role == StickRole::Move ? a_laserHand : 1 - a_laserHand;
    }

    // A pad button by its name in the INI (lower case): its XInput bit, or for the triggers NGVR's own tags 0x10000 (LT) and 0x20000 (RT),
    // which aren't XInput bits; 0 for anything else, None included.
    inline std::uint32_t PadBitOf(std::string_view a_name)
    {
        constexpr std::pair<std::string_view, std::uint32_t> kNames[]{
            { "a", 0x1000 }, { "b", 0x2000 }, { "x", 0x4000 }, { "y", 0x8000 }, { "lb", 0x0100 }, { "rb", 0x0200 }, { "start", 0x0010 },
            { "back", 0x0020 }, { "ls", 0x0040 }, { "rs", 0x0080 }, { "dpadup", 0x0001 }, { "dpaddown", 0x0002 }, { "dpadleft", 0x0004 },
            { "dpadright", 0x0008 }, { "lt", 0x10000 }, { "rt", 0x20000 }
        };
        for (const auto& [n, bit] : kNames) if (a_name == n) return bit;
        return 0;
    }

    // [Input] sTriggerPadMenus: "Menu:Button" entries, comma separated ("PlayBinkMenu:Y,CreditsMenu:B"): a menu by the game's name and
    // the pad button both triggers press while it's up, by PadBitOf's names in any case. An entry without a known button is left out.
    struct TriggerPadEntry
    {
        std::string   menu;
        std::uint32_t pad = 0;
    };
    inline std::vector<TriggerPadEntry> TriggerPadEntries(std::string_view a_list)
    {
        const auto trim = [](std::string_view a_s) {
            while (!a_s.empty() && (a_s.front() == ' ' || a_s.front() == '\t')) a_s.remove_prefix(1);
            while (!a_s.empty() && (a_s.back() == ' ' || a_s.back() == '\t')) a_s.remove_suffix(1);
            return a_s;
        };
        std::vector<TriggerPadEntry> out;
        for (std::size_t at = 0; at <= a_list.size();) {
            const auto comma = std::min(a_list.find(',', at), a_list.size());
            const auto entry = a_list.substr(at, comma - at);
            at = comma + 1;
            const auto colon = entry.find(':');
            if (colon == std::string_view::npos) continue;
            const auto menu = trim(entry.substr(0, colon));
            std::string button(trim(entry.substr(colon + 1)));
            for (auto& ch : button) if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
            const auto pad = PadBitOf(button);
            if (!menu.empty() && pad != 0) out.push_back({ std::string(menu), pad });
        }
        return out;
    }

    // And back: a pad button's name in the INI (lower case) by its bit, the triggers by NGVR's tags; "" for anything else.
    inline std::string_view PadNameOf(std::uint32_t a_bit)
    {
        constexpr std::string_view kNames[]{ "a", "b", "x", "y", "lb", "rb", "start", "back", "ls", "rs", "dpadup", "dpaddown", "dpadleft",
            "dpadright", "lt", "rt" };
        for (const auto n : kNames) if (PadBitOf(n) == a_bit && a_bit != 0) return n;
        return {};
    }

    // [Input] fVatsNearHeadMetres: a control mapped to VATS reaches the game only for a press that began with its hand within a_near of
    // the head (between the eyes); a press begun further off reaches nothing until it's let go, so the trigger can work a bolt or hang
    // free the rest of the time. The decision is made as the press goes down and kept until it's let go, so moving the hand while it's
    // held changes nothing. a_near 0: every press, wherever the hand is. An unknown distance (no pose) is far.
    struct NearGate { bool down = false, passes = false; };
    inline bool StepNearGate(NearGate& a_g, bool a_held, float a_distance, float a_near)
    {
        if (a_held && !a_g.down) a_g.passes = a_near <= 0.0f || (a_distance >= 0.0f && a_distance <= a_near);
        a_g.down = a_held;
        if (!a_held) a_g.passes = false;
        return a_held && a_g.passes;
    }

    // [Input] fPowerArmorOnHandTapSeconds: in power armor the on hand's Activate reaches the game for at most a_cap seconds of each press,
    // so a tap still activates what you look at but a hold can't reach the game's hold to leave the armor; that's the off hand's
    // ([Input] bPowerArmorExitOffHand). Whether a press is capped is decided as it goes down (a_applies then) and kept until it's let go.
    // a_cap 0: never capped.
    struct TapCap { bool down = false, capped = false; float held = 0; };
    inline bool StepTapCap(TapCap& a_t, bool a_pressed, bool a_applies, float a_dt, float a_cap)
    {
        if (a_pressed && !a_t.down) { a_t.capped = a_applies && a_cap > 0.0f; a_t.held = 0; }
        a_t.down = a_pressed;
        if (!a_pressed) { a_t.capped = false; a_t.held = 0; return false; }
        const bool pass = !a_t.capped || a_t.held < a_cap;
        a_t.held += a_dt;
        return pass;
    }

    // [Workshop] bHoldToEnter: a press of the off hand's upper button begun in play with a workshop near is held back from the game. Let go
    // before a_hold seconds, it reaches the game then, as a press of a_tap seconds (the button's own control: Pause); held that long, it
    // fires once (workshop mode starts) and never reaches the game. A press begun with a_applies false reaches the game as it is.
    struct HoldOrTap { bool down = false, gated = false, fired = false; float held = 0, tapLeft = 0; };
    struct HoldOrTapStep { bool toGame = false, fire = false; };
    inline HoldOrTapStep StepHoldOrTap(HoldOrTap& a_g, bool a_pressed, bool a_applies, float a_dt, float a_hold, float a_tap)
    {
        HoldOrTapStep out;
        if (a_pressed && !a_g.down) { a_g.gated = a_applies && a_hold > 0.0f; a_g.fired = false; a_g.held = 0; a_g.tapLeft = 0; }
        if (!a_pressed && a_g.down && a_g.gated && !a_g.fired) a_g.tapLeft = a_tap;
        a_g.down = a_pressed;
        if (a_pressed) {
            if (!a_g.gated) { out.toGame = true; return out; }
            a_g.held += a_dt;
            if (!a_g.fired && a_g.held >= a_hold) { a_g.fired = true; out.fire = true; }
            return out;
        }
        a_g.gated = false;
        if (a_g.tapLeft > 1e-4f) { out.toGame = true; a_g.tapLeft -= a_dt; }
        return out;
    }

    // The code the game's control map has for a pad button: the XInput bit, but 0x9 and 0xa for the triggers (measured, its gameplay
    // map: SecondaryAttack 0x9, PrimaryAttack 0xa). And back.
    inline std::uint32_t GameCodeOf(std::uint32_t a_bit) { return a_bit == 0x10000 ? 0x9 : a_bit == 0x20000 ? 0xa : a_bit; }
    inline std::uint32_t PadBitOfGameCode(std::uint32_t a_code)
    {
        if (a_code == 0x9) return 0x10000;
        if (a_code == 0xa) return 0x20000;
        return a_code != 0 && a_code <= 0xF3FF && (a_code & (a_code - 1)) == 0 ? a_code : 0;   // one XInput button
    }
}
