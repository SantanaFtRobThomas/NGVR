#pragma once
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace ngvr::pad
{
    enum class Region : std::uint8_t { None, Centre, Up, Down, Left, Right };
    inline constexpr std::array<std::string_view, 6> kRegionNames{ "None", "Centre", "Up", "Down", "Left", "Right" };

    enum class Does : std::uint8_t { None, A, B, Menu, StickClick, Push };
    inline constexpr std::array<std::string_view, 6> kDoesNames{ "None", "A", "B", "Menu", "StickClick", "Push" };

    // as FO4VR 1.2.72's pad classifier, read from its exe: centre 0.5 for favourites and Pip-Boy, quarters at 45 degrees
    inline Region RegionOf(float a_x, float a_y, float a_centre)
    {
        const float r = std::hypot(a_x, a_y);
        if (r <= a_centre) return Region::Centre;
        constexpr float kCos45 = 0.70710678f;
        const float ux = a_x / r;
        if (ux >= kCos45) return Region::Right;
        if (ux <= -kCos45) return Region::Left;
        return a_y < 0 ? Region::Down : Region::Up;
    }

    struct Map
    {
        std::array<Does, 6> does{};
        bool pressOnly = false;
        bool operator==(const Map&) const = default;
    };

    inline bool SameWord(std::string_view a, std::string_view b)
    {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i)
            if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
        return true;
    }
    inline std::string_view Trim(std::string_view a_s)
    {
        while (!a_s.empty() && (a_s.front() == ' ' || a_s.front() == '\t')) a_s.remove_prefix(1);
        while (!a_s.empty() && (a_s.back() == ' ' || a_s.back() == '\t' || a_s.back() == '\r')) a_s.remove_suffix(1);
        return a_s;
    }

    inline Map ParseMap(std::string_view a_text, Map a_base, int* a_bad = nullptr)
    {
        Map m = a_base;
        while (!a_text.empty()) {
            const auto comma = a_text.find(',');
            const std::string_view entry = Trim(a_text.substr(0, comma));
            a_text = comma == std::string_view::npos ? std::string_view() : a_text.substr(comma + 1);
            if (entry.empty()) continue;
            const auto colon = entry.find(':');
            bool ok = colon != std::string_view::npos;
            int does = -1;
            if (ok) {
                const auto what = Trim(entry.substr(colon + 1));
                for (std::size_t i = 0; i < kDoesNames.size(); ++i)
                    if (SameWord(what, kDoesNames[i])) does = static_cast<int>(i);
                ok = does >= 0;
            }
            if (ok) {
                const auto where = Trim(entry.substr(0, colon));
                const auto set = [&](Region r) { m.does[static_cast<int>(r)] = static_cast<Does>(does); };
                if (SameWord(where, "Edge")) { set(Region::Up); set(Region::Down); set(Region::Left); set(Region::Right); }
                else if (SameWord(where, "Center")) set(Region::Centre);
                else {
                    ok = false;
                    for (std::size_t i = 1; i < kRegionNames.size(); ++i)
                        if (SameWord(where, kRegionNames[i])) { set(static_cast<Region>(i)); ok = true; }
                }
            }
            if (!ok && a_bad) ++*a_bad;
        }
        return m;
    }

    inline Map MapFrom(std::string_view a_text, bool a_pressOnly, int* a_bad = nullptr)
    {
        Map m = ParseMap(a_text, Map{}, a_bad);
        m.pressOnly = a_pressOnly;
        return m;
    }

    inline unsigned RegionsDoing(const Map& a_m, Does a_d)
    {
        unsigned bits = 0;
        for (int i = 1; i < static_cast<int>(a_m.does.size()); ++i)
            if (a_m.does[i] == a_d) bits |= 1u << i;
        return bits;
    }
    inline constexpr unsigned kEdgeBits = (1u << static_cast<int>(Region::Up)) | (1u << static_cast<int>(Region::Down)) |
                                          (1u << static_cast<int>(Region::Left)) | (1u << static_cast<int>(Region::Right));

    // the last press's job outlives it: a tap shorter than [Input] fStickClickWaitSeconds reaches the game after it's up
    struct Hand
    {
        bool   down = false;
        Region region = Region::None;
        Does   lastClick = Does::StickClick;
        float  dirX = 0, dirY = 0;   // the push's way, the region's (the centre's: the thumb's at the press), kept after for a tap's pulse
    };
    struct Out
    {
        float x = 0, y = 0;
        Does  click = Does::StickClick;
    };
    // a push waits for the other pad as a click does: both pressed is NGVR's two-stick hold
    inline Out Step(Hand& a_h, bool a_click, float a_x, float a_y, const Map& a_m, float a_centre, bool a_pass)
    {
        if (a_click && !a_h.down) {
            a_h.region = RegionOf(a_x, a_y, a_centre);
            a_h.lastClick = a_m.does[static_cast<int>(a_h.region)];
            const float r = std::hypot(a_x, a_y);
            a_h.dirX = a_h.dirY = 0;
            switch (a_h.region) {   // the push is the region's, latched with it: a thumb sliding up from a right press doesn't jump
            case Region::Up: a_h.dirY = 1; break;
            case Region::Down: a_h.dirY = -1; break;
            case Region::Left: a_h.dirX = -1; break;
            case Region::Right: a_h.dirX = 1; break;
            default:
                if (r > 0.05f) { a_h.dirX = a_x / r; a_h.dirY = a_y / r; }
                break;
            }
        }
        a_h.down = a_click;
        if (!a_click) a_h.region = Region::None;
        Out o;
        o.click = a_h.lastClick;
        if (a_h.lastClick == Does::Push && (a_click || a_pass)) {
            if (a_pass) { o.x = a_h.dirX; o.y = a_h.dirY; }
            else if (!a_m.pressOnly) { o.x = a_x; o.y = a_y; }   // waiting for the other pad: the touch as it is
        } else if (a_m.pressOnly) {
            // a press-only pad's touch moves nothing, nor its press that's a button
        } else if (a_click && a_h.region == Region::Centre && a_h.lastClick != Does::StickClick) {
            // the thumb near the middle doesn't walk while a centre button is held
        } else {
            o.x = a_x;
            o.y = a_y;
        }
        return o;
    }

    // the centre is A because wands with no A (the Vive's) need one; the turning pad is FO4VR's right
    inline Map DefaultTurnMap()
    {
        Map m;
        m.does = { Does::None, Does::A, Does::Push, Does::Push, Does::Push, Does::Push };
        m.pressOnly = true;
        return m;
    }
    inline Map DefaultMoveMap()
    {
        Map m;
        m.does = { Does::None, Does::A, Does::StickClick, Does::StickClick, Does::StickClick, Does::StickClick };
        return m;
    }
}
