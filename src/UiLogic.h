// UiLogic.h - the flat panel and the menu laser: where the panel sits, how it lands on an eye, which menus call for it,
// where the laser hits it. Pure logic; tests/UiTests.cpp. The laser's ray test, smoothing and click hold follow the design
// of NVVR's src/LaserLogic.h (GPL-3.0, the same licence as this project).
#pragma once
#include "MathLogic.h"

#include <cmath>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace ngvr::ui
{
    struct Rect { float x = 0, y = 0, w = 0, h = 0; };   // pixels, from the image's top left

    // capped at the eye's size as UI layers share its depth target; multiples of 8 so 1/8-size targets come exact
    struct GameSize { int w = 0, h = 0; };
    inline GameSize GameSizeFor(int a_wanted, int a_winW, int a_winH, int a_eyeW, int a_eyeH)
    {
        if (a_wanted <= a_winW || a_winW <= 0 || a_winH <= 0) return {};
        int w = a_eyeW > 0 ? std::min(a_wanted, a_eyeW) : a_wanted;
        int h = static_cast<int>(static_cast<long long>(w) * a_winH / a_winW);
        if (a_eyeH > 0 && h > a_eyeH) {
            h = a_eyeH;
            w = static_cast<int>(static_cast<long long>(h) * a_winW / a_winH);
        }
        w &= ~7;
        h = (h + 4) & ~7;
        if (a_eyeH > 0 && h > a_eyeH) h -= 8;
        if (w <= a_winW) return {};
        return { w, h };
    }

    // case-sensitive, as the game's menu names are
    inline bool NameInList(std::string_view a_list, std::string_view a_name)
    {
        while (!a_list.empty()) {
            const auto end = a_list.find_first_of(", ");
            const auto item = a_list.substr(0, end);
            if (!item.empty() && item == a_name) return true;
            a_list.remove_prefix(end == std::string_view::npos ? a_list.size() : end + 1);
        }
        return false;
    }

    inline bool MouseMenuEntries(std::string_view a_list, std::string_view a_menu, std::vector<std::string>& a_elements)
    {
        a_elements.clear();
        bool whole = false;
        while (!a_list.empty() && !a_menu.empty()) {
            const auto end = a_list.find_first_of(", ");
            const auto item = a_list.substr(0, end);
            if (item == a_menu) whole = true;
            else if (item.size() > a_menu.size() + 1 && item.substr(0, a_menu.size()) == a_menu && item[a_menu.size()] == '.')
                a_elements.emplace_back(item.substr(a_menu.size() + 1));
            a_list.remove_prefix(end == std::string_view::npos ? a_list.size() : end + 1);
        }
        return whole;
    }

    // the context of a menu that brings none, INPUT_CONTEXT_ID::kNone
    inline constexpr std::int32_t kNoInputContext = 0x22;

    // flags from UI_MENU_FLAGS, context from IMenu::inputContext
    struct MenuUp
    {
        std::string_view name;
        std::uint32_t    flags = 0;
        std::int32_t     context = kNoInputContext;
        bool             listed = false;
    };

    // kPausesGame, kUsesCursor, kUsesMenuContext, kModal, kUpdateUsesCursor; ExamineMenu's flags 0x80ca540 hold only the last, PromptMenu's 0x8cc840 none
    inline constexpr std::uint32_t kInputMenuFlags = 0x1 | 0x4 | 0x8 | 0x10 | 0x400;

    // a conversation's DialogueMenu (0x18840) has neither flag nor context yet its choices are picked, hence [UI] sInputMenus
    inline bool TakesInput(const MenuUp& a_menu)
    {
        return a_menu.listed || (a_menu.flags & kInputMenuFlags) != 0 || a_menu.context != kNoInputContext;
    }

    inline bool MenuNeedsPanel(const MenuUp& a_menu, std::string_view a_worldMenus, bool a_onlyInput)
    {
        if (a_menu.name.empty() || NameInList(a_worldMenus, a_menu.name)) return false;
        return !a_onlyInput || TakesInput(a_menu);
    }

    inline bool NeedsPanel(const std::vector<MenuUp>& a_menus, std::string_view a_worldMenus, bool a_onlyInput)
    {
        for (const auto& m : a_menus)
            if (MenuNeedsPanel(m, a_worldMenus, a_onlyInput)) return true;
        return false;
    }

    inline bool OnlyMenuNeedsPanel(const std::vector<MenuUp>& a_menus, std::string_view a_name, std::string_view a_worldMenus, bool a_onlyInput)
    {
        bool up = false;
        for (const auto& m : a_menus) {
            if (m.name == a_name) { up = true; continue; }
            if (MenuNeedsPanel(m, a_worldMenus, a_onlyInput)) return false;
        }
        return up;
    }

    // a world menu above the menu in use didn't bring up the panel, so is passed over (SitWaitMenu above conversations)
    inline std::vector<std::string> PointedMenus(const std::vector<std::string>& a_stack, std::string_view a_passive, std::string_view a_worldMenus)
    {
        const auto pick = [&](bool a_passWorld, bool& a_inUse) {
            std::vector<std::string> out;
            a_inUse = false;
            for (auto it = a_stack.rbegin(); it != a_stack.rend(); ++it) {
                if (*it == "HUDMenu" || *it == "CursorMenu") continue;
                const bool passive = NameInList(a_passive, *it);
                if (a_passWorld && !passive && NameInList(a_worldMenus, *it)) continue;
                out.push_back(*it);
                if (!passive) { a_inUse = true; break; }
            }
            return out;
        };
        bool inUse = false;
        auto out = pick(true, inUse);
        return inUse ? out : pick(false, inUse);
    }

    inline bool OnlyConsoleNeedsPanel(const std::vector<MenuUp>& a_menus, std::string_view a_worldMenus, bool a_onlyInput)
    {
        return OnlyMenuNeedsPanel(a_menus, "Console", a_worldMenus, a_onlyInput);
    }

    // an entry's @Other wants Other up too: the workshop's "Store ...?" is a MessageBoxMenu, as are long notices elsewhere
    inline bool SmallPanelPart(std::string_view a_list, const std::vector<MenuUp>& a_menus, std::string_view a_worldMenus, bool a_onlyInput, float a_part[4], std::string& a_menu)
    {
        while (!a_list.empty()) {
            const auto end = a_list.find(';');
            auto entry = a_list.substr(0, end);
            a_list.remove_prefix(end == std::string_view::npos ? a_list.size() : end + 1);
            while (!entry.empty() && entry.front() == ' ') entry.remove_prefix(1);
            const auto colon = entry.find(':');
            if (colon == std::string_view::npos || colon == 0) continue;
            auto name = entry.substr(0, colon);
            std::string_view with;
            if (const auto at = name.find('@'); at != std::string_view::npos) {
                with = name.substr(at + 1);
                name = name.substr(0, at);
                if (name.empty() || with.empty()) continue;
            }
            float f[4]{};
            int n = 0;
            for (auto rest = entry.substr(colon + 1); n < 4 && !rest.empty(); ++n) {
                const auto comma = rest.find(',');
                const std::string number(rest.substr(0, comma));
                char* stop = nullptr;
                f[n] = std::strtof(number.c_str(), &stop);
                if (stop == number.c_str()) break;
                rest.remove_prefix(comma == std::string_view::npos ? rest.size() : comma + 1);
            }
            if (n < 4 || !(f[2] > 0) || !(f[3] > 0)) continue;
            if (!OnlyMenuNeedsPanel(a_menus, name, a_worldMenus, a_onlyInput)) continue;
            if (!with.empty() && std::ranges::none_of(a_menus, [&](const MenuUp& a_m) { return a_m.name == with; })) continue;
            a_part[0] = std::clamp(f[0], 0.0f, 1.0f);
            a_part[1] = std::clamp(f[1], 0.0f, 1.0f);
            a_part[2] = std::clamp(f[0] + f[2], 0.0f, 1.0f);
            a_part[3] = std::clamp(f[1] + f[3], 0.0f, 1.0f);
            a_menu = std::string(name);
            return a_part[2] > a_part[0] && a_part[3] > a_part[1];
        }
        return false;
    }

    inline bool GrowPart(float a_part[4], const float a_shows[4], float a_margin)
    {
        if (!(a_shows[2] > a_shows[0]) || !(a_shows[3] > a_shows[1])) return false;
        const float want[4]{ std::clamp(std::min(a_part[0], a_shows[0] - a_margin), 0.0f, 1.0f), std::clamp(std::min(a_part[1], a_shows[1] - a_margin), 0.0f, 1.0f),
            std::clamp(std::max(a_part[2], a_shows[2] + a_margin), 0.0f, 1.0f), std::clamp(std::max(a_part[3], a_shows[3] + a_margin), 0.0f, 1.0f) };
        const bool grew = want[0] < a_part[0] || want[1] < a_part[1] || want[2] > a_part[2] || want[3] > a_part[3];
        std::copy(std::begin(want), std::end(want), a_part);
        return grew;
    }

    // tracking space: x right, y up, -z forward, metres
    struct PanelPose
    {
        math::Vec3 centre, right{ 1, 0, 0 }, up{ 0, 1, 0 };
        float      width = 0, height = 0;
        // radians of arc; width is measured along the arc, and the edges bend towards the viewer
        float      curve = 0;
    };

    // heading only, so looking at the floor as a menu opens doesn't put the menu in the floor
    inline PanelPose PlacePanel(const math::Vec3& a_headPos, const math::Vec3& a_headForward, float a_depth, float a_lift, float a_width, float a_aspect)
    {
        math::Vec3 f{ a_headForward.x, 0, a_headForward.z };
        f = math::Length(f) > 1e-3f ? math::Normalized(f) : math::Vec3{ 0, 0, -1 };
        PanelPose p;
        p.up = { 0, 1, 0 };
        p.right = math::Cross(f, p.up);
        p.centre = math::Add(math::Add(a_headPos, math::Scale(f, a_depth)), math::Scale(p.up, a_lift));
        p.width = a_width;
        p.height = a_aspect > 0 ? a_width / a_aspect : a_width;
        return p;
    }

    inline PanelPose WristPanel(const math::Vec3& a_handPos, const math::Mat3& a_handRot, const math::Vec3& a_offset, float a_pitch, float a_yaw, float a_roll, float a_width, float a_aspect)
    {
        const float cp = std::cos(math::Rad(a_pitch)), sp = std::sin(math::Rad(a_pitch)), cy = std::cos(math::Rad(a_yaw)), sy = std::sin(math::Rad(a_yaw)),
                    cr = std::cos(math::Rad(a_roll)), sr = std::sin(math::Rad(a_roll));
        const auto rx = math::FromColumns({ 1, 0, 0 }, { 0, cp, sp }, { 0, -sp, cp });
        const auto ry = math::FromColumns({ cy, 0, -sy }, { 0, 1, 0 }, { sy, 0, cy });
        const auto rz = math::FromColumns({ cr, sr, 0 }, { -sr, cr, 0 }, { 0, 0, 1 });
        const auto r = math::Mul(a_handRot, math::Mul(rx, math::Mul(ry, rz)));
        PanelPose p;
        p.centre = math::Add(a_handPos, math::Mul(a_handRot, a_offset));
        p.right = math::Column(r, 0);
        p.up = math::Column(r, 1);
        p.width = a_width;
        p.height = a_aspect > 0 ? a_width / a_aspect : a_width;
        return p;
    }

    inline bool Curved(const PanelPose& a_p) { return std::abs(a_p.curve) > 1e-4f && a_p.width > 0; }

    inline math::Vec3 PanelPoint(const PanelPose& a_p, float a_u, float a_v)
    {
        const auto up = math::Scale(a_p.up, (0.5f - a_v) * a_p.height);
        if (!Curved(a_p)) return math::Add(math::Add(a_p.centre, math::Scale(a_p.right, (a_u - 0.5f) * a_p.width)), up);
        const float r = a_p.width / a_p.curve, a = (a_u - 0.5f) * a_p.curve;
        const auto n = math::Cross(a_p.right, a_p.up);
        return math::Add(math::Add(math::Add(a_p.centre, math::Scale(a_p.right, r * std::sin(a))), math::Scale(n, r * (1 - std::cos(a)))), up);
    }

    inline float InViewShare(const PanelPose& a_p, const math::Vec3& a_headPos, const math::Vec3& a_headForward, float a_nearDegrees, float a_farDegrees)
    {
        const auto to = math::Sub(a_p.centre, a_headPos);
        const float d = math::Length(to), f = math::Length(a_headForward);
        if (d < 1e-4f || f < 1e-6f) return 1;
        auto ramp = [&](float a_cos) {
            const float deg = math::Deg(std::acos(std::clamp(a_cos, -1.0f, 1.0f)));
            const float t = std::clamp((a_farDegrees - deg) / std::max(a_farDegrees - a_nearDegrees, 1e-3f), 0.0f, 1.0f);
            return t * t * (3 - 2 * t);
        };
        const float look = math::Dot(to, a_headForward) / (d * f);
        const float face = -math::Dot(math::Cross(a_p.right, a_p.up), to) / d;
        return ramp(look) * ramp(face);
    }
    // keeps a far container's loot list readable, as FO4VR's world_Loot does by riding on the hand
    inline float GrowToDegrees(float a_width, float a_distance, float a_minDegrees)
    {
        if (a_minDegrees <= 0 || a_width <= 1e-5f || a_distance <= 1e-5f) return 1.0f;
        const float want = 2.0f * a_distance * std::tan(math::Rad(std::min(a_minDegrees, 170.0f)) * 0.5f);
        return std::max(1.0f, want / a_width);
    }

    inline PanelPose Grown(const PanelPose& a_p, const math::Vec3& a_eye, float a_scale, float a_toEye)
    {
        PanelPose q = a_p;
        q.width *= a_scale;
        q.height *= a_scale;
        q.centre = math::Add(a_p.centre, math::Scale(math::Sub(a_eye, a_p.centre), a_toEye));
        return q;
    }

    struct PanelRect { float u0 = 0, v0 = 0, u1 = 1, v1 = 1; };
    inline PanelPose SubPanel(const PanelPose& a_p, const PanelRect& a_r)
    {
        PanelPose q = a_p;
        const float cu = (a_r.u0 + a_r.u1) * 0.5f, cv = (a_r.v0 + a_r.v1) * 0.5f;
        q.centre = PanelPoint(a_p, cu, cv);
        if (Curved(a_p)) {
            const float a = (cu - 0.5f) * a_p.curve;
            q.right = math::Add(math::Scale(a_p.right, std::cos(a)), math::Scale(math::Cross(a_p.right, a_p.up), std::sin(a)));
            q.curve = a_p.curve * (a_r.u1 - a_r.u0);
        }
        q.width = a_p.width * (a_r.u1 - a_r.u0);
        q.height = a_p.height * (a_r.v1 - a_r.v0);
        return q;
    }

    inline int StripCount(const PanelPose& a_p, float a_degreesEach = 3.0f)
    {
        if (!Curved(a_p)) return 1;
        return std::clamp(static_cast<int>(std::ceil(std::abs(math::Deg(a_p.curve)) / std::max(a_degreesEach, 0.25f))), 2, 128);
    }
    inline PanelPose Strip(const PanelPose& a_p, int a_i, int a_n, float& a_u0, float& a_u1)
    {
        a_u0 = static_cast<float>(a_i) / static_cast<float>(a_n);
        a_u1 = static_cast<float>(a_i + 1) / static_cast<float>(a_n);
        if (!Curved(a_p)) { PanelPose q = SubPanel(a_p, { a_u0, 0, a_u1, 1 }); q.curve = 0; return q; }
        const auto l = PanelPoint(a_p, a_u0, 0.5f), r = PanelPoint(a_p, a_u1, 0.5f);
        PanelPose q = a_p;
        q.centre = math::Scale(math::Add(l, r), 0.5f);
        q.width = math::Length(math::Sub(r, l));
        q.right = q.width > 0 ? math::Scale(math::Sub(r, l), 1.0f / q.width) : a_p.right;
        q.curve = 0;
        return q;
    }

    inline void FromPart(const PanelRect& a_part, float& a_u, float& a_v)
    {
        a_u = a_part.u0 + a_u * (a_part.u1 - a_part.u0);
        a_v = a_part.v0 + a_v * (a_part.v1 - a_part.v0);
    }

    inline PanelRect CentredRect(float a_top, float a_height, float a_screenAspect, float a_panelAspect)
    {
        float w = a_height * a_screenAspect / a_panelAspect;
        float h = a_height;
        if (w > 1.0f) { h = a_height / w; w = 1.0f; }
        const float top = a_top + (a_height - h) * 0.5f;
        return { 0.5f - w * 0.5f, top, 0.5f + w * 0.5f, top + h };
    }

    // units of the screen's half-height, centred; Blit.cpp's PSFramed does the same sums
    struct Frame
    {
        float aspect = 1.25f;
        float margin = 0.12f;
        float bulge = 0.06f;
        float corner = 0.12f;
        float border = 0.02f;
    };
    inline float FrameHalfWidth(const Frame& a_f, float a_y)
    {
        const float y = std::clamp(a_y, -1.0f, 1.0f);
        return a_f.aspect + a_f.bulge * (1.0f - y * y);
    }
    inline float FrameHalfHeight(const Frame& a_f, float a_x)
    {
        const float t = a_f.aspect > 0 ? std::clamp(a_x / a_f.aspect, -1.0f, 1.0f) : 0.0f;
        return 1.0f + a_f.bulge * (1.0f - t * t);
    }
    inline std::pair<float, float> ScreenUvOnFrame(const Frame& a_f, float a_u, float a_v)
    {
        const float x = (a_u - 0.5f) * 2.0f * (a_f.aspect + a_f.margin), y = (a_v - 0.5f) * 2.0f * (1.0f + a_f.margin);
        const float hx = FrameHalfWidth(a_f, y) - a_f.border, hy = FrameHalfHeight(a_f, x) - a_f.border;
        return { 0.5f + 0.5f * x / hx, 0.5f + 0.5f * y / hy };
    }
    inline PanelRect FrameRect(const PanelRect& a_screen, float a_margin, float a_panelAspect)
    {
        const float halfV = (a_screen.v1 - a_screen.v0) * 0.5f;
        const float dv = a_margin * halfV, du = a_panelAspect > 0 ? dv / a_panelAspect : dv;
        return { a_screen.u0 - du, a_screen.v0 - dv, a_screen.u1 + du, a_screen.v1 + dv };
    }

    inline bool OnTopOfStack(const std::vector<std::string>& a_stack, std::string_view a_name, std::string_view a_passive)
    {
        bool found = false;
        for (const auto& m : a_stack) {
            if (m == a_name) found = true;
            else if (found && !NameInList(a_passive, m)) return false;
        }
        return found;
    }

    // triangle strip order: top left, top right, bottom left, bottom right
    inline void PanelCorners(const PanelPose& a_p, math::Vec3 a_out[4])
    {
        const auto r = math::Scale(a_p.right, a_p.width * 0.5f), u = math::Scale(a_p.up, a_p.height * 0.5f);
        a_out[0] = math::Add(math::Sub(a_p.centre, r), u);
        a_out[1] = math::Add(math::Add(a_p.centre, r), u);
        a_out[2] = math::Sub(math::Sub(a_p.centre, r), u);
        a_out[3] = math::Sub(math::Add(a_p.centre, r), u);
    }

    // depth ahead of the eye goes in w, so the hardware clips what's behind it and interpolates with perspective
    struct ClipPoint { float x = 0, y = 0, z = 0, w = 0; };
    inline ClipPoint ToEyeClip(const math::Vec3& a_p, const math::Vec3& a_headPos, const math::Mat3& a_headRot,
        const math::Vec3& a_eyeOffset, const math::Mat3& a_eyeRot, const math::EyeTangents& a_t)
    {
        const auto inHead = math::Mul(math::Transpose(a_headRot), math::Sub(a_p, a_headPos));
        const auto inEye = math::Mul(math::Transpose(a_eyeRot), math::Sub(inHead, a_eyeOffset));
        const float d = -inEye.z;
        return { (2 * inEye.x - (a_t.right + a_t.left) * d) / (a_t.right - a_t.left),
                 (2 * inEye.y - (a_t.up + a_t.down) * d) / (a_t.up - a_t.down), 0, d };
    }

    // same corner order as PanelCorners
    inline void BeamCorners(const math::Vec3& a_from, const math::Vec3& a_to, const math::Vec3& a_viewer, float a_halfWidth, math::Vec3 a_out[4])
    {
        const auto along = math::Sub(a_to, a_from);
        const auto side = math::Scale(math::Normalized(math::Cross(along, math::Sub(a_viewer, a_from))), a_halfWidth);
        a_out[0] = math::Sub(a_to, side);
        a_out[1] = math::Add(a_to, side);
        a_out[2] = math::Sub(a_from, side);
        a_out[3] = math::Add(a_from, side);
    }

    inline math::Vec3 LaserDirection(const math::Mat3& a_controllerRot, float a_pitchDegrees)
    {
        const float a = math::Rad(a_pitchDegrees);
        return math::Mul(a_controllerRot, math::Vec3{ 0, std::sin(a), -std::cos(a) });
    }

    struct PanelHit { bool hit = false; float u = 0, v = 0, distance = 0; };
    inline PanelHit HitPanel(const math::Vec3& a_origin, const math::Vec3& a_dir, const PanelPose& a_p)
    {
        PanelHit h;
        if (a_p.width <= 0 || a_p.height <= 0) return h;
        if (Curved(a_p)) {
            // cylinder axis: centre plus r towards the viewer; there x = r sin a, z = -r cos a
            const float r = a_p.width / a_p.curve;
            const auto n = math::Cross(a_p.right, a_p.up);
            const auto o = math::Sub(a_origin, math::Add(a_p.centre, math::Scale(n, r)));
            const float ox = math::Dot(o, a_p.right), oz = math::Dot(o, n), dx = math::Dot(a_dir, a_p.right), dz = math::Dot(a_dir, n);
            const float qa = dx * dx + dz * dz, qb = 2 * (ox * dx + oz * dz), qc = ox * ox + oz * oz - r * r;
            const float disc = qb * qb - 4 * qa * qc;
            if (!(qa > 1e-8f) || disc < 0) return h;
            const float root = std::sqrt(disc);
            for (const float t : { (-qb - root) / (2 * qa), (-qb + root) / (2 * qa) }) {
                if (!(t > 0)) continue;
                const float x = ox + t * dx, z = oz + t * dz;
                if (x * dx + z * dz <= 0) continue;   // the outside, from behind
                const auto at = math::Add(a_origin, math::Scale(a_dir, t));
                h.u = std::atan2(x, -z) / a_p.curve + 0.5f;
                h.v = 0.5f - math::Dot(math::Sub(at, a_p.centre), a_p.up) / a_p.height;
                h.distance = t;
                h.hit = h.u >= 0 && h.u <= 1 && h.v >= 0 && h.v <= 1;
                return h;
            }
            return h;
        }
        const auto n = math::Cross(a_p.right, a_p.up);
        const float dn = math::Dot(a_dir, n);
        if (!(dn < -1e-4f)) return h;
        const float t = math::Dot(math::Sub(a_p.centre, a_origin), n) / dn;
        if (!(t > 0)) return h;
        const auto at = math::Sub(math::Add(a_origin, math::Scale(a_dir, t)), a_p.centre);
        h.u = math::Dot(at, a_p.right) / a_p.width + 0.5f;
        h.v = 0.5f - math::Dot(at, a_p.up) / a_p.height;
        h.distance = t;
        h.hit = h.u >= 0 && h.u <= 1 && h.v >= 0 && h.v <= 1;
        return h;
    }

    struct Cursor { float x = 0, y = 0; };

    // takes out hand tremor
    inline Cursor SmoothCursor(const Cursor& a_previous, const Cursor& a_target, float a_strength, float a_snapPixels, bool a_havePrevious)
    {
        if (!a_havePrevious || !(a_strength > 0)) return a_target;
        const float dx = a_target.x - a_previous.x, dy = a_target.y - a_previous.y;
        if (dx * dx + dy * dy > a_snapPixels * a_snapPixels) return a_target;
        const float s = a_strength > 0.95f ? 0.95f : a_strength;
        return { a_previous.x + dx * (1 - s), a_previous.y + dy * (1 - s) };
    }

    // a trigger pull tips the hand, and many menus ignore a press and release on different spots
    struct ClickHold { bool down = false, held = false, have = false; int after = 0; Cursor at, last; };
    inline Cursor HoldForClick(ClickHold& a_h, const Cursor& a_laser, bool a_down, float a_slopPixels)
    {
        if (a_down && !a_h.down) { a_h.held = a_slopPixels > 0; a_h.at = a_h.have ? a_h.last : a_laser; }
        if (!a_down && a_h.down) a_h.after = a_h.held ? 1 : 0;
        a_h.down = a_down;
        Cursor out = a_laser;
        if (a_down && a_h.held) {
            const float dx = a_laser.x - a_h.at.x, dy = a_laser.y - a_h.at.y;
            if (dx * dx + dy * dy <= a_slopPixels * a_slopPixels) out = a_h.at;
            else a_h.held = false;
        } else if (!a_down && a_h.after > 0) {
            --a_h.after;
            out = a_h.at;
        } else if (!a_down) {
            a_h.held = false;
        }
        a_h.last = out;
        a_h.have = true;
        return out;
    }

    // the highlight follows the mouse only while it moves; a hand is never still, so small moves count as still
    struct HoverGate { bool have = false, moving = false; Cursor settled, from; float still = 0; };
    inline void Park(HoverGate& a_g, const Cursor& a_at)
    {
        a_g.have = true;
        a_g.moving = false;
        a_g.settled = a_g.from = a_at;
        a_g.still = 0;
    }
    inline bool PassHover(HoverGate& a_g, const Cursor& a_at, float a_slopPixels, float a_seconds, float a_settleSeconds)
    {
        if (!(a_slopPixels > 0)) return true;
        const auto far = [](const Cursor& a, const Cursor& b, float d) { const float dx = a.x - b.x, dy = a.y - b.y; return dx * dx + dy * dy > d * d; };
        if (!a_g.have) { Park(a_g, a_at); return false; }   // a menu that comes up keeps its own choice till the laser moves
        if (!a_g.moving) {
            if (!far(a_at, a_g.settled, a_slopPixels)) return false;
            a_g.moving = true;
            a_g.from = a_at;
            a_g.still = 0;
            return true;
        }
        if (far(a_at, a_g.from, a_slopPixels * 0.5f)) {
            a_g.from = a_at;
            a_g.still = 0;
        } else if (a_seconds > 0) {
            a_g.still += a_seconds;
            if (a_g.still >= a_settleSeconds) { Park(a_g, a_at); return true; }   // this frame still goes, at where it settles
        }
        return true;
    }

    struct StickStep { int direction = 0; float untilRepeat = 0; };
    inline int StepFromStick(StickStep& a_s, float a_value, float a_seconds, float a_threshold = 0.6f, float a_firstDelay = 0.35f, float a_repeatEvery = 0.12f)
    {
        const int want = a_value >= a_threshold ? 1 : a_value <= -a_threshold ? -1 : 0;
        if (want == 0) { a_s = StickStep{}; return 0; }
        if (want != a_s.direction) { a_s.direction = want; a_s.untilRepeat = a_firstDelay; return want; }
        if (!(a_seconds > 0) || a_seconds > 0.25f) return 0;
        a_s.untilRepeat -= a_seconds;
        if (a_s.untilRepeat > 0) return 0;
        a_s.untilRepeat += a_repeatEvery;
        return want;
    }

    inline int VirtualKey(std::string_view a_name)
    {
        std::string n(a_name);
        for (auto& c : n) c = static_cast<char>(c >= 'a' && c <= 'z' ? c - 32 : c);
        if (n.size() == 1 && ((n[0] >= 'A' && n[0] <= 'Z') || (n[0] >= '0' && n[0] <= '9'))) return n[0];
        static constexpr std::pair<std::string_view, int> kNames[]{ { "ESC", 0x1B }, { "ENTER", 0x0D }, { "TAB", 0x09 }, { "SPACE", 0x20 },
            { "UP", 0x26 }, { "DOWN", 0x28 }, { "LEFT", 0x25 }, { "RIGHT", 0x27 }, { "BACKSPACE", 0x08 }, { "SHIFT", 0x10 }, { "CTRL", 0x11 }, { "ALT", 0x12 } };
        for (const auto& [name, vk] : kNames) if (n == name) return vk;
        return 0;
    }
}
