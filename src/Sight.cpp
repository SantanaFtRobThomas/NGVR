// Sight.cpp - the laser sight. Drawn over the eye's picture the way the menu laser is, so nothing in front of it hides it: it stops where the barrel's line meets something, which is
// where it matters, but a hand passed between the eye and the beam won't cover it.
#include "Sight.h"

#include "Blit.h"
#include "Config.h"
#include "HandLogic.h"
#include "Panel.h"
#include "UiLogic.h"

#include <mutex>

namespace ngvr::sight
{
    namespace
    {
        std::mutex g_mutex;
        bool       g_any = false, g_hit = false;
        math::Vec3 g_from, g_to;
    }

    void Set(bool a_any, const math::Vec3& a_from, const math::Vec3& a_to, bool a_hit)
    {
        std::scoped_lock l(g_mutex);
        g_any = a_any;
        g_from = a_from;
        g_to = a_to;
        g_hit = a_hit;
    }

    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame)
    {
        const auto& s = GetSettings();
        auto* const headset = GetHeadset();
        if (!s.sightEnabled || !headset || !a_ctx || !a_eye || !a_frame.head.valid) return;
        bool any, hit;
        math::Vec3 from, to;
        {
            std::scoped_lock l(g_mutex);
            any = g_any;
            hit = g_hit;
            from = g_from;
            to = g_to;
        }
        if (!any) return;
        const auto& e = headset->Eye(a_eyeIndex);
        const math::Vec3 headPos{ a_frame.head.pos[0], a_frame.head.pos[1], a_frame.head.pos[2] };
        math::Mat3 headRot;
        std::memcpy(headRot.m, a_frame.head.rot, sizeof headRot.m);
        const auto eyePos = math::Add(headPos, math::Mul(headRot, math::Vec3{ e.toHead[0][3], e.toHead[1][3], e.toHead[2][3] }));
        math::Vec3 corners[4];
        float clip[4][4];
        if (s.sightBeam) {
            ui::BeamCorners(from, to, eyePos, s.sightBeamWidth * 0.5f, corners);
            panel::EyeClip(corners, headPos, headRot, e, clip);
            blit::DrawSolid(a_ctx, a_eye, clip, s.sightBeamColor);
        }
        if (hit) {
            const auto facing = hands::FacingEye(to, eyePos, s.sightDotDegrees);
            ui::PanelPose dot;
            dot.centre = to;
            dot.right = facing.right;
            dot.up = facing.up;
            dot.width = dot.height = facing.width;
            ui::PanelCorners(dot, corners);
            panel::EyeClip(corners, headPos, headRot, e, clip);
            blit::DrawSolid(a_ctx, a_eye, clip, s.sightDotColor);
        }
    }
}
