#pragma once
// GunPaletteLogic.h - [GunPalette]'s pure logic: its buttons as sButtons names them, and its mount on either hand. No game types;
// tests/GunPaletteTests.cpp.
#include "QuickLogic.h"

#include <cmath>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::gunpalette
{
    // A button: its label, the aid item it uses, and what the drawn gun must have for it to show: a keyword, or a form list of keywords.
    struct Button
    {
        std::string    label;
        quick::FormKey item;
        bool           needs = false;
        quick::FormKey need;
    };
    inline constexpr std::size_t kMostButtons = 8;

    namespace detail
    {
        inline std::string_view Trim(std::string_view a_s)
        {
            while (!a_s.empty() && (a_s.front() == ' ' || a_s.front() == '\t')) a_s.remove_prefix(1);
            while (!a_s.empty() && (a_s.back() == ' ' || a_s.back() == '\t')) a_s.remove_suffix(1);
            return a_s;
        }
        // One plugin|id, alone; false if it isn't one.
        inline bool OneKey(std::string_view a_s, quick::FormKey& a_key)
        {
            a_s = Trim(a_s);
            if (a_s.empty() || a_s.find(',') != std::string_view::npos) return false;
            const auto keys = quick::FormKeysOf(a_s);
            if (keys.size() != 1) return false;
            a_key = keys.front();
            return true;
        }
    }

    // sButtons: entries separated by ';', each "Label=plugin|id" or "Label=plugin|id@plugin|id" (the item, then what the gun needs), at
    // most kMostButtons. An entry that doesn't parse, or one past the last, is left out and named in a_bad.
    inline std::vector<Button> ButtonsOf(std::string_view a_list, std::vector<std::string>* a_bad = nullptr)
    {
        std::vector<Button> out;
        while (!a_list.empty()) {
            const auto semi = a_list.find(';');
            const std::string_view entry = detail::Trim(a_list.substr(0, semi));
            a_list.remove_prefix(semi == std::string_view::npos ? a_list.size() : semi + 1);
            if (entry.empty()) continue;
            const auto equals = entry.find('=');
            Button b;
            bool good = equals != std::string_view::npos && equals > 0;
            if (good) {
                b.label = std::string(detail::Trim(entry.substr(0, equals)));
                std::string_view rest = entry.substr(equals + 1);
                const auto at = rest.find('@');
                good = !b.label.empty() && detail::OneKey(rest.substr(0, at), b.item);
                if (good && at != std::string_view::npos) good = b.needs = detail::OneKey(rest.substr(at + 1), b.need);
            }
            if (good && out.size() < kMostButtons) out.push_back(std::move(b));
            else if (a_bad) a_bad->emplace_back(entry);
        }
        return out;
    }

    // [GunPalette] sMount is given for a gun in the right hand: on the left hand, mirrored (x, yaw and roll), as HandHud mirrors its pieces.
    // In the order the INI has it: x, y, z, pitch, yaw, roll.
    struct MountValues { float x = 0, y = 0, z = 0, pitch = 0, yaw = 0, roll = 0; };
    inline MountValues MountFor(const float (&a_m)[6], int a_hand)
    {
        MountValues m{ a_m[0], a_m[1], a_m[2], a_m[3], a_m[4], a_m[5] };
        if (a_hand == 0) { m.x = -m.x; m.yaw = -m.yaw; m.roll = -m.roll; }
        return m;
    }

    // [GunPalette] bStickMenu: a push of the stick to a side, once, as the gun stick menu takes it. 0 up, 1 right, 2 down, 3 left, the
    // longer axis winning, as the stick goes past a_threshold; -1 otherwise. It must be back under half of a_threshold first: as the
    // menu opens (a stick pushed as the grip was held, to turn, picks nothing) and between pushes, as Input.cpp's flicks are.
    struct StickPick
    {
        bool centred = false;   // been near the middle since the menu opened or the last push
        bool pushed = false;    // past a_threshold now
    };
    inline int StepStickPick(StickPick& a_p, float a_x, float a_y, float a_threshold)
    {
        const float r = std::sqrt(a_x * a_x + a_y * a_y);
        if (r < a_threshold * 0.5f) {
            a_p.centred = true;
            a_p.pushed = false;
            return -1;
        }
        if (r < a_threshold || a_p.pushed || !a_p.centred) return -1;
        a_p.pushed = true;
        a_p.centred = false;
        if (std::fabs(a_y) >= std::fabs(a_x)) return a_y > 0 ? 0 : 2;
        return a_x > 0 ? 1 : 3;
    }
    // The side the stick leans to now, for the menu to light it: as StepStickPick's sides, past half of a_threshold; -1 nearer the middle.
    inline int StickLean(float a_x, float a_y, float a_threshold)
    {
        if (std::sqrt(a_x * a_x + a_y * a_y) < a_threshold * 0.5f) return -1;
        if (std::fabs(a_y) >= std::fabs(a_x)) return a_y > 0 ? 0 : 2;
        return a_x > 0 ? 1 : 3;
    }
}
