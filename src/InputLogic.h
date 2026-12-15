#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ngvr::input
{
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

    // y must also beat x so a turn pushed a little up isn't a flick; off under half the threshold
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

    // taken only once near the middle with the grip held, so a walk already going goes on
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

    // x must also beat y so a flick up doesn't turn
    inline int StepSnap(bool& a_armed, float a_x, float a_y, float a_threshold)
    {
        if (std::fabs(a_x) < a_threshold) { a_armed = true; return 0; }
        if (!a_armed || std::fabs(a_x) <= std::fabs(a_y)) return 0;
        a_armed = false;
        return a_x > 0 ? 1 : -1;
    }

    struct Sticks
    {
        float down[2]{};
        float pulse[2]{};
        bool  passing[2]{};
        bool  together = false;
    };

    struct SticksOut
    {
        bool pass[2]{};
    };

    // hands can't press both clicks on one frame, so a lone click waits a_wait before the game sees it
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
                if (a_s.down[h] > 0 && !a_s.passing[h] && !a_s.together && a_wait > 0) a_s.pulse[h] = a_wait;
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

    inline bool HeldFor(float& a_held, bool a_down, float a_dt, float a_hold)
    {
        a_held = a_down ? a_held + a_dt : 0;
        return a_down && a_held >= a_hold - 1e-5f;
    }

    inline int QuickClickHand(bool a_quickEnabled, int a_openHand) { return a_quickEnabled ? a_openHand : -1; }

    // shared by Input.cpp's presses and PromptsLogic.h's hints so the two can't disagree; 8 and 9 are the stick clicks
    inline bool ReachesGame(int a_control, int a_hand, int a_quickHand) { return !((a_control == 8 || a_control == 9) && a_hand == a_quickHand); }

    inline int MenuStickHand(StickRole a_role, int a_laserHand)
    {
        if (a_laserHand < 0 || a_laserHand > 1 || a_role == StickRole::None) return -1;
        return a_role == StickRole::Move ? a_laserHand : 1 - a_laserHand;
    }

    // the triggers get NGVR's own tags 0x10000 (LT) and 0x20000 (RT), which aren't XInput bits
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

    inline std::string_view PadNameOf(std::uint32_t a_bit)
    {
        constexpr std::string_view kNames[]{ "a", "b", "x", "y", "lb", "rb", "start", "back", "ls", "rs", "dpadup", "dpaddown", "dpadleft",
            "dpadright", "lt", "rt" };
        for (const auto n : kNames) if (PadBitOf(n) == a_bit && a_bit != 0) return n;
        return {};
    }

    // far presses reach nothing so the trigger can work a bolt; decided at press, so moving while held changes nothing
    struct NearGate { bool down = false, passes = false; };
    inline bool StepNearGate(NearGate& a_g, bool a_held, float a_distance, float a_near)
    {
        if (a_held && !a_g.down) a_g.passes = a_near <= 0.0f || (a_distance >= 0.0f && a_distance <= a_near);
        a_g.down = a_held;
        if (!a_held) a_g.passes = false;
        return a_held && a_g.passes;
    }

    // a tap still activates, but a hold can't reach the game's hold that leaves the armor; that's the off hand's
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

    // triggers are 0x9 and 0xa in the game's control map, measured from its gameplay map: SecondaryAttack 0x9, PrimaryAttack 0xa
    inline std::uint32_t GameCodeOf(std::uint32_t a_bit) { return a_bit == 0x10000 ? 0x9 : a_bit == 0x20000 ? 0xa : a_bit; }
    inline std::uint32_t PadBitOfGameCode(std::uint32_t a_code)
    {
        if (a_code == 0x9) return 0x10000;
        if (a_code == 0xa) return 0x20000;
        return a_code != 0 && a_code <= 0xF3FF && (a_code & (a_code - 1)) == 0 ? a_code : 0;   // one XInput button
    }
}
