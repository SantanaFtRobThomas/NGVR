// PlanckTests.cpp - what NGVR took from PLANCK as code (PlanckLogic.h).
#include "PlanckLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr::planck;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a_a, float a_b, float a_tolerance = 1e-4f) { return std::fabs(a_a - a_b) <= a_tolerance; }
}

int main()
{
    {   // PLANCK's numbers: 0.45 across, 0.35 up and down, 0.9 a joint, 8 joints.
        const Vec hand{ 2, -4, 1 };
        const Vec held = YankSpeedChange(hand, 0, 0.45f, 0.35f, 0.35f, 0.9f, 8);
        CHECK(Near(held.x, 0.9f) && Near(held.y, -1.8f) && Near(held.z, 0.35f));
        const Vec two = YankSpeedChange(hand, 2, 0.45f, 0.35f, 0.35f, 0.9f, 8);
        CHECK(Near(two.x, 0.9f * 0.81f) && Near(two.y, -1.8f * 0.81f) && Near(two.z, 0.35f * 0.81f));
        const Vec down = YankSpeedChange({ 0, 0, -2 }, 0, 0.45f, 0.35f, 0.5f, 0.9f, 8);
        CHECK(Near(down.z, -1.0f));
        const Vec far = YankSpeedChange(hand, 9, 0.45f, 0.35f, 0.35f, 0.9f, 8);
        CHECK(far.x == 0 && far.y == 0 && far.z == 0);
        const Vec none = YankSpeedChange(hand, -1, 0.45f, 0.35f, 0.35f, 0.9f, 8);
        CHECK(none.x == 0 && none.y == 0 && none.z == 0);
    }
    {   // A yank is faster than the least, not at it.
        CHECK(Near(BottomRingRise(0.543f, 0.257f, 0.257f, 0.25f), 0.543f));             // the same ring: where it was
        CHECK(Near(BottomRingRise(0.543f, 0.257f, 0.2f, 0.25f), 0.2f * 0.543f / 0.257f)); // pulled in a little: on the slope
        CHECK(Near(BottomRingRise(0.543f, 0.257f, 0.093f, 0.25f), 0.293f));              // pulled in far: down 0.25 at most
        CHECK(Near(BottomRingRise(0.543f, 0, 0.1f, 0.25f), 0.543f));
        CHECK(IsYank(4.1f, 4));
        CHECK(!IsYank(4, 4));
        CHECK(!IsYank(0, 4));
    }
    {   // A foot held 3 along its bone's x: on its animated place, nothing; the bone turned a quarter about z, the point swings to y.
        const Vec axes[3]{ { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
        const Vec on = BoneDisplacement({ 13, 0, 5 }, { 3, 0, 0 }, { 10, 0, 5 }, axes);
        CHECK(Near(on.x, 0) && Near(on.y, 0) && Near(on.z, 0));
        const Vec turned[3]{ { 0, 1, 0 }, { -1, 0, 0 }, { 0, 0, 1 } };
        const Vec off = BoneDisplacement({ 13, 0, 5 }, { 3, 0, 0 }, { 10, 0, 5 }, turned);
        CHECK(Near(off.x, 3) && Near(off.y, -3) && Near(off.z, 0));
        CHECK(IsFootYank(22.5f, 22));
        CHECK(!IsFootYank(22, 22));
    }
    {   // Fallout 4's settings: 1Mass 20 (Fallout4.esm), damage 1, speed base 1, mult 0.0001, least 500.
        CHECK(Near(ThrownDamage(0.2f, 650, 20, 1, 0, 1, 0.0001f, 500), 0.01f * 1.065f));      // a bowling ball, fast
        CHECK(Near(ThrownDamage(10, 250, 20, 1, 0, 1, 0.0001f, 500), 0.5f * 0.525f));         // light and slow
        CHECK(Near(ThrownDamage(70, 249, 20, 1, 5, 1, 0.0001f, 500), 5 * (0.498f + 0.0249f))); // a typewriter, slow
        CHECK(Near(ThrownDamage(70, 854, 20, 1, 5, 1, 0.0001f, 500), 5 * 1.0854f));            // fast: the game's own
        CHECK(ThrownDamage(0, 650, 20, 1, 0, 1, 0.0001f, 500) == 0);
        CHECK(ThrownDamage(5, 0, 20, 1, 0, 1, 0.0001f, 500) == 0);
        CHECK(ThrownDamage(5, 650, 0, 1, 0, 1, 0.0001f, 500) == 0);
    }
    {   // Aggression at PLANCK's settings, stepped at 0.1 s.
        const AggressionSettings set;
        const auto held = [](float a_now) { AggressionInput in; in.now = a_now; in.dt = 0.1f; in.interacted = true; in.canBump = true; return in; };
        {   // Held: somewhat miffed past 0.5 s with a bump at once, the next 2 s later; very miffed past 4.5; the alarm past 9.
            Aggression a;
            float t = 0;
            int bumps = 0, firstBump = -1, steps = 0;
            bool assault = false;
            while (!assault && steps < 200) {
                t += 0.1f;
                ++steps;
                const auto out = StepAggression(a, set, held(t));
                if (out.bump && firstBump < 0) firstBump = steps;
                bumps += out.bump;
                assault = out.assault;
            }
            CHECK(firstBump == 6);                       // 0.6 s
            CHECK(assault && steps == 91);               // 9.1 s
            CHECK(a.mood == Mood::kVeryMiffed);
            CHECK(bumps == 5);                           // 0.6, 2.7, 4.8 (very miffed now), 6.9, 9.0
            AfterAssault(a, false);
            CHECK(a.mood == Mood::kVeryMiffed);          // the alarm didn't take: asked again
            CHECK(StepAggression(a, set, held(t + 0.1f)).assault);
            AfterAssault(a, true);
            CHECK(a.mood == Mood::kAssaulted);
        }
        {   // Not while in furniture when somewhat miffed; very miffed, it bumps them out of it.
            Aggression a;
            auto in = held(0.6f);
            in.inFurniture = true;
            a.accumulated = 0.5f;
            CHECK(!StepAggression(a, set, in).bump && a.mood == Mood::kSomewhatMiffed);
            a.accumulated = 4.5f;
            in.now = 0.7f;
            const auto out = StepAggression(a, set, in);
            CHECK(a.mood == Mood::kVeryMiffed && out.bump && out.bumpLeavesFurniture);
        }
        {   // A knock-down from normal: 10 at once, past all three, so the alarm in the same step.
            Aggression a;
            AggressionInput in;
            in.now = 1;
            in.ragdolled = true;
            CHECK(StepAggression(a, set, in).assault && a.mood == Mood::kVeryMiffed && Near(a.accumulated, 10));
        }
        {   // Shoves: 2.5 each, three very miffed, the fourth the alarm.
            Aggression a;
            AggressionInput in;
            in.shoved = true;
            for (int i = 1; i <= 3; ++i) {
                in.now = static_cast<float>(i);
                CHECK(!StepAggression(a, set, in).assault);
            }
            CHECK(a.mood == Mood::kVeryMiffed && Near(a.accumulated, 7.5f));
            in.now = 4;
            CHECK(StepAggression(a, set, in).assault);
        }
        {   // It goes back down only 10 s after the last, a second a second; 20 at most; nothing adds up when exempt.
            Aggression a;
            AggressionInput in;
            for (int i = 0; i < 10; ++i) { in.now = static_cast<float>(i); in.shoved = true; StepAggression(a, set, in); }
            CHECK(Near(a.accumulated, 20));
            in.shoved = false;
            in.dt = 1;
            in.now = 18.9f;
            StepAggression(a, set, in);
            CHECK(Near(a.accumulated, 20));
            in.now = 19;
            StepAggression(a, set, in);
            CHECK(Near(a.accumulated, 19));
            Aggression b;
            in.exempt = true;
            in.shoved = true;
            StepAggression(b, set, in);
            CHECK(b.accumulated == 0 && b.mood == Mood::kNormal);
        }
        {   // Hostile already: nothing; once it isn't, back to normal from nothing.
            Aggression a;
            AggressionInput in;
            in.now = 1;
            in.hostile = true;
            in.ragdolled = true;
            const auto out = StepAggression(a, set, in);
            CHECK(!out.assault && !out.bump && a.mood == Mood::kHostile);
            in.hostile = false;
            in.ragdolled = false;
            in.now = 2;
            StepAggression(a, set, in);
            CHECK(a.mood == Mood::kNormal && a.accumulated == 0);
        }
        {   // Assaulted: forgiven 1600 units away, never at 0.
            Aggression a;
            a.mood = Mood::kAssaulted;
            a.accumulated = 12;
            AggressionInput in;
            in.now = 1;
            in.hostile = true;
            in.distance = 1599;
            CHECK(!StepAggression(a, set, in).forgive && a.mood == Mood::kAssaulted);
            in.distance = 1600;
            CHECK(StepAggression(a, set, in).forgive && a.mood == Mood::kNormal && a.accumulated == 0);
            AggressionSettings never = set;
            never.forgiveDistance = 0;
            a.mood = Mood::kAssaulted;
            in.distance = 100000;
            CHECK(!StepAggression(a, never, in).forgive && a.mood == Mood::kAssaulted);
        }
    }
    {   // SolvePlanarYaw: a set turned 30 degrees counter-clockwise about the origin and moved (5, -3) is fitted back exactly.
        const Vec rest[]{ { 10, 0, 1 }, { 0, 20, 2 }, { -15, -5, 3 }, { 4, -12, 0 } };
        const float yaw = 30 * 3.14159265f / 180, c = std::cos(yaw), s = std::sin(yaw);
        Vec phys[4];
        for (int i = 0; i < 4; ++i) phys[i] = { c * rest[i].x - s * rest[i].y + 5, s * rest[i].x + c * rest[i].y - 3, rest[i].z + 40 };
        const float w[]{ 1, 1, 1, 1 };
        const auto fit = SolvePlanarYaw(rest, phys, w);
        CHECK(fit.fitted && Near(fit.yaw, yaw, 1e-4f) && Near(fit.offset.x, 5, 1e-3f) && Near(fit.offset.y, -3, 1e-3f) && fit.offset.z == 0);
        // Moved only: no turn, the move itself.
        Vec moved[4];
        for (int i = 0; i < 4; ++i) moved[i] = { rest[i].x - 7, rest[i].y + 2, rest[i].z };
        const auto only = SolvePlanarYaw(rest, moved, w);
        CHECK(Near(only.yaw, 0, 1e-5f) && Near(only.offset.x, -7, 1e-4f) && Near(only.offset.y, 2, 1e-4f));
        // One point pulled far, its weight 0: as if it weren't there.
        Vec pulled[4]{ moved[0], moved[1], moved[2], { 200, 200, 0 } };
        const float w3[]{ 1, 1, 1, 0 };
        const auto weighed = SolvePlanarYaw(rest, pulled, w3);
        CHECK(Near(weighed.offset.x, -7, 1e-3f) && Near(weighed.offset.y, 2, 1e-3f));
        // Sizes that differ, or no weight: not fitted.
        CHECK(!SolvePlanarYaw(std::span<const Vec>(rest, 3), phys, w).fitted);
        const float none[]{ 0, 0, 0, 0 };
        CHECK(!SolvePlanarYaw(rest, phys, none).fitted);
    }
    std::printf("PlanckTests: all passed\n");
    return 0;
}
