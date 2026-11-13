#include "NudgeAxes.h"
#include "Blit.h"
#include "Config.h"
#include "Hands.h"
#include "Panel.h"
#include "Rays.h"
#include "UiLogic.h"
#include "Workshop.h"

#include <algorithm>
#include <chrono>
#include <cstring>

namespace ngvr::nudgeaxes
{
    void Draw(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_eye, int a_eyeIndex, const Frame& a_frame)
    {
        const auto& s = GetSettings();
        auto* const headset = GetHeadset();
        if (!headset || !a_ctx || !a_eye || !a_frame.head.valid || s.workshopNudgeAxisMetres <= 0) return;
        math::Vec3 origin, axes[3];
        const bool any = workshop::NudgeAxes(origin, axes);
        // The game's world to tracking space as the last frame had it, end by end, so the beams sit on what's held as it's drawn.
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
        const math::Vec3 headPos{ a_frame.head.pos[0], a_frame.head.pos[1], a_frame.head.pos[2] };
        math::Mat3 headRot;
        std::memcpy(headRot.m, a_frame.head.rot, sizeof headRot.m);
        const auto eyePos = math::Add(headPos, math::Mul(headRot, math::Vec3{ e.toHead[0][3], e.toHead[1][3], e.toHead[2][3] }));
        // X red, Y green, Z blue, as the wheel's buttons are tinted.
        constexpr float kColours[3][4]{ { 1.0f, 0.25f, 0.2f, 0.9f }, { 0.25f, 0.95f, 0.3f, 0.9f }, { 0.3f, 0.5f, 1.0f, 0.9f } };
        for (int i = 0; i < 3; ++i) {
            math::Vec3 to;
            if (!hands::TrackFromWorld(math::Add(origin, math::Scale(axes[i], s.workshopNudgeAxisMetres * math::kUnitsPerMetre)), to)) continue;
            math::Vec3 corners[4];
            float clip[4][4];
            // As wide as fNudgeAxisWidthDegrees at what's held, however far off: a laser's width there is under a pixel.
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
        // [Workshop] bPointerBeamAtHand: along the hand's line as it is now, not the line the game was handed, which fSmoothSeconds eases
        // and so trails a moving hand (the user's play test, 2026-11-12, F10 125815), as far out as the game's pick ends. Its start alone
        // wasn't enough: a turning hand barely moves the line's start, and the beam's end, on the eased line, still swung behind (bpa1).
        // Its own ray along that line, as the laser sight casts one from the muzzle: the eased line's length, put on the hand's line,
        // ran through walls and the ground the hand's line met sooner, and stopped short in the air where it met later (the user's play
        // test, 2026-11-13: "doesn't interact with the world"). Cast once a frame, for the left eye, and the right eye takes the same.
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
        const math::Vec3 headPos{ a_frame.head.pos[0], a_frame.head.pos[1], a_frame.head.pos[2] };
        math::Mat3 headRot;
        std::memcpy(headRot.m, a_frame.head.rot, sizeof headRot.m);
        const auto eyePos = math::Add(headPos, math::Mul(headRot, math::Vec3{ e.toHead[0][3], e.toHead[1][3], e.toHead[2][3] }));
        math::Vec3 corners[4];
        float clip[4][4];
        ui::BeamCorners(from, to, eyePos, s.workshopPointerBeamWidth * 0.5f, corners);
        panel::EyeClip(corners, headPos, headRot, e, clip);
        const float* c = s.workshopPointerBeamColour;
        const float colour[4]{ c[0], c[1], c[2], c[3] };
        // [Workshop] bPointerBeamDepth: hidden where the eye's depth has something in front of it, the hand that holds it or what it
        // passes behind, as the laser sight is: drawn over all, it crossed the fingers (the user's F10 of 17:10:53). Solid all through, as
        // DrawSolid draws it.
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
        // And a dot where it ends, as wide as fPointerBeamDotDegrees from the eye, so the end shows however far off it is.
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
