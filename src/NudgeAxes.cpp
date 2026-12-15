#include "NudgeAxes.h"
#include "Blit.h"
#include "PoseMath.h"
#include "Config.h"
#include "Hands.h"
#include "Panel.h"
#include "Rays.h"
#include "UiLogic.h"
#include "Workshop.h"

#include <algorithm>
#include <chrono>

namespace ngvr::nudgeaxes
{
    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame)
    {
        const auto& s = GetSettings();
        auto* const headset = GetHeadset();
        if (!headset || !a_ctx || !a_eye || !a_frame.head.valid || s.workshopNudgeAxisMetres <= 0) return;
        math::Vec3 origin, axes[3];
        const bool any = workshop::NudgeAxes(origin, axes);
        // each end converted to tracking space as the last frame had it, so beams sit on what's held as drawn
        math::Vec3 from{};
        const bool tracked = any && hands::TrackFromWorld(origin, from);
        if (s.workshopLog && a_eyeIndex == 0) {
            static auto s_next = std::chrono::steady_clock::time_point{};
            if (const auto now = std::chrono::steady_clock::now(); any && now >= s_next) {
                s_next = now + std::chrono::seconds(1);
                REX::INFO("nudge axes: from ({:.1f} {:.1f} {:.1f}) in the world, {} ({:.2f} {:.2f} {:.2f}) m; head ({:.2f} {:.2f} {:.2f})", origin.x, origin.y, origin.z,
                    tracked ? "in the room" : "not placed in the room", from.x, from.y, from.z, a_frame.head.pos[0], a_frame.head.pos[1], a_frame.head.pos[2]);
            }
        }
        if (!tracked) return;
        const auto& e = headset->Eye(a_eyeIndex);
        const math::Vec3 headPos = PosOf(a_frame.head);
        const math::Mat3 headRot = MatOf(a_frame.head);
        const auto eyePos = EyeAt(a_frame.head, e);
        // x red, y green, z blue, matching the wheel's button tints
        constexpr float kColours[3][4]{ { 1.0f, 0.25f, 0.2f, 0.9f }, { 0.25f, 0.95f, 0.3f, 0.9f }, { 0.3f, 0.5f, 1.0f, 0.9f } };
        for (int i = 0; i < 3; ++i) {
            math::Vec3 to;
            if (!hands::TrackFromWorld(math::Add(origin, math::Scale(axes[i], s.workshopNudgeAxisMetres * math::kUnitsPerMetre)), to)) continue;
            math::Vec3 corners[4];
            float clip[4][4];
            // sized by angle at what's held: a laser's width there is under a pixel
            const float half = math::Length(math::Sub(from, eyePos)) * std::tan(math::Rad(s.workshopNudgeAxisWidthDegrees) * 0.5f);
            ui::BeamCorners(from, to, eyePos, half, corners);
            panel::EyeClip(corners, headPos, headRot, e, clip);
            blit::DrawSolid(a_ctx, a_eye, clip, kColours[i]);
        }
    }

    void DrawPointer(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame, const sight::EyeDepth& a_depth)
    {
        const auto& s = GetSettings();
        auto* const headset = GetHeadset();
        if (!headset || !a_ctx || !a_eye || !a_frame.head.valid || !s.workshopPointerBeam) return;
        math::Vec3 fromWorld, toWorld, from, to;
        if (!workshop::PointerBeam(fromWorld, toWorld)) return;
        // the game's line is eased by fSmoothSeconds and trails the hand; own ray since its length ran through walls
        if (s.workshopPointerBeamAtHand && s.workshopPointerHand >= 0) {
            static math::Vec3 s_from{}, s_to{};
            static bool s_have = false;
            if (a_eyeIndex == 0) {
                s_have = false;
                if (math::Vec3 at, along; hands::WorldPointing(s.workshopPointerHand, at, along)) {
                    const float reach = workshop::PointerReach();
                    const auto end = math::Add(at, math::Scale(along, reach > 0 ? reach : math::Length(math::Sub(toWorld, fromWorld))));
                    const auto ray = rays::Cast(at, end, 6);   // as Workshop.cpp's: statics, the ground and bodies
                    s_from = at;
                    s_to = ray.hit ? ray.point : end;
                    s_have = true;
                }
            }
            if (s_have) {
                fromWorld = s_from;
                toWorld = s_to;
            }
        }
        if (!hands::TrackFromWorld(fromWorld, from) || !hands::TrackFromWorld(toWorld, to)) return;
        const auto& e = headset->Eye(a_eyeIndex);
        const math::Vec3 headPos = PosOf(a_frame.head);
        const math::Mat3 headRot = MatOf(a_frame.head);
        const auto eyePos = EyeAt(a_frame.head, e);
        math::Vec3 corners[4];
        float clip[4][4];
        ui::BeamCorners(from, to, eyePos, s.workshopPointerBeamWidth * 0.5f, corners);
        panel::EyeClip(corners, headPos, headRot, e, clip);
        const float* c = s.workshopPointerBeamColour;
        const float colour[4]{ c[0], c[1], c[2], c[3] };
        // solid all through like DrawSolid, but depth tested: drawn over all, the beam crossed the fingers
        blit::GlowLook look;
        look.coreShare = 1.0f;
        look.farShare = 1.0f;
        std::copy_n(colour, 4, look.core);
        std::copy_n(colour, 4, look.halo);
        if (s.workshopPointerBeamDepth) sight::DepthInto(look, a_depth);
        const auto draw = [&](const float a_clip[4][4]) {
            if (s.workshopPointerBeamDepth && look.depth) blit::DrawGlow(a_ctx, a_eye, a_clip, nullptr, look);
            else blit::DrawSolid(a_ctx, a_eye, a_clip, colour);
        };
        draw(clip);
        // end dot sized by angle from the eye so it shows however far off it is
        const float half = math::Length(math::Sub(to, eyePos)) * std::tan(math::Rad(s.workshopPointerBeamDotDegrees) * 0.5f);
        if (half > 0) {
            const auto along = math::Sub(to, from);
            const float length = math::Length(along);
            if (length > 1e-4f) {
                const auto back = math::Sub(to, math::Scale(along, half / length));
                ui::BeamCorners(back, to, eyePos, half, corners);
                panel::EyeClip(corners, headPos, headRot, e, clip);
                draw(clip);
            }
        }
    }
}
