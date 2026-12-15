#pragma once
// HandHudLogic.h - pieces of the HUD, cut from the UI layer and mounted on a controller or the head. No game or graphics
// types. The mount's convention and the glance's hysteresis follow NVVR's HandHudLogic.h (GPL-3.0), itself after OBVR.
#include "UiLogic.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace ngvr::handhud
{
    struct Rect { float x = 0, y = 0, w = 0, h = 0; };
    inline bool Empty(const Rect& a_r) { return !(a_r.w > 0 && a_r.h > 0); }

    inline Rect Union(const Rect& a_a, const Rect& a_b)
    {
        if (Empty(a_a)) return a_b;
        if (Empty(a_b)) return a_a;
        const float x0 = std::min(a_a.x, a_b.x), y0 = std::min(a_a.y, a_b.y);
        const float x1 = std::max(a_a.x + a_a.w, a_b.x + a_b.w), y1 = std::max(a_a.y + a_a.h, a_b.y + a_b.h);
        return { x0, y0, x1 - x0, y1 - y0 };
    }

    inline Rect Padded(const Rect& a_r, float a_pad)
    {
        return Empty(a_r) ? a_r : Rect{ a_r.x - a_pad, a_r.y - a_pad, a_r.w + 2 * a_pad, a_r.h + 2 * a_pad };
    }

    inline Rect Clipped(const Rect& a_r, float a_w, float a_h)
    {
        const float x0 = std::clamp(a_r.x, 0.0f, a_w), y0 = std::clamp(a_r.y, 0.0f, a_h);
        const float x1 = std::clamp(a_r.x + a_r.w, 0.0f, a_w), y1 = std::clamp(a_r.y + a_r.h, 0.0f, a_h);
        return { x0, y0, x1 - x0, y1 - y0 };
    }

    inline bool Holds(const Rect& a_r, float a_x, float a_y) { return a_x > a_r.x && a_x < a_r.x + a_r.w && a_y > a_r.y && a_y < a_r.y + a_r.h; }

    enum class Claim { Taken, Named, GoInto };
    inline Claim ClaimOf(const std::string& a_path, const std::vector<std::string>& a_claimed)
    {
        bool inside = false;
        for (const auto& c : a_claimed) {
            if (c == a_path) return Claim::Named;
            if (c.size() < a_path.size() && a_path.compare(0, c.size(), c) == 0 && a_path[c.size()] == '.') return Claim::Named;
            if (c.size() > a_path.size() && c.compare(0, a_path.size(), a_path) == 0 && c[a_path.size()] == '.') inside = true;
        }
        return inside ? Claim::GoInto : Claim::Taken;
    }

    // where own and other boxes overlap the smaller wins: FallUI's requirements list box reaches over rows it never draws on
    inline std::vector<Rect> PartsLeftOut(const Rect& a_box, const std::vector<Rect>& a_own, const std::vector<Rect>& a_others)
    {
        if (Empty(a_box)) return {};
        const float bx1 = a_box.x + a_box.w, by1 = a_box.y + a_box.h;
        std::vector<float> xs{ a_box.x, bx1 }, ys{ a_box.y, by1 };
        bool any = false;
        const auto edges = [&](const Rect& a_r) {
            if (a_r.x + a_r.w <= a_box.x || a_r.x >= bx1 || a_r.y + a_r.h <= a_box.y || a_r.y >= by1) return;
            for (const float x : { a_r.x, a_r.x + a_r.w }) if (x > a_box.x && x < bx1) xs.push_back(x);
            for (const float y : { a_r.y, a_r.y + a_r.h }) if (y > a_box.y && y < by1) ys.push_back(y);
        };
        for (const auto& r : a_others) {
            if (Empty(r) || r.x + r.w <= a_box.x || r.x >= bx1 || r.y + r.h <= a_box.y || r.y >= by1) continue;
            any = true;
            edges(r);
        }
        if (!any) return { a_box };
        for (const auto& r : a_own) if (!Empty(r)) edges(r);
        std::sort(xs.begin(), xs.end());
        xs.erase(std::unique(xs.begin(), xs.end()), xs.end());
        std::sort(ys.begin(), ys.end());
        ys.erase(std::unique(ys.begin(), ys.end()), ys.end());
        std::vector<Rect> out;
        std::vector<Rect> above;
        bool cut = false;
        for (std::size_t j = 0; j + 1 < ys.size(); ++j) {
            const float cy = (ys[j] + ys[j + 1]) * 0.5f;
            std::vector<Rect> row;
            for (std::size_t i = 0; i + 1 < xs.size(); ++i) {
                const float cx = (xs[i] + xs[i + 1]) * 0.5f;
                const auto least = [&](const std::vector<Rect>& a_list) {
                    float smallest = -1;
                    for (const auto& r : a_list) if (Holds(r, cx, cy) && (smallest < 0 || r.w * r.h < smallest)) smallest = r.w * r.h;
                    return smallest;
                };
                const float other = least(a_others);
                const float own = other >= 0 ? least(a_own) : -1;
                if (other >= 0 && (own < 0 || other < own)) { cut = true; continue; }
                if (!row.empty() && row.back().x + row.back().w == xs[i]) row.back().w = xs[i + 1] - row.back().x;
                else row.push_back({ xs[i], ys[j], xs[i + 1] - xs[i], ys[j + 1] - ys[j] });
            }
            std::vector<Rect> next;
            for (auto r : row) {
                const auto match = std::ranges::find_if(above, [&](const Rect& a_a) { return a_a.x == r.x && a_a.w == r.w && a_a.y + a_a.h == r.y; });
                if (match != above.end()) { r.y = match->y; r.h += match->h; above.erase(match); }
                next.push_back(r);
            }
            for (const auto& a : above) out.push_back(a);
            above = std::move(next);
        }
        for (const auto& a : above) out.push_back(a);
        if (!cut) return { a_box };
        return out;
    }

    struct StageMap
    {
        float x1 = 0, y1 = 0, x2 = 1, y2 = 1;   // visible frame, stage units
        float left = 0, top = 0, width = 1, height = 1;   // viewport, pixels
    };

    inline Rect ToPixels(const Rect& a_stage, const StageMap& a_m)
    {
        const float fw = a_m.x2 - a_m.x1, fh = a_m.y2 - a_m.y1;
        if (!(fw > 0) || !(fh > 0)) return {};
        const float sx = a_m.width / fw, sy = a_m.height / fh;
        return { a_m.left + (a_stage.x - a_m.x1) * sx, a_m.top + (a_stage.y - a_m.y1) * sy, a_stage.w * sx, a_stage.h * sy };
    }

    inline Rect FromPixels(const Rect& a_pixels, const StageMap& a_m)
    {
        const float fw = a_m.x2 - a_m.x1, fh = a_m.y2 - a_m.y1;
        if (!(fw > 0) || !(fh > 0) || !(a_m.width > 0) || !(a_m.height > 0)) return {};
        const float sx = a_m.width / fw, sy = a_m.height / fh;
        return { a_m.x1 + (a_pixels.x - a_m.left) / sx, a_m.y1 + (a_pixels.y - a_m.top) / sy, a_pixels.w / sx, a_pixels.h / sy };
    }

    // a UI mod's transparent shape (FallUI HUD's FallUiHUD_coverAllFix) counts in getBounds, so the piece would cut the whole HUD
    inline bool CoversStage(const Rect& a_r, const StageMap& a_m)
    {
        const float fw = a_m.x2 - a_m.x1, fh = a_m.y2 - a_m.y1;
        return fw > 0 && fh > 0 && a_r.w >= 0.9f * fw && a_r.h >= 0.9f * fh;
    }

    inline Rect FromFractions(const float a_region[4], const StageMap& a_m)
    {
        return { a_m.x1 + a_region[0] * (a_m.x2 - a_m.x1), a_m.y1 + a_region[1] * (a_m.y2 - a_m.y1), a_region[2] * (a_m.x2 - a_m.x1), a_region[3] * (a_m.y2 - a_m.y1) };
    }

    struct Mount { float x = 0, y = 0, z = 0, pitch = 0, yaw = 0, roll = 0; };

    inline void TurnToFace(ui::PanelPose& a_p, const math::Vec3& a_eye)
    {
        const math::Vec3 front = math::Cross(a_p.right, a_p.up);
        const math::Vec3 to = math::Sub(a_eye, a_p.centre);
        if (std::hypot(front.x, front.z) < 1e-4f || std::hypot(to.x, to.z) < 1e-4f) return;
        const float turn = std::atan2(to.x, to.z) - std::atan2(front.x, front.z);
        const float c = std::cos(turn), s = std::sin(turn);
        const auto about = [&](const math::Vec3& a_v) { return math::Vec3{ a_v.x * c + a_v.z * s, a_v.y, -a_v.x * s + a_v.z * c }; };
        a_p.right = about(a_p.right);
        a_p.up = about(a_p.up);
    }

    inline ui::PanelPose PieceOn(const math::Vec3& a_pos, const math::Mat3& a_rot, const Mount& a_m, float a_width, float a_height)
    {
        const float cp = std::cos(math::Rad(a_m.pitch)), sp = std::sin(math::Rad(a_m.pitch)), cy = std::cos(math::Rad(a_m.yaw)), sy = std::sin(math::Rad(a_m.yaw)),
                    cr = std::cos(math::Rad(a_m.roll)), sr = std::sin(math::Rad(a_m.roll));
        const auto ry = math::FromColumns({ cy, 0, -sy }, { 0, 1, 0 }, { sy, 0, cy });
        const auto rx = math::FromColumns({ 1, 0, 0 }, { 0, cp, sp }, { 0, -sp, cp });
        const auto rz = math::FromColumns({ cr, sr, 0 }, { -sr, cr, 0 }, { 0, 0, 1 });
        const auto r = math::Mul(a_rot, math::Mul(ry, math::Mul(rx, rz)));
        ui::PanelPose p;
        p.centre = math::Add(a_pos, math::Mul(a_rot, math::Vec3{ a_m.x, a_m.y, a_m.z }));
        p.right = math::Column(r, 0);
        p.up = math::Column(r, 1);
        p.width = a_width;
        p.height = a_height;
        return p;
    }

    inline math::Mat3 FacingFrom(const math::Vec3& a_at, const math::Vec3& a_eye, bool a_tilt = false)
    {
        const math::Vec3 to = math::Sub(a_eye, a_at);
        math::Vec3 level{ to.x, 0, to.z };
        if (!(math::Length(level) > 1e-4f)) return math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        level = math::Normalized(level);
        const math::Vec3 z = a_tilt ? math::Normalized(to) : level;
        const math::Vec3 x = math::Normalized(math::Cross(math::Vec3{ 0, 1, 0 }, level));
        const math::Vec3 y = math::Cross(z, x);
        return math::FromColumns(x, y, z);
    }

    // leaving takes a wider cone than entering, so it doesn't flicker at the edge
    inline bool WithinCone(const math::Vec3& a_dir, const math::Vec3& a_to, float a_enterDegrees, float a_leaveDegrees, bool a_shown)
    {
        const float n = math::Length(a_dir), e = math::Length(a_to);
        if (!(n > 1e-6f) || !(e > 1e-6f)) return false;
        const float cosine = (a_dir.x * a_to.x + a_dir.y * a_to.y + a_dir.z * a_to.z) / (n * e);
        return cosine >= std::cos(math::Rad(a_shown ? a_leaveDegrees : a_enterDegrees));
    }

    inline float StepFade(float a_alpha, bool a_shown, float a_dt, float a_seconds)
    {
        if (!(a_seconds > 0)) return a_shown ? 1.0f : 0.0f;
        const float step = a_dt / a_seconds;
        return std::clamp(a_alpha + (a_shown ? step : -step), 0.0f, 1.0f);
    }
}
