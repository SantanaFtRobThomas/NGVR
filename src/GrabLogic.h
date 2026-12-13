// GrabLogic.h - a loose thing held in the hand: where it belongs, how fast it has to go, and how it leaves. See HANDOFF, "Grabbing".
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

    // [Grab] bThrownByWeight: a thrown thing's damage and the throw's action points, by its weight (the game's, as the Pip-Boy shows it)
    // and the player's Strength, against Strength 5: a_perWeight damage a pound times Strength / 5, and a_pointsPerWeight action points a
    // pound times 5 / Strength. Strength under 1 counts as 1; no weight, nothing.
    inline constexpr float kThrowStrength = 5;
    inline float ThrownDamage(float a_weight, float a_strength, float a_perWeight)
    {
        return std::max(a_weight, 0.0f) * std::max(a_perWeight, 0.0f) * std::max(a_strength, 1.0f) / kThrowStrength;
    }
    inline float ThrowCost(float a_weight, float a_strength, float a_pointsPerWeight)
    {
        return std::max(a_weight, 0.0f) * std::max(a_pointsPerWeight, 0.0f) * kThrowStrength / std::max(a_strength, 1.0f);
    }
    // The share of a throw's cost a_have action points pay: all of it with enough (or a free throw), else theirs.
    inline float CostPaid(float a_cost, float a_have) { return a_cost > 0 ? std::clamp(a_have / a_cost, 0.0f, 1.0f) : 1.0f; }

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

    // [Grab] fPullRadiusUnits: how far a thing at a_at is off the pull's line, in units, if it's ahead within a_most and within the cone
    // (a_cosLeast, the cosine of fPullDegrees) or a_radius of the line; < 0 if neither. HIGGS's far grab casts a 0.3 m ball along the
    // line and takes what's nearest it, so a near thing counts though it's well off the line's way: its idea, none of its code.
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

    // [Grab] bFlickUp and bFlickAway: a flick's speed, the hand's toward the head, or with a_up its upward speed too (a_upSpeed, up in
    // tracking space), or with a_away its speed away from the locked thing (a_awaySpeed), whichever is most. Alyx's gravity gloves take a
    // flick of the wrist upward; HIGGS the hand going away from the thing (src/hand.cpp, controllerSpeedTowardsHand); iPullMode 2 the
    // hand coming back toward you.
    inline float FlickSpeed(float a_towardHead, float a_upSpeed, bool a_up, float a_awaySpeed = 0, bool a_away = false)
    {
        float most = a_towardHead;
        if (a_up) most = std::max(most, a_upSpeed);
        if (a_away) most = std::max(most, a_awaySpeed);
        return most;
    }

    // What a locked thing does this frame: let go with the grip or with the thing gone, pulled once the flick is faster than a_least, else wait.
    enum class FlickStep { kWait, kPull, kCancel };
    inline FlickStep StepFlick(bool a_gripDown, bool a_thingThere, float a_towardHead, float a_least)
    {
        if (!a_gripDown || !a_thingThere) return FlickStep::kCancel;
        return a_towardHead > a_least ? FlickStep::kPull : FlickStep::kWait;
    }

    // [Grab] bFingerHint: the fingers curl a little before the grip, as HIGGS's do (its hand.cpp, selectedCloseFingerAnimValue; the idea and
    // its numbers, none of its code). On while a thing in reach is marked, not one that would be pulled, and the hand is slower than
    // a_mostSpeed; and for a_afterLet seconds after the hand lets go of what it held, a_sinceLet ago (negative: never).
    inline bool FingerHintOn(bool a_nearMarked, float a_speed, float a_mostSpeed, float a_sinceLet, float a_afterLet)
    {
        return (a_nearMarked && a_speed < a_mostSpeed) || (a_sinceLet >= 0 && a_sinceLet < a_afterLet);
    }

    // [Grab] bThrownNoise: a thing let go has landed on something when its velocity changed by a_leastChange or more in a frame (m/s, any
    // direction), from a_before last frame to a_now. Gravity alone adds 0.33 m/s at 30 frames a second, so the default 1 isn't fooled by
    // falling. HIGGS hears a contact from Havok instead; FO4's hknp gives no contact callback to hang on a body, so it's watched.
    inline bool Landed(const math::Vec3& a_before, const math::Vec3& a_now, float a_leastChange)
    {
        return math::Length(math::Sub(a_now, a_before)) >= a_leastChange;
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

    // [Grab] bTwoHands: where a thing held in both hands goes. Each hand's hold (the thing in that hand, as HeldIn has it) says where on
    // the thing the hand is. The thing turns halfway between what the two holds would turn it to, then the least more that lays the line
    // between those two places along the line between the hands, and the middle of the two places goes midway between the hands. With
    // the two places nearer than a_least, the first hand's hold alone.
    inline Xform TwoHandTarget(const Xform& a_handA, const Xform& a_inA, const Xform& a_handB, const Xform& a_inB, float a_least)
    {
        const Xform wantA = HeldAt(a_handA, a_inA), wantB = HeldAt(a_handB, a_inB);
        const math::Vec3 pA = hands::Inverse(a_inA).t, pB = hands::Inverse(a_inB).t;   // where each hand is, in the thing's own frame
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

    // How far a hand is from where the thing held in both hands has its place for it: a_target is where the thing went, a_in that hand's hold.
    inline float OffItsPlace(const Xform& a_hand, const Xform& a_target, const Xform& a_in)
    {
        return math::Length(math::Sub(a_hand.t, hands::Apply(a_target, hands::Inverse(a_in).t)));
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

    // [Grab] bPullSeats: the way the hand's palm faces, in its bone's frame: the way its fingers close. From the open and closed hand
    // (HandPoseData.h), the index finger's first bone, closed, with its part along the hand taken out.
    inline math::Vec3 PalmNormal(int a_side)
    {
        const auto& rows = hands::kFingerPoses[a_side == 0 ? 0 : 1][1][0].closed;   // its first row is where the bone's x goes, as PoseFingers reads it
        return math::Normalized(math::Vec3{ 0, rows[1], rows[2] });
    }

    // How far a box (bounds a_min to a_max on a_box, in the hand's frame) has to move along a_normal for all of it to be a_clear in front of
    // the hand's bone that way. 0 if it already is: it's never drawn in.
    inline float SeatDepth(const Xform& a_box, const math::Vec3& a_min, const math::Vec3& a_max, const math::Vec3& a_normal, float a_clear)
    {
        float least = 1e30f;
        for (int i = 0; i < 8; ++i) {
            const math::Vec3 corner{ (i & 1) ? a_max.x : a_min.x, (i & 2) ? a_max.y : a_min.y, (i & 4) ? a_max.z : a_min.z };
            least = std::min(least, math::Dot(Apply(a_box, corner), a_normal));
        }
        return std::max(0.0f, a_clear - least);
    }

    // [Grab] bSeatByMesh: SeatDepth for the model's own points (on a_box's frame), not its bounds' corners: a round thing's box sticks out
    // up to 1.7 times its radius at a slant, so the box seated a ball well off the palm (the user's play test of 2026-11-27, F10 18:43:54).
    // 0 with no points.
    inline float SeatDepthOfPoints(const Xform& a_box, const std::vector<math::Vec3>& a_points, const math::Vec3& a_normal, float a_clear)
    {
        if (a_points.empty()) return 0;
        float least = 1e30f;
        for (const auto& p : a_points) least = std::min(least, math::Dot(Apply(a_box, p), a_normal));
        return std::max(0.0f, a_clear - least);
    }

    // [Grab] fSeatSlabUnits: SeatDepthOfPoints for the points within a_half of the palm (a_palm) along the grip line (a_line): the part the
    // hand closes round, not the whole thing. A long thing presented along the grip line has its middle at the palm; measured by all its
    // points, a part past the hand that's wider than where it's held kept that off the palm: the shovel the user pulled in the play test of
    // 27 November (F10 23:22:56, "thinner items still don't") was seated 12.4 units off it by all 250 of its points. A long handle's points
    // are only at its ends, so with fewer than a_least in the slab the 2 x a_least nearest the palm along the line are taken instead (the
    // test cell's shovel: none of its 250 within 4 units; ties go to the points standing out most). All the points when there are no
    // more than that, or a_half is 0. a_used, if given, says how many were measured.
    inline float SeatDepthNearPalm(const Xform& a_box, const std::vector<math::Vec3>& a_points, const math::Vec3& a_normal, float a_clear,
        const math::Vec3& a_palm, const math::Vec3& a_line, float a_half, int a_least = 4, int* a_used = nullptr)
    {
        if (a_used) *a_used = static_cast<int>(a_points.size());
        if (a_half > 0 && a_least > 0 && static_cast<int>(a_points.size()) > 2 * a_least) {
            std::vector<std::pair<float, float>> along;   // how far along the line from the palm, and how far toward the palm
            along.reserve(a_points.size());
            int in = 0;
            for (const auto& p : a_points) {
                const math::Vec3 at = Apply(a_box, p);
                const float d = std::fabs(math::Dot(math::Sub(at, a_palm), a_line));
                if (d <= a_half) ++in;
                along.emplace_back(d, math::Dot(at, a_normal));
            }
            const std::size_t take = in >= a_least ? static_cast<std::size_t>(in) : static_cast<std::size_t>(2 * a_least);
            // Ties along the line go to the points that stand out most toward the palm, so the pick doesn't hang on the points' order.
            std::nth_element(along.begin(), along.begin() + (take - 1), along.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.first : a.second < b.second; });
            float least = 1e30f;
            for (std::size_t k = 0; k < take; ++k) least = std::min(least, along[k].second);
            if (a_used) *a_used = static_cast<int>(take);
            return std::max(0.0f, a_clear - least);
        }
        return SeatDepthOfPoints(a_box, a_points, a_normal, a_clear);
    }

    // [Grab] bTakeDrawsIn: how far a thing taken in reach moves, in the hand's frame, to bring the point of its model (a_points on a_box's
    // frame) nearest the palm (a_palm) to a_clear in front of it along a_normal, as HIGGS brings the nearest point of what's grabbed to the
    // palm. Zero with no points.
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

    // [Grab] bFingersClose: one finger as the hand's bones have it. Its three joints' places, each in the one before and the first in the
    // hand, their open and closed turns (HandPoseData.h's, as PoseFingers blends them), and how far its tip is past the last joint, along x.
    struct FingerChain
    {
        math::Vec3 at[3];
        math::Quat open[3], closed[3];
        float      tip = 2;
    };

    // The finger's three joints and its tip in the hand's frame, a_curl of the way from open (0) to closed (1).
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

    // The least distance between two segments, a_a0 to a_a1 and a_b0 to a_b1.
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

    // What a held thing's fingers close on, in the hand's frame: its bounds, or, when its two short sides are within a_roundWithin of each
    // other (a can, a bottle, a syringe), a capsule along its long side as round as the wider of them, which a box's corners would hold the
    // fingers off.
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

    // How far a segment is from the shape.
    inline float ShapeGap(const HeldShape& a_shape, const math::Vec3& a_p0, const math::Vec3& a_p1)
    {
        if (a_shape.round) return SegmentGap(a_p0, a_p1, a_shape.a, a_shape.b) - a_shape.radius;
        return SegmentBoxGap(a_p0, a_p1, a_shape.box.r, a_shape.box.t, a_shape.box.s, a_shape.lo, a_shape.hi, 5);
    }

    // How far the finger closes before its bones, a_radius round, touch the shape: the last of a_steps curls from 0 to a_most that's
    // clear, or a_most if none touches. A bone already in it when the finger's open says nothing, as it can't be moved out of it; with all
    // three in, the finger closes all the way, as it would with nothing held.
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

    // The same for how a thing turns: its spin over the last a_window seconds, radians a second about the world's axes, or none.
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

    // [Grab] bKeepUpWithPlayer and bCarryContents: the player's own movement, from its place each frame. Step gives the change in its
    // velocity since the step before, in the units its places are in a second: nothing for the first two steps, and nothing again after
    // its place jumps more than a_jump in one step (a door, a load, setpos), which starts it over.
    struct PlayerMotion
    {
        Recent     track;
        math::Vec3 last{}, velocity{};
        float      lastTime = 0, frame = 0;   // frame: the last step's length
        int        steps = 0;

        math::Vec3 Step(float a_time, const math::Vec3& a_at, float a_window, float a_jump)
        {
            if (steps > 0 && math::Length(math::Sub(a_at, last)) > a_jump) *this = {};
            track.Push(a_time, a_at);
            last = a_at;
            ++steps;
            // A window shorter than the last frame still takes that frame: 0 is the last frame alone.
            const math::Vec3 now = track.Velocity(std::max(a_window, a_time - lastTime + 1e-5f));
            frame = a_time - lastTime;
            lastTime = a_time;
            const math::Vec3 change = steps >= 3 ? math::Sub(now, velocity) : math::Vec3{};
            velocity = now;
            return change;
        }

        bool Known() const { return steps >= 2; }
    };

    // [Grab] bKeepUpWithPlayer: a_v with its speed apart from a_base (the player's velocity) capped at a_most, a_base itself left whole.
    inline math::Vec3 CapBeside(const math::Vec3& a_v, const math::Vec3& a_base, float a_most)
    {
        const math::Vec3 beside = math::Sub(a_v, a_base);
        const float speed = math::Length(beside);
        if (speed <= a_most || speed <= 0) return a_v;
        return math::Add(a_base, math::Scale(beside, a_most / speed));
    }

    // [Grab] bLeadWithPlayer: a_lead (the player's own velocity) on top of the servo's a_servo, that capped at a_most: the thing moves with the
    // player in the physics step that moves the player, and toward the hand at no more than the top speed beside the player.
    inline math::Vec3 LeadWith(const math::Vec3& a_servo, const math::Vec3& a_lead, float a_most)
    {
        return math::Add(a_lead, CapBeside(a_servo, {}, a_most));
    }

    // [Grab] bCarryContents: whether a point rests on or in a box (a held thing's model bounds, a_lo to a_hi on its own axes, which are a_r's
    // columns, at a_t and scaled by a_s in the world): inside it, or no more than a_above straight above it, the world's up. HIGGS casts each
    // body's shape down onto the container (GetContainedRigidBodies); this is the cheaper test of the line from the point down a_above
    // against the bounds, a slab test on the box's own axes.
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

    // Whether it's been stuck behind something too far from the hand for too long, so it's dropped. The time builds up while it's too far and starts again when it's not.
    inline bool LostHold(float a_distance, float a_limit, float a_dt, float a_seconds, float& a_tooFarFor)
    {
        a_tooFarFor = a_distance > a_limit ? a_tooFarFor + a_dt : 0;
        return a_tooFarFor > a_seconds;
    }

    // [Grab] bHeldWalkNormalised: the held walk's speed as the movement planner takes one. PLANCK gives it Skyrim's
    // ActorState_NormalizeSpeed of the units a second, not the units; given units the planner never moved them here (hwl5). NGVR's
    // scale: 0 standing, 1 at the NPC's own walk, 2 at its run, 3 at its sprint, straight between, and 3 past the sprint. a_speeds: its
    // forward speeds (stand, walk, run, sprint) from its movement type.
    inline float PlannerSpeed(float a_units, const std::array<float, 4>& a_speeds)
    {
        if (!(a_units > a_speeds[0])) return 0.0f;
        for (int i = 1; i < 4; ++i) {
            const float lo = a_speeds[static_cast<std::size_t>(i - 1)], hi = a_speeds[static_cast<std::size_t>(i)];
            if (a_units <= hi) return hi > lo ? static_cast<float>(i - 1) + (a_units - lo) / (hi - lo) : static_cast<float>(i);
        }
        return 3.0f;
    }

    // [Grab] bSmashGlass: whether a thing smashes by its model, the file name (the path's last part) holding one of a_names (comma
    // separated) and none of a_not, case ignored.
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

    // [Grab] bStretchLetGo: what a hold on a standing one's part does once the part is pulled a_pulled units from where its animation has
    // it (the user's play test of 28 November, Q7: any part lets go once stretched as far as a foot trips; and of 29 November, Q2: a pull
    // at fStretchYankMetresPerSecond or faster knocks them over along it). Past a_least: Knock with the hand that fast in the room (a_yank
    // 0: never), else LetGo; Hold under it.
    enum class Stretch { Hold, LetGo, Knock };
    inline Stretch StretchAction(float a_pulled, float a_least, float a_handSpeed, float a_yank)
    {
        if (!(a_pulled > a_least)) return Stretch::Hold;
        return a_yank > 0 && a_handSpeed >= a_yank ? Stretch::Knock : Stretch::LetGo;
    }

    // The same while bHeldWalks walks them (a_walked): a fast pull past a_least still knocks them over, and a slow one lets go only past
    // a_walkingLeast ([Grab] fStretchWalkingUnits), since the hand leads them while they start walking.
    inline Stretch StretchActionWalked(float a_pulled, float a_least, float a_walkingLeast, bool a_walked, float a_handSpeed, float a_yank)
    {
        const Stretch what = StretchAction(a_pulled, a_least, a_handSpeed, a_yank);
        return what == Stretch::LetGo && a_walked && !(a_pulled > a_walkingLeast) ? Stretch::Hold : what;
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
