// Sight.cpp - the laser sight, drawn over each eye's picture while that eye's depth is still the game's. As light ([Sight] bGlow), it's
// hidden where the gun, the hands or the world are in front of it (bDepthTest). Flat (bGlow=0), as the menu laser is, nothing hides it.
#include "Sight.h"

#include "Blit.h"
#include "Config.h"
#include "HandLogic.h"
#include "Panel.h"
#include "SightLogic.h"
#include "UiLogic.h"

#include <mutex>

namespace ngvr::sight
{
    namespace
    {
        std::mutex g_mutex;
        bool       g_any = false, g_hit = false;
        math::Vec3 g_from, g_to;
        bool       g_marked[2]{ false, false };
        math::Vec3 g_markAt[2];

        // A dot square to the eye, a_degrees across as it sees it, over the picture.
        void DrawDot(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, const math::Vec3& a_at, const math::Vec3& a_eyePos, const math::Vec3& a_headPos, const math::Mat3& a_headRot,
            const EyeInfo& a_info, float a_degrees, const float a_color[4])
        {
            const auto facing = hands::FacingEye(a_at, a_eyePos, a_degrees);
            ui::PanelPose dot;
            dot.centre = a_at;
            dot.right = facing.right;
            dot.up = facing.up;
            dot.width = dot.height = facing.width;
            math::Vec3 corners[4];
            float clip[4][4];
            ui::PanelCorners(dot, corners);
            panel::EyeClip(corners, a_headPos, a_headRot, a_info, clip);
            blit::DrawSolid(a_ctx, a_eye, clip, a_color);
        }

        // The beam and its spot as light ([Sight] bGlow), after NVVR's GlowBeam and RoundDot: a halo about half the core's strength,
        // fading to 0.3 of it at the far end; a spot whose soft rim is 1.6 times its size, round a middle 0.45 times it, lighter. NVVR adds
        // the spot's middle; here it covers what's behind, since red added to a bright bush barely showed (run lg4).
        // The first-person pass (arms, gun) writes its depth into the bottom hundredth of the range, from a near plane of 1 unit:
        // d = 0.01 * (1 - 1 / z). Measured in the dump of run lg2: the right hand 0.4 m out read 0.00964 to 0.00968, the world 0.96 up.
        constexpr float kFirstPersonTop = 0.01f, kFirstPersonNear = 1.0f;

        void DrawGlow(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, bool a_beam, bool a_hit, const math::Vec3& a_from, const math::Vec3& a_to,
            const math::Vec3& a_eyePos, const math::Vec3& a_headPos, const math::Mat3& a_headRot, const EyeInfo& a_info, const EyeDepth& a_depth)
        {
            const auto& s = GetSettings();
            const auto withDepth = [&](blit::GlowLook& a_look) { if (s.sightDepthTest) DepthInto(a_look, a_depth); };
            float clip[4][4];
            if (a_beam) {
                sight::Strip strip;
                if (sight::BeamStrip(a_from, a_to, a_eyePos, s.sightBeamDegrees * s.sightHaloWidth, strip)) {
                    panel::EyeClip(strip.corner, a_headPos, a_headRot, a_info, clip);
                    blit::GlowLook look;
                    look.coreShare = 1.0f / s.sightHaloWidth;
                    look.farShare = 0.3f;
                    std::copy_n(s.sightBeamColor, 4, look.core);
                    std::copy_n(s.sightBeamColor, 4, look.halo);
                    look.halo[3] *= 0.55f;
                    withDepth(look);
                    blit::DrawGlow(a_ctx, a_eye, clip, strip.halfWidth, look);
                }
            }
            if (!a_hit) return;
            const float spot = sight::SpotDegrees(math::Length(math::Sub(a_eyePos, a_to)), s.sightDotCentimetres * 0.01f, s.sightDotMinDegrees, s.sightDotDegrees);
            const auto facing = hands::FacingEye(a_to, a_eyePos, spot * 1.6f);
            ui::PanelPose quad;
            quad.centre = a_to;
            quad.right = facing.right;
            quad.up = facing.up;
            quad.width = quad.height = facing.width;
            math::Vec3 corners[4];
            ui::PanelCorners(quad, corners);
            panel::EyeClip(corners, a_headPos, a_headRot, a_info, clip);
            blit::GlowLook look;
            look.round = true;
            look.coreShare = 0.45f / 1.6f;
            for (int i = 0; i < 3; ++i) {
                look.halo[i] = s.sightDotColor[i];
                look.core[i] = std::min(1.0f, s.sightDotColor[i] + 0.5f);
            }
            look.halo[3] = s.sightDotColor[3] * 0.8f;
            look.core[3] = s.sightDotColor[3];
            withDepth(look);
            blit::DrawGlow(a_ctx, a_eye, clip, nullptr, look);
        }
    }

    void Set(bool a_any, const math::Vec3& a_from, const math::Vec3& a_to, bool a_hit)
    {
        std::scoped_lock l(g_mutex);
        g_any = a_any;
        g_from = a_from;
        g_to = a_to;
        g_hit = a_hit;
    }

    void SetMarks(const bool a_any[2], const math::Vec3 a_at[2])
    {
        std::scoped_lock l(g_mutex);
        for (int i = 0; i < 2; ++i) {
            g_marked[i] = a_any[i];
            g_markAt[i] = a_at[i];
        }
    }

    void DepthInto(blit::GlowLook& a_look, const EyeDepth& a_depth)
    {
        if (!a_depth.srv) return;
        a_look.depth = a_depth.srv;
        a_look.p22 = a_depth.p22;
        a_look.p32 = a_depth.p32;
        a_look.firstTop = a_depth.firstInWorld ? 0.0f : kFirstPersonTop;
        a_look.firstNear = kFirstPersonNear;
        a_look.unitsPerMetre = math::kUnitsPerMetre * GetSettings().worldScale;
    }

    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame, const EyeDepth& a_depth)
    {
        const auto& s = GetSettings();
        auto* const headset = GetHeadset();
        if (!headset || !a_ctx || !a_eye || !a_frame.head.valid) return;
        bool any, hit, marked[2];
        math::Vec3 from, to, markAt[2];
        {
            std::scoped_lock l(g_mutex);
            any = g_any && s.sightEnabled;
            hit = g_hit;
            from = g_from;
            to = g_to;
            for (int i = 0; i < 2; ++i) {
                marked[i] = g_marked[i] && s.grabMarker;
                markAt[i] = g_markAt[i];
            }
        }
        if (!any && !marked[0] && !marked[1]) return;
        const auto& e = headset->Eye(a_eyeIndex);
        const math::Vec3 headPos{ a_frame.head.pos[0], a_frame.head.pos[1], a_frame.head.pos[2] };
        math::Mat3 headRot;
        std::memcpy(headRot.m, a_frame.head.rot, sizeof headRot.m);
        const auto eyePos = math::Add(headPos, math::Mul(headRot, math::Vec3{ e.toHead[0][3], e.toHead[1][3], e.toHead[2][3] }));
        for (int i = 0; i < 2; ++i) if (marked[i]) DrawDot(a_ctx, a_eye, markAt[i], eyePos, headPos, headRot, e, s.grabMarkerDegrees, s.grabMarkerColor);
        if (!any) return;
        if (s.sightGlow) { DrawGlow(a_ctx, a_eye, s.sightBeam, hit, from, to, eyePos, headPos, headRot, e, a_depth); return; }
        math::Vec3 corners[4];
        float clip[4][4];
        if (s.sightBeam) {
            ui::BeamCorners(from, to, eyePos, s.sightBeamWidth * 0.5f, corners);
            panel::EyeClip(corners, headPos, headRot, e, clip);
            blit::DrawSolid(a_ctx, a_eye, clip, s.sightBeamColor);
        }
        if (hit) DrawDot(a_ctx, a_eye, to, eyePos, headPos, headRot, e, s.sightDotDegrees, s.sightDotColor);
    }
}
