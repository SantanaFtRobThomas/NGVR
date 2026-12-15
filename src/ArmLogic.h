#pragma once
// ArmLogic.h - [Hands] bFrikArms: where the shoulder and the elbow go for a hand, FRIK's way; and bHandDamping, FRIK's steadying of the
// hands. No game types, so it's tested.
//
// Ported from FRIK, Fallout 4 VR Body (https://github.com/rollingrock/Fallout-4-VR-Body), src/skeleton/Skeleton.cpp,
// Skeleton::solveArmToHandWorldTarget and its helpers smoothingMoveFraction, smoothMax and smoothMin, and Skeleton::dampenHand, at commit
// 0a2a61d (2026-10-29).
// Copyright (C) 2021 Jason Pharis and FRIK's contributors; FRIK credits the algorithm to prog's VRIK for Skyrim VR.
// FRIK is under the GNU General Public License version 3, and so is this file: GPL-3.0-only, not "or later" like the rest of NGVR.
//
// What's ported is the part that decides the joints: how far the shoulder reaches after the hand, and which way the elbow points, from
// the wrist's turn and where the hand is against the body (behind it, across the chest, raised). Laying the bones on those joints stays
// NGVR's (BoneTree.cpp's PoseArm). FRIK's matrices are row-axes (NiMatrix3's rows are the bone's axes); here a Mat3's columns are, so
// FRIK's `rot.Transpose() * v` of a bone axis is Column(rot, i). FRIK's helpers for vectors (rotateXY, an axis-angle rotation) are
// written fresh from what they do.
#include "MathLogic.h"
#include <algorithm>
#include <cmath>

namespace ngvr::arm
{
    using math::Mat3;
    using math::Vec3;

    struct Settings
    {
        float shoulderReach = 0.15f;
        float shoulderDownwardDamp = 0.4f;
        float minFlexionDegrees = 10;         // the elbow stays bent at least this much: a straight arm loses the elbow's way and spins
        float maxFlexionDegrees = 145;
        float twistWindowMinDegrees = 15;
        bool  smoothBlends = true;
        float twistRetention = 0.75f;
        float zoneScale = 1;
    };

    // per arm, owned by the caller and stepped once a frame
    struct Twist
    {
        float angle = 0;
        bool  started = false;
    };

    // retention is given per 90 Hz frame, so the result is the same at any frame rate
    inline float MoveFraction(float a_retentionAt90Hz, float a_dt)
    {
        const float retention = std::clamp(a_retentionAt90Hz, 0.0f, 0.999f);
        constexpr float kMostDt = 3.0f / 90.0f;
        return 1.0f - std::pow(retention, std::clamp(a_dt, 0.0f, kMostDt) * 90.0f);
    }

    // corners rounded over a band k, so a blend's rate doesn't step where its inputs cross
    inline float SmoothMax(float a, float b, float k)
    {
        const float h = std::max(k - std::fabs(a - b), 0.0f) / k;
        return std::max(a, b) + h * h * k * 0.25f;
    }
    inline float SmoothMin(float a, float b, float k) { return -SmoothMax(-a, -b, k); }

    // damped in tracking space, unlike FRIK's world-space dampenHand, so the player's own moving and turning needn't be taken out
    struct Damped
    {
        Vec3 at;
        Mat3 rot;
        bool seeded = false;   // false: the next pose is taken as it is, as when the hand comes back after being lost
    };
    inline void Damp(Damped& a_d, const Vec3& a_at, const Mat3& a_rot, float a_rotationRetention, float a_translationRetention, float a_dt)
    {
        if (!a_d.seeded) {
            a_d.at = a_at;
            a_d.rot = a_rot;
            a_d.seeded = true;
            return;
        }
        a_d.rot = math::MatOf(math::Slerp(math::QuatOf(a_d.rot), math::QuatOf(a_rot), MoveFraction(a_rotationRetention, a_dt)));
        a_d.at = math::Add(a_d.at, math::Scale(math::Sub(a_at, a_d.at), MoveFraction(a_translationRetention, a_dt)));
    }

    // counter-clockwise seen from above
    inline Vec3 RotateXY(const Vec3& a_v, float a_radians)
    {
        const float c = std::cos(a_radians), s = std::sin(a_radians);
        return { a_v.x * c - a_v.y * s, a_v.x * s + a_v.y * c, a_v.z };
    }

    // right-handed, about a unit-length a_axis
    inline Vec3 RotateAbout(const Vec3& a_v, const Vec3& a_axis, float a_radians)
    {
        const float c = std::cos(a_radians), s = std::sin(a_radians);
        return math::Add(math::Add(math::Scale(a_v, c), math::Scale(math::Cross(a_axis, a_v), s)), math::Scale(a_axis, math::Dot(a_axis, a_v) * (1 - c)));
    }

    inline Mat3 TurnBetween(const Vec3& a_from, const Vec3& a_to)
    {
        const Vec3 f = math::Normalized(a_from), t = math::Normalized(a_to);
        const Vec3 axis = math::Cross(f, t);
        const float s = math::Length(axis), c = math::Dot(f, t);
        if (s < 1e-6f) {
            if (c > 0) return math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
            const Vec3 side = math::Normalized(math::Cross(f, std::fabs(f.x) < 0.9f ? Vec3{ 1, 0, 0 } : Vec3{ 0, 1, 0 }));
            return math::FromColumns(RotateAbout({ 1, 0, 0 }, side, math::kPi), RotateAbout({ 0, 1, 0 }, side, math::kPi), RotateAbout({ 0, 0, 1 }, side, math::kPi));
        }
        const Vec3 u = math::Scale(axis, 1.0f / s);
        const float angle = std::atan2(s, c);
        return math::FromColumns(RotateAbout({ 1, 0, 0 }, u, angle), RotateAbout({ 0, 1, 0 }, u, angle), RotateAbout({ 0, 0, 1 }, u, angle));
    }

    inline Vec3 ShoulderReach(const Vec3& a_shoulder, const Vec3& a_hand, float a_armLength, const Settings& a_s)
    {
        const Vec3 toHand = math::Sub(a_hand, a_shoulder);
        const float distance = math::Length(toHand);
        const float range = a_armLength * 0.85f;
        if (range <= 0 || distance < 1e-4f) return {};
        const float amount = std::clamp(distance - a_armLength * 0.5f, 0.0f, range) / range;
        Vec3 offset = math::Scale(toHand, amount * a_armLength * a_s.shoulderReach / distance);
        if (offset.z < 0) offset.z *= a_s.shoulderDownwardDamp;
        return offset;
    }

    struct Elbow
    {
        Vec3 at{};
        bool ok = false;   // false: the hand is too far from the shoulder to trust, so solve it some other way
    };

    // hand axes are a_handRot's columns, x away from the wrist and y its side; the world's z is up
    inline Elbow FrikElbow(int a_side, const Vec3& a_shoulder, const Vec3& a_collar, const Mat3& a_handRot, const Vec3& a_hand, float a_upper, float a_fore,
        const Vec3& a_forward, float a_chestZ, float a_dt, Twist& a_twist, const Settings& a_s)
    {
        using math::Rad;
        Elbow out;
        const float negLeft = a_side == 0 ? -1.0f : 1.0f;
        float upper = a_upper, fore = a_fore;
        const Vec3 handToShoulder = math::Sub(a_shoulder, a_hand);
        const float hsLen = std::max(math::Length(handToShoulder), 0.1f);
        if (!(upper > 0 && fore > 0) || hsLen > (upper + fore) * 2.25f || hsLen > 200) return out;

        // the bones stretch so the hand is reached with the elbow still bent at least minFlexion
        const float minFlexion = Rad(a_s.minFlexionDegrees);
        if (minFlexion > 0) {
            const float reachAtMin = std::sqrt(upper * upper + fore * fore + 2 * upper * fore * std::cos(minFlexion));
            if (hsLen > reachAtMin) {
                const float stretch = hsLen / reachAtMin;
                upper *= stretch;
                fore *= stretch;
            }
        } else if (hsLen > upper + fore) {
            const float diff = hsLen - upper - fore;
            const float ratio = fore / (fore + upper);
            fore += ratio * diff + 0.1f;
            upper += (1 - ratio) * diff + 0.1f;
        }
        // near the shoulder the bend stops at the ceiling: the triangle is solved for that reach, shortening the upper arm
        float triangle = hsLen;
        const float maxFlexion = Rad(a_s.maxFlexionDegrees);
        if (maxFlexion > 0) triangle = std::max(hsLen, std::sqrt(std::max(upper * upper + fore * fore + 2 * upper * fore * std::cos(maxFlexion), 0.0f)));

        Vec3 forward{ a_forward.x, a_forward.y, 0 };
        if (math::Length(forward) < 1e-4f) forward = { 0, 1, 0 };
        forward = math::Normalized(forward);
        const Vec3 rightOfBody{ forward.y, -forward.x, 0 };
        const Vec3 sideways = math::Scale(rightOfBody, negLeft);

        const Vec3 handBack = math::Scale(math::Column(a_handRot, 0), -1);
        const Vec3 handSide = math::Scale(math::Column(a_handRot, 1), -1);
        float twist = std::asin(std::clamp(handBack.z, -0.999f, 0.999f));
        const float twist2 = -std::asin(std::clamp(handSide.z, -0.599f, 0.999f));
        const float blend = std::clamp((handBack.z + 0.866f) * 1.155f, 0.45f, 0.8f);
        twist = twist + blend * (twist2 - twist);
        if (a_twist.started) twist = a_twist.angle + (twist - a_twist.angle) * MoveFraction(a_s.twistRetention, a_dt);
        a_twist.angle = twist;
        a_twist.started = true;

        const float size = a_s.zoneScale;
        const float behindD = -(forward.x * a_collar.x + forward.y * a_collar.y) - 10.0f * size;
        const float handBehind = -(a_hand.x * forward.x + a_hand.y * forward.y + behindD);
        const float behindAmount = std::clamp(handBehind / (40.0f * size), 0.0f, 1.0f);
        const Vec3 planeDir = RotateXY(forward, negLeft * Rad(135));
        const float planeD = -(planeDir.x * a_collar.x + planeDir.y * a_collar.y) + 16.0f * size;
        const float crossAmount = std::clamp((a_hand.x * planeDir.x + a_hand.y * planeDir.y + planeD) / (20.0f * size), 0.0f, 1.0f);
        const float liftThreshold = 60.0f * size;
        const float liftLimit = std::clamp((a_chestZ + liftThreshold - a_hand.z) / liftThreshold, 0.0f, 1.0f);   // 1 low, 0 high
        const float upLimit = std::clamp((1 - liftLimit) * 1.4f, 0.0f, 1.0f);

        constexpr float kAmountBand = 0.1f;
        const float kAngleBand = Rad(9);
        const bool smooth = a_s.smoothBlends;
        const float adjustMin = smooth ? SmoothMax(behindAmount, SmoothMin(crossAmount, liftLimit, kAmountBand), kAmountBand)
                                       : std::max(behindAmount, std::min(crossAmount, liftLimit));
        const float twistMin = Rad(-85) + Rad(50) * adjustMin;
        const float crossPenalty = Rad(90) * crossAmount, liftPenalty = Rad(70) * upLimit;
        float twistMax = Rad(55) - (smooth ? SmoothMax(crossPenalty, liftPenalty, kAngleBand) : std::max(crossPenalty, liftPenalty));
        twistMax = std::max(twistMax, twistMin + Rad(a_s.twistWindowMinDegrees));
        const float twistLimit = twistMin + (twist + math::kPi / 2) / math::kPi * (twistMax - twistMin);

        // right-handed about the body's right, as FRIK's transposed getRotationAxisAngle; the other way, a palm held up bent the arm backwards
        const Vec3 bendDown = RotateAbout(forward, rightOfBody, twistLimit);
        const Vec3 xDir = math::Normalized(handToShoulder);
        const float sideD = -(sideways.x * a_collar.x + sideways.y * a_collar.y) - 8.0f * size;
        float across = -(a_hand.x * sideways.x + a_hand.y * sideways.y + sideD) / (16.0f * size);
        const float outward = math::Dot(handSide, math::Normalized(math::Add(sideways, math::Scale(forward, 0.5f))));
        const float armTwist = std::clamp(outward - std::max(0.0f, across + 0.25f), 0.0f, 1.0f);
        if (across < 0) across *= 0.2f;
        const float behindHead = std::clamp(handBehind / (15.0f * size), 0.0f, 1.0f) * std::clamp(upLimit * 1.2f, 0.0f, 1.0f);
        const float acrossTwist = across * Rad(90), behindHeadTwist = behindHead * Rad(120);
        const float twistForward = smooth ? SmoothMax(acrossTwist, behindHeadTwist, kAngleBand) : std::max(acrossTwist, behindHeadTwist);
        const Vec3 elbowDir = RotateXY(bendDown, -negLeft * (Rad(150) - armTwist * Rad(25) - twistForward));
        Vec3 yDir = math::Sub(elbowDir, math::Scale(xDir, math::Dot(elbowDir, xDir)));
        if (math::Length(yDir) < 1e-5f) return out;
        yDir = math::Normalized(yDir);

        float cosWrist = (fore * fore + triangle * triangle - upper * upper) / (2 * fore * triangle);
        if (!(std::fabs(cosWrist) <= 1)) {
            fore = upper = (a_upper + a_fore) / 2;
            cosWrist = std::clamp((fore * fore + triangle * triangle - upper * upper) / (2 * fore * triangle), -1.0f, 1.0f);
        }
        const float wrist = std::acos(cosWrist);
        out.at = math::Add(a_hand, math::Add(math::Scale(xDir, std::cos(wrist) * fore), math::Scale(yDir, std::sin(wrist) * fore)));
        out.ok = std::isfinite(out.at.x) && std::isfinite(out.at.y) && std::isfinite(out.at.z);
        return out;
    }

    // tracking space, metres: a controller aims along its -z, top along y, and NGVR's hand has its palm at -y
    inline bool HangingPose(const math::Vec3& a_headPos, const math::Mat3& a_headRot, int a_side, const math::Vec3& a_place, math::Vec3& a_pos, math::Mat3& a_rot)
    {
        const math::Vec3 back{ a_headRot.m[0][2], 0, a_headRot.m[2][2] };
        if (math::Length(back) < 1e-3f) return false;
        const math::Vec3 forward = math::Scale(math::Normalized(back), -1.0f);
        const math::Vec3 up{ 0, 1, 0 };
        const math::Vec3 right = math::Cross(forward, up);
        const float out = a_side == 0 ? -a_place.x : a_place.x;
        a_pos = math::Add(a_headPos, math::Add(math::Scale(right, out), math::Add(math::Scale(up, a_place.y), math::Scale(forward, a_place.z))));
        const math::Vec3 inward = a_side == 0 ? right : math::Scale(right, -1.0f);   // where the palm faces: -y
        const math::Vec3 y = math::Scale(inward, -1.0f);
        a_rot = math::FromColumns(math::Cross(y, up), y, up);   // z (back along the aim) up: aimed down
        return true;
    }

    inline void BlendPose(const math::Vec3& a_fromPos, const math::Mat3& a_fromRot, const math::Vec3& a_toPos, const math::Mat3& a_toRot, float a_t,
        math::Vec3& a_pos, math::Mat3& a_rot)
    {
        const float t = std::clamp(a_t, 0.0f, 1.0f);
        a_pos = math::Add(math::Scale(a_fromPos, 1 - t), math::Scale(a_toPos, t));
        math::Vec3 y = math::Normalized(math::Add(math::Scale(math::Column(a_fromRot, 1), 1 - t), math::Scale(math::Column(a_toRot, 1), t)));
        const math::Vec3 z0 = math::Add(math::Scale(math::Column(a_fromRot, 2), 1 - t), math::Scale(math::Column(a_toRot, 2), t));
        math::Vec3 x = math::Normalized(math::Cross(y, z0));
        if (math::Length(x) < 0.5f) { a_rot = t < 0.5f ? a_fromRot : a_toRot; return; }   // turned right round: no way between to take
        const math::Vec3 z = math::Cross(x, y);
        a_rot = math::FromColumns(x, y, z);
    }
}
