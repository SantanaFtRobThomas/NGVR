#pragma once
// WellLogic.h - a held magazine against the gun ([Reload] bCollide), with no game in it. Tested in tests/WellTests.cpp.
//
// The gun is two capsules: its grip, round the line a seated magazine fills, and its slide and barrel. The held magazine is a capsule
// down its own length from its top. It's pushed out of both, unless it's lined up with the well and its top is near the well's line:
// then it goes up that line and nowhere else, straightening onto it as it goes in. What the last call gave (Memory) keeps the way in
// to the mouth: a magazine is taken into the well only if it was in it or below the mouth before, so one pushed through the grip's
// side isn't caught, and it's kept on the side it came from: pushed out there, and held there when the hand goes through to up to
// twice the capsule's reach past the gun's line. A hand further past than that, or round an end, takes it.
// Everything is in the gun's frame (+y to the muzzle, +z up), in units.
#include "ArmLogic.h"
#include "MathLogic.h"
#include <algorithm>
#include <cmath>

namespace ngvr::reload::well
{
    using math::Mat3;
    using math::Vec3;

    inline Vec3 Lerp(const Vec3& a, const Vec3& b, float t) { return math::Add(a, math::Scale(math::Sub(b, a), t)); }

    // The nearest points of the segments p1 to q1 and p2 to q2, as fractions along each.
    inline void Nearest(const Vec3& p1, const Vec3& q1, const Vec3& p2, const Vec3& q2, float& a_s, float& a_t)
    {
        constexpr float kTiny = 1e-8f;
        const Vec3 d1 = math::Sub(q1, p1), d2 = math::Sub(q2, p2), r = math::Sub(p1, p2);
        const float a = math::Dot(d1, d1), e = math::Dot(d2, d2), f = math::Dot(d2, r);
        if (a <= kTiny && e <= kTiny) { a_s = a_t = 0; return; }
        if (a <= kTiny) { a_s = 0; a_t = std::clamp(f / e, 0.0f, 1.0f); return; }
        const float c = math::Dot(d1, r);
        if (e <= kTiny) { a_t = 0; a_s = std::clamp(-c / a, 0.0f, 1.0f); return; }
        const float b = math::Dot(d1, d2), under = a * e - b * b;
        a_s = under > kTiny ? std::clamp((b * f - c * e) / under, 0.0f, 1.0f) : 0.0f;   // parallel: any point does, so the first
        a_t = (b * a_s + f) / e;
        if (a_t < 0) { a_t = 0; a_s = std::clamp(-c / a, 0.0f, 1.0f); }
        else if (a_t > 1) { a_t = 1; a_s = std::clamp((b - c) / a, 0.0f, 1.0f); }
    }

    struct Gun
    {
        Vec3  top;                      // where a seated magazine's top is
        Vec3  down{ 0, 0, -1 };         // a seated magazine's length, top to bottom (unit): the well's line, out of the gun
        float length = 8;               // a seated magazine's length, so the grip it fills runs from top to top + down * length
        bool  barrel = false;           // the slide and barrel's line is known
        Vec3  barrelFrom, barrelTo;
        float gripRadius = 1.5f, barrelRadius = 1.5f, magazineRadius = 0.5f;
        float catchRadius = 2.0f;       // how near the well's line an aligned magazine's top is taken into it; twice that keeps it there
        float alignDegrees = 20;        // how far from the well's line it may be turned and go in; twice that once it's past the mouth
        float straightenShare = 0.3f;   // it's straight on the line by this share of its length in
    };

    struct Placed
    {
        Vec3  top;          // where the magazine's top goes
        Mat3  turn;         // a turn to put on the left of its rotation, about its top
        bool  inWell = false;
        float depth = 0;    // in the well: how far its top is from seated, along the line
        float pushed = 0;   // out of it: how far the gun pushed it
        float along = 0, aside = 0, degrees = 0;   // where the hand had it against the well's line: up it from seated, off it, turned from it
    };

    // What the last call gave, for the next. Not known: the first, with nothing to go by.
    struct Memory
    {
        bool known = false, inWell = false;
        Vec3 top;
    };

    // a_top and a_axis: the held magazine's top and its length, top to bottom, where the hand has it.
    inline Placed Collide(const Gun& g, const Vec3& a_top, const Vec3& a_axis, const Memory& a_last = {})
    {
        Placed p;
        p.top = a_top;
        p.turn = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        const Vec3 axis = math::Normalized(a_axis);
        const Vec3 down = math::Normalized(g.down);
        const Vec3 fromTop = math::Sub(a_top, g.top);
        const float along = math::Dot(fromTop, down);   // 0 seated, length at the mouth
        const float aside = math::Length(math::Sub(fromTop, math::Scale(down, along)));
        const bool pastMouth = along < g.length;
        const float most = math::Rad(std::min(pastMouth ? 2 * g.alignDegrees : g.alignDegrees, 89.0f));
        const float cosine = std::clamp(math::Dot(axis, down), -1.0f, 1.0f);
        const bool aligned = cosine >= std::cos(most);
        p.along = along;
        p.aside = aside;
        p.degrees = math::Deg(std::acos(cosine));
        const float lastAlong = a_last.known ? math::Dot(math::Sub(a_last.top, g.top), down) : g.length;
        const bool cameUp = !a_last.known || a_last.inWell || lastAlong >= g.length - g.magazineRadius;   // in it, or at the mouth or below
        const float reach = a_last.inWell ? 2 * g.catchRadius : g.catchRadius;
        if (cameUp && aligned && aside <= reach && along <= g.length + g.catchRadius && along >= -g.catchRadius) {
            p.inWell = true;
            p.depth = std::max(along, 0.0f);
            p.top = math::Add(g.top, math::Scale(down, p.depth));
            const float in = g.length - p.depth;
            const float share = g.straightenShare > 0 && g.length > 0 ? std::clamp(in / (g.straightenShare * g.length), 0.0f, 1.0f) : 1.0f;
            if (share > 0) {
                const math::Quat whole = math::QuatOf(arm::TurnBetween(axis, down));
                p.turn = math::MatOf(math::Slerp(math::Quat{}, whole, share));
            }
            return p;
        }
        Vec3 top = a_top;
        const auto pushOut = [&](const Vec3& a_from, const Vec3& a_to, float a_radius) {
            const Vec3 bottom = math::Add(top, math::Scale(axis, g.length));
            float s = 0, t = 0;
            Nearest(top, bottom, a_from, a_to, s, t);
            const Vec3 offset = math::Sub(Lerp(top, bottom, s), Lerp(a_from, a_to, t));
            const float apart = math::Length(offset);
            Vec3 away;
            float out = 0;
            // The side it was on, if it was outside: so it can't be pushed or carried through to the other.
            bool sided = false;
            if (a_last.known && !a_last.inWell) {
                const Vec3 lastBottom = math::Add(a_last.top, math::Scale(axis, g.length));
                float ls = 0, lt = 0;
                Nearest(a_last.top, lastBottom, a_from, a_to, ls, lt);
                const Vec3 was = math::Sub(Lerp(a_last.top, lastBottom, ls), Lerp(a_from, a_to, lt));
                const float wasApart = math::Length(was);
                if (wasApart >= a_radius * 0.99f) {
                    away = math::Scale(was, 1.0f / wasApart);
                    const float onSide = math::Dot(offset, away);
                    const bool through = onSide < 0 && onSide > -2 * a_radius && t > 0 && t < 1;   // across the line, not round an end
                    if (apart >= a_radius && !through) return;
                    out = std::max(0.0f, a_radius - onSide);
                    sided = true;
                }
            }
            if (!sided && apart >= a_radius) return;
            if (!sided) {
                if (apart > 1e-4f) away = math::Scale(offset, 1.0f / apart);
                else {
                    // On the gun's line: out sideways from it, whichever way is across it.
                    const Vec3 line = math::Normalized(math::Sub(a_to, a_from));
                    away = math::Normalized(math::Cross(line, std::fabs(line.x) < 0.9f ? Vec3{ 1, 0, 0 } : Vec3{ 0, 1, 0 }));
                }
                out = a_radius - apart;
            }
            top = math::Add(top, math::Scale(away, out));
            p.pushed += out;
        };
        for (int pass = 0; pass < 2; ++pass) {   // out of one can be into the other
            pushOut(g.top, math::Add(g.top, math::Scale(down, g.length)), g.gripRadius + g.magazineRadius);
            if (g.barrel) pushOut(g.barrelFrom, g.barrelTo, g.barrelRadius + g.magazineRadius);
        }
        p.top = top;
        return p;
    }

    inline Memory Remember(const Placed& a_placed) { return { true, a_placed.inWell, a_placed.top }; }
}
