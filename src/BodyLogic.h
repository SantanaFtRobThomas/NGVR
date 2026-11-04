#pragma once
#include <vector>
#include <string_view>
#include <string>
#include <cctype>
// BodyLogic.h - where the body stands, given where the head is. Heading is clockwise from north in radians, as the player's, and a body with a
// heading has the rotation RotZ(-heading), its y along that heading.
#include "HandLogic.h"
#include <algorithm>

namespace ngvr::body
{
    using hands::Xform;
    using math::Vec3;

    // The body's heading after a_dt: it stays until the head is more than a_deadzone off it, then follows no faster than a_rate per second.
    // A rate of 0 keeps up at once.
    inline float StepHeading(float a_body, float a_head, float a_deadzone, float a_rate, float a_dt)
    {
        const float off = math::WrapPi(a_head - a_body);
        const float excess = off > a_deadzone ? off - a_deadzone : off < -a_deadzone ? off + a_deadzone : 0.0f;
        if (a_rate <= 0) return math::WrapPi(a_body + excess);
        const float most = a_rate * a_dt;
        return math::WrapPi(a_body + std::clamp(excess, -most, most));
    }

    inline Vec3 ForwardOf(float a_heading) { return { std::sin(a_heading), std::cos(a_heading), 0 }; }

    // The model's root: on the floor below the head, set back so the eyes are ahead of the neck.
    inline Xform RootUnderHead(const Vec3& a_head, float a_floorZ, float a_heading, float a_back, float a_up, float a_scale)
    {
        Xform x;
        x.r = math::RotZ(-a_heading);
        const Vec3 forward = ForwardOf(a_heading);
        x.t = { a_head.x - forward.x * a_back, a_head.y - forward.y * a_back, a_floorZ + a_up };
        x.s = a_scale;
        return x;
    }

    // The model's size to have its eyes at the head's height, within limits. Below the lower one the body has to crouch for the rest.
    inline float ScaleToHead(float a_headHeight, float a_modelEyes, float a_least, float a_most)
    {
        if (a_modelEyes <= 0 || a_headHeight <= 0) return 1;
        return std::clamp(a_headHeight / a_modelEyes, a_least, a_most);
    }

    // How far the hips drop for a head below the model's eyes, within what the legs can do.
    inline float CrouchOf(float a_headHeight, float a_eyes, float a_most)
    {
        return std::clamp(a_eyes - a_headHeight, 0.0f, std::max(a_most, 0.0f));
    }

    // a_rot turned the least that takes a_from along a_to. Any bone, whichever of its axes runs along it.
    inline math::Mat3 TurnedBy(const math::Mat3& a_rot, const Vec3& a_from, const Vec3& a_to)
    {
        const Vec3 from = math::Normalized(a_from), to = math::Normalized(a_to);
        const Vec3 axis = math::Cross(from, to);
        const float c = math::Dot(from, to), sn = math::Length(axis);
        if (sn < 1e-5f) return a_rot;   // along it already, or exactly opposite, which a knee never asks for
        const Vec3 u = math::Scale(axis, 1.0f / sn);
        const auto turn = [&](const Vec3& v) { return math::Add(math::Add(math::Scale(v, c), math::Scale(math::Cross(u, v), sn)), math::Scale(u, math::Dot(u, v) * (1 - c))); };
        return math::FromColumns(turn(math::Column(a_rot, 0)), turn(math::Column(a_rot, 1)), turn(math::Column(a_rot, 2)));
    }

    // How high a model's eyes are, on its root. The camera bone says, unless it's off on a camera move of the game's own (it was a metre
    // and a half away after leaving power armor), when the head's the better guess.
    inline float EyesOf(const Vec3& a_camera, const Vec3& a_head, float a_mostApart)
    {
        const float x = a_camera.x - a_head.x, y = a_camera.y - a_head.y;
        return x * x + y * y <= a_mostApart * a_mostApart ? a_camera.z : a_head.z;
    }

    // Does a_name have one of a_words in it, whatever the case?
    inline bool NameHasAny(std::string_view a_name, const std::vector<std::string>& a_words)
    {
        const auto same = [](char a, char b) { return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)); };
        for (const auto& word : a_words) {
            if (!word.empty() && std::search(a_name.begin(), a_name.end(), word.begin(), word.end(), same) != a_name.end()) return true;
        }
        return false;
    }

    // The feet, since the game's third-person animation doesn't run in first person. The idea follows FRIK's Skeleton::walk (Fallout 4 VR Body, GPL-3.0):
    // a foot stays planted in the world until the place it would stand has moved away from it, then steps there along an arc. One at a time, unless one
    // has been left far behind. Written fresh.
    struct FootState { Vec3 at, from; float t = 1; };
    struct Walk { FootState foot[2]; int next = 0; bool started = false; };
    struct WalkSettings
    {
        float threshold = 12;   // a foot steps when it's this far from where it would stand
        float stride = 45;      // a step takes the time to cover this at the body's speed
        float leastSeconds = 0.18f, mostSeconds = 0.4f;
        float height = 7;       // how high it lifts
        float snap = 200;       // further than this and it's a teleport: the foot is simply there
    };

    inline float StepSeconds(float a_speed, const WalkSettings& a_s)
    {
        return std::clamp(a_s.stride / std::max(a_speed, 1.0f), a_s.leastSeconds, a_s.mostSeconds);
    }

    // Moves the feet on by a_dt. a_rest is where each foot would stand now, for a body going at a_velocity. Afterwards a_walk.foot[i].at is where it is.
    inline void StepFeet(Walk& a_walk, const Vec3 a_rest[2], const Vec3& a_velocity, float a_dt, const WalkSettings& a_s)
    {
        const float seconds = StepSeconds(math::Length(a_velocity), a_s);
        // Where a step lands, ahead of the body by half a step's travel.
        Vec3 target[2];
        for (int i = 0; i < 2; ++i) target[i] = math::Add(a_rest[i], math::Scale(a_velocity, seconds * 0.5f));
        if (!a_walk.started) {
            a_walk.started = true;
            for (int i = 0; i < 2; ++i) { a_walk.foot[i].at = target[i]; a_walk.foot[i].from = target[i]; a_walk.foot[i].t = 1; }
            return;
        }
        for (int i = 0; i < 2; ++i) {
            auto& f = a_walk.foot[i];
            if (math::Length(math::Sub(target[i], f.at)) > a_s.snap) { f.at = target[i]; f.from = target[i]; f.t = 1; continue; }
            if (f.t >= 1) continue;
            f.t = std::min(f.t + a_dt / seconds, 1.0f);
            const float eased = f.t * f.t * (3 - 2 * f.t);
            f.at = math::Add(f.from, math::Scale(math::Sub(target[i], f.from), eased));
            f.at.z += a_s.height * std::sin(3.14159265f * f.t);
        }
        const auto stepping = [&](int i) { return a_walk.foot[i].t < 1; };
        const auto away = [&](int i) { return math::Length(math::Sub(target[i], a_walk.foot[i].at)); };
        const auto start = [&](int i) { auto& f = a_walk.foot[i]; f.from = f.at; f.t = 0; a_walk.next = 1 - i; };
        const int first = a_walk.next, second = 1 - first;
        if (!stepping(0) && !stepping(1)) {
            if (away(first) > a_s.threshold) start(first);
            else if (away(second) > a_s.threshold) start(second);
        } else {
            for (int i = 0; i < 2; ++i) if (!stepping(i) && away(i) > a_s.threshold * 4) start(i);
        }
    }

    // How far the ground under a foot is above where the body stands. Further off than a_most, or nothing there, and it's a ledge or a gap: the
    // foot stays level with the body.
    inline float GroundAbove(bool a_hit, float a_ground, float a_stand, float a_most)
    {
        const float above = a_ground - a_stand;
        return a_hit && std::fabs(above) <= a_most ? above : 0.0f;
    }

    // How far the hips go down so the lower foot still reaches the ground: the game holds the body up on its capsule on a slope or a stair.
    inline float HipDrop(float a_lowerFootBelow, float a_most)
    {
        return std::clamp(a_lowerFootBelow, 0.0f, a_most);
    }

    // A foot wanted further than the leg reaches comes back along the line to the hip, so the leg stays whole.
    inline Vec3 WithinReach(const Vec3& a_hip, const Vec3& a_foot, float a_reach)
    {
        const Vec3 to = math::Sub(a_foot, a_hip);
        const float distance = math::Length(to);
        if (distance <= a_reach || distance < 1e-4f) return a_foot;
        return math::Add(a_hip, math::Scale(to, a_reach / distance));
    }

    // a_at moved the least, along the floor, to be within a_radius of a_wanted. Lean past that and you take the body with you.
    inline Vec3 FollowWithin(const Vec3& a_at, const Vec3& a_wanted, float a_radius)
    {
        Vec3 to = math::Sub(a_at, a_wanted);
        to.z = 0;
        const float distance = math::Length(to);
        Vec3 out = a_wanted;
        if (distance > a_radius && distance > 1e-4f) { out.x += to.x * a_radius / distance; out.y += to.y * a_radius / distance; }
        else if (distance <= a_radius) { out.x = a_at.x; out.y = a_at.y; }
        return out;
    }

    // The rotation that takes a_from towards a_to by at most a_most radians.
    inline math::Mat3 LeanFrom(const Vec3& a_from, const Vec3& a_to, float a_most)
    {
        const Vec3 from = math::Normalized(a_from), to = math::Normalized(a_to);
        const float angle = std::acos(std::clamp(math::Dot(from, to), -1.0f, 1.0f));
        if (angle < 1e-4f) return math::Mat3{};
        const float use = std::min(angle, a_most) / angle;
        const Vec3 partway = math::Normalized(math::Add(math::Scale(from, 1 - use), math::Scale(to, use)));
        return TurnedBy(math::Mat3{}, from, partway);
    }

    // Half of that same rotation's way, by direction: a turn split over two bones.
    inline math::Mat3 HalfWay(const Vec3& a_from, const Vec3& a_to)
    {
        const Vec3 from = math::Normalized(a_from), to = math::Normalized(a_to);
        const Vec3 mid = math::Add(from, to);
        if (math::Length(mid) < 1e-4f) return math::Mat3{};
        return TurnedBy(math::Mat3{}, from, mid);
    }

    // Turns the body round to face you, this far ahead of the head: the world as seen in a mirror, without a mirror's flip. Test aid and a look at yourself.
    inline Xform SelfieOf(const Vec3& a_head, float a_heading, float a_ahead)
    {
        Xform x;
        x.r = math::RotZ(3.14159265f);
        const Vec3 forward = ForwardOf(a_heading);
        const Vec3 to{ a_head.x + forward.x * a_ahead, a_head.y + forward.y * a_ahead, a_head.z };
        x.t = math::Sub(to, math::Mul(x.r, a_head));
        return x;
    }
}
