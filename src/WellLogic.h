#pragma once
// WellLogic.h - a held magazine against the gun ([Reload] bCollide), with no game in it. Tested in tests/WellTests.cpp.
//
// Measured ([Reload] bMeasureShapes), the gun is a box round each of its parts and the held magazine a box round its points; it can't
// enter a part except up the well (MoveAgainst, below). Otherwise the gun is two capsules: its grip, round the line a seated magazine fills, and its slide and barrel. The held magazine is a capsule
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
#include <cstddef>
#include <iterator>
#include <limits>
#include <vector>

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

    // ---- Boxes ([Reload] bMeasureShapes) ----
    // The gun as a box round each of its parts and the held magazine as the box round its points, each in its own axes, so a long or a
    // drum magazine is its own size. The 10mm's magazine is 15.7 units long with its origin in its middle (run shp6), so a line from its
    // origin down missed its upper half.

    // An oriented box: its middle, its axes as a turn's columns, and half its size along each.
    struct Box3
    {
        Vec3 centre;
        Mat3 axes = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        Vec3 half;
    };

    // The box a_lo to a_hi in a frame turned a_turn, its origin at a_at, scaled a_scale.
    inline Box3 BoxOf(const Vec3& a_lo, const Vec3& a_hi, const Mat3& a_turn, const Vec3& a_at, float a_scale = 1)
    {
        Box3 b;
        b.axes = a_turn;
        b.half = math::Scale(math::Sub(a_hi, a_lo), 0.5f * a_scale);
        b.centre = math::Add(a_at, math::Mul(a_turn, math::Scale(math::Add(a_lo, a_hi), 0.5f * a_scale)));
        return b;
    }

    // How far a box reaches from its middle along a unit axis.
    inline float Reach(const Box3& b, const Vec3& a_axis)
    {
        return b.half.x * std::fabs(math::Dot(math::Column(b.axes, 0), a_axis)) + b.half.y * std::fabs(math::Dot(math::Column(b.axes, 1), a_axis)) +
               b.half.z * std::fabs(math::Dot(math::Column(b.axes, 2), a_axis));
    }

    // The axes that can part two boxes: each one's three, and the cross of each pair. How many.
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

    // a_m out of a_g, as little as will do: along an axis a_was (where it was before) was clear of a_g on, back to that side, so it can't
    // be pushed through; with none (a_was was in it too, or there's no a_was), along the axis they overlap least on. The move: zero if
    // they're apart. a_gap is kept between them.
    inline Vec3 PushOut(const Box3& a_m, const Box3& a_g, const Box3* a_was, float a_gap)
    {
        if (!Overlap(a_m, a_g)) return {};
        Vec3 axes[15];
        float best = std::numeric_limits<float>::max();
        Vec3 move{};
        const auto consider = [&](const Vec3& a_axis, float a_side) {
            // How far a_m goes along -a_side * a_axis to leave a_g on a_side of it, a_gap apart.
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

    // [Reload] bSeatClearsParts, cells only: the parts the cell overlaps where it sits seated are the slot's own pieces, or a part whose box
    // reaches over the slot (the automatic plasma rifle's receiver, over its cell). Left out, they can't push it out of its slot on its way
    // in. a_parts keeps the rest, in order; the count left out.
    inline std::size_t DropSeatParts(std::vector<Box3>& a_parts, const Box3& a_seated)
    {
        const auto before = a_parts.size();
        std::erase_if(a_parts, [&](const Box3& a_part) { return Overlap(a_seated, a_part); });
        return before - a_parts.size();
    }

    // [Reload] bWellMouthAtParts: where the well opens. How far down its line from seated the magazine's origin is when its top has
    // just cleared the parts round its seat (the parts its seated box a_seated overlaps): 0 if none does. A pistol's grip holds its
    // magazine to the bottom, so this is about its length; a rifle's long magazine hangs below the receiver, and this is where the
    // receiver ends: the Handmade's 30-round magazine is 13.3 units long and the parts round its seat end 4.5 down (the user
    // couldn't reload it, 2026-11-16; in the harness, lined up 8 units down, hm0 never took it in and hm1 did). a_lo, a_hi its box
    // in its own axes, a_ownDown its way out.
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
        Vec3  top;                      // where a seated magazine's top is
        Vec3  down{ 0, 0, -1 };         // a seated magazine's length, top to bottom (unit): the well's line, out of the gun
        Vec3  ownDown{ 0, 0, -1 };      // the same in the magazine's own axes (unit): -z, unless it loads another way (the Pipe's, from the side)
        float length = 8;               // a seated magazine's length, so the grip it fills runs from top to top + down * length
        bool  barrel = false;           // the slide and barrel's line is known
        Vec3  barrelFrom, barrelTo;
        float gripRadius = 1.5f, barrelRadius = 1.5f, magazineRadius = 0.5f;
        float catchRadius = 2.0f;       // how near the well's line an aligned magazine's top is taken into it; twice that keeps it there
        float alignDegrees = 20;        // how far from the well's line it may be turned and go in; twice that once it's past the mouth
        float straightenShare = 0.3f;   // it's straight on the line by this share of its length in
        // [Reload] bWellStraightensRoll: by that share it's also rolled about the line to how it sits seated, seatedTurn (in the gun's
        // axes), not only its length straightened. A box magazine goes in one way round: WE2's WH-77 LSW's, which goes in from the
        // gun's left, was drawn going in a quarter turn about the line from its seat, its body 2 to 4 cm back and down of where it sits
        // (the user's weapon test of 10 December, 16:00:43). Not for a cell: bCellEitherEnd and bCellAnyRoll draw one in turned.
        bool  straightenRoll = false;
        Mat3  seatedTurn = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });
        // [Reload] bCellGoesInStraight: taken in, it's drawn as it sits seated at once (seatedTurn, its length and its roll), however
        // it's held and however far up the line it was taken. A cell is taken in up to fCellCatchUnits above its mouth, where the
        // share above hadn't begun: WE2's XM73's coil, taken 8 units up and 30 degrees turned, slid down the line tilted as it was
        // held (the user's weapon test of 12 December, 14:46:26: "it goes in at 45 degrees from the right").
        bool  straightAtOnce = false;
        // [Reload] bCellFromAnySide: taken in wherever the hand came from, not only coming down the line from beyond the mouth (cameUp
        // below). The XM73's coil sits on top of the gun; brought in from the side at the gun's height, it was pushed off the gun's parts
        // 3.6 to 12 units and never taken (the same test).
        bool  fromAnySide = false;
        // Measured: with these, the capsules aren't used. "top" above is then the magazine's origin, wherever that is in it, and length
        // how far it goes from seated to clear of the mouth.
        const Box3* parts = nullptr;    // the gun's parts, in its frame
        std::size_t partCount = 0;
        Vec3  magazineLo, magazineHi;   // the magazine's box in its own axes, about its origin
        float gap = 0.1f;               // kept between it and the parts
        float step = 0.5f;              // the most it moves at once on its way to the hand
        float letGo = 14;               // a hand this far from where the magazine is held back takes it at once, if it's clear there
        float mouth = 0;                // [Reload] bWellMouthAtParts: how far down the line it's taken in from (MouthAtParts); 0 = length
    };

    // A magazine's length, top to bottom, in its own axes, as most guns' are.
    inline const Vec3 kOwnDown{ 0, 0, -1 };

    // How long a box is along a way (unit length), in its own axes: each side's length times how much of the way runs along it. A way
    // slanted across two sides with signs that differ, as the Minigun's drum's (0.06 -0.86 0.51: back and up, as the game's reload
    // takes it out), counts both: the dot of the box's diagonal with it took one from the other, 4.2 units for the drum's 37.1.
    inline float ExtentAlong(const Vec3& a_lo, const Vec3& a_hi, const Vec3& a_way)
    {
        const Vec3 d = math::Sub(a_hi, a_lo);
        return std::abs(d.x * a_way.x) + std::abs(d.y * a_way.y) + std::abs(d.z * a_way.z);
    }

    // The way a magazine runs from its origin, from its box in its own axes: towards the face farthest from the origin. A box magazine
    // runs down from its top (-z: the 10mm's reaches 14.95 down against 3.86 up); the Pipe's, on its side, runs out along -x (3.78 against
    // 2.74, magpose's pmag-facts.txt and run pp2). Ties go to -z, then the order below.
    inline Vec3 FarthestFace(const Vec3& a_lo, const Vec3& a_hi)
    {
        const struct { float reach; Vec3 axis; } faces[]{
            { -a_lo.z, { 0, 0, -1 } }, { a_hi.z, { 0, 0, 1 } }, { -a_lo.x, { -1, 0, 0 } }, { a_hi.x, { 1, 0, 0 } }, { -a_lo.y, { 0, -1, 0 } }, { a_hi.y, { 0, 1, 0 } },
        };
        std::size_t best = 0;
        for (std::size_t i = 1; i < std::size(faces); ++i) if (faces[i].reach > faces[best].reach) best = i;
        return faces[best].axis;
    }

    // [Reload] fHeldAtMiddleUnits: the point of a magazine the reload holds it by, turns it about and runs up the well, in its own axes,
    // from its box: its origin, 0, which on the game's guns is in it or at its top (0.49 units out at most, the Chinese Grenade
    // Launcher's), or the box's middle where the origin is more than a_units outside it (Combined Arms' Steyr AUG's, 15.6 in front of
    // it). a_units 0: always the origin.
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
        Vec3  top;          // where the magazine's top goes
        Mat3  turn;         // a turn to put on the left of its rotation, about its top
        Mat3  placedTurn;   // its rotation after that turn
        bool  inWell = false;
        float depth = 0;    // in the well: how far its top is from seated, along the line
        float pushed = 0;   // out of it: how far the gun pushed it
        float along = 0, aside = 0, degrees = 0;   // where the hand had it against the well's line: up it from seated, off it, turned from it
        float roll = 0;     // in the well: how far the hand has it rolled about the line from how it sits seated, in degrees
    };

    // What the last call gave, for the next. Not known: the first, with nothing to go by.
    struct Memory
    {
        bool known = false, inWell = false;
        Vec3 top;
        Mat3 turn = math::FromColumns({ 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 });   // measured: its rotation
    };

    // Measured: the held magazine on its way from where it was to where the hand has it, a_step at a time, pushed out of each part it
    // meets back to the side it was on (PushOut). A step that would still leave it in a part it wasn't in goes nowhere. Where it ends up,
    // turned as the hand has it.
    inline Vec3 MoveAgainst(const Gun& g, const Vec3& a_top, const Mat3& a_turn, const Memory& a_last)
    {
        constexpr int kMostSteps = 64;
        Vec3 at = a_last.known ? a_last.top : a_top;
        Mat3 turnWas = a_last.known ? a_last.turn : a_turn;
        if (!(math::Length(math::Sub(a_top, at)) <= g.letGo)) {
            // The hand far from where it's held back: it goes to the hand if it's clear of the gun there, and stays held back if not.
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

    // [Reload] bCellEitherEnd: a magazine turned end for end about its middle, so a near-symmetric cell can go in its far end first.
    // a_turn and a_origin: its rotation and origin on the gun's frame; a_middle: its middle in its own axes. The turn is half a turn about
    // an axis across a_ownDown, so its own down comes out reversed and its middle stays where it was.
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

    // A round magazine's length: the own axis (0 x, 1 y, 2 z) its box is round about, its other two widths within a_share of each other
    // and its own more than a_share off them; -1 for none, or more than one (a cube). The Flamer's propellant tank, 7.3 by 13.3 by 7.2 in
    // its axes (the user's log, 2026-11-22 23:35), is round about y; the Gatling Laser's core, 5.4 by 5.4 by 14.3, about z.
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

    // A round magazine looks the same at any roll about its length: a_turn (its own axes into the gun's) and a_origin turned about the
    // line along a_axis through a_middle (both in its own axes) to the roll that brings its own down nearest the well's line, a_wellDown.
    // With a_eitherEnd, first end for end when its length points against a_seatedAxis (its length seated, in the gun's axes). False,
    // and nothing changed, when its own down runs within 30 degrees of its length (a roll changes nothing) or the well's line does.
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
        const Vec3 d = math::Mul(math::Transpose(turn), a_wellDown);   // the well's line in its own axes
        const Vec3 flat = math::Sub(d, math::Scale(a, math::Dot(d, a)));
        if (math::Length(flat) < 0.5f * math::Length(d))
            return false;
        const Vec3 p = math::Normalized(flat);
        const float c = math::Dot(u, p), sn = math::Dot(a, math::Cross(u, p));
        const float v[3]{ a.x, a.y, a.z };
        const float k[3][3]{ { 0, -a.z, a.y }, { a.z, 0, -a.x }, { -a.y, a.x, 0 } };
        Mat3 roll;   // about a, from u to p
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) roll.m[i][j] = (i == j ? c : 0.0f) + (1 - c) * v[i] * v[j] + sn * k[i][j];
        const Vec3 middle = math::Add(a_origin, math::Mul(a_turn, a_middle));
        a_turn = math::Mul(turn, roll);
        a_origin = math::Sub(middle, math::Mul(a_turn, a_middle));
        return true;
    }

    // a_top and a_turn: the held magazine's top and its rotation where the hand has it, its length along a_turn * g.ownDown.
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
        const float mouth = g.mouth > 0 ? std::min(g.mouth, g.length) : g.length;   // bWellMouthAtParts: where the gun's parts end
        const bool cameUp = g.fromAnySide || !a_last.known || a_last.inWell || lastAlong >= mouth - g.magazineRadius;   // in it, or at the mouth or below
        const float reach = a_last.inWell ? 2 * g.catchRadius : g.catchRadius;
        // Measured, the well is a hole in the gun's parts: once in, it stays on the line until its top is out of the mouth, however it's
        // turned, unless the hand goes right off.
        const bool held = g.parts && a_last.known && a_last.inWell && pastMouth && along >= -g.catchRadius && aside <= g.letGo;
        if (held || (cameUp && aligned && aside <= reach && along <= g.length + g.catchRadius && along >= -g.catchRadius)) {
            p.inWell = true;
            p.depth = std::max(along, 0.0f);
            p.top = math::Add(g.top, math::Scale(down, p.depth));
            const float in = g.length - p.depth;
            const float share = g.straightAtOnce ? 1.0f : g.straightenShare > 0 && g.length > 0 ? std::clamp(in / (g.straightenShare * g.length), 0.0f, 1.0f) : 1.0f;
            const Mat3 straight = arm::TurnBetween(axis, down);
            const Mat3 rest = math::Mul(g.seatedTurn, math::Transpose(math::Mul(straight, a_turn)));   // what's left once straight: about the line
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

    // The same with its length, a_axis, in place of its rotation: turned the least way from g.ownDown.
    inline Placed Collide(const Gun& g, const Vec3& a_top, const Vec3& a_axis, const Memory& a_last = {})
    {
        return CollideTurned(g, a_top, arm::TurnBetween(math::Normalized(g.ownDown), math::Normalized(a_axis)), a_last);
    }

    // [Reload] bHideMagazineCopies: a part of the gun outside its magazine is a copy of it when its box, in the magazine's axes, is the
    // seated magazine's: every side within a_slack of the magazine's. The MK18's Quick magazines carry a second magazine on WeaponExtra3,
    // MagSecond, its box the same as Mag's on WeaponMagazine to 0.05 units, for the game's reload to swap in: left there, it showed in
    // the gun with the magazine out (the user's weapon test of 10 December, 16:05:03). Only inside the box, or most of its length, took
    // in parts that aren't the magazine in 816 builds of the user's guns (copysweep): the M1911's and TT-33's night sights (0.7 and 1.3
    // off at a side), Combined Arms' AKM magwells, the Gamma Gun's glow, the Mk.76's receiver.
    inline bool CopyOf(const Vec3& a_lo, const Vec3& a_hi, const Vec3& a_magLo, const Vec3& a_magHi, float a_slack)
    {
        const float longest = std::max({ a_magHi.x - a_magLo.x, a_magHi.y - a_magLo.y, a_magHi.z - a_magLo.z });
        if (!(longest > 0)) return false;
        const auto near = [&](float a, float b) { return std::fabs(a - b) <= a_slack; };
        return near(a_lo.x, a_magLo.x) && near(a_lo.y, a_magLo.y) && near(a_lo.z, a_magLo.z) &&
               near(a_hi.x, a_magHi.x) && near(a_hi.y, a_magHi.y) && near(a_hi.z, a_magHi.z);
    }

    inline Memory Remember(const Placed& a_placed) { return { true, a_placed.inWell, a_placed.top, a_placed.placedTurn }; }

    // A magazine sitting in the gun, as the last call would have left it: so the next takes it up the well.
    inline Memory Seated(const Vec3& a_top, const Mat3& a_turn) { return { true, true, a_top, a_turn }; }

    // [Reload] bPullOut: a magazine pulled out of the well by a hand that took it a_offset further out along the line than it sits
    // (negative: further in). How far back up the line to put it from where the hand would have it, a_along out from seated (negative:
    // down it): all of a_offset as the hand takes it, so it starts where it sat, and none once the hand is where it would have it at the
    // mouth, a_length out, so it has caught up with the hand as it leaves the well, without a jump either way. Never further in than it sat.
    inline float PullBack(float a_along, float a_offset, float a_length)
    {
        if (a_offset == 0 || !std::isfinite(a_offset) || !std::isfinite(a_along) || !(a_length > a_offset)) return 0;
        return std::min(a_offset * std::clamp((a_length - a_along) / (a_length - a_offset), 0.0f, 1.0f), a_along);
    }
}
