#pragma once
#include "HandLogic.h"
#include "HandPoseData.h"
#include "PhysicsLogic.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <vector>

namespace ngvr::grab
{
    using hands::Xform;

    // the hand's own scale isn't part of it: a body has none
    inline Xform HeldIn(Xform a_hand, const Xform& a_thing)
    {
        a_hand.s = 1;
        Xform held = hands::Compose(hands::Inverse(a_hand), a_thing);
        held.s = 1;
        return held;
    }

    inline Xform HeldAt(Xform a_hand, const Xform& a_held)
    {
        a_hand.s = 1;
        return hands::Compose(a_hand, a_held);
    }

    // driven by the centre of mass because Havok spins a body about it; an origin at one end would swing
    inline physics::Velocities Servo(const math::Vec3& a_centre, const Xform& a_now, const Xform& a_wanted, float a_dt, float a_most)
    {
        const math::Vec3 inside = math::Mul(math::Transpose(a_now.r), math::Sub(a_centre, a_now.t));
        const math::Vec3 centreWanted = math::Add(a_wanted.t, math::Mul(a_wanted.r, inside));
        return physics::DriveTo(a_centre, a_now.r, centreWanted, a_wanted.r, a_dt, a_most);
    }

    inline float HeavyShare(float a_kg, float a_lightKg, float a_least)
    {
        if (a_lightKg <= 0 || a_kg <= a_lightKg) return 1;
        return std::clamp(a_lightKg / a_kg, std::clamp(a_least, 0.0f, 1.0f), 1.0f);
    }

    inline constexpr float kThrowStrength = 5;
    inline float ThrownDamage(float a_weight, float a_strength, float a_perWeight)
    {
        return std::max(a_weight, 0.0f) * std::max(a_perWeight, 0.0f) * std::max(a_strength, 1.0f) / kThrowStrength;
    }
    inline float ThrowCost(float a_weight, float a_strength, float a_pointsPerWeight)
    {
        return std::max(a_weight, 0.0f) * std::max(a_pointsPerWeight, 0.0f) * kThrowStrength / std::max(a_strength, 1.0f);
    }
    inline float CostPaid(float a_cost, float a_have) { return a_cost > 0 ? std::clamp(a_have / a_cost, 0.0f, 1.0f) : 1.0f; }

    inline float Gap(const math::Vec3& a_palm, const math::Vec3& a_centre, float a_radius)
    {
        return std::max(math::Length(math::Sub(a_palm, a_centre)) - a_radius, 0.0f);
    }

    inline float Pointing(const math::Vec3& a_from, const math::Vec3& a_along, const math::Vec3& a_at, float a_most)
    {
        const math::Vec3 to = math::Sub(a_at, a_from);
        const float length = math::Length(to);
        if (length < 1e-4f || length > a_most) return -1;
        return math::Dot(to, a_along) / length;
    }

    // after HIGGS's far grab, which casts a 0.3 m ball along the line: its idea, none of its code
    inline float PullOffLine(const math::Vec3& a_from, const math::Vec3& a_along, const math::Vec3& a_at, float a_most, float a_cosLeast, float a_radius)
    {
        const math::Vec3 to = math::Sub(a_at, a_from);
        const float length = math::Length(to);
        if (length < 1e-4f || length > a_most) return -1;
        const float ahead = math::Dot(to, a_along);
        if (ahead <= 0) return -1;
        const float off = std::sqrt(std::max(length * length - ahead * ahead, 0.0f));
        return ahead / length >= a_cosLeast || off <= a_radius ? off : -1;
    }

    inline Xform ArrivingAt(const Xform& a_held, const math::Vec3& a_inside, const math::Vec3& a_palm)
    {
        Xform out = a_held;
        out.t = math::Sub(a_palm, math::Mul(a_held.r, a_inside));
        return out;
    }

    // [Grab] iPullMode 2: a press locks the thing pointed at, and a flick of the hand toward you pulls it. ROCK's Higgs-style pull
    // (iFarGrabMode 2, GPL-3.0-only) is the idea; none of its code. The flick is read from the hand's places in tracking space, so moving
    // with the stick isn't one; a real step back moves the hand toward where the head was, and is. How fast a_hand moves toward a_head,
    // from its velocity: positive toward, negative away, nothing with the two together.
    inline float TowardHead(const math::Vec3& a_velocity, const math::Vec3& a_hand, const math::Vec3& a_head)
    {
        const math::Vec3 to = math::Sub(a_head, a_hand);
        const float length = math::Length(to);
        return length < 1e-4f ? 0.0f : math::Dot(a_velocity, to) / length;
    }

    // the away speed follows HIGGS (src/hand.cpp, controllerSpeedTowardsHand), the upward flick Alyx's gravity gloves
    inline float FlickSpeed(float a_towardHead, float a_upSpeed, bool a_up, float a_awaySpeed = 0, bool a_away = false)
    {
        float most = a_towardHead;
        if (a_up) most = std::max(most, a_upSpeed);
        if (a_away) most = std::max(most, a_awaySpeed);
        return most;
    }

    enum class FlickStep { kWait, kPull, kCancel };
    inline FlickStep StepFlick(bool a_gripDown, bool a_thingThere, float a_towardHead, float a_least)
    {
        if (!a_gripDown || !a_thingThere) return FlickStep::kCancel;
        return a_towardHead > a_least ? FlickStep::kPull : FlickStep::kWait;
    }

    // as HIGGS's hand.cpp selectedCloseFingerAnimValue: the idea and its numbers, none of its code
    inline bool FingerHintOn(bool a_nearMarked, float a_speed, float a_mostSpeed, float a_sinceLet, float a_afterLet)
    {
        return (a_nearMarked && a_speed < a_mostSpeed) || (a_sinceLet >= 0 && a_sinceLet < a_afterLet);
    }

    // hknp in FO4 gives no contact callback to hang on a body, so a landing is read from velocity
    inline bool Landed(const math::Vec3& a_before, const math::Vec3& a_now, float a_leastChange)
    {
        return math::Length(math::Sub(a_now, a_before)) >= a_leastChange;
    }

    inline math::Vec3 ArcPoint(const math::Vec3& a_from, const math::Vec3& a_to, float a_u, float a_height)
    {
        const float u = std::clamp(a_u, 0.0f, 1.0f);
        math::Vec3 at = math::Add(a_from, math::Scale(math::Sub(a_to, a_from), u));
        at.z += 4.0f * a_height * u * (1.0f - u);
        return at;
    }

    // [Grab] bPullPresents: a long thing pulled to the hand turns on the way to lie along the hand's grip line, as a gun's grip does: through
    // the fist, the hand bone's z (the gun's z in Hands.cpp's HandOnGun). ROCK's long-axis presentation (GPL-3.0-only) is the idea; none of
    // its code. Which side of a box (a base form's bounds) is longest, 0 x, 1 y, 2 z, and how many times the next longest it is.
    inline int LongSide(const math::Vec3& a_min, const math::Vec3& a_max, float& a_ratio)
    {
        const float e[3]{ a_max.x - a_min.x, a_max.y - a_min.y, a_max.z - a_min.z };
        const int longest = e[0] >= e[1] && e[0] >= e[2] ? 0 : e[1] >= e[2] ? 1 : 2;
        const float next = std::max(e[(longest + 1) % 3], e[(longest + 2) % 3]);
        a_ratio = next > 1e-4f ? e[longest] / next : (e[longest] > 1e-4f ? 1e9f : 1.0f);
        return longest;
    }

    // either way along the line, as a long thing has no ends to tell apart
    inline math::Mat3 TurnOnto(const math::Vec3& a_from, const math::Vec3& a_to)
    {
        const math::Vec3 f = math::Normalized(a_from);
        math::Vec3 t = math::Normalized(a_to);
        if (math::Dot(f, t) < 0) t = math::Scale(t, -1);
        const math::Vec3 axis = math::Cross(f, t);
        const float s = math::Length(axis), c = math::Dot(f, t);
        if (s < 1e-6f) return math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        const math::Vec3 u = math::Scale(axis, 1.0f / s);
        const auto turn = [&](const math::Vec3& v) {   // by Rodrigues' rotation formula
            return math::Add(math::Add(math::Scale(v, c), math::Scale(math::Cross(u, v), s)), math::Scale(u, math::Dot(u, v) * (1 - c)));
        };
        return math::FromColumns(turn({ 1, 0, 0 }), turn({ 0, 1, 0 }), turn({ 0, 0, 1 }));
    }

    inline Xform TwoHandTarget(const Xform& a_handA, const Xform& a_inA, const Xform& a_handB, const Xform& a_inB, float a_least)
    {
        const Xform wantA = HeldAt(a_handA, a_inA), wantB = HeldAt(a_handB, a_inB);
        const math::Vec3 pA = hands::Inverse(a_inA).t, pB = hands::Inverse(a_inB).t;
        const math::Vec3 span = math::Sub(pB, pA);
        if (math::Length(span) < a_least) return wantA;
        math::Mat3 r = math::MatOf(math::Slerp(math::QuatOf(wantA.r), math::QuatOf(wantB.r), 0.5f));
        const math::Vec3 handLine = math::Sub(a_handB.t, a_handA.t);
        if (math::Length(handLine) > 1e-6f) r = math::Mul(math::TurnFromTo(math::Mul(r, span), handLine), r);
        Xform out;
        out.r = r;
        out.t = math::Sub(math::Scale(math::Add(a_handA.t, a_handB.t), 0.5f), math::Mul(r, math::Scale(math::Add(pA, pB), 0.5f)));
        return out;
    }

    inline float OffItsPlace(const Xform& a_hand, const Xform& a_target, const Xform& a_in)
    {
        return math::Length(math::Sub(a_hand.t, hands::Apply(a_target, hands::Inverse(a_in).t)));
    }

    // the left hand's bone has its z the other way (SideLogic.h's MirrorHandOnGun)
    inline math::Vec3 GripLine(int a_side, float a_tiltDegrees)
    {
        const float t = a_tiltDegrees * 0.017453292f;
        return { std::sin(t), 0.0f, a_side == 0 ? -std::cos(t) : std::cos(t) };
    }

    inline math::Mat3 Presented(const math::Mat3& a_inHand, const math::Vec3& a_longInThing, const math::Vec3& a_gripLine)
    {
        return math::Mul(TurnOnto(math::Mul(a_inHand, a_longInThing), a_gripLine), a_inHand);
    }

    inline float OffLine(const math::Vec3& a_long, const math::Vec3& a_line)
    {
        const float c = std::fabs(math::Dot(math::Normalized(a_long), math::Normalized(a_line)));
        return std::acos(std::min(c, 1.0f)) * 57.29578f;
    }

    // [Grab] bMouthUse: food, drink or a chem held to the mouth is used. ROCK's mouth consume (GPL-3.0-only) is the idea, and its numbers
    // the defaults: a sphere 7 units in front of the headset and 7 below, 5.5 across, held there 0.08 s slower than 120 units a second.
    // None of its code. Where the mouth is: a_forwardUnits along the head's forward and a_belowUnits down its up, so it tilts with the head.
    inline math::Vec3 MouthAt(const math::Vec3& a_head, const math::Vec3& a_forward, const math::Vec3& a_up, float a_forwardUnits, float a_belowUnits)
    {
        return math::Add(a_head, math::Sub(math::Scale(a_forward, a_forwardUnits), math::Scale(a_up, a_belowUnits)));
    }

    inline float BoxGap(const math::Vec3& a_point, const math::Mat3& a_r, const math::Vec3& a_t, float a_scale, const math::Vec3& a_min, const math::Vec3& a_max)
    {
        const float s = a_scale > 1e-6f ? a_scale : 1.0f;
        const math::Vec3 local = math::Scale(math::Mul(math::Transpose(a_r), math::Sub(a_point, a_t)), 1.0f / s);
        const math::Vec3 nearest{ std::clamp(local.x, a_min.x, a_max.x), std::clamp(local.y, a_min.y, a_max.y), std::clamp(local.z, a_min.z, a_max.z) };
        return math::Length(math::Sub(local, nearest)) * s;
    }

    inline bool AtMouth(float a_gap, float a_radius, float a_speed, float a_most, float a_dt, float a_seconds, float& a_for)
    {
        a_for = a_gap <= a_radius && a_speed <= a_most ? a_for + a_dt : 0.0f;
        return a_for >= a_seconds;
    }

    // [Grab] bAidInjects: an injector held against the body a moment is used. ROCK's immersive aid (GPL-3.0-only) is the idea, and its list
    // of Fallout4.esm's injectors, each checked by its editor ID in the esm; none of its code. By key, plugin|id as WeaponKey makes it.
    inline bool IsInjector(std::string_view a_key)
    {
        for (std::string_view k : { "fallout4.esm|023736",     // editor id Stimpak
                                    "fallout4.esm|19c0d9",     // editor id CurieHealthpak
                                    "fallout4.esm|055f10",     // editor id MS19Cure
                                    "fallout4.esm|033779",     // editor id MedX
                                    "fallout4.esm|058aa7",     // editor id Calmex
                                    "fallout4.esm|03377d",     // editor id Psycho
                                    "fallout4.esm|058aac",     // editor id Psychobuff
                                    "fallout4.esm|058aaa",     // editor id Psychotats
                                    "fallout4.esm|058aa8",     // editor id PsychoJet
                                    "fallout4.esm|0ec4f7" })   // editor id MS09LorenzoSerum
            if (a_key == k) return true;
        return false;
    }

    // the game uses a Stimpak only with a weapon or the fists out; Med-X and RadAway work with neither
    inline bool NeedsDrawn(std::string_view a_key) { return a_key == "fallout4.esm|023736"; }

    inline math::Vec3 NearestOnSegment(const math::Vec3& a_p, const math::Vec3& a_a, const math::Vec3& a_b)
    {
        const math::Vec3 ab = math::Sub(a_b, a_a);
        const float l2 = math::Dot(ab, ab);
        const float u = l2 > 1e-8f ? std::clamp(math::Dot(math::Sub(a_p, a_a), ab) / l2, 0.0f, 1.0f) : 0.0f;
        return math::Add(a_a, math::Scale(ab, u));
    }

    inline float SegmentBoxGap(const math::Vec3& a_a, const math::Vec3& a_b, const math::Mat3& a_r, const math::Vec3& a_t, float a_scale, const math::Vec3& a_min, const math::Vec3& a_max, int a_samples = 9)
    {
        float least = 1e30f;
        const int n = std::max(a_samples, 2);
        for (int i = 0; i < n; ++i) {
            const float u = static_cast<float>(i) / static_cast<float>(n - 1);
            least = std::min(least, BoxGap(math::Add(a_a, math::Scale(math::Sub(a_b, a_a), u)), a_r, a_t, a_scale, a_min, a_max));
        }
        return least;
    }

    inline float IntoAngle(const math::Vec3& a_long, const math::Vec3& a_middle, const math::Vec3& a_a, const math::Vec3& a_b)
    {
        const math::Vec3 in = math::Sub(NearestOnSegment(a_middle, a_a, a_b), a_middle);
        if (math::Length(in) < 1e-4f || math::Length(a_long) < 1e-6f) return 0;
        const float c = std::fabs(math::Dot(math::Normalized(a_long), math::Normalized(in)));
        return std::acos(std::min(c, 1.0f)) * 57.29578f;
    }

    inline math::Vec3 PalmNormal(int a_side)
    {
        const auto& rows = hands::kFingerPoses[a_side == 0 ? 0 : 1][1][0].closed;   // its first row is where the bone's x goes, as PoseFingers reads it
        return math::Normalized(math::Vec3{ 0, rows[1], rows[2] });
    }

    inline float SeatDepth(const Xform& a_box, const math::Vec3& a_min, const math::Vec3& a_max, const math::Vec3& a_normal, float a_clear)
    {
        float least = 1e30f;
        for (int i = 0; i < 8; ++i) {
            const math::Vec3 corner{ (i & 1) ? a_max.x : a_min.x, (i & 2) ? a_max.y : a_min.y, (i & 4) ? a_max.z : a_min.z };
            least = std::min(least, math::Dot(Apply(a_box, corner), a_normal));
        }
        return std::max(0.0f, a_clear - least);
    }

    inline float SeatDepthOfPoints(const Xform& a_box, const std::vector<math::Vec3>& a_points, const math::Vec3& a_normal, float a_clear)
    {
        if (a_points.empty()) return 0;
        float least = 1e30f;
        for (const auto& p : a_points) least = std::min(least, math::Dot(Apply(a_box, p), a_normal));
        return std::max(0.0f, a_clear - least);
    }

    inline float SeatDepthNearPalm(const Xform& a_box, const std::vector<math::Vec3>& a_points, const math::Vec3& a_normal, float a_clear,
        const math::Vec3& a_palm, const math::Vec3& a_line, float a_half, int a_least = 4, int* a_used = nullptr)
    {
        if (a_used) *a_used = static_cast<int>(a_points.size());
        if (a_half > 0 && a_least > 0 && static_cast<int>(a_points.size()) > 2 * a_least) {
            std::vector<std::pair<float, float>> along;
            along.reserve(a_points.size());
            int in = 0;
            for (const auto& p : a_points) {
                const math::Vec3 at = Apply(a_box, p);
                const float d = std::fabs(math::Dot(math::Sub(at, a_palm), a_line));
                if (d <= a_half) ++in;
                along.emplace_back(d, math::Dot(at, a_normal));
            }
            const std::size_t take = in >= a_least ? static_cast<std::size_t>(in) : static_cast<std::size_t>(2 * a_least);
            // ties go to the points standing out most toward the palm, so the pick doesn't hang on the points' order
            std::nth_element(along.begin(), along.begin() + (take - 1), along.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.first : a.second < b.second; });
            float least = 1e30f;
            for (std::size_t k = 0; k < take; ++k) least = std::min(least, along[k].second);
            if (a_used) *a_used = static_cast<int>(take);
            return std::max(0.0f, a_clear - least);
        }
        return SeatDepthOfPoints(a_box, a_points, a_normal, a_clear);
    }

    inline math::Vec3 DrawIn(const Xform& a_box, const std::vector<math::Vec3>& a_points, const math::Vec3& a_palm, const math::Vec3& a_normal, float a_clear)
    {
        if (a_points.empty()) return {};
        float best = 1e30f;
        math::Vec3 nearest;
        for (const auto& p : a_points) {
            const math::Vec3 at = Apply(a_box, p);
            const math::Vec3 d = math::Sub(at, a_palm);
            if (const float dd = math::Dot(d, d); dd < best) { best = dd; nearest = at; }
        }
        return math::Sub(math::Add(a_palm, math::Scale(a_normal, a_clear)), nearest);
    }

    struct FingerChain
    {
        math::Vec3 at[3];
        math::Quat open[3], closed[3];
        float      tip = 2;
    };

    inline std::array<math::Vec3, 4> FingerPoints(const FingerChain& a_c, float a_curl)
    {
        std::array<math::Vec3, 4> out{};
        Xform x;
        for (int j = 0; j < 3; ++j) {
            Xform local;
            local.r = math::MatOf(math::Slerp(a_c.open[j], a_c.closed[j], a_curl));
            local.t = a_c.at[j];
            x = Compose(x, local);
            out[j] = x.t;
        }
        out[3] = Apply(x, math::Vec3{ a_c.tip, 0, 0 });
        return out;
    }

    inline float SegmentGap(const math::Vec3& a_a0, const math::Vec3& a_a1, const math::Vec3& a_b0, const math::Vec3& a_b1)
    {
        const math::Vec3 d1 = math::Sub(a_a1, a_a0), d2 = math::Sub(a_b1, a_b0), r = math::Sub(a_a0, a_b0);
        const float a = math::Dot(d1, d1), e = math::Dot(d2, d2), f = math::Dot(d2, r);
        float s = 0, t = 0;
        if (a <= 1e-8f && e <= 1e-8f) return math::Length(r);
        if (a <= 1e-8f) t = std::clamp(f / e, 0.0f, 1.0f);
        else {
            const float c = math::Dot(d1, r);
            if (e <= 1e-8f) s = std::clamp(-c / a, 0.0f, 1.0f);
            else {
                const float b = math::Dot(d1, d2), denom = a * e - b * b;
                s = denom > 1e-8f ? std::clamp((b * f - c * e) / denom, 0.0f, 1.0f) : 0.0f;
                t = (b * s + f) / e;
                if (t < 0) { t = 0; s = std::clamp(-c / a, 0.0f, 1.0f); }
                else if (t > 1) { t = 1; s = std::clamp((b - c) / a, 0.0f, 1.0f); }
            }
        }
        return math::Length(math::Sub(math::Add(a_a0, math::Scale(d1, s)), math::Add(a_b0, math::Scale(d2, t))));
    }

    // round things get a capsule because a box's corners would hold the fingers off a can or bottle
    struct HeldShape
    {
        Xform      box;
        math::Vec3 lo, hi;
        bool       round = false;
        math::Vec3 a, b;
        float      radius = 0;
    };
    inline HeldShape ShapeOf(const Xform& a_box, const math::Vec3& a_min, const math::Vec3& a_max, float a_roundWithin)
    {
        HeldShape out{ a_box, a_min, a_max };
        const float e[3]{ a_max.x - a_min.x, a_max.y - a_min.y, a_max.z - a_min.z };
        float ratio = 0;
        const int longest = LongSide(a_min, a_max, ratio);
        const float s1 = e[(longest + 1) % 3], s2 = e[(longest + 2) % 3];
        if (a_roundWithin <= 0 || std::min(s1, s2) <= 1e-4f || std::max(s1, s2) > std::min(s1, s2) * (1 + a_roundWithin)) return out;
        out.round = true;
        out.radius = std::max(s1, s2) * 0.5f * a_box.s;
        const float half = std::max(e[longest] * 0.5f * a_box.s - out.radius, 0.0f);
        const math::Vec3 middle = Apply(a_box, math::Scale(math::Add(a_min, a_max), 0.5f));
        const math::Vec3 along = math::Normalized(math::Column(a_box.r, longest));
        out.a = math::Sub(middle, math::Scale(along, half));
        out.b = math::Add(middle, math::Scale(along, half));
        return out;
    }

    inline float ShapeGap(const HeldShape& a_shape, const math::Vec3& a_p0, const math::Vec3& a_p1)
    {
        if (a_shape.round) return SegmentGap(a_p0, a_p1, a_shape.a, a_shape.b) - a_shape.radius;
        return SegmentBoxGap(a_p0, a_p1, a_shape.box.r, a_shape.box.t, a_shape.box.s, a_shape.lo, a_shape.hi, 5);
    }

    // a bone already in the shape when open is ignored, as curling can't move it out
    inline float CurlToTouch(const FingerChain& a_c, const HeldShape& a_shape, float a_radius, float a_most, int a_steps = 24)
    {
        const auto touches = [&](const std::array<math::Vec3, 4>& a_p, int a_k) { return ShapeGap(a_shape, a_p[a_k], a_p[a_k + 1]) <= a_radius; };
        const auto open = FingerPoints(a_c, 0);
        const bool in[3]{ touches(open, 0), touches(open, 1), touches(open, 2) };
        if (in[0] && in[1] && in[2]) return a_most;
        const int n = std::max(a_steps, 1);
        for (int i = 1; i <= n; ++i) {
            const auto p = FingerPoints(a_c, a_most * static_cast<float>(i) / static_cast<float>(n));
            for (int k = 0; k < 3; ++k)
                if (!in[k] && touches(p, k)) return a_most * static_cast<float>(i - 1) / static_cast<float>(n);
        }
        return a_most;
    }

    inline bool HeldFor(bool a_in, float a_dt, float a_seconds, float& a_for)
    {
        a_for = a_in ? a_for + a_dt : 0.0f;
        return a_in && a_for >= a_seconds;
    }

    // the length formula is near enough for a parabola no higher than its span
    inline float ArcSeconds(float a_distance, float a_height, float a_speed)
    {
        if (a_speed <= 0) return 0;
        return std::sqrt(a_distance * a_distance + 16.0f / 3.0f * a_height * a_height) / a_speed;
    }

    // kept so a throw is the arm's motion, not the last frame's jitter
    class Recent
    {
    public:
        void Clear() { m_count = 0; m_next = 0; }

        void Push(float a_time, const math::Vec3& a_at)
        {
            m_samples[m_next] = { a_time, a_at };
            m_next = (m_next + 1) % m_samples.size();
            m_count = std::min(m_count + 1, m_samples.size());
        }

        math::Vec3 Velocity(float a_window) const
        {
            if (m_count < 2) return {};
            const auto at = [&](std::size_t a_back) -> const Sample& { return m_samples[(m_next + m_samples.size() - 1 - a_back) % m_samples.size()]; };
            const Sample& newest = at(0);
            const Sample* oldest = nullptr;
            for (std::size_t i = 1; i < m_count; ++i) {
                if (newest.time - at(i).time > a_window) break;
                oldest = &at(i);
            }
            if (!oldest || newest.time - oldest->time < 1e-4f) return {};
            return math::Scale(math::Sub(newest.at, oldest->at), 1.0f / (newest.time - oldest->time));
        }

    private:
        struct Sample { float time = 0; math::Vec3 at; };
        std::array<Sample, 32> m_samples{};
        std::size_t m_count = 0, m_next = 0;
    };

    class RecentTurn
    {
    public:
        void Clear() { m_count = 0; m_next = 0; }

        void Push(float a_time, const math::Mat3& a_rot)
        {
            m_samples[m_next] = { a_time, a_rot };
            m_next = (m_next + 1) % m_samples.size();
            m_count = std::min(m_count + 1, m_samples.size());
        }

        math::Vec3 Spin(float a_window) const
        {
            if (m_count < 2) return {};
            const auto at = [&](std::size_t a_back) -> const Sample& { return m_samples[(m_next + m_samples.size() - 1 - a_back) % m_samples.size()]; };
            const Sample& newest = at(0);
            const Sample* oldest = nullptr;
            for (std::size_t i = 1; i < m_count; ++i) {
                if (newest.time - at(i).time > a_window) break;
                oldest = &at(i);
            }
            if (!oldest || newest.time - oldest->time < 1e-4f) return {};
            return physics::DriveTo({}, oldest->rot, {}, newest.rot, newest.time - oldest->time, 1e9f).angular;
        }

    private:
        struct Sample { float time = 0; math::Mat3 rot; };
        std::array<Sample, 32> m_samples{};
        std::size_t m_count = 0, m_next = 0;
    };

    // a jump past a_jump in one step (a door, a load, setpos) starts it over
    struct PlayerMotion
    {
        Recent     track;
        math::Vec3 last{}, velocity{};
        float      lastTime = 0, frame = 0;
        int        steps = 0;

        math::Vec3 Step(float a_time, const math::Vec3& a_at, float a_window, float a_jump)
        {
            if (steps > 0 && math::Length(math::Sub(a_at, last)) > a_jump) *this = {};
            track.Push(a_time, a_at);
            last = a_at;
            ++steps;
            // a window shorter than the last frame still takes that frame, so 0 means the last frame alone
            const math::Vec3 now = track.Velocity(std::max(a_window, a_time - lastTime + 1e-5f));
            frame = a_time - lastTime;
            lastTime = a_time;
            const math::Vec3 change = steps >= 3 ? math::Sub(now, velocity) : math::Vec3{};
            velocity = now;
            return change;
        }

        bool Known() const { return steps >= 2; }
    };

    inline math::Vec3 CapBeside(const math::Vec3& a_v, const math::Vec3& a_base, float a_most)
    {
        const math::Vec3 beside = math::Sub(a_v, a_base);
        const float speed = math::Length(beside);
        if (speed <= a_most || speed <= 0) return a_v;
        return math::Add(a_base, math::Scale(beside, a_most / speed));
    }

    inline math::Vec3 LeadWith(const math::Vec3& a_servo, const math::Vec3& a_lead, float a_most)
    {
        return math::Add(a_lead, CapBeside(a_servo, {}, a_most));
    }

    // a cheaper stand-in for HIGGS's GetContainedRigidBodies, which casts each body's shape down onto the container
    inline bool RestsIn(const math::Vec3& a_point, const math::Mat3& a_r, const math::Vec3& a_t, float a_s, const math::Vec3& a_lo, const math::Vec3& a_hi, float a_above)
    {
        if (a_s <= 0) return false;
        const math::Mat3 back = math::Transpose(a_r);
        const math::Vec3 from = math::Scale(math::Mul(back, math::Sub(a_point, a_t)), 1.0f / a_s);
        const math::Vec3 down = math::Scale(math::Mul(back, math::Vec3{ 0, 0, -std::max(a_above, 0.0f) }), 1.0f / a_s);
        const float f[3]{ from.x, from.y, from.z }, d[3]{ down.x, down.y, down.z }, lo[3]{ a_lo.x, a_lo.y, a_lo.z }, hi[3]{ a_hi.x, a_hi.y, a_hi.z };
        float enter = 0, leave = 1;
        for (int i = 0; i < 3; ++i) {
            if (std::abs(d[i]) < 1e-6f) {
                if (f[i] < lo[i] || f[i] > hi[i]) return false;
                continue;
            }
            float t0 = (lo[i] - f[i]) / d[i], t1 = (hi[i] - f[i]) / d[i];
            if (t0 > t1) std::swap(t0, t1);
            enter = std::max(enter, t0);
            leave = std::min(leave, t1);
            if (enter > leave) return false;
        }
        return true;
    }

    inline math::Vec3 ThrowOf(const math::Vec3& a_velocity, float a_scale, float a_most)
    {
        const math::Vec3 v = math::Scale(a_velocity, a_scale);
        const float speed = math::Length(v);
        return speed > a_most && speed > 0 ? math::Scale(v, a_most / speed) : v;
    }

    inline bool LostHold(float a_distance, float a_limit, float a_dt, float a_seconds, float& a_tooFarFor)
    {
        a_tooFarFor = a_distance > a_limit ? a_tooFarFor + a_dt : 0;
        return a_tooFarFor > a_seconds;
    }

    // the planner takes a normalised speed, as PLANCK's ActorState_NormalizeSpeed gives; given units it never moved them
    inline float PlannerSpeed(float a_units, const std::array<float, 4>& a_speeds)
    {
        if (!(a_units > a_speeds[0])) return 0.0f;
        for (int i = 1; i < 4; ++i) {
            const float lo = a_speeds[static_cast<std::size_t>(i - 1)], hi = a_speeds[static_cast<std::size_t>(i)];
            if (a_units <= hi) return hi > lo ? static_cast<float>(i - 1) + (a_units - lo) / (hi - lo) : static_cast<float>(i);
        }
        return 3.0f;
    }

    inline bool SmashesByModel(std::string_view a_path, std::string_view a_names, std::string_view a_not)
    {
        const auto slash = a_path.find_last_of("\\/");
        const std::string_view file = slash == std::string_view::npos ? a_path : a_path.substr(slash + 1);
        const auto lower = [](char a_c) { return a_c >= 'A' && a_c <= 'Z' ? static_cast<char>(a_c - 'A' + 'a') : a_c; };
        const auto any = [&](std::string_view a_list) {
            while (!a_list.empty()) {
                const auto comma = a_list.find(',');
                std::string_view name = a_list.substr(0, comma);
                a_list = comma == std::string_view::npos ? std::string_view{} : a_list.substr(comma + 1);
                while (!name.empty() && name.front() == ' ') name.remove_prefix(1);
                while (!name.empty() && name.back() == ' ') name.remove_suffix(1);
                if (name.empty()) continue;
                const auto at = std::search(file.begin(), file.end(), name.begin(), name.end(), [&](char a_x, char a_y) { return lower(a_x) == lower(a_y); });
                if (at != file.end()) return true;
            }
            return false;
        };
        return any(a_names) && !any(a_not);
    }

    enum class Stretch { Hold, LetGo, Knock };
    inline Stretch StretchAction(float a_pulled, float a_least, float a_handSpeed, float a_yank)
    {
        if (!(a_pulled > a_least)) return Stretch::Hold;
        return a_yank > 0 && a_handSpeed >= a_yank ? Stretch::Knock : Stretch::LetGo;
    }

    // a slow pull lets go only past a_walkingLeast when walked, since the hand leads them as they start walking
    inline Stretch StretchActionWalked(float a_pulled, float a_least, float a_walkingLeast, bool a_walked, float a_handSpeed, float a_yank)
    {
        const Stretch what = StretchAction(a_pulled, a_least, a_handSpeed, a_yank);
        return what == Stretch::LetGo && a_walked && !(a_pulled > a_walkingLeast) ? Stretch::Hold : what;
    }

    // bits 16 up are the system group; bodies in one group don't touch, per bhkCollisionFilter's test at 0x141887d50
    inline std::uint32_t InGroup(std::uint32_t a_filter, std::uint32_t a_groupBits)
    {
        return (a_filter & 0xFFFFu) | (a_groupBits & 0xFFFF0000u);
    }

    // hkHalf is the top 16 bits of a float
    inline float FromHalf(std::int16_t a_half)
    {
        const std::uint32_t bits = static_cast<std::uint32_t>(static_cast<std::uint16_t>(a_half)) << 16;
        float out;
        std::memcpy(&out, &bits, sizeof out);
        return out;
    }
}
