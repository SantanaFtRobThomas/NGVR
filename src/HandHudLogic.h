#pragma once
// HandHudLogic.h - pieces of the HUD, cut from the UI layer and mounted on a controller or the head. No game or graphics
// types. The mount's convention and the glance's hysteresis follow NVVR's HandHudLogic.h (GPL-3.0), itself after OBVR.
#include "UiLogic.h"

#include <algorithm>
#include <cmath>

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

    // The movie's stage against the layer: the part of the stage on show, and the viewport it fills.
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

    // ToPixels undone: the stage units a part of the layer shows.
    inline Rect FromPixels(const Rect& a_pixels, const StageMap& a_m)
    {
        const float fw = a_m.x2 - a_m.x1, fh = a_m.y2 - a_m.y1;
        if (!(fw > 0) || !(fh > 0) || !(a_m.width > 0) || !(a_m.height > 0)) return {};
        const float sx = a_m.width / fw, sy = a_m.height / fh;
        return { a_m.x1 + (a_pixels.x - a_m.left) / sx, a_m.y1 + (a_pixels.y - a_m.top) / sy, a_pixels.w / sx, a_pixels.h / sy };
    }

    // [HandHud] bSkipStageCovers: bounds that cover the whole visible stage, 90% of it or more each way. A UI mod can put such a shape
    // inside a widget (FallUI - HUD 1.7.1's FallUiHUD_coverAllFix, a transparent Shape in the compass's CompassBar_mc), and getBounds
    // counts it, so the piece would cut the whole HUD.
    inline bool CoversStage(const Rect& a_r, const StageMap& a_m)
    {
        const float fw = a_m.x2 - a_m.x1, fh = a_m.y2 - a_m.y1;
        return fw > 0 && fh > 0 && a_r.w >= 0.9f * fw && a_r.h >= 0.9f * fh;
    }

    // A fraction of the screen, for a piece with no element to go by.
    inline Rect FromFractions(const float a_region[4], const StageMap& a_m)
    {
        return { a_m.x1 + a_region[0] * (a_m.x2 - a_m.x1), a_m.y1 + a_region[1] * (a_m.y2 - a_m.y1), a_region[2] * (a_m.x2 - a_m.x1), a_region[3] * (a_m.y2 - a_m.y1) };
    }

    // In the frame it hangs from: x right, y up, z back towards you; metres and degrees; Ry(yaw) * Rx(pitch) * Rz(roll).
    struct Mount { float x = 0, y = 0, z = 0, pitch = 0, yaw = 0, roll = 0; };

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

    // A frame at a_at that faces a_eye: z back towards the eye, y as near the room's up as that allows, x right. With a_tilt, z points
    // straight at the eye, so the frame leans back or forward to face eyes above or below it; without, z stays level and the frame upright.
    // Straight above or below the eye, it faces along the room's +z instead.
    inline math::Mat3 FacingFrom(const math::Vec3& a_at, const math::Vec3& a_eye, bool a_tilt = false)
    {
        const math::Vec3 to = math::Sub(a_eye, a_at);
        math::Vec3 level{ to.x, 0, to.z };
        if (!(math::Length(level) > 1e-4f)) return math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        level = math::Normalized(level);
        const math::Vec3 z = a_tilt ? math::Normalized(to) : level;
        // Up, less its part along z: for a level z that's the room's up.
        const math::Vec3 x = math::Normalized(math::Cross(math::Vec3{ 0, 1, 0 }, level));
        const math::Vec3 y = math::Cross(z, x);
        return math::FromColumns(x, y, z);
    }

    // Within this cone of the direction, once in; further out to leave, so it doesn't flicker at the edge.
    inline bool WithinCone(const math::Vec3& a_dir, const math::Vec3& a_to, float a_enterDegrees, float a_leaveDegrees, bool a_shown)
    {
        const float n = math::Length(a_dir), e = math::Length(a_to);
        if (!(n > 1e-6f) || !(e > 1e-6f)) return false;
        const float cosine = (a_dir.x * a_to.x + a_dir.y * a_to.y + a_dir.z * a_to.z) / (n * e);
        return cosine >= std::cos(math::Rad(a_shown ? a_leaveDegrees : a_enterDegrees));
    }

    // Opacity moving towards shown or hidden, the whole way in a_seconds (0: at once).
    inline float StepFade(float a_alpha, bool a_shown, float a_dt, float a_seconds)
    {
        if (!(a_seconds > 0)) return a_shown ? 1.0f : 0.0f;
        const float step = a_dt / a_seconds;
        return std::clamp(a_alpha + (a_shown ? step : -step), 0.0f, 1.0f);
    }
}
