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

    // The turn, in radians from -pi to pi, that leaves the wrist least past what it can do, held near none and near a_last, last frame's.
    inline float BestTurn(int a_side, const Vec3& a_shoulder, const Vec3& a_elbow, const Vec3& a_hand, const Mat3& a_handRot, float a_last, const Settings& a_s)
    {
        if (!(math::Length(math::Sub(a_hand, a_shoulder)) > 1e-3f)) return 0;
        float best = 0, bestCost = std::numeric_limits<float>::max();
        const auto consider = [&](float a_turn) {
            const float t = Wrapped(a_turn);
            const float deg = math::Deg(t), fromLast = math::Deg(Wrapped(t - a_last));
            const float c = Cost(WristAt(a_side, a_shoulder, TurnedElbow(a_shoulder, a_elbow, a_hand, t), a_hand, a_handRot), a_s) +
                            a_s.stayWeight * (deg * deg + fromLast * fromLast);
            if (c < bestCost) { bestCost = c; best = t; }
        };
        for (int i = -36; i < 36; ++i) consider(math::Rad(5.0f * static_cast<float>(i)));   // every 5 degrees round
        consider(a_last);
        const float coarse = best;
        for (int i = -10; i <= 10; ++i) consider(coarse + math::Rad(0.5f * static_cast<float>(i)));   // then every half degree near the best
        return best;
    }

    // The turn a_from moved a_fraction of the way to a_to, the short way round.
    inline float Toward(float a_from, float a_to, float a_fraction)
    {
        return Wrapped(a_from + Wrapped(a_to - a_from) * std::clamp(a_fraction, 0.0f, 1.0f));
    }
}
