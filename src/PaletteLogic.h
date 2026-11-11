#pragma once
// PaletteLogic.h - [Workshop] bPalette's pure logic: where a point is on the off-hand palette, which of its buttons that is, and when a
// fingertip's poke presses one. No game types; tests/PaletteTests.cpp.
#include "MathLogic.h"
#include "UiLogic.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ngvr::palette
{
    // A point in the panel's own terms: u from its left and v from its top, 0..1 across it, and how far it is in front of it in metres,
    // towards the side it faces (where its picture is seen from). Behind it is below 0.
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

    // The buttons stack top to bottom, a row each, a_gap of a row between two (half of it at each edge). Which one a point is on; -1 for
    // none, off the panel or in a gap.
    inline int ButtonAt(float a_u, float a_v, int a_count, float a_gap)
    {
        if (a_count <= 0 || !OnIt(a_u, a_v)) return -1;
        const float row = a_v * static_cast<float>(a_count);
        const int i = std::clamp(static_cast<int>(row), 0, a_count - 1);
        const float in = row - static_cast<float>(i);
        if (in < a_gap * 0.5f || in > 1.0f - a_gap * 0.5f) return -1;
        return i;
    }
    // Button a_index's middle, as u and v.
    inline std::pair<float, float> ButtonMiddle(int a_index, int a_count)
    {
        return { 0.5f, a_count > 0 ? (static_cast<float>(a_index) + 0.5f) / static_cast<float>(a_count) : 0.5f };
    }

    // A poke: the fingertip going from in front of the panel to on it or behind it between two frames, where it crosses inside a button.
    // The crossing is found on the line between the two, so a quick poke in and out again in one frame still counts if it ended behind.
    // A press disarms it until the tip is a_release in front again or off the panel's edges, so resting on a button presses it once.
    // Only from in front: a tip coming through from behind, past the hand, presses nothing. A tip more than kNear from the panel on
    // either side isn't poking it (a tracking jump), so it presses nothing either.
    inline constexpr float kNear = 0.1f;
    struct Poke
    {
        bool    have = false;   // last holds the tip's last frame
        OnPanel last;
        bool    armed = true;
    };
    struct PokeStep
    {
        int pressed = -1;   // the button pressed this frame, -1 for none
        int over = -1;      // the button the tip is over, within a_hover in front of it, -1 for none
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

    // Where the poking controller is, and how it's turned, for its fingertip (a_tip, in its own axes: x right, y up, z back) to be a_depth
    // in front of a_point on the panel, pointing straight in. For [Debug] sFakeInput's RP entries.
    inline void ControllerFor(const ui::PanelPose& a_pose, const math::Vec3& a_point, float a_depth, const math::Vec3& a_tip, math::Vec3& a_pos, math::Mat3& a_rot)
    {
        const auto n = math::Cross(a_pose.right, a_pose.up);
        a_rot = math::FromColumns(a_pose.right, a_pose.up, n);   // -z, the way it points, into the panel
        a_pos = math::Sub(math::Add(a_point, math::Scale(n, a_depth)), math::Mul(a_rot, a_tip));
    }
    // The point at u, v on the panel.
    inline math::Vec3 PointAt(const ui::PanelPose& a_pose, float a_u, float a_v)
    {
        return math::Add(a_pose.centre, math::Add(math::Scale(a_pose.right, (a_u - 0.5f) * a_pose.width), math::Scale(a_pose.up, (0.5f - a_v) * a_pose.height)));
    }
}
