// HighlightTests.cpp - [Grab] bHighlight: what's lit follows the hands, once per thing, and steps aside for the game's own targets; the
// colour goes back only while it's still ours.
#include "HighlightLogic.h"
#include <cstdio>
#include <cstdlib>
using namespace ngvr::highlight;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Has(const std::array<Key, 2>& a_keys, Key a_key) { return a_keys[0] == a_key || a_keys[1] == a_key; }
    int Count(const std::array<Key, 2>& a_keys) { return (a_keys[0] != 0) + (a_keys[1] != 0); }
}

int main()
{
    const Key a = 0x1000, b = 0x2000, c = 0x3000;

    // Nothing wanted, nothing lit: nothing to do.
    {
        const Plan p = PlanFor({ 0, 0 }, { 0, 0 }, false);
        CHECK(Count(p.stop) == 0 && Count(p.start) == 0);
    }
    // One hand on a thing lights it.
    {
        const Plan p = PlanFor({ a, 0 }, { 0, 0 }, false);
        CHECK(Count(p.stop) == 0 && Count(p.start) == 1 && Has(p.start, a));
    }
    // Both hands on the same thing light it once.
    {
        const Plan p = PlanFor({ a, a }, { 0, 0 }, false);
        CHECK(Count(p.start) == 1 && Has(p.start, a));
        const Plan kept = PlanFor({ a, a }, { a, 0 }, false);
        CHECK(Count(kept.stop) == 0 && Count(kept.start) == 0);
    }
    // Already lit: kept, whichever slot it's in.
    {
        const Plan p = PlanFor({ 0, a }, { a, 0 }, false);
        CHECK(Count(p.stop) == 0 && Count(p.start) == 0);
    }
    // The hand moves to another thing: the old one stops, the new one starts.
    {
        const Plan p = PlanFor({ b, 0 }, { a, 0 }, false);
        CHECK(Count(p.stop) == 1 && Has(p.stop, a));
        CHECK(Count(p.start) == 1 && Has(p.start, b));
    }
    // Two hands on two things, one changing: only that one changes.
    {
        const Plan p = PlanFor({ a, c }, { a, b }, false);
        CHECK(Count(p.stop) == 1 && Has(p.stop, b));
        CHECK(Count(p.start) == 1 && Has(p.start, c));
    }
    // The hands want nothing: everything lit stops.
    {
        const Plan p = PlanFor({ 0, 0 }, { a, b }, false);
        CHECK(Count(p.stop) == 2 && Has(p.stop, a) && Has(p.stop, b) && Count(p.start) == 0);
    }
    // The game has targets of its own: what's lit stops and nothing starts, even what the hands still want.
    {
        const Plan p = PlanFor({ a, b }, { a, 0 }, true);
        CHECK(Count(p.stop) == 1 && Has(p.stop, a) && Count(p.start) == 0);
        const Plan idle = PlanFor({ a, 0 }, { 0, 0 }, true);
        CHECK(Count(idle.stop) == 0 && Count(idle.start) == 0);
    }

    // The colour goes back only while ours is what's there.
    {
        const Override ours{ true, { 0.0f, 0.25f, 1.0f } };
        CHECK(ShouldRestore(ours, ours));
        CHECK(!ShouldRestore(Override{ false, { 0.0f, 0.25f, 1.0f } }, ours));   // the game cleared it
        CHECK(!ShouldRestore(Override{ true, { 1.0f, 1.0f, 1.0f } }, ours));     // the game set its own
    }

    // The colour handed over: scaled by the intensity, held to 0 to 1.
    {
        const float blue[3]{ 0.0f, 0.25f, 1.0f };
        const auto s = Scaled(blue, 0.8f);
        CHECK(s[0] == 0.0f && s[1] == 0.25f * 0.8f && s[2] == 0.8f);
        const float bright[3]{ 2.0f, -1.0f, 0.5f };
        const auto t = Scaled(bright, 1.0f);
        CHECK(t[0] == 1.0f && t[1] == 0.0f && t[2] == 0.5f);
    }

    std::printf("HighlightTests passed\n");
    return 0;
}
