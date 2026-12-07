#pragma once
// PadLogic.h - [Input] sPadRegions: a touchpad's click counted by where the thumb is on it, so wands with no A (the Vive's) have one.
// The user, 2026-12-07, on item 16's pictures (TAKE showed A and TAKE ALL X, which the wands don't have): split the pad, "Look how
// F4VR handles vive controllers". Fallout 4 VR's way, read from its exe (1.2.72's pad classifier and the per-menu layouts it's called
// with) and its help pages for the wands:
// - A press within half the pad's radius of its middle is the centre (FO4VR's centre size for its favourites and Pip-Boy, 0.5); past
//   it, the quarter the thumb is in: right or left where its direction is within 45 degrees of that side, else up or down.
// - Each region is its own button per hand: the right pad's centre activates and talks, its left and right turn; the left pad's touch
//   moves, pressed at its top it sprints, its centre is the Pip-Boy.
// NGVR keeps its own controls (the Quest's layout) and gives each region one of the same hand's: by default the turning pad's centre
// is that hand's A and the rest of it the stick pushed that way, only while pressed; the moving pad's centre is its A (X on the left)
// and the rest of it its stick click, its touch moving as before.
// Pure logic: tests/PadTests.cpp.
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace ngvr::pad
{
    enum class Region : std::uint8_t { None, Centre, Up, Down, Left, Right };
    inline constexpr std::array<std::string_view, 6> kRegionNames{ "None", "Centre", "Up", "Down", "Left", "Right" };

    // What a region's press does: a control of the same hand (its A, B, menu button or stick click, as [Input] routes that control),
    // the stick pushed fully that way while it's held, or nothing.
    enum class Does : std::uint8_t { None, A, B, Menu, StickClick, Push };
    inline constexpr std::array<std::string_view, 6> kDoesNames{ "None", "A", "B", "Menu", "StickClick", "Push" };

    // Where the thumb is, x right and y up, -1 to 1: within a_centre of the middle the centre, else FO4VR's four quarters (the unit
    // direction's x against cos 45 degrees: right at or past it, left at or past its negative, else up or down by y's sign).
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

    // One pad's regions: what each does (by Region), and whether its touch alone moves the stick (pressOnly: no, only a press does).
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

    // [Input] sTurnPad and sMovePad: "Region:Does, ...", comma-separated, over a_base. Region is Centre, Up, Down, Left, Right, or Edge
    // (all four of those); Does one of kDoesNames ("Centre" may be spelt "Center"). An entry it can't read is left out and counted in
    // a_bad.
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

    // A pad's map from its INI list alone (no region does anything it doesn't name), and whether its touch alone moves the stick.
    inline Map MapFrom(std::string_view a_text, bool a_pressOnly, int* a_bad = nullptr)
    {
        Map m = ParseMap(a_text, Map{}, a_bad);
        m.pressOnly = a_pressOnly;
        return m;
    }

    // The regions whose press is a_d, as bits (1 << Region): the hints' mark for that control (Prompts' PadMarks).
    inline unsigned RegionsDoing(const Map& a_m, Does a_d)
    {
        unsigned bits = 0;
        for (int i = 1; i < static_cast<int>(a_m.does.size()); ++i)
            if (a_m.does[i] == a_d) bits |= 1u << i;
        return bits;
    }
    inline constexpr unsigned kEdgeBits = (1u << static_cast<int>(Region::Up)) | (1u << static_cast<int>(Region::Down)) |
                                          (1u << static_cast<int>(Region::Left)) | (1u << static_cast<int>(Region::Right));

    // One pad through one frame. The region is the one the press started in, kept till it's let go, so a thumb sliding while it's held
    // doesn't change the button; the click's job after it's let go is the last press's (lastClick), as a tap shorter than [Input]
    // fStickClickWaitSeconds reaches the game after it's up (InputLogic.h's StepSticks).
    struct Hand
    {
        bool   down = false;
        Region region = Region::None;
        Does   lastClick = Does::StickClick;
        float  dirX = 0, dirY = 0;   // the push's way, the region's (the centre's: the thumb's at the press), kept after for a tap's pulse
    };
    struct Out
    {
        float x = 0, y = 0;            // the stick, as everything after reads it
        Does  click = Does::StickClick;   // what the pad's click is while it's down, and its last press's once it's up
    };
    // a_click the pad pressed; a_x, a_y the thumb; a_pass the click as StepSticks passes it (alone past the wait, or a tap's pulse after),
    // so a push waits for the other pad as a click does: both pressed is NGVR's two-stick hold (recentre, its menu, adjust mode).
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
            // A press-only pad's touch moves nothing, nor its press that's a button.
        } else if (a_click && a_h.region == Region::Centre && a_h.lastClick != Does::StickClick) {
            // A centre press that's a button: the thumb near the middle doesn't walk while it's held.
        } else {
            o.x = a_x;
            o.y = a_y;
        }
        return o;
    }

    // The defaults: the turning pad (FO4VR's right) and the moving pad (its left).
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
