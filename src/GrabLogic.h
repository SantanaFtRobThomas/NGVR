// GrabLogic.h - a loose thing held in the hand: where it belongs, how fast it has to go, and how it leaves. See HANDOFF, "Grabbing".
#pragma once
#include "HandLogic.h"
#include "PhysicsLogic.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace ngvr::grab
{
    using hands::Xform;

    // Where a thing sits in the hand, kept from the moment it's taken. The hand's own scale isn't part of it: a body has none.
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

    // Havok spins a body about its centre of mass, and its origin may be elsewhere, so it's the centre of mass that's sent. Sent the origin's way, a
    // thing with its origin at one end would swing about as it turned.
    inline physics::Velocities Servo(const math::Vec3& a_centre, const Xform& a_now, const Xform& a_wanted, float a_dt, float a_most)
    {
        const math::Vec3 inside = math::Mul(math::Transpose(a_now.r), math::Sub(a_centre, a_now.t));
        const math::Vec3 centreWanted = math::Add(a_wanted.t, math::Mul(a_wanted.r, inside));
        return physics::DriveTo(a_centre, a_now.r, centreWanted, a_wanted.r, a_dt, a_most);
    }

    // How much of the top speed a held thing this heavy keeps: all of it up to a_lightKg, then less in proportion to its mass, never under a_least.
    // a_lightKg of 0 leaves weight out.
    inline float HeavyShare(float a_kg, float a_lightKg, float a_least)
    {
        if (a_lightKg <= 0 || a_kg <= a_lightKg) return 1;
        return std::clamp(a_lightKg / a_kg, std::clamp(a_least, 0.0f, 1.0f), 1.0f);
    }

    // How far a hand is from a body's surface, as near as a sphere round its centre of mass can say. Inside it counts as nothing.
    inline float Gap(const math::Vec3& a_palm, const math::Vec3& a_centre, float a_radius)
    {
        return std::max(math::Length(math::Sub(a_palm, a_centre)) - a_radius, 0.0f);
    }

    // How nearly a line points at something, as a cosine, or -1 if it's behind or further off than a_most.
    inline float Pointing(const math::Vec3& a_from, const math::Vec3& a_along, const math::Vec3& a_at, float a_most)
    {
        const math::Vec3 to = math::Sub(a_at, a_from);
        const float length = math::Length(to);
        if (length < 1e-4f || length > a_most) return -1;
        return math::Dot(to, a_along) / length;
    }

    // A thing pulled to the hand arrives with its centre of mass at the palm, turned as it was. a_held is where it was in the hand, a_inside its centre of mass on its own frame.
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

    // What a locked thing does this frame: let go with the grip or with the thing gone, pulled once the flick is faster than a_least, else wait.
    enum class FlickStep { kWait, kPull, kCancel };
    inline FlickStep StepFlick(bool a_gripDown, bool a_thingThere, float a_towardHead, float a_least)
    {
        if (!a_gripDown || !a_thingThere) return FlickStep::kCancel;
        return a_towardHead > a_least ? FlickStep::kPull : FlickStep::kWait;
    }

    // Where a thing pulled in an arc is wanted, a_u of the way (0 to 1) from where it set off to where the hand wants it: on the line
    // between, raised by a parabola that peaks a_height above it halfway. Up is z, the game's and Havok's.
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

    // The least turn that lays a_from along the line of a_to, either way along it, whichever is nearer: a long thing has no ends to tell apart.
    inline math::Mat3 TurnOnto(const math::Vec3& a_from, const math::Vec3& a_to)
    {
        const math::Vec3 f = math::Normalized(a_from);
        math::Vec3 t = math::Normalized(a_to);
        if (math::Dot(f, t) < 0) t = math::Scale(t, -1);
        const math::Vec3 axis = math::Cross(f, t);
        const float s = math::Length(axis), c = math::Dot(f, t);
        if (s < 1e-6f) return math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        const math::Vec3 u = math::Scale(axis, 1.0f / s);
        const auto turn = [&](const math::Vec3& v) {   // Rodrigues
            return math::Add(math::Add(math::Scale(v, c), math::Scale(math::Cross(u, v), s)), math::Scale(u, math::Dot(u, v) * (1 - c)));
        };
        return math::FromColumns(turn({ 1, 0, 0 }), turn({ 0, 1, 0 }), turn({ 0, 0, 1 }));
    }

    // The hand's grip line, in its bone's axes: z, through the fist, tilted a_tiltDegrees toward the fingers (x). The left hand's bone has
    // its z the other way (SideLogic.h's MirrorHandOnGun), so its line leans the same way in the world.
    inline math::Vec3 GripLine(int a_side, float a_tiltDegrees)
    {
        const float t = a_tiltDegrees * 0.017453292f;
        return { std::sin(t), 0.0f, a_side == 0 ? -std::cos(t) : std::cos(t) };
    }

    // How a held thing's turn in the hand (a_inHand, its axes in the hand's) becomes presented: turned the least that lays its long side
    // (a_longInThing, in its own axes) along the grip line.
    inline math::Mat3 Presented(const math::Mat3& a_inHand, const math::Vec3& a_longInThing, const math::Vec3& a_gripLine)
    {
        return math::Mul(TurnOnto(math::Mul(a_inHand, a_longInThing), a_gripLine), a_inHand);
    }

    // The angle between a long side and the grip line, either way along it, in degrees: 0 is presented.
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

    // How far a point is from a box: bounds a_min to a_max on a frame whose axes are a_r's columns, at a_t, scaled a_scale, as a model's
    // bounds are in the world. Inside it is nothing.
    inline float BoxGap(const math::Vec3& a_point, const math::Mat3& a_r, const math::Vec3& a_t, float a_scale, const math::Vec3& a_min, const math::Vec3& a_max)
    {
        const float s = a_scale > 1e-6f ? a_scale : 1.0f;
        const math::Vec3 local = math::Scale(math::Mul(math::Transpose(a_r), math::Sub(a_point, a_t)), 1.0f / s);
        const math::Vec3 nearest{ std::clamp(local.x, a_min.x, a_max.x), std::clamp(local.y, a_min.y, a_max.y), std::clamp(local.z, a_min.z, a_max.z) };
        return math::Length(math::Sub(local, nearest)) * s;
    }

    // Held at the mouth long enough, and steadily: the time builds while it's within a_radius and slower than a_most, and starts again when not.
    inline bool AtMouth(float a_gap, float a_radius, float a_speed, float a_most, float a_dt, float a_seconds, float& a_for)
    {
        a_for = a_gap <= a_radius && a_speed <= a_most ? a_for + a_dt : 0.0f;
        return a_for >= a_seconds;
    }

    // [Grab] bAidInjects: an injector held against the body a moment is used. ROCK's immersive aid (GPL-3.0-only) is the idea, and its list
    // of Fallout4.esm's injectors, each checked by its editor ID in the esm; none of its code. By key, plugin|id as WeaponKey makes it.
    inline bool IsInjector(std::string_view a_key)
    {
        for (std::string_view k : { "fallout4.esm|023736",     // Stimpak
                                    "fallout4.esm|19c0d9",     // CurieHealthpak
                                    "fallout4.esm|055f10",     // MS19Cure
                                    "fallout4.esm|033779",     // MedX
                                    "fallout4.esm|058aa7",     // Calmex
                                    "fallout4.esm|03377d",     // Psycho
                                    "fallout4.esm|058aac",     // Psychobuff
                                    "fallout4.esm|058aaa",     // Psychotats
                                    "fallout4.esm|058aa8",     // PsychoJet
                                    "fallout4.esm|0ec4f7" })   // MS09LorenzoSerum
            if (a_key == k) return true;
        return false;
    }

    // The game uses a Stimpak only with a weapon or the fists out: with neither its use did nothing, where Med-X and RadAway were used
    // (HANDOFF, "An injector held against the body"). A key as IsInjector takes it.
    inline bool NeedsDrawn(std::string_view a_key) { return a_key == "fallout4.esm|023736"; }

    // The nearest point to a_p on the segment from a_a to a_b.
    inline math::Vec3 NearestOnSegment(const math::Vec3& a_p, const math::Vec3& a_a, const math::Vec3& a_b)
    {
        const math::Vec3 ab = math::Sub(a_b, a_a);
        const float l2 = math::Dot(ab, ab);
        const float u = l2 > 1e-8f ? std::clamp(math::Dot(math::Sub(a_p, a_a), ab) / l2, 0.0f, 1.0f) : 0.0f;
        return math::Add(a_a, math::Scale(ab, u));
    }

    // How far a box (as BoxGap has it) is from a segment, near enough: the least of its gaps to a_samples points along it.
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

    // The angle, in degrees, between a thing's long side and the way into a body part from it: from its middle straight to the part's
    // axis, either end of the long side. 0 points straight in; 90 lies along the part or across it. A middle on the axis counts as 0.
    inline float IntoAngle(const math::Vec3& a_long, const math::Vec3& a_middle, const math::Vec3& a_a, const math::Vec3& a_b)
    {
        const math::Vec3 in = math::Sub(NearestOnSegment(a_middle, a_a, a_b), a_middle);
        if (math::Length(in) < 1e-4f || math::Length(a_long) < 1e-6f) return 0;
        const float c = std::fabs(math::Dot(math::Normalized(a_long), math::Normalized(in)));
        return std::acos(std::min(c, 1.0f)) * 57.29578f;
    }

    // In a place long enough: the time builds while a_in, and starts again when not.
    inline bool HeldFor(bool a_in, float a_dt, float a_seconds, float& a_for)
    {
        a_for = a_in ? a_for + a_dt : 0.0f;
        return a_in && a_for >= a_seconds;
    }

    // How long that arc takes at a_speed: its length, near enough for a parabola no higher than its span, over the speed.
    inline float ArcSeconds(float a_distance, float a_height, float a_speed)
    {
        if (a_speed <= 0) return 0;
        return std::sqrt(a_distance * a_distance + 16.0f / 3.0f * a_height * a_height) / a_speed;
    }

    // Where the thing has been lately, so that a throw is the arm's motion and not the last frame's jitter.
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

        // The average velocity over the last a_window seconds, or nothing with fewer than two samples in it.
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

    inline math::Vec3 ThrowOf(const math::Vec3& a_velocity, float a_scale, float a_most)
    {
        const math::Vec3 v = math::Scale(a_velocity, a_scale);
        const float speed = math::Length(v);
        return speed > a_most && speed > 0 ? math::Scale(v, a_most / speed) : v;
    }

    // Whether it's been stuck behind something too far from the hand for too long, so it's dropped. The time builds up while it's too far and starts again when it's not.
    inline bool LostHold(float a_distance, float a_limit, float a_dt, float a_seconds, float& a_tooFarFor)
    {
        a_tooFarFor = a_distance > a_limit ? a_tooFarFor + a_dt : 0;
        return a_tooFarFor > a_seconds;
    }

    // A system group of our own on a body's filter: bits 16 up. Two bodies in one group don't touch, by bhkCollisionFilter's test at 0x141887d50.
    inline std::uint32_t InGroup(std::uint32_t a_filter, std::uint32_t a_groupBits)
    {
        return (a_filter & 0xFFFFu) | (a_groupBits & 0xFFFF0000u);
    }

    // hkHalf: the top 16 bits of a float.
    inline float FromHalf(std::int16_t a_half)
    {
        const std::uint32_t bits = static_cast<std::uint32_t>(static_cast<std::uint16_t>(a_half)) << 16;
        float out;
        std::memcpy(&out, &bits, sizeof out);
        return out;
    }
}
