#pragma once
#include "QuickLogic.h"

#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::gunpalette
{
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

    // sMount is for the right hand, mirrored on the left as HandHud mirrors its pieces; fields in the INI's order
    struct MountValues { float x = 0, y = 0, z = 0, pitch = 0, yaw = 0, roll = 0; };
    inline MountValues MountFor(const float (&a_m)[6], int a_hand)
    {
        MountValues m{ a_m[0], a_m[1], a_m[2], a_m[3], a_m[4], a_m[5] };
        if (a_hand == 0) { m.x = -m.x; m.yaw = -m.yaw; m.roll = -m.roll; }
        return m;
    }

    // must recentre under half the threshold first, so a stick held to turn as the menu opens picks nothing
    struct StickPick
    {
        bool centred = false;
        bool pushed = false;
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
    inline int StickLean(float a_x, float a_y, float a_threshold)
    {
        if (std::sqrt(a_x * a_x + a_y * a_y) < a_threshold * 0.5f) return -1;
        if (std::fabs(a_y) >= std::fabs(a_x)) return a_y > 0 ? 0 : 2;
        return a_x > 0 ? 1 : 3;
    }

    // on and off are weapon mods on one attach point, named like "[Laser Sight] OFF", "ON - Dot", "Flashlight (On)"
    inline char LowerAscii(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }
    inline bool HasWordAt(std::string_view a_text, std::size_t a_at, std::size_t a_len)
    {
        const auto letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); };
        return (a_at == 0 || !letter(a_text[a_at - 1])) && (a_at + a_len >= a_text.size() || !letter(a_text[a_at + a_len]));
    }
    inline std::size_t FindNoCase(std::string_view a_text, std::string_view a_what, std::size_t a_from = 0)
    {
        for (std::size_t i = a_from; i + a_what.size() <= a_text.size(); ++i) {
            std::size_t k = 0;
            while (k < a_what.size() && LowerAscii(a_text[i + k]) == a_what[k]) ++k;
            if (k == a_what.size()) return i;
        }
        return std::string_view::npos;
    }
    inline bool IsLaserName(std::string_view a_name) { return FindNoCase(a_name, "laser") != std::string_view::npos; }
    // not "Flash Hider": that isn't a torch
    inline bool IsTorchName(std::string_view a_name)
    {
        for (const std::string_view w : { "flashlight", "flash light", "torch", "tactical light" })
            if (FindNoCase(a_name, w) != std::string_view::npos) return true;
        return false;
    }
    // a colour mod tints the laser another mod puts on the gun and is no laser by itself
    inline bool IsColourName(std::string_view a_name) { return FindNoCase(a_name, "colour") != std::string_view::npos || FindNoCase(a_name, "color") != std::string_view::npos; }
    inline bool IsSwitchName(std::string_view a_name) { return IsLaserName(a_name) || IsTorchName(a_name); }
    // "=Name" matches whole names (before a ':'): WE2's P99 "Beam" as a part would match far more than lasers
    inline bool IsBeamNode(std::string_view a_name, std::string_view a_list)
    {
        while (!a_list.empty()) {
            const auto comma = a_list.find(',');
            std::string_view part = a_list.substr(0, comma);
            a_list.remove_prefix(comma == std::string_view::npos ? a_list.size() : comma + 1);
            while (!part.empty() && part.front() == ' ') part.remove_prefix(1);
            while (!part.empty() && part.back() == ' ') part.remove_suffix(1);
            if (!part.empty() && part.front() == '=') {
                part.remove_prefix(1);
                const std::string_view whole = a_name.substr(0, a_name.find(':'));
                bool same = !part.empty() && whole.size() == part.size();
                for (std::size_t k = 0; same && k < part.size(); ++k) same = LowerAscii(whole[k]) == LowerAscii(part[k]);
                if (same) return true;
                continue;
            }
            for (std::size_t i = 0; !part.empty() && i + part.size() <= a_name.size(); ++i) {   // not FindNoCase, which wants a lower-case a_what
                std::size_t k = 0;
                while (k < part.size() && LowerAscii(a_name[i + k]) == LowerAscii(part[k])) ++k;
                if (k == part.size()) return true;
            }
        }
        return false;
    }
    inline bool IsOffName(std::string_view a_name)
    {
        for (auto at = FindNoCase(a_name, "off"); at != std::string_view::npos; at = FindNoCase(a_name, "off", at + 1))
            if (HasWordAt(a_name, at, 3)) return true;
        return false;
    }
    struct LaserMod
    {
        std::uint32_t id = 0;
        std::string   name;
    };
    inline std::uint32_t LaserSwitchTo(const LaserMod& a_now, const std::vector<LaserMod>& a_choices, std::uint32_t a_remembered = 0)
    {
        const bool toOn = IsOffName(a_now.name);
        if (toOn && a_remembered)
            for (const auto& c : a_choices)
                if (c.id == a_remembered && c.id != a_now.id && !IsOffName(c.name)) return c.id;
        const auto common = [&](std::string_view a_b) {
            std::size_t n = 0;
            while (n < a_now.name.size() && n < a_b.size() && LowerAscii(a_now.name[n]) == LowerAscii(a_b[n])) ++n;
            return n;
        };
        const LaserMod* best = nullptr;
        for (const auto& c : a_choices) {
            if (c.id == a_now.id || IsOffName(c.name) == toOn) continue;   // to on, an on one; to off, an off one
            if (!best || common(c.name) > common(best->name) || (common(c.name) == common(best->name) && c.name.size() < best->name.size())) best = &c;
        }
        return best ? best->id : 0;
    }
}
