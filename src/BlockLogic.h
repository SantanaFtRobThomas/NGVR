#pragma once
// BlockLogic.h - [Melee] bRaiseToBlock: a melee weapon held across in front of the face is a block. The sums, no game types; tested in
// tests/BlockTests.cpp.
//
// FO4VR's own rule (Fallout4VR.exe 1.2.72, re/text.asm 0x140ef8685 to 0x140ef87b8, the PlayerCharacter's update): with a weapon of type
// 6 or below (fists or melee) out and not cooling down, the weapon's yaw less the player's heading between fBlockingWandYawMin and
// YawMax:VRInput (-100 and -40 degrees, mirrored for left-handed mode) and its pitch between fBlockingWandPitchMin and Max (-15 and 15)
// is a block: its PlayerCharacter answers GetBlocking from that (vtable slot 291, 0x140efa010), and a hit that does damage ends it and
// starts fBlockCooldown (2 s; slot 271, 0x140ef8ec0). It has no test of where the weapon is. Here the angles are the blade's, hilt to
// tip, against the head's heading, and the blade's middle has to be in front of the face as well.
#include "MathLogic.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ngvr::block
{
    namespace m = ngvr::math;

    // The blade against the head: its yaw (degrees, + to the right of where the head faces, level), pitch (+ up), and its middle's place
    // from the eyes in cm: right, up and forward, on the head's heading with the world's up.
    struct Pose
    {
        float yaw = 0, pitch = 0;
        float right = 0, up = 0, forward = 0;
    };

    struct Params
    {
        float yawMin = -135, yawMax = -40, pitchMin = -20, pitchMax = 20;   // degrees; FO4VR's yaw (its -100 widened: a blade held close angles back), its ±15 pitch widened: its is the controller's
        float forwardMin = 0, forwardMax = 60;                             // cm in front of the eyes
        float below = 40, above = 25, side = 40;                           // cm below and above the eyes, and to either side
        float margin = 10;                                                 // degrees and cm wider to stay raised than to raise
        float hold = 0.1f;                                                 // seconds in the pose before it's a block
        float maxSpeed = 1.5f;                                             // m/s: faster isn't raising, it's a swing going through
        float cooldown = 2;                                                // seconds after a hit that does damage; 0 none
    };

    // The head's heading as a frame: forward level, the world's up (+z), right across. From the head's back axis (its z, the game's) or, if
    // the head looks almost straight up or down, its up axis.
    inline void HeadingFrame(const m::Vec3& a_headBack, const m::Vec3& a_headUp, m::Vec3& a_right, m::Vec3& a_forward)
    {
        m::Vec3 f{ -a_headBack.x, -a_headBack.y, 0 };
        if (m::Length(f) < 0.3f) {
            // Looking down, the head's up points forward; looking up, back.
            f = { a_headUp.x, a_headUp.y, 0 };
            if (-a_headBack.z > 0) f = m::Scale(f, -1);
        }
        a_forward = m::Normalized(f);
        a_right = { a_forward.y, -a_forward.x, 0 };   // forward x up
    }

    // The pose of a blade from hilt to tip (world units) against the eyes at a_eyes. a_mirror: the weapon's in the left hand, so the
    // yaw and the side are mirrored (a right hand's guard points its tip left, a left hand's right).
    inline Pose Measure(const m::Vec3& a_eyes, const m::Vec3& a_right, const m::Vec3& a_forward, const m::Vec3& a_hilt, const m::Vec3& a_tip,
        bool a_mirror, float a_unitsPerCm)
    {
        constexpr float kDeg = 180.0f / std::numbers::pi_v<float>;
        Pose p;
        const m::Vec3 d = m::Normalized(m::Sub(a_tip, a_hilt));
        const float r = m::Dot(d, a_right), f = m::Dot(d, a_forward);
        p.yaw = std::atan2(r, f) * kDeg;
        p.pitch = std::asin(std::clamp(d.z, -1.0f, 1.0f)) * kDeg;
        const m::Vec3 mid = m::Scale(m::Add(a_hilt, a_tip), 0.5f);
        const m::Vec3 off = m::Scale(m::Sub(mid, a_eyes), 1.0f / a_unitsPerCm);
        p.right = m::Dot(off, a_right);
        p.forward = m::Dot(off, a_forward);
        p.up = off.z;
        if (a_mirror) {
            p.yaw = -p.yaw;
            p.right = -p.right;
        }
        return p;
    }

    // In the pose, with the ranges a_widen wider each way (degrees for the angles, cm for the place).
    inline bool Inside(const Pose& a_p, const Params& a_k, float a_widen)
    {
        const float w = a_widen;
        return a_p.yaw >= a_k.yawMin - w && a_p.yaw <= a_k.yawMax + w && a_p.pitch >= a_k.pitchMin - w && a_p.pitch <= a_k.pitchMax + w &&
               a_p.forward >= a_k.forwardMin - w && a_p.forward <= a_k.forwardMax + w && a_p.up >= -a_k.below - w && a_p.up <= a_k.above + w &&
               std::fabs(a_p.right) <= a_k.side + w;
    }

    struct State
    {
        bool  raised = false;
        float heldFor = 0;         // seconds in the pose, slow enough, while not raised
        float coolUntil = -1e9f;   // no block before then
    };

    // One frame. a_valid: a melee weapon is out and its blade measured; a_speed its middle's speed in m/s. Returns whether it's a block.
    // Raised: stays so while the pose holds within the margin, whatever the speed. Not: the pose held a_k.hold seconds, each frame slower
    // than a_k.maxSpeed, and not cooling down.
    inline bool Step(State& a_s, bool a_valid, const Pose& a_p, float a_speed, float a_now, float a_dt, const Params& a_k)
    {
        if (!a_valid) {
            a_s.raised = false;
            a_s.heldFor = 0;
            return false;
        }
        if (a_s.raised) {
            if (!Inside(a_p, a_k, a_k.margin)) {
                a_s.raised = false;
                a_s.heldFor = 0;
            }
            return a_s.raised;
        }
        if (a_now < a_s.coolUntil || !Inside(a_p, a_k, 0) || a_speed > a_k.maxSpeed) {
            a_s.heldFor = 0;
            return false;
        }
        a_s.heldFor += a_dt;
        if (a_s.heldFor + 1e-4f >= a_k.hold) a_s.raised = true;   // six frames at 60 Hz sum to a hair under 0.1
        return a_s.raised;
    }

    // A hit that did damage while raised: the guard is broken, for a_k.cooldown seconds. True if it was raised.
    inline bool Broken(State& a_s, float a_now, const Params& a_k)
    {
        if (!a_s.raised) return false;
        a_s.raised = false;
        a_s.heldFor = 0;
        a_s.coolUntil = a_now + a_k.cooldown;
        return true;
    }
}
