#pragma once
// all in the gun's frame: +y to the muzzle, +z up, in units
#include "ArmLogic.h"
#include "MathLogic.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <vector>

namespace ngvr::reload::well
{
    using math::Mat3;
    using math::Vec3;

    inline Vec3 Lerp(const Vec3& a, const Vec3& b, float t) { return math::Add(a, math::Scale(math::Sub(b, a), t)); }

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


    // a line down from the origin missed the 10mm magazine's upper half: it's 15.7 units with its origin mid-way
    struct Box3
    {
        Vec3 centre;
        Mat3 axes = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        Vec3 half;
    };

    inline Box3 BoxOf(const Vec3& a_lo, const Vec3& a_hi, const Mat3& a_turn, const Vec3& a_at, float a_scale = 1)
    {
        Box3 b;
        b.axes = a_turn;
        b.half = math::Scale(math::Sub(a_hi, a_lo), 0.5f * a_scale);
        b.centre = math::Add(a_at, math::Mul(a_turn, math::Scale(math::Add(a_lo, a_hi), 0.5f * a_scale)));
        return b;
    }

    inline float Reach(const Box3& b, const Vec3& a_axis)
    {
        return b.half.x * std::fabs(math::Dot(math::Column(b.axes, 0), a_axis)) + b.half.y * std::fabs(math::Dot(math::Column(b.axes, 1), a_axis)) +
               b.half.z * std::fabs(math::Dot(math::Column(b.axes, 2), a_axis));
    }

    inline int PartingAxes(const Box3& a, const Box3& b, Vec3 (&a_out)[15])
    {
        int n = 0;
        for (int i = 0; i < 3; ++i) a_out[n++] = math::Column(a.axes, i);
        for (int j = 0; j < 3; ++j) a_out[n++] = math::Column(b.axes, j);
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) {
                const Vec3 c = math::Cross(math::Column(a.axes, i), math::Column(b.axes, j));
                const float l = math::Length(c);
                if (l > 1e-3f) a_out[n++] = math::Scale(c, 1.0f / l);   // parallel edges: one of the boxes' own axes already does
            }
        return n;
    }

    inline bool Overlap(const Box3& a, const Box3& b)
    {
        Vec3 axes[15];
        const int n = PartingAxes(a, b, axes);
        const Vec3 d = math::Sub(b.centre, a.centre);
        for (int k = 0; k < n; ++k)
            if (std::fabs(math::Dot(d, axes[k])) >= Reach(a, axes[k]) + Reach(b, axes[k])) return false;
        return true;
    }

    // pushed back to the side it was clear on before, so it can't be pushed through the part
    inline Vec3 PushOut(const Box3& a_m, const Box3& a_g, const Box3* a_was, float a_gap)
    {
        if (!Overlap(a_m, a_g)) return {};
        Vec3 axes[15];
        float best = std::numeric_limits<float>::max();
        Vec3 move{};
        const auto consider = [&](const Vec3& a_axis, float a_side) {
            const float push = Reach(a_m, a_axis) + Reach(a_g, a_axis) + a_gap - a_side * math::Dot(math::Sub(a_g.centre, a_m.centre), a_axis);
            if (push < best) { best = push; move = math::Scale(a_axis, -a_side * push); }
        };
        if (a_was) {
            const int n = PartingAxes(*a_was, a_g, axes);
            const Vec3 d = math::Sub(a_g.centre, a_was->centre);
            for (int k = 0; k < n; ++k) {
                const float along = math::Dot(d, axes[k]);
                if (std::fabs(along) >= Reach(*a_was, axes[k]) + Reach(a_g, axes[k])) consider(axes[k], along >= 0 ? 1.0f : -1.0f);
            }
            if (best < std::numeric_limits<float>::max()) return move;
        }
        const int n = PartingAxes(a_m, a_g, axes);
        const Vec3 d = math::Sub(a_g.centre, a_m.centre);
        for (int k = 0; k < n; ++k) consider(axes[k], math::Dot(d, axes[k]) >= 0 ? 1.0f : -1.0f);
        return move;
    }

    // parts the seated cell overlaps are its slot or over it; kept, they'd push it out on its way in
    inline std::size_t DropSeatParts(std::vector<Box3>& a_parts, const Box3& a_seated)
    {
        const auto before = a_parts.size();
        std::erase_if(a_parts, [&](const Box3& a_part) { return Overlap(a_seated, a_part); });
        return before - a_parts.size();
    }

    // a rifle's long magazine hangs below the receiver: parts round the Handmade's 13.3-unit magazine's seat end 4.5 down
    inline float MouthAtParts(const Box3* a_parts, std::size_t a_count, const Box3& a_seated, const Vec3& a_top, const Vec3& a_down,
        const Vec3& a_lo, const Vec3& a_hi, const Vec3& a_ownDown, float a_scale)
    {
        const Vec3 down = math::Normalized(a_down);
        bool any = false;
        float low = 0;
        for (std::size_t i = 0; i < a_count; ++i) {
            if (!Overlap(a_seated, a_parts[i])) continue;
            const float reach = math::Dot(math::Sub(a_parts[i].centre, a_top), down) + Reach(a_parts[i], down);
            low = any ? std::max(low, reach) : reach;
            any = true;
        }
        if (!any) return 0;
        const Vec3 mid = math::Scale(math::Add(a_lo, a_hi), 0.5f), half = math::Scale(math::Sub(a_hi, a_lo), 0.5f);
        const float above = (-math::Dot(mid, a_ownDown) + std::fabs(half.x * a_ownDown.x) + std::fabs(half.y * a_ownDown.y) + std::fabs(half.z * a_ownDown.z)) * a_scale;
        return std::max(low + above, 0.0f);
    }

    struct Gun
    {
        Vec3  top;
        Vec3  down{ 0, 0, -1 };         // a seated magazine's length, top to bottom (unit): the well's line, out of the gun
        Vec3  ownDown{ 0, 0, -1 };      // the same in the magazine's own axes (unit): -z, unless it loads another way (the Pipe's, from the side)
        float length = 8;
        bool  barrel = false;
        Vec3  barrelFrom, barrelTo;
        float gripRadius = 1.5f, barrelRadius = 1.5f, magazineRadius = 0.5f;
        float catchRadius = 2.0f;       // how near the well's line an aligned magazine's top is taken into it; twice that keeps it there
        float alignDegrees = 20;        // how far from the well's line it may be turned and go in; twice that once it's past the mouth
        float straightenShare = 0.3f;
        // a box magazine goes in one way round; not for cells, which bCellEitherEnd and bCellAnyRoll draw in turned
        bool  straightenRoll = false;
        Mat3  seatedTurn = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        // cells are taken up to fCellCatchUnits above the mouth, before straightenShare begins, and slid down tilted without it
        bool  straightAtOnce = false;
        // the XM73's coil sits atop the gun, and coming in from the side its parts pushed it off
        bool  fromAnySide = false;
        // with parts, capsules go unused, top means the magazine's origin and length runs from seated to clear of the mouth
        const Box3* parts = nullptr;
        std::size_t partCount = 0;
        Vec3  magazineLo, magazineHi;   // the magazine's box in its own axes, about its origin
        float gap = 0.1f;
        float step = 0.5f;
        float letGo = 14;
        float mouth = 0;                // from MouthAtParts; 0 means length
    };

    inline const Vec3 kOwnDown{ 0, 0, -1 };

    // abs per side, not the diagonal's dot: signs differing across sides cancelled, the Minigun drum gave 4.2 units for 37.1
    inline float ExtentAlong(const Vec3& a_lo, const Vec3& a_hi, const Vec3& a_way)
    {
        const Vec3 d = math::Sub(a_hi, a_lo);
        return std::abs(d.x * a_way.x) + std::abs(d.y * a_way.y) + std::abs(d.z * a_way.z);
    }

    // not always -z: the Pipe's magazine lies on its side and runs out along -x (3.78 against 2.74)
    inline Vec3 FarthestFace(const Vec3& a_lo, const Vec3& a_hi)
    {
        const struct { float reach; Vec3 axis; } faces[]{
            { -a_lo.z, { 0, 0, -1 } }, { a_hi.z, { 0, 0, 1 } }, { -a_lo.x, { -1, 0, 0 } }, { a_hi.x, { 1, 0, 0 } }, { -a_lo.y, { 0, -1, 0 } }, { a_hi.y, { 0, 1, 0 } },
        };
        std::size_t best = 0;
        for (std::size_t i = 1; i < std::size(faces); ++i) if (faces[i].reach > faces[best].reach) best = i;
        return faces[best].axis;
    }

    // game magazines' origins sit in them or at the top (0.49 out at most); Combined Arms' AUG's is 15.6 out
    inline Vec3 HeldPoint(float a_units, const Vec3& a_lo, const Vec3& a_hi)
    {
        if (a_units <= 0) return {};
        const auto out = [](float a_lo, float a_hi) { return a_lo > 0 ? a_lo : a_hi < 0 ? -a_hi : 0.0f; };
        const Vec3 o{ out(a_lo.x, a_hi.x), out(a_lo.y, a_hi.y), out(a_lo.z, a_hi.z) };
        if (o.x * o.x + o.y * o.y + o.z * o.z <= a_units * a_units) return {};
        return { (a_lo.x + a_hi.x) * 0.5f, (a_lo.y + a_hi.y) * 0.5f, (a_lo.z + a_hi.z) * 0.5f };
    }

    struct Placed
    {
        Vec3  top;
        Mat3  turn;         // a turn to put on the left of its rotation, about its top
        Mat3  placedTurn;
        bool  inWell = false;
        float depth = 0;
        float pushed = 0;
        float along = 0, aside = 0, degrees = 0;
        float roll = 0;     // in degrees, from how it sits seated
    };

    struct Memory
    {
        bool known = false, inWell = false;
        Vec3 top;
        Mat3 turn = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
    };

    inline Vec3 MoveAgainst(const Gun& g, const Vec3& a_top, const Mat3& a_turn, const Memory& a_last)
    {
        constexpr int kMostSteps = 64;
        Vec3 at = a_last.known ? a_last.top : a_top;
        Mat3 turnWas = a_last.known ? a_last.turn : a_turn;
        if (!(math::Length(math::Sub(a_top, at)) <= g.letGo)) {
            bool clear = true;
            const Box3 there = BoxOf(g.magazineLo, g.magazineHi, a_turn, a_top);
            for (std::size_t k = 0; k < g.partCount && clear; ++k) clear = !Overlap(there, g.parts[k]);
            if (clear || !a_last.known) { at = a_top; turnWas = a_turn; }
        }
        const float step = std::max(g.step, 0.05f);
        for (int i = 0; i < kMostSteps; ++i) {
            const Vec3 to = math::Sub(a_top, at);
            const float far = math::Length(to);
            const bool last = far <= step;
            Vec3 next = last ? a_top : math::Add(at, math::Scale(to, step / far));
            const Box3 was = BoxOf(g.magazineLo, g.magazineHi, turnWas, at);
            for (int pass = 0; pass < 3; ++pass) {   // out of one can be into another
                bool moved = false;
                for (std::size_t k = 0; k < g.partCount; ++k) {
                    const Vec3 move = PushOut(BoxOf(g.magazineLo, g.magazineHi, a_turn, next), g.parts[k], &was, g.gap);
                    if (move.x != 0 || move.y != 0 || move.z != 0) { next = math::Add(next, move); moved = true; }
                }
                if (!moved) break;
            }
            const Box3 now = BoxOf(g.magazineLo, g.magazineHi, a_turn, next);
            for (std::size_t k = 0; k < g.partCount; ++k)
                if (Overlap(now, g.parts[k]) && !Overlap(was, g.parts[k])) { next = at; break; }
            const float moved = math::Length(math::Sub(next, at));
            at = next;
            turnWas = a_turn;
            if (last || moved < 1e-4f) break;
        }
        return at;
    }

    // so a near-symmetric cell can go in its far end first
    inline void EndForEnd(const Vec3& a_ownDown, const Vec3& a_middle, Mat3& a_turn, Vec3& a_origin)
    {
        const Vec3 d = math::Normalized(a_ownDown);
        Vec3 a = std::fabs(d.x) < 0.9f ? Vec3{ 1, 0, 0 } : Vec3{ 0, 1, 0 };
        a = math::Normalized(math::Sub(a, math::Scale(d, math::Dot(a, d))));
        const float v[3]{ a.x, a.y, a.z };
        Mat3 half;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) half.m[i][j] = 2 * v[i] * v[j] - (i == j ? 1.0f : 0.0f);
        const Vec3 middle = math::Add(a_origin, math::Mul(a_turn, a_middle));
        a_turn = math::Mul(a_turn, half);
        a_origin = math::Sub(middle, math::Mul(a_turn, a_middle));
    }

    // not always z: the Flamer's propellant tank, 7.3 by 13.3 by 7.2, is round about y
    inline int RoundAxis(const Vec3& a_lo, const Vec3& a_hi, float a_share)
    {
        const float e[3]{ a_hi.x - a_lo.x, a_hi.y - a_lo.y, a_hi.z - a_lo.z };
        int found = -1;
        for (int i = 0; i < 3; ++i) {
            const float a = e[(i + 1) % 3], b = e[(i + 2) % 3], wide = std::max(a, b);
            if (wide <= 0 || std::fabs(a - b) > a_share * wide || std::fabs(e[i] - wide) <= a_share * std::max(e[i], wide))
                continue;
            if (found >= 0)
                return -1;
            found = i;
        }
        return found;
    }

    // a round magazine looks the same at any roll; within 30 degrees of the length a roll changes nothing
    inline bool RollToWell(const Vec3& a_axis, const Vec3& a_ownDown, const Vec3& a_middle, const Vec3& a_wellDown, const Vec3& a_seatedAxis, bool a_eitherEnd,
        Mat3& a_turn, Vec3& a_origin)
    {
        const Vec3 a = math::Normalized(a_axis);
        const Vec3 across = math::Sub(a_ownDown, math::Scale(a, math::Dot(a_ownDown, a)));
        if (math::Length(across) < 0.5f * math::Length(a_ownDown))
            return false;
        const Vec3 u = math::Normalized(across);
        Mat3 turn = a_turn;
        if (a_eitherEnd && math::Dot(math::Mul(turn, a), a_seatedAxis) < 0) {   // a half turn about u: its length reversed, its own down kept
            const float v[3]{ u.x, u.y, u.z };
            Mat3 half;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) half.m[i][j] = 2 * v[i] * v[j] - (i == j ? 1.0f : 0.0f);
            turn = math::Mul(turn, half);
        }
        const Vec3 d = math::Mul(math::Transpose(turn), a_wellDown);
        const Vec3 flat = math::Sub(d, math::Scale(a, math::Dot(d, a)));
        if (math::Length(flat) < 0.5f * math::Length(d))
            return false;
        const Vec3 p = math::Normalized(flat);
        const float c = math::Dot(u, p), sn = math::Dot(a, math::Cross(u, p));
        const float v[3]{ a.x, a.y, a.z };
        const float k[3][3]{ { 0, -a.z, a.y }, { a.z, 0, -a.x }, { -a.y, a.x, 0 } };
        Mat3 roll;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) roll.m[i][j] = (i == j ? c : 0.0f) + (1 - c) * v[i] * v[j] + sn * k[i][j];
        const Vec3 middle = math::Add(a_origin, math::Mul(a_turn, a_middle));
        a_turn = math::Mul(turn, roll);
        a_origin = math::Sub(middle, math::Mul(a_turn, a_middle));
        return true;
    }

    inline Placed CollideTurned(const Gun& g, const Vec3& a_top, const Mat3& a_turn, const Memory& a_last = {})
    {
        Placed p;
        p.top = a_top;
        p.turn = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        p.placedTurn = a_turn;
        const Vec3 axis = math::Normalized(math::Mul(a_turn, g.ownDown));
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
        const float mouth = g.mouth > 0 ? std::min(g.mouth, g.length) : g.length;
        // only one that was in it or below the mouth is caught, not one pushed through the grip's side
        const bool cameUp = g.fromAnySide || !a_last.known || a_last.inWell || lastAlong >= mouth - g.magazineRadius;
        const float reach = a_last.inWell ? 2 * g.catchRadius : g.catchRadius;
        // the well is a hole in the parts: once in, it keeps to the line till out of the mouth
        const bool held = g.parts && a_last.known && a_last.inWell && pastMouth && along >= -g.catchRadius && aside <= g.letGo;
        if (held || (cameUp && aligned && aside <= reach && along <= g.length + g.catchRadius && along >= -g.catchRadius)) {
            p.inWell = true;
            p.depth = std::max(along, 0.0f);
            p.top = math::Add(g.top, math::Scale(down, p.depth));
            const float in = g.length - p.depth;
            const float share = g.straightAtOnce ? 1.0f : g.straightenShare > 0 && g.length > 0 ? std::clamp(in / (g.straightenShare * g.length), 0.0f, 1.0f) : 1.0f;
            const Mat3 straight = arm::TurnBetween(axis, down);
            const Mat3 rest = math::Mul(g.seatedTurn, math::Transpose(math::Mul(straight, a_turn)));
            p.roll = math::Deg(std::acos(std::clamp((rest.m[0][0] + rest.m[1][1] + rest.m[2][2] - 1) * 0.5f, -1.0f, 1.0f)));
            if (share > 0) {
                const math::Quat whole = math::QuatOf(g.straightenRoll || g.straightAtOnce ? math::Mul(g.seatedTurn, math::Transpose(a_turn)) : straight);
                p.turn = math::MatOf(math::Slerp(math::Quat{}, whole, share));
            }
            p.placedTurn = math::Mul(p.turn, a_turn);
            return p;
        }
        if (g.parts && g.partCount) {
            p.top = MoveAgainst(g, a_top, a_turn, a_last);
            p.pushed = math::Length(math::Sub(p.top, a_top));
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
            // kept to the side it was on, so it can't be pushed or carried through to the other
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

    inline Placed Collide(const Gun& g, const Vec3& a_top, const Vec3& a_axis, const Memory& a_last = {})
    {
        return CollideTurned(g, a_top, arm::TurnBetween(math::Normalized(g.ownDown), math::Normalized(a_axis)), a_last);
    }

    // every side, not just inside the box: that caught night sights, AKM magwells and receivers in 816 builds
    inline bool CopyOf(const Vec3& a_lo, const Vec3& a_hi, const Vec3& a_magLo, const Vec3& a_magHi, float a_slack)
    {
        const float longest = std::max({ a_magHi.x - a_magLo.x, a_magHi.y - a_magLo.y, a_magHi.z - a_magLo.z });
        if (!(longest > 0)) return false;
        const auto near = [&](float a, float b) { return std::fabs(a - b) <= a_slack; };
        return near(a_lo.x, a_magLo.x) && near(a_lo.y, a_magLo.y) && near(a_lo.z, a_magLo.z) &&
               near(a_hi.x, a_magHi.x) && near(a_hi.y, a_magHi.y) && near(a_hi.z, a_magHi.z);
    }

    inline Memory Remember(const Placed& a_placed) { return { true, a_placed.inWell, a_placed.top, a_placed.placedTurn }; }

    inline Memory Seated(const Vec3& a_top, const Mat3& a_turn) { return { true, true, a_top, a_turn }; }

    // all of a_offset at first, none at the mouth, so it neither jumps at the start nor leaving the well
    inline float PullBack(float a_along, float a_offset, float a_length)
    {
        if (a_offset == 0 || !std::isfinite(a_offset) || !std::isfinite(a_along) || !(a_length > a_offset)) return 0;
        return std::min(a_offset * std::clamp((a_length - a_along) / (a_length - a_offset), 0.0f, 1.0f), a_along);
    }
}
