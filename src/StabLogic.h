#pragma once
// StabLogic.h - [Melee] bStab: a thrust with a blade sticks in what it struck and holds there until it's pulled back out. Pure sums,
// tested (tests/StabTests.cpp). The game's side is in Melee.cpp (what counts as a stab) and Hands.cpp (the blade held where it went in).
#include "HandLogic.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace ngvr::stab
{
    using hands::Xform;
    namespace m = math;

    // A thrust: the far end moved within a_coneDegrees of the blade's own way, hilt to tip, from where it was carried to (MeleeLogic's
    // Carried) to where it is. a_carriedTip, a_hilt and a_tip are in the same space; a slash moves the tip across the blade's way.
    // a_byHilt: a_carriedTip is the hilt as it was, and the hilt's move (a_hilt from it) is judged instead of the tip's.
    inline bool IsThrust(const m::Vec3& a_carriedTip, const m::Vec3& a_hilt, const m::Vec3& a_tip, float a_coneDegrees, bool a_byHilt = false)
    {
        const m::Vec3 move = m::Sub(a_byHilt ? a_hilt : a_tip, a_carriedTip);
        const m::Vec3 blade = m::Sub(a_tip, a_hilt);
        const float lm = m::Length(move), lb = m::Length(blade);
        if (lm < 1e-4f || lb < 1e-4f) return false;
        return m::Dot(move, blade) / (lm * lb) >= std::cos(a_coneDegrees * std::numbers::pi_v<float> / 180.0f);
    }

    // [Melee] bStabByHilt: how fast the tip turned about the hilt for each unit the hilt moved, the turn taken as at a_radius along the
    // blade (a shorter blade's as it is), so a long blade's wrist wobble counts as a knife's would. -1 when the hilt didn't move. A thrust
    // moves the whole blade along, so its share is small; a slash swings the far end round a hand that hardly moves, so its share is many
    // times one. The Chinese Greatsword's slashes of 6 December had shares from 1.6 up (its tip at 8.8 to 19.6 m/s, its hilt at 0.4 to 1.2).
    inline float TurnShare(const m::Vec3& a_carriedHilt, const m::Vec3& a_carriedTip, const m::Vec3& a_hilt, const m::Vec3& a_tip, float a_radius)
    {
        const m::Vec3 hiltMove = m::Sub(a_hilt, a_carriedHilt);
        const m::Vec3 turn = m::Sub(m::Sub(a_tip, a_carriedTip), hiltMove);
        const float lh = m::Length(hiltMove), lb = m::Length(m::Sub(a_tip, a_hilt));
        if (lh < 1e-4f || lb < 1e-4f) return -1;
        return m::Length(turn) * std::min(1.0f, a_radius / lb) / lh;
    }

    // [Melee] bStabByHilt: a push. The hilt moved within a_coneDegrees of the blade's way, so the point leads, and the tip turned about it no
    // faster than a_mostTurn times that (TurnShare). Any way the blade points: a thrust straight ahead with a blade tipped down by the hold or
    // [Hands] fSwungTurnPitchDegrees was 40 to 68 degrees off the blade (the user's play test of 6 December, 15:21).
    inline bool IsPush(const m::Vec3& a_carriedHilt, const m::Vec3& a_carriedTip, const m::Vec3& a_hilt, const m::Vec3& a_tip, float a_coneDegrees, float a_mostTurn,
        float a_radius)
    {
        const float share = TurnShare(a_carriedHilt, a_carriedTip, a_hilt, a_tip, a_radius);
        return share >= 0 && share <= a_mostTurn && IsThrust(a_carriedHilt, a_hilt, a_tip, a_coneDegrees, true);
    }

    // [Melee] bLogThrusts: IsThrust's angle, in degrees from the blade's way (0 straight along it, 180 straight back), or -1 when the
    // move or the blade is too short to have a way.
    inline float ThrustDegrees(const m::Vec3& a_carried, const m::Vec3& a_hilt, const m::Vec3& a_tip, bool a_byHilt = false)
    {
        const m::Vec3 move = m::Sub(a_byHilt ? a_hilt : a_tip, a_carried);
        const m::Vec3 blade = m::Sub(a_tip, a_hilt);
        const float lm = m::Length(move), lb = m::Length(blade);
        if (lm < 1e-4f || lb < 1e-4f) return -1;
        return std::acos(std::clamp(m::Dot(move, blade) / (lm * lb), -1.0f, 1.0f)) * 180.0f / std::numbers::pi_v<float>;
    }

    // A blade stuck in: the weapon's frame on the struck node's frame as it went in, the blade's hilt and tip on the weapon's frame,
    // and how deep the tip was then and can go, in units along the blade from where it went in.
    struct Pin
    {
        Xform   onNode;
        m::Vec3 hilt, tip;
        float   depth = 0;
        float   most = 0;
        float   reached = 0;   // with a pull's slack (HeldAt's a_pull), how deep the blade has got: it holds there
    };

    // a_weapon and a_node are the weapon's and the struck node's frames as the blade goes in, a_contact where it met the body, all in
    // the same space; a_hilt and a_tip on the weapon's frame. a_share of the blade's length is how deep it can go.
    inline Pin PinAt(const Xform& a_weapon, const Xform& a_node, const m::Vec3& a_contact, const m::Vec3& a_hilt, const m::Vec3& a_tip, float a_share)
    {
        Pin p;
        p.onNode = hands::Compose(hands::Inverse(a_node), a_weapon);
        p.hilt = a_hilt;
        p.tip = a_tip;
        const m::Vec3 hiltAt = hands::Apply(a_weapon, a_hilt), tipAt = hands::Apply(a_weapon, a_tip);
        const m::Vec3 blade = m::Sub(tipAt, hiltAt);
        const float length = m::Length(blade);
        p.most = length * a_share;
        const float in = length > 1e-4f ? m::Dot(m::Sub(tipAt, a_contact), m::Scale(blade, 1.0f / length)) : 0.0f;
        p.depth = std::clamp(in, 0.0f, p.most);
        p.reached = p.depth;
        return p;
    }

    // Where the stuck blade is now: on the node as it is (a_node), slid along its own way as far as the hand (a_free, the weapon as the
    // controllers have it) takes it, no deeper than the most. depth is how deep the hand's tip is, below 0 once it's out; blade where the
    // blade sits; off how far the hand's hilt is from the stuck one, the pull against the body. With a_pull ([Melee] fStabPullUnits)
    // the blade only slides further in: pulled back, it holds as deep as it has got (Pin::reached, Reach) and the hand comes off it.
    struct Held
    {
        Xform weapon;
        float depth = 0;
        float blade = 0;
        float off = 0;
    };
    inline Held HeldAt(const Pin& a_pin, const Xform& a_node, const Xform& a_free, float a_pull = 0)
    {
        Held h;
        const Xform in = hands::Compose(a_node, a_pin.onNode);   // as it went in, where the node is now
        const m::Vec3 hiltIn = hands::Apply(in, a_pin.hilt), tipIn = hands::Apply(in, a_pin.tip);
        const m::Vec3 blade = m::Sub(tipIn, hiltIn);
        const float length = m::Length(blade);
        const m::Vec3 way = length > 1e-4f ? m::Scale(blade, 1.0f / length) : m::Vec3{ 0, 1, 0 };
        const float along = m::Dot(m::Sub(hands::Apply(a_free, a_pin.tip), tipIn), way);   // the hand's push in, or pull out
        h.depth = std::min(a_pin.depth + along, a_pin.most);
        h.blade = a_pull > 0 ? std::max(h.depth, a_pin.reached) : h.depth;
        h.weapon = in;
        h.weapon.t = m::Add(in.t, m::Scale(way, h.blade - a_pin.depth));
        h.off = m::Length(m::Sub(hands::Apply(a_free, a_pin.hilt), hands::Apply(h.weapon, a_pin.hilt)));
        return h;
    }

    // Out: the tip back out of the body, or with a_pull the hand's tip that far back from the blade's, or the hand pulled further than
    // a_break from the stuck hilt.
    inline bool PulledOut(const Held& a_held, float a_pull = 0) { return a_pull > 0 ? a_held.depth < a_held.blade - a_pull : a_held.depth < 0; }
    inline bool Out(const Held& a_held, float a_break, float a_pull = 0) { return PulledOut(a_held, a_pull) || a_held.off > a_break; }
    // Held this frame: with a pull's slack it holds at least this deep from now on.
    inline void Reach(Pin& a_pin, const Held& a_held) { a_pin.reached = std::max(a_pin.reached, a_held.blade); }
}
