#pragma once
#include "MathLogic.h"
#include "UiLogic.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ngvr::palette
{
    // 0 to 1, u from the left, v from the top; depth in metres, positive on the facing side
    struct OnPanel { float u = 0, v = 0, depth = 0; };
    inline OnPanel ToPanel(const math::Vec3& a_point, const ui::PanelPose& a_pose)
    {
        const auto n = math::Cross(a_pose.right, a_pose.up);
        const auto d = math::Sub(a_point, a_pose.centre);
        OnPanel p;
        p.u = a_pose.width > 0 ? math::Dot(d, a_pose.right) / a_pose.width + 0.5f : -1.0f;
        p.v = a_pose.height > 0 ? 0.5f - math::Dot(d, a_pose.up) / a_pose.height : -1.0f;
        p.depth = math::Dot(d, n);
        return p;
    }
    inline bool OnIt(float a_u, float a_v) { return a_u >= 0 && a_u <= 1 && a_v >= 0 && a_v <= 1; }

    inline int ButtonAt(float a_u, float a_v, int a_count, float a_gap)
    {
        if (a_count <= 0 || !OnIt(a_u, a_v)) return -1;
        const float row = a_v * static_cast<float>(a_count);
        const int i = std::clamp(static_cast<int>(row), 0, a_count - 1);
        const float in = row - static_cast<float>(i);
        if (in < a_gap * 0.5f || in > 1.0f - a_gap * 0.5f) return -1;
        return i;
    }
    inline std::pair<float, float> ButtonMiddle(int a_index, int a_count)
    {
        return { 0.5f, a_count > 0 ? (static_cast<float>(a_index) + 0.5f) / static_cast<float>(a_count) : 0.5f };
    }

    // a tip further than this either side of the panel is a tracking jump, not a poke
    inline constexpr float kNear = 0.1f;
    struct Poke
    {
        bool    have = false;
        OnPanel last;
        bool    armed = true;
    };
    struct PokeStep
    {
        int pressed = -1;
        int over = -1;
    };
    inline PokeStep StepPoke(Poke& a_p, const OnPanel& a_now, int a_count, float a_gap, float a_release, float a_hover)
    {
        PokeStep out;
        if (a_p.have && a_p.armed && a_p.last.depth > 0 && a_now.depth <= 0 && a_p.last.depth <= kNear && a_now.depth >= -kNear) {
            const float t = a_p.last.depth / (a_p.last.depth - a_now.depth);
            const float u = a_p.last.u + (a_now.u - a_p.last.u) * t, v = a_p.last.v + (a_now.v - a_p.last.v) * t;
            if (const int b = ButtonAt(u, v, a_count, a_gap); b >= 0) {
                out.pressed = b;
                a_p.armed = false;
            }
        }
        if (!a_p.armed && out.pressed < 0 && (a_now.depth >= a_release || !OnIt(a_now.u, a_now.v))) a_p.armed = true;
        if (a_now.depth > -0.02f && a_now.depth < a_hover) out.over = ButtonAt(a_now.u, a_now.v, a_count, a_gap);
        a_p.last = a_now;
        a_p.have = true;
        return out;
    }

    // for [Debug] sFakeInput's RP entries; a_tip in the controller's axes: x right, y up, z back
    inline void ControllerFor(const ui::PanelPose& a_pose, const math::Vec3& a_point, float a_depth, const math::Vec3& a_tip, math::Vec3& a_pos, math::Mat3& a_rot)
    {
        const auto n = math::Cross(a_pose.right, a_pose.up);
        a_rot = math::FromColumns(a_pose.right, a_pose.up, n);   // -z, the way it points, into the panel
        a_pos = math::Sub(math::Add(a_point, math::Scale(n, a_depth)), math::Mul(a_rot, a_tip));
    }
    inline math::Vec3 PointAt(const ui::PanelPose& a_pose, float a_u, float a_v)
    {
        return math::Add(a_pose.centre, math::Add(math::Scale(a_pose.right, (a_u - 0.5f) * a_pose.width), math::Scale(a_pose.up, (0.5f - a_v) * a_pose.height)));
    }
}
