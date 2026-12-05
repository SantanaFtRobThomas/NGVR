#pragma once
// WristLogic.h - [Hands] bWristAwareElbow: the elbow turned about the line from the shoulder to the hand until the wrist it leaves is one
// a wrist can make. Whatever solves the elbow, FRIK's way or NGVR's, picks its direction from the body and where the hand is; nothing
// there looks at the bend and roll that leaves between the forearm and the hand. A hand held up in front of the chest, the gun pointing
// up, came out bent 102 degrees from its forearm and rolled 161 (run wb6). Turning the elbow round that line keeps both bones' lengths and
// the hand where it is, and changes only the forearm's line and its roll. No game types; tested in tests/WristTests.cpp.
#include "HandLogic.h"
#include "MathLogic.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace ngvr::arm::wrist
{
    using math::Mat3;
    using math::Vec3;

    struct Settings
    {
        float bendFreeDegrees = 35;   // the hand's bend from the forearm's line that costs nothing
        float rollFreeDegrees = 70;   // its roll about that line that costs nothing; the forearm takes most of a roll
        float rollWeight = 0.5f;      // a degree of roll past that against a degree of bend past its own
        float stayWeight = 0.02f;     // per degree squared of turn from the solved elbow, and from last frame's turn
        float retention = 0.8f;       // how much of last frame's turn is kept each frame at 90 Hz, against a jump
        // [Hands] fElbowInMostDegrees, fElbowOutMostDegrees, fElbowPastWeight: for a hand ahead of the body, the way the elbow may point
        // round the line from the shoulder to the hand, from hanging straight under it: this far in towards the body, this far out and
        // on up (90 straight out to the side, 120 a third of the way up from there). Past either costs this per degree squared, against
        // the wrist's own. Without it the turn put an elbow pointing in at the chest, or up, wherever that eased the wrist (run elf2).
        float elbowInMostDegrees = 30, elbowOutMostDegrees = 120;
        float elbowPastWeight = 3;
    };

    // a_v turned about the unit a_axis by a_radians.
    inline Vec3 Turned(const Vec3& a_v, const Vec3& a_axis, float a_radians)
    {
        const float c = std::cos(a_radians), s = std::sin(a_radians);
        return math::Add(math::Add(math::Scale(a_v, c), math::Scale(math::Cross(a_axis, a_v), s)), math::Scale(a_axis, math::Dot(a_axis, a_v) * (1 - c)));
    }

    // An angle in radians brought into -pi to pi.
    inline float Wrapped(float a_radians)
    {
        return std::remainder(a_radians, 2 * math::kPi);
    }

    struct Wrist
    {
        float bend = 0;   // degrees between the forearm's line and the hand's length
        float roll = 0;   // degrees the hand is rolled from the forearm's rest, either way
    };

    // The hand against the forearm for an elbow at a_elbow, as BoneTree's PoseArm lays the bones: the forearm from the elbow to the hand,
    // hinged across the upper arm and the forearm, the hand at rest a quarter turn round from it (right +, left -). a_handRot's columns are
    // the hand's axes, x along it from the wrist.
    inline Wrist WristAt(int a_side, const Vec3& a_shoulder, const Vec3& a_elbow, const Vec3& a_hand, const Mat3& a_handRot)
    {
        Wrist w;
        const Vec3 ux = math::Normalized(math::Sub(a_elbow, a_shoulder)), fx = math::Normalized(math::Sub(a_hand, a_elbow));
        w.bend = math::Deg(std::acos(std::clamp(math::Dot(fx, math::Column(a_handRot, 0)), -1.0f, 1.0f)));
        Vec3 inner = math::Sub(fx, math::Scale(ux, math::Dot(fx, ux)));
        if (math::Length(inner) < 1e-3f) return w;   // a straight arm has no hinge to roll from
        inner = math::Normalized(inner);
        const Vec3 hinge = math::Cross(ux, inner);
        const Mat3 fore = math::FromColumns(fx, math::Cross(hinge, fx), hinge);
        const Mat3 neutral = hands::RollX(fore, (a_side == 1 ? 1.0f : -1.0f) * math::Rad(90));
        w.roll = math::Deg(hands::RollBetween(neutral, a_handRot, 1));
        return w;
    }

    inline float Cost(const Wrist& a_w, const Settings& a_s)
    {
        const float bend = std::max(0.0f, a_w.bend - a_s.bendFreeDegrees), roll = std::max(0.0f, std::fabs(a_w.roll) - a_s.rollFreeDegrees);
        return bend * bend + a_s.rollWeight * roll * roll;
    }

    // The elbow a_elbow turned by a_radians about the line from the shoulder to the hand.
    inline Vec3 TurnedElbow(const Vec3& a_shoulder, const Vec3& a_elbow, const Vec3& a_hand, float a_radians)
    {
        const Vec3 line = math::Sub(a_hand, a_shoulder);
        const float length = math::Length(line);
        if (!(length > 1e-3f)) return a_elbow;
        return math::Add(a_shoulder, Turned(math::Sub(a_elbow, a_shoulder), math::Scale(line, 1.0f / length), a_radians));
    }

    // Where an elbow points round the line from the shoulder to the hand, in degrees from hanging straight under it: + out to the side
    // (a_right is the body's right, a_side 0 left, 1 right), 180 straight up, - in towards the body. And how much that counts, 0 to 1, in
    // a_weight: all of it for a hand ahead of the body (a_forward), none for one beside or behind it, nor for a line near upright, which
    // has no under. False with no body given.
    inline bool ElbowWay(int a_side, const Vec3& a_shoulder, const Vec3& a_elbow, const Vec3& a_hand, const Vec3& a_forward, const Vec3& a_right,
        float& a_degrees, float& a_weight)
    {
        const Vec3 toHand = math::Sub(a_hand, a_shoulder);
        const float length = math::Length(toHand);
        if (!(length > 1e-3f) || !(math::Length(a_forward) > 1e-3f) || !(math::Length(a_right) > 1e-3f)) return false;
        const Vec3 line = math::Scale(toHand, 1.0f / length);
        const Vec3 down = math::Sub(Vec3{ 0, 0, -1 }, math::Scale(line, -line.z));
        const float downLength = math::Length(down);
        const Vec3 toElbow = math::Sub(a_elbow, a_shoulder);
        const Vec3 off = math::Sub(toElbow, math::Scale(line, math::Dot(toElbow, line)));
        if (downLength < 1e-3f || math::Length(off) < 1e-4f) return false;
        const Vec3 under = math::Scale(down, 1.0f / downLength);
        Vec3 out = math::Cross(line, under);
        if (math::Dot(out, math::Scale(math::Normalized(a_right), a_side == 1 ? 1.0f : -1.0f)) < 0) out = math::Scale(out, -1);
        a_degrees = math::Deg(std::atan2(math::Dot(off, out), math::Dot(off, under)));
        a_weight = std::clamp(math::Dot(line, math::Normalized(a_forward)) / 0.5f, 0.0f, 1.0f) * std::clamp((downLength - 0.3f) / 0.4f, 0.0f, 1.0f);
        return true;
    }

    // ElbowWay's degrees past fElbowInMostDegrees or fElbowOutMostDegrees, the shorter way round to the nearer, times its weight, squared
    // and weighed (fElbowPastWeight). 0 within them.
    inline float ElbowCost(int a_side, const Vec3& a_shoulder, const Vec3& a_elbow, const Vec3& a_hand, const Vec3& a_forward, const Vec3& a_right, const Settings& a_s)
    {
        float degrees = 0, weight = 0;
        if (a_s.elbowPastWeight <= 0 || !ElbowWay(a_side, a_shoulder, a_elbow, a_hand, a_forward, a_right, degrees, weight)) return 0;
        if (degrees >= -a_s.elbowInMostDegrees && degrees <= a_s.elbowOutMostDegrees) return 0;
        const auto around = [](float a_from, float a_to) { return std::fabs(std::remainder(a_to - a_from, 360.0f)); };
        const float past = std::min(around(degrees, a_s.elbowOutMostDegrees), around(degrees, -a_s.elbowInMostDegrees)) * weight;
        return a_s.elbowPastWeight * past * past;
    }

    // The turn, in radians from -pi to pi, that leaves the wrist least past what it can do, held near none and near a_last, last frame's.
    // a_forward and a_right, the body's, keep the elbow within fElbowInMostDegrees and fElbowOutMostDegrees (ElbowCost); none given, no such limit.
    inline float BestTurn(int a_side, const Vec3& a_shoulder, const Vec3& a_elbow, const Vec3& a_hand, const Mat3& a_handRot, float a_last, const Settings& a_s,
        const Vec3& a_forward = {}, const Vec3& a_right = {})
    {
        if (!(math::Length(math::Sub(a_hand, a_shoulder)) > 1e-3f)) return 0;
        float best = 0, bestCost = std::numeric_limits<float>::max();
        const auto consider = [&](float a_turn) {
            const float t = Wrapped(a_turn);
            const float deg = math::Deg(t), fromLast = math::Deg(Wrapped(t - a_last));
            const Vec3 turned = TurnedElbow(a_shoulder, a_elbow, a_hand, t);
            const float c = Cost(WristAt(a_side, a_shoulder, turned, a_hand, a_handRot), a_s) + ElbowCost(a_side, a_shoulder, turned, a_hand, a_forward, a_right, a_s) +
                            a_s.stayWeight * (deg * deg + fromLast * fromLast);
            if (c < bestCost) { bestCost = c; best = t; }
        };
        for (int i = -36; i < 36; ++i) consider(math::Rad(5.0f * static_cast<float>(i)));   // every 5 degrees round
        consider(a_last);
        const float coarse = best;
        for (int i = -10; i <= 10; ++i) consider(coarse + math::Rad(0.5f * static_cast<float>(i)));   // then every half degree near the best
        return best;
    }

    // [Hands] fTwoHandWristBackMostDegrees, fTwoHandWristInMostDegrees, fTwoHandWristSideMostDegrees: how far a hand may bend from its
    // forearm's line each way, in the hand's own axes. Its length is its x, and its palm faces its -y on both hands: the fingers close
    // that way (HandPoseData.h's closed index finger, as grab::PalmNormal reads it). Back is towards the back of the hand, in towards the
    // palm, and the sides along its z. 180 = no limit that way.
    struct Limit
    {
        float backDegrees = 180, inDegrees = 180, sideDegrees = 180;
    };

    // How a hand's bent from its forearm, in degrees: back + (towards the back of the hand) or - (in, towards the palm), and to its +z
    // side or its -z. a_local is the forearm's way, from the elbow to the wrist, in the hand's axes: a hand bent back has it towards -y.
    struct Bent
    {
        float back = 0, side = 0;
    };
    inline Bent BentOf(const Vec3& a_local)
    {
        return { math::Deg(std::atan2(-a_local.y, a_local.x)), math::Deg(std::atan2(-a_local.z, a_local.x)) };
    }

    // The turn, in the hand's axes, that brings a hand bent past a_limit back to it the least way: the forearm's way in the hand's axes,
    // a_local, onto the nearest way within the limit, into a_turn. False, and a_turn untouched, if it is within it. A hand's new axes are
    // its old times a_turn's transpose.
    inline bool LimitTurn(const Vec3& a_local, const Limit& a_limit, Mat3& a_turn, Bent* a_was = nullptr)
    {
        const Vec3 f = math::Normalized(a_local);
        const Bent b = BentOf(f);
        if (a_was) *a_was = b;
        const float back = std::clamp(b.back, -a_limit.inDegrees, a_limit.backDegrees);
        const float side = std::clamp(b.side, -a_limit.sideDegrees, a_limit.sideDegrees);
        if (back == b.back && side == b.side) return false;
        const float tb = std::tan(math::Rad(std::clamp(back, -89.0f, 89.0f))), ts = std::tan(math::Rad(std::clamp(side, -89.0f, 89.0f)));
        a_turn = math::TurnFromTo(f, math::Vec3{ 1, -tb, -ts });
        return true;
    }

    // The turn a_from moved a_fraction of the way to a_to, the short way round.
    inline float Toward(float a_from, float a_to, float a_fraction)
    {
        return Wrapped(a_from + Wrapped(a_to - a_from) * std::clamp(a_fraction, 0.0f, 1.0f));
    }
}
