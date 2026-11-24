// ThrowTests.cpp - a throwable by hand: summoned behind the back, the pin pulled by the other hand, cooked, thrown or put back.
#include "ThrowLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

using namespace ngvr::throwing;

namespace
{
    bool Near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }

    Input Reaching(bool a_grip, bool a_atBack = true)
    {
        Input in;
        in.onGrip = a_grip;
        in.atBack = a_atBack;
        in.have = true;
        in.dt = 0.011f;
        in.fuse = 3.0f;
        return in;
    }

    void Zone()
    {
        const Back b;                         // over the shoulder (the user's choice, 2026-11-24)
        CHECK(AtBack(15, -15, 0, b));         // over the right shoulder, the eyes' height
        CHECK(AtBack(-15, -12, 8, b));        // over the left
        CHECK(AtBack(0, -20, -9, b));         // behind the neck
        CHECK(AtBack(20, -12, -24, b));       // on the shoulder
        CHECK(!AtBack(15, -5, 0, b));         // beside the head, not behind it
        CHECK(!AtBack(20, -12, -30, b));      // below the shoulders: the holsters' side
        CHECK(!AtBack(31, -26, -34, b));      // the user's reach of 18:59:43, behind the hip
        CHECK(!AtBack(15, -15, 35, b));       // far above
        CHECK(!AtBack(50, -15, 0, b));        // out to the side
        CHECK(!AtBack(NAN, -15, 0, b));
    }

    void SummonNeedsAPressThere()
    {
        const Settings s;
        State st;
        // Held from the start: not a press.
        CHECK(!Update(st, Reaching(true), s).summon);
        CHECK(st.stage == Stage::kIdle);
        CHECK(!Update(st, Reaching(false), s).summon);
        // Pressed in front, then moved behind still held: nothing.
        CHECK(!Update(st, Reaching(true, false), s).summon);
        CHECK(!Update(st, Reaching(true, true), s).summon);
        CHECK(!Update(st, Reaching(false), s).summon);
        // Pressed behind the back: it comes into the hand.
        CHECK(Update(st, Reaching(true), s).summon);
        CHECK(st.stage == Stage::kHeld);
    }

    void NoneToTake()
    {
        const Settings s;
        State st;
        Update(st, Reaching(false), s);
        Input in = Reaching(true);
        in.have = false;
        const Step step = Update(st, in, s);
        CHECK(!step.summon && step.none);
        CHECK(st.stage == Stage::kIdle);
        // A hand already holding something doesn't take one.
        Update(st, Reaching(false), s);
        in = Reaching(true);
        in.free = false;
        CHECK(!Update(st, in, s).summon);
    }

    void LetGoBeforeThePinPutsItBack()
    {
        const Settings s;
        State st;
        Update(st, Reaching(false), s);
        CHECK(Update(st, Reaching(true), s).summon);
        // Moving it about, held, does nothing.
        Input in = Reaching(true, false);
        for (int i = 0; i < 30; ++i) CHECK(!Update(st, in, s).thrown);
        in.onGrip = false;
        const Step step = Update(st, in, s);
        CHECK(step.cancel && !step.thrown);
        CHECK(st.stage == Stage::kIdle);
    }

    void ThePinTakenAndLetGoBeforeItsOut()
    {
        const Settings s;
        State st;
        Update(st, Reaching(false), s);
        Update(st, Reaching(true), s);
        Input in = Reaching(true, false);
        // The off-hand's grab too far off doesn't take it.
        in.offGrip = true;
        in.offDistanceCm = 30;
        Update(st, in, s);
        CHECK(st.stage == Stage::kHeld);
        in.offGrip = false;
        Update(st, in, s);
        // Near: taken.
        in.offGrip = true;
        in.offDistanceCm = 8;
        Update(st, in, s);
        CHECK(st.stage == Stage::kPinning);
        // Let go before pulling it far enough: back to held, the pin in.
        in.offDistanceCm = 12;
        Update(st, in, s);
        CHECK(st.stage == Stage::kPinning);
        in.offGrip = false;
        Update(st, in, s);
        CHECK(st.stage == Stage::kHeld);
        // Let go of the throwable now: it goes back.
        in.onGrip = false;
        CHECK(Update(st, in, s).cancel);
    }

    void PulledCookedThrown()
    {
        const Settings s;
        State st;
        Update(st, Reaching(false), s);
        Update(st, Reaching(true), s);
        Input in = Reaching(true, false);
        in.offGrip = true;
        in.offDistanceCm = 5;
        Update(st, in, s);
        in.offDistanceCm = 5 + s.pinPullCm;
        const Step pulled = Update(st, in, s);
        CHECK(pulled.pin);
        CHECK(Near(pulled.budget, 3.0f));
        CHECK(st.stage == Stage::kArmed);
        // A swing: the fastest frame leaves, whole past fullSpeed.
        in.offGrip = false;
        in.velocity = { 0, 2, 1 };
        Update(st, in, s);
        in.velocity = { 0, 6, 2 };
        Update(st, in, s);
        in.velocity = { 0, 4, 1 };
        Update(st, in, s);
        in.onGrip = false;
        const Step thrown = Update(st, in, s);
        CHECK(thrown.thrown && !thrown.cookedOff);
        CHECK(Near(thrown.velocity.y, 6) && Near(thrown.velocity.z, 2));
        CHECK(Near(thrown.cooked, 4 * 0.011f));
        CHECK(st.stage == Stage::kIdle);
    }

    // [Throw] fLightReachCm: the lighter's flame at the rag lights it with no grab of the off hand's, held or mid-pull alike.
    void LitByTheFlame()
    {
        const Settings s;
        State st;
        Update(st, Reaching(false), s);
        Update(st, Reaching(true), s);
        Input in = Reaching(true, false);
        CHECK(!Update(st, in, s).pin);
        CHECK(st.stage == Stage::kHeld);
        in.lit = true;
        const Step lit = Update(st, in, s);
        CHECK(lit.pin);
        CHECK(Near(lit.budget, 3.0f));
        CHECK(st.stage == Stage::kArmed);
        // Lit again while it burns: nothing more.
        CHECK(!Update(st, in, s).pin);
        // Let go before it's lit: back to the inventory, as before.
        State st2;
        Update(st2, Reaching(false), s);
        Update(st2, Reaching(true), s);
        Input gone = Reaching(false, false);
        gone.lit = true;
        CHECK(Update(st2, gone, s).cancel);
        CHECK(st2.stage == Stage::kIdle);
    }

    void ArmedAndLetGoSlowlyIsDropped()
    {
        const Settings s;
        State st;
        Update(st, Reaching(false), s);
        Update(st, Reaching(true), s);
        Input in = Reaching(true, false);
        in.offGrip = true;
        in.offDistanceCm = 5;
        Update(st, in, s);
        in.offDistanceCm = 20;
        CHECK(Update(st, in, s).pin);
        in.velocity = { 0, 0.1f, 0 };
        Update(st, in, s);
        in.onGrip = false;
        const Step step = Update(st, in, s);
        CHECK(step.thrown && !step.cancel);   // it can't go back with the pin out
        CHECK(Length(step.velocity) == 0);
    }

    void CooksOffInTheHand()
    {
        Settings s;
        State st;
        Update(st, Reaching(false), s);
        Update(st, Reaching(true), s);
        Input in = Reaching(true, false);
        in.fuse = 0.5f;
        in.offGrip = true;
        in.offDistanceCm = 5;
        Update(st, in, s);
        in.offDistanceCm = 20;
        CHECK(Update(st, in, s).pin);
        in.dt = 0.1f;
        bool off = false;
        unsigned ticks = 0;
        for (int i = 0; i < 10 && !off; ++i) {
            const Step step = Update(st, in, s);
            off = step.cookedOff;
            ticks += step.tick;
            if (off) CHECK(step.thrown && Length(step.velocity) == 0);
        }
        CHECK(off);
        CHECK(ticks >= 1);
        CHECK(st.stage == Stage::kIdle);
        // With a minimum, a short fuse burns that long in the hand.
        s.minCookSeconds = 2.0f;
        CHECK(Near(CookBudget(0.5f, s.minCookSeconds), 2.0f));
        CHECK(Near(CookBudget(0, 2.0f), 0));   // none: it goes off when it hits
    }

    void NoFuseNoCooking()
    {
        const Settings s;
        State st;
        Update(st, Reaching(false), s);
        Update(st, Reaching(true), s);
        Input in = Reaching(true, false);
        in.fuse = 0;
        in.offGrip = true;
        in.offDistanceCm = 5;
        Update(st, in, s);
        in.offDistanceCm = 20;
        Update(st, in, s);
        in.dt = 1.0f;
        for (int i = 0; i < 20; ++i) CHECK(!Update(st, in, s).cookedOff);
    }

    void FuseLeftAndSpeed()
    {
        CHECK(Near(FuseLeft(3, 3, 1), 2));
        CHECK(Near(FuseLeft(1.5f, 2.5f, 1.25f), 0.75f));
        CHECK(Near(FuseLeft(3, 3, 5), 0.01f));
        CHECK(Near(FuseLeft(3, 3, 0), 3));
        // Ease: a tenth at rest, whole at fullSpeed.
        CHECK(Near(Ease(0, 3), 0.1f));
        CHECK(Near(Ease(3, 3), 1));
        CHECK(Near(Ease(9, 3), 1));
        // Past maxSpeed is a glitch: nothing.
        Settings s;
        History h;
        Push(h, { 0, 50, 0 });
        CHECK(Length(Velocity(h, s)) == 0);
        // A glitch frame among a swing's: the fastest of the others.
        Push(h, { 0, 5, 0 });
        Push(h, { 0, 4, 0 });
        CHECK(Near(Velocity(h, s).y, 5));
        // The history keeps the last eight.
        h = {};
        for (int i = 0; i < 12; ++i) Push(h, { 0, static_cast<float>(i), 0 });
        CHECK(h.count == kHistoryFrames);
        CHECK(Near(h.v[0].y, 4));
        float yaw = 0, pitch = 0;
        CHECK(Angles({ 1, 1, 0 }, yaw, pitch) && Near(yaw, 0.7853982f) && Near(pitch, 0));
        CHECK(Angles({ 0, 1, 1 }, yaw, pitch) && Near(pitch, -0.7853982f));
        CHECK(!Angles({ 0, 0, 0 }, yaw, pitch));
    }
}

int main()
{
    Zone();
    SummonNeedsAPressThere();
    NoneToTake();
    LetGoBeforeThePinPutsItBack();
    ThePinTakenAndLetGoBeforeItsOut();
    PulledCookedThrown();
    LitByTheFlame();
    ArmedAndLetGoSlowlyIsDropped();
    CooksOffInTheHand();
    NoFuseNoCooking();
    FuseLeftAndSpeed();
    std::printf("throw tests passed\n");
    return 0;
}
