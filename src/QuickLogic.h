#pragma once
// QuickLogic.h - the quick menu's wheel ([Quick]), with no game in it. Tested in tests/QuickTests.cpp.
//
// The wheel's shape and how a point finds its part of it come from RobCo PALM (Bruno Catani, GPL-3.0-or-later,
// https://github.com/brunocatani/RobCo_PALM, src/WheelModel.h: hitSlot and hitCenter), generalised from its eight item slots and
// its fixed navigation ring to any number of sectors: Cancel in the middle, the sections round it, the active section's items
// round those.
#include "MathLogic.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::quick
{
    // the wheel's rings, as fractions of the picture's side
    constexpr float kCancel = 0.12f, kSectionsInner = 0.14f, kSectionsOuter = 0.29f, kItemsInner = 0.31f, kItemsOuter = 0.49f;
    constexpr int   kSlots = 8;          // items round the wheel at once, as PALM has
    constexpr float kGap = 0.025f;       // a sector's edges, as a share of it, belong to neither side (PALM's 0.025)

    // y down as on the picture; sector 0 centred at twelve o'clock, going clockwise
    inline int HitSector(float a_x, float a_y, float a_inner, float a_outer, int a_count, float a_gap = kGap)
    {
        if (a_count <= 0) return -1;
        const float radius = std::sqrt(a_x * a_x + a_y * a_y);
        if (!(radius >= a_inner && radius <= a_outer)) return -1;
        const float step = 2 * math::kPi / static_cast<float>(a_count);
        float angle = std::atan2(a_y, a_x) + math::kPi / 2 + step / 2;
        while (angle < 0) angle += 2 * math::kPi;
        while (angle >= 2 * math::kPi) angle -= 2 * math::kPi;
        const float segment = angle / step;
        const float within = segment - std::floor(segment);
        if (within < a_gap || within > 1 - a_gap) return -1;
        const int out = static_cast<int>(segment);
        return out < a_count ? out : -1;
    }

    inline math::Vec3 SectorMiddle(int a_index, int a_count, float a_radius)
    {
        if (a_count <= 0) return {};
        const float angle = -math::kPi / 2 + static_cast<float>(a_index) * 2 * math::kPi / static_cast<float>(a_count);
        return { std::cos(angle) * a_radius, std::sin(angle) * a_radius, 0 };
    }

    struct Hit
    {
        bool cancel = false;
        int  section = -1, slot = -1;
    };
    inline Hit HitWheel(float a_x, float a_y, int a_sections, int a_slots = kSlots)
    {
        Hit h;
        if (std::sqrt(a_x * a_x + a_y * a_y) <= kCancel) { h.cancel = true; return h; }
        h.section = HitSector(a_x, a_y, kSectionsInner, kSectionsOuter, a_sections);
        h.slot = HitSector(a_x, a_y, kItemsInner, kItemsOuter, a_slots);
        return h;
    }

    struct Page
    {
        int  first = 0, count = 0;
        bool more = false;
    };
    inline int PageCount(int a_total, int a_slots = kSlots)
    {
        if (a_total <= a_slots || a_slots < 2) return 1;
        return (a_total + a_slots - 2) / (a_slots - 1);
    }
    inline Page PageOf(int a_total, int a_page, int a_slots = kSlots)
    {
        Page p;
        if (a_total <= 0 || a_slots <= 0) return p;
        if (a_total <= a_slots || a_slots < 2) { p.count = std::min(a_total, a_slots); return p; }
        const int pages = PageCount(a_total, a_slots);
        const int page = ((a_page % pages) + pages) % pages;
        p.first = page * (a_slots - 1);
        p.count = std::min(a_slots - 1, a_total - p.first);
        p.more = true;
        return p;
    }

    struct FormKey
    {
        std::string   plugin;
        std::uint32_t id = 0;
    };
    inline std::vector<FormKey> FormKeysOf(std::string_view a_list)
    {
        std::vector<FormKey> out;
        while (!a_list.empty()) {
            const auto comma = a_list.find(',');
            std::string_view one = a_list.substr(0, comma);
            a_list.remove_prefix(comma == std::string_view::npos ? a_list.size() : comma + 1);
            while (!one.empty() && (one.front() == ' ' || one.front() == '\t')) one.remove_prefix(1);
            while (!one.empty() && (one.back() == ' ' || one.back() == '\t')) one.remove_suffix(1);
            const auto bar = one.find('|');
            if (bar == std::string_view::npos || bar == 0 || bar + 1 >= one.size()) continue;
            std::string_view hex = one.substr(bar + 1);
            while (!hex.empty() && hex.front() == ' ') hex.remove_prefix(1);
            if (hex.size() > 2 && hex[0] == '0' && (hex[1] == 'x' || hex[1] == 'X')) hex.remove_prefix(2);
            if (hex.empty() || hex.size() > 8) continue;
            std::uint32_t id = 0;
            bool good = true;
            for (const char c : hex) {
                const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
                if (d < 0) { good = false; break; }
                id = id * 16 + static_cast<std::uint32_t>(d);
            }
            std::string_view plugin = one.substr(0, bar);
            while (!plugin.empty() && plugin.back() == ' ') plugin.remove_suffix(1);
            if (good && !plugin.empty()) out.push_back({ std::string(plugin), id });
        }
        return out;
    }

    // the flat game's cross round the wheel; indices in FAVORITE_SLOT order: left 3,2,1, right 1,2,3, up 3,2,1, down 1,2,3
    constexpr int kFavourites = 12;
    constexpr int kFavouriteAt[kFavourites]{ 7, 6, 3, 4, 5, 9, 10, 11, 2, 1, 0, 8 };
    inline int FavouriteSector(int a_index)
    {
        for (int s = 0; s < kFavourites; ++s) if (kFavouriteAt[s] == a_index) return s;
        return -1;
    }
    inline std::string FavouriteName(int a_index)
    {
        if (a_index < 0 || a_index >= kFavourites) return {};
        static constexpr const char* kArms[4]{ "Left", "Right", "Up", "Down" };
        const int arm = a_index / 3, within = a_index % 3;
        const int number = (arm == 0 || arm == 2) ? 3 - within : within + 1;   // left and up count in towards the middle
        return std::string(kArms[arm]) + " " + std::to_string(number);
    }

    inline std::vector<std::string> SectionsOf(std::string_view a_list, std::span<const std::string_view> a_known)
    {
        const auto same = [](std::string_view a, std::string_view b) {
            if (a.size() != b.size()) return false;
            for (std::size_t i = 0; i < a.size(); ++i) {
                const char x = a[i] >= 'A' && a[i] <= 'Z' ? static_cast<char>(a[i] - 'A' + 'a') : a[i];
                const char y = b[i] >= 'A' && b[i] <= 'Z' ? static_cast<char>(b[i] - 'A' + 'a') : b[i];
                if (x != y) return false;
            }
            return true;
        };
        std::vector<std::string> out;
        while (!a_list.empty()) {
            const auto comma = a_list.find(',');
            std::string_view name = a_list.substr(0, comma);
            a_list.remove_prefix(comma == std::string_view::npos ? a_list.size() : comma + 1);
            while (!name.empty() && (name.front() == ' ' || name.front() == '\t')) name.remove_prefix(1);
            while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) name.remove_suffix(1);
            for (const auto known : a_known) {
                if (!same(name, known)) continue;
                bool seen = false;
                for (const auto& o : out) seen = seen || o == known;
                if (!seen) out.emplace_back(known);
                break;
            }
        }
        return out;
    }
}
