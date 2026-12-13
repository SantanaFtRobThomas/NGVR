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

    // A mine, a knife or a dart ([Throw] bMinesWithoutPin, bThrownWeaponsWithoutPin): armed as it comes into the hand, no pin, no cooking
    // however long it's held; let go in front it's thrown, let go behind the back it goes back.
    void PinlessArmedAtOnce()
    {
        const Settings s;
        State st;
        Input in = Reaching(false);
        in.pinless = true;
        in.fuse = 0;   // Throw.cpp gives a pinless one no fuse to cook
        Update(st, in, s);
        in.onGrip = true;
        Step step = Update(st, in, s);
        CHECK(step.summon && !step.pin && st.stage == Stage::kArmed);
        in.atBack = false;
        in.dt = 1.0f;
        for (int i = 0; i < 20; ++i) {
            step = Update(st, in, s);
            CHECK(!step.cookedOff && !step.thrown && !step.tick);
        }
        // Swung and let go in front: thrown, no cooking to take off.
        in.dt = 0.011f;
        in.velocity = { 0, 6, 2 };
        Update(st, in, s);
        in.onGrip = false;
        step = Update(st, in, s);
        CHECK(step.thrown && !step.cancel && Length(step.velocity) > 1 && Near(step.budget, 0));
        CHECK(st.stage == Stage::kIdle);
        // Taken again and let go behind the back: put back, nothing thrown.
        in.atBack = true;
        Update(st, in, s);
        in.onGrip = true;
        CHECK(Update(st, in, s).summon);
        in.onGrip = false;
        step = Update(st, in, s);
        CHECK(step.cancel && !step.thrown && st.stage == Stage::kIdle);
        // With a pin, let go behind the back after it's out is a throw as before.
        Input pinned = Reaching(false);
        State p;
        Update(p, pinned, s);
        pinned.onGrip = true;
        Update(p, pinned, s);
        CHECK(p.stage == Stage::kHeld);
    }

    // [Throw] fCookFrom 2: the short fuses of the user's weapon test of 12 December start at the throw, held as long as you like.
    void ShortFusesStartAtTheThrow()
    {
        CHECK(FuseToCook(0.8f, 2) == 0);    // the Artillery Smoke Grenade, the Homing Beacon
        CHECK(FuseToCook(1.0f, 2) == 0);    // the Energy Relay
        CHECK(Near(FuseToCook(2.5f, 2), 2.5f) && Near(FuseToCook(5.5f, 2), 5.5f) && Near(FuseToCook(2, 2), 2));   // the frag, the stick grenades
        CHECK(Near(FuseToCook(0.8f, 0), 0.8f) && FuseToCook(0, 0) == 0);    // 0: every fuse cooks
        Settings s;
        State st;
        Input in;
        in.have = in.free = in.atBack = true;
        in.dt = 0.5f;
        in.fuse = FuseToCook(0.8f, 2);
        Update(st, in, s);   // the hand open first: the grip has to be a press
        in.onGrip = true;
        CHECK(Update(st, in, s).summon);
        in.atBack = false;
        in.lit = true;
        const Step armed = Update(st, in, s);
        CHECK(armed.pin && armed.budget == 0);
        in.lit = false;
        for (int i = 0; i < 20; ++i) CHECK(!Update(st, in, s).cookedOff);   // 10 s in the hand
        in.onGrip = false;
        CHECK(Update(st, in, s).thrown);
        CHECK(Near(FuseLeft(0.8f, st.budget, st.cooked), 0.8f));
    }

    // [Throw] fKnifeHoldFromBack: the two knives' boxes as the game read them (tbk3, tbk4), and other throwables' (tbc1, tbc6).
    void AKnifeByItsHandle()
    {
        float along = 99;
        CHECK(KnifeHoldAlong(Vec{ -2.0f, -12.8f, -0.2f }, Vec{ 2.0f, 12.8f, 0.2f }, 0.25f, along) && Near(along, -6.4f));
        CHECK(KnifeHoldAlong(Vec{ -1.3f, -12.0f, -2.6f }, Vec{ 1.3f, 14.2f, 2.6f }, 0.25f, along) && Near(along, -5.45f));
        CHECK(KnifeHoldAlong(Vec{ -1.3f, -12.0f, -2.6f }, Vec{ 1.3f, 14.2f, 2.6f }, 0.5f, along) && Near(along, 1.1f));
        along = 99;
        CHECK(!KnifeHoldAlong(Vec{ -3.2f, -3.9f, -3.4f }, Vec{ 3.8f, 4.0f, 3.4f }, 0.25f, along) && Near(along, 99));      // the Baseball Grenade
        CHECK(!KnifeHoldAlong(Vec{ -14.4f, -3.5f, -3.4f }, Vec{ 14.4f, 3.5f, 3.5f }, 0.25f, along) && Near(along, 99));   // long along x
        CHECK(!KnifeHoldAlong(Vec{ -1.4f, -6.3f, -1.4f }, Vec{ 1.4f, 7.9f, 2.5f }, 0.25f, along) && Near(along, 99));     // a dart (ChemBleedDart.nif)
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
        // Back off the floor: what went into it at a third, what went along it at the half; going away from it, as it was.
        const Vec off = OffSurface({ 4, 0, -9 }, { 0, 0, 1 }, 1.0f / 3, 0.5f);
        CHECK(Near(off.x, 2) && Near(off.y, 0) && Near(off.z, 3));
        CHECK(Near(OffSurface({ 4, 0, 9 }, { 0, 0, 1 }, 0.3f, 0.5f).z, 9));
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
    PinlessArmedAtOnce();
    ShortFusesStartAtTheThrow();
    AKnifeByItsHandle();
    FuseLeftAndSpeed();
    std::printf("throw tests passed\n");
    return 0;
}
