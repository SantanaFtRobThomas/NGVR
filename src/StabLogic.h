#pragma once
#include "HandLogic.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace ngvr::stab
{
    using hands::Xform;
    namespace m = math;

    inline bool IsThrust(const m::Vec3& a_carriedTip, const m::Vec3& a_hilt, const m::Vec3& a_tip, float a_coneDegrees, bool a_byHilt = false)
    {
        const m::Vec3 move = m::Sub(a_byHilt ? a_hilt : a_tip, a_carriedTip);
        const m::Vec3 blade = m::Sub(a_tip, a_hilt);
        const float lm = m::Length(move), lb = m::Length(blade);
        if (lm < 1e-4f || lb < 1e-4f) return false;
        return m::Dot(move, blade) / (lm * lb) >= std::cos(a_coneDegrees * std::numbers::pi_v<float> / 180.0f);
    }

    // the turn taken as at a_radius along the blade so a long blade's wrist wobble counts as a knife's
    inline float TurnShare(const m::Vec3& a_carriedHilt, const m::Vec3& a_carriedTip, const m::Vec3& a_hilt, const m::Vec3& a_tip, float a_radius)
    {
        const m::Vec3 hiltMove = m::Sub(a_hilt, a_carriedHilt);
        const m::Vec3 turn = m::Sub(m::Sub(a_tip, a_carriedTip), hiltMove);
        const float lh = m::Length(hiltMove), lb = m::Length(m::Sub(a_tip, a_hilt));
        if (lh < 1e-4f || lb < 1e-4f) return -1;
        return m::Length(turn) * std::min(1.0f, a_radius / lb) / lh;
    }

    // a thrust with the blade tipped down by the hold was 40 to 68 degrees off the blade
    inline bool IsPush(const m::Vec3& a_carriedHilt, const m::Vec3& a_carriedTip, const m::Vec3& a_hilt, const m::Vec3& a_tip, float a_coneDegrees, float a_mostTurn,
        float a_radius)
    {
        const float share = TurnShare(a_carriedHilt, a_carriedTip, a_hilt, a_tip, a_radius);
        return share >= 0 && share <= a_mostTurn && IsThrust(a_carriedHilt, a_hilt, a_tip, a_coneDegrees, true);
    }

    inline float ThrustDegrees(const m::Vec3& a_carried, const m::Vec3& a_hilt, const m::Vec3& a_tip, bool a_byHilt = false)
    {
        const m::Vec3 move = m::Sub(a_byHilt ? a_hilt : a_tip, a_carried);
        const m::Vec3 blade = m::Sub(a_tip, a_hilt);
        const float lm = m::Length(move), lb = m::Length(blade);
        if (lm < 1e-4f || lb < 1e-4f) return -1;
        return std::acos(std::clamp(m::Dot(move, blade) / (lm * lb), -1.0f, 1.0f)) * 180.0f / std::numbers::pi_v<float>;
    }

    struct Pin
    {
        Xform   onNode;
        m::Vec3 hilt, tip;
        float   depth = 0;
        float   most = 0;
        float   reached = 0;
    };

    // the frames and a_contact share one space; a_hilt and a_tip are on the weapon's frame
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
        const Xform in = hands::Compose(a_node, a_pin.onNode);
        const m::Vec3 hiltIn = hands::Apply(in, a_pin.hilt), tipIn = hands::Apply(in, a_pin.tip);
        const m::Vec3 blade = m::Sub(tipIn, hiltIn);
        const float length = m::Length(blade);
        const m::Vec3 way = length > 1e-4f ? m::Scale(blade, 1.0f / length) : m::Vec3{ 0, 1, 0 };
        const float along = m::Dot(m::Sub(hands::Apply(a_free, a_pin.tip), tipIn), way);
        h.depth = std::min(a_pin.depth + along, a_pin.most);
        h.blade = a_pull > 0 ? std::max(h.depth, a_pin.reached) : h.depth;
        h.weapon = in;
        h.weapon.t = m::Add(in.t, m::Scale(way, h.blade - a_pin.depth));
        h.off = m::Length(m::Sub(hands::Apply(a_free, a_pin.hilt), hands::Apply(h.weapon, a_pin.hilt)));
        return h;
    }

    inline bool PulledOut(const Held& a_held, float a_pull = 0) { return a_pull > 0 ? a_held.depth < a_held.blade - a_pull : a_held.depth < 0; }
    inline bool Out(const Held& a_held, float a_break, float a_pull = 0) { return PulledOut(a_held, a_pull) || a_held.off > a_break; }
    inline void Reach(Pin& a_pin, const Held& a_held) { a_pin.reached = std::max(a_pin.reached, a_held.blade); }
}
