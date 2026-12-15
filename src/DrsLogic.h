#pragma once
// DrsLogic.h - what NGVR takes from Dynamic Ragdoll System as code: plain formulas with no game or Havok types, so they're tested.
//
// Ported from DynamicRagdollSystem-F4 (https://github.com/80x08/DynamicRagdollSystem-F4), physics hit reactions for Fallout 4's
// NPCs, at commit 820f5ce (2026-11-09). Copyright (C) 80x08 and its contributors.
// DynamicRagdollSystem is under the GNU General Public License version 3, and so is this file: GPL-3.0-only, not "or later" like the
// rest of NGVR. Keep NGVR's own code out of it.
//
// What's here, and where it is in DynamicRagdollSystem (src/Reaction.cpp, constants in src/Common.h):
//   GainForStep: InjectRigidBodyControls, makeControl's conversion of the gains, and kReferenceRate.
//   Stiffness, Weight: Hook_DriveToPose, the stiffness from the hit's softness back to 1, and the weight fading out at the end.
//   PushScale: HitPushScale, the push from the hit's damage.
//   PushSpeed: PushSpeed, the struck body's push and its neighbours', and kPushRings.
//   JointsBetween: JointsFromHit.
//   KeepOffFloor: ApplyHitPush, no downward push on a body near the floor, and kFloorBodyHeight.
//   Control, Soften: RigidBodyControl's defaults (src/Common.h) and InjectRigidBodyControls's makeControl.
//   kFootHeight, kFloorHeight: kFootBodyHeight and kFloorBodyHeight (src/Common.h).
//   JointGap, kJointGapFit, kJointGapWrong: FitJointsToSkeleton (src/Physics.cpp), how far apart a joint's two pivots are, the body
//   order tried both ways, and its 8 % and 50 % lines. Its fit, one pivot moved onto the other, isn't taken (SoftBody.cpp says why).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace ngvr::drs
{
    // in Havok units above the ragdoll's lowest body, as DRS's kFootBodyHeight and kFloorBodyHeight
    inline constexpr float kFootHeight = 0.1f;
    inline constexpr float kFloorHeight = 0.36f;

    // the engine corrects a fraction of the error each update, and DRS's gains are tuned at a_referenceRate updates a second
    inline float GainForStep(float a_gain, float a_dt, float a_referenceRate = 30.0f)
    {
        const float steps = std::clamp(a_dt * a_referenceRate, 0.05f, 4.0f);
        return 1.0f - std::pow(1.0f - std::clamp(a_gain, 0.0f, 0.99f), steps);
    }

    inline float Stiffness(float a_sinceHit, float a_softness, float a_recoverSeconds)
    {
        const float r = a_recoverSeconds > 0 ? std::clamp(a_sinceHit / a_recoverSeconds, 0.0f, 1.0f) : 1.0f;
        const float smooth = r * r * (3.0f - 2.0f * r);
        return a_softness + (1.0f - a_softness) * smooth;
    }

    inline float Weight(float a_untilEnd, float a_blendOut)
    {
        if (a_blendOut <= 0) return a_untilEnd > 0 ? 1.0f : 0.0f;
        return std::clamp(a_untilEnd / a_blendOut, 0.0f, 1.0f);
    }

    inline float PushScale(float a_damage, float a_reference, float a_least, float a_most)
    {
        return a_reference > 0 ? std::clamp(a_damage / a_reference, a_least, a_most) : 1.0f;
    }

    inline float PushSpeed(int a_joints, float a_hitPush, float a_bodyPush, int a_rings = 3)
    {
        if (a_joints == 0) return a_hitPush;
        if (a_joints > 0 && a_joints <= a_rings) return a_bodyPush * std::ldexp(1.0f, 1 - a_joints);
        return 0.0f;
    }

    inline int JointsBetween(const std::vector<std::pair<std::uint32_t, std::uint32_t>>& a_bodyParent, std::uint32_t a_hit, std::uint32_t a_id, int a_rings = 3)
    {
        std::vector<std::uint32_t> ring{ a_hit }, seen{ a_hit };
        const auto has = [](const std::vector<std::uint32_t>& a_list, std::uint32_t a_v) { return std::find(a_list.begin(), a_list.end(), a_v) != a_list.end(); };
        for (int joints = 0; joints <= a_rings && !ring.empty(); ++joints) {
            if (has(ring, a_id)) return joints;
            std::vector<std::uint32_t> next;
            for (const auto& [id, parent] : a_bodyParent) {
                if (has(ring, parent) && !has(seen, id)) { next.push_back(id); seen.push_back(id); }
                if (has(ring, id) && !has(seen, parent)) { next.push_back(parent); seen.push_back(parent); }
            }
            ring.swap(next);
        }
        return -1;
    }

    // one entry of the engine ragdoll controller's rigid-body controls, 0x40 bytes; defaults from DRS
    struct Control
    {
        float hierarchyGain = 0.17f;
        float velocityDamping = 0.0f;
        float accelerationGain = 1.0f;
        float velocityGain = 0.6f;
        float positionGain = 0.1f;
        float positionMaxLinearVelocity = 1.4f;
        float positionMaxAngularVelocity = 1.8f;
        float snapGain = 0.25f;
        float snapMaxLinearVelocity = 0.3f;
        float snapMaxAngularVelocity = 0.3f;
        float snapMaxLinearDistance = 0.03f;
        float snapMaxAngularDistance = 0.1f;
        float durationToBlend = 0.5f;
        float pad[3]{};
    };
    static_assert(sizeof(Control) == 0x40);

    // held-back velocity damping brings the body's speed to the animation's, which stops it swinging back past its pose
    inline Control Soften(float a_stiffness, float a_dt, float a_catchUp, float a_keepDamping = 0)
    {
        Control c;
        c.hierarchyGain *= a_stiffness;
        c.accelerationGain *= a_stiffness;
        c.velocityGain *= a_stiffness + (1.0f - a_stiffness) * std::clamp(a_keepDamping, 0.0f, 1.0f);
        c.positionGain *= a_stiffness;
        c.snapGain *= a_stiffness;
        for (float* gain : { &c.hierarchyGain, &c.velocityGain, &c.positionGain, &c.snapGain }) *gain = GainForStep(*gain, a_dt);
        c.positionMaxLinearVelocity = a_catchUp;
        return c;
    }

    // a body near the floor pushed down goes through the ground, so only the horizontal and upward push is kept
    inline float KeepOffFloor(float a_pushZ, float a_aboveLowest, float a_floorHeight)
    {
        return a_aboveLowest < a_floorHeight ? std::max(a_pushZ, 0.0f) : a_pushZ;
    }

    // an adult's pivots meet within the keyframes' lag, a child-sized skeleton's were about 12 % apart
    inline constexpr float kJointGapFit = 0.08f;
    inline constexpr float kJointGapWrong = 0.5f;

    using Vec = std::array<float, 3>;
    struct Frame
    {
        std::array<Vec, 3> axis{ Vec{ 1, 0, 0 }, Vec{ 0, 1, 0 }, Vec{ 0, 0, 1 } };
        Vec                at{};
    };

    inline Vec ToWorld(const Frame& a_body, const Vec& a_local)
    {
        Vec out = a_body.at;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) out[j] += a_body.axis[i][j] * a_local[i];
        return out;
    }

    inline float Length(const Vec& a_v) { return std::sqrt(a_v[0] * a_v[0] + a_v[1] * a_v[1] + a_v[2] * a_v[2]); }

    struct JointGapOf
    {
        float gap = 0;
        bool  swapped = false;
        bool  apart = false;
    };

    inline JointGapOf JointGap(const Frame& a_first, const Frame& a_second, const Vec& a_a, const Vec& a_b, float a_least = kJointGapFit)
    {
        JointGapOf out;
        const float span = std::max(Length(a_a), Length(a_b));
        const auto apart = [](const Vec& a_x, const Vec& a_y) { return Length(Vec{ a_x[0] - a_y[0], a_x[1] - a_y[1], a_x[2] - a_y[2] }); };
        float gap = apart(ToWorld(a_first, a_a), ToWorld(a_second, a_b));
        if (const float other = apart(ToWorld(a_second, a_a), ToWorld(a_first, a_b)); other < gap) {
            out.swapped = true;
            gap = other;
        }
        if (span < 1.0e-3f) return out;
        out.gap = gap / span;
        out.apart = out.gap >= a_least;
        return out;
    }
}
