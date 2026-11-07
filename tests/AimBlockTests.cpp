// AimBlockTests.cpp - the aim block keeps whole presses from the game, and never half of one.
#include "AimBlockLogic.h"
#include <cstdio>
#include <cstdlib>
using namespace ngvr::aimblock;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    {   // A gun drawn: the press, its hold and its release are all swallowed.
        Gate g;
        CHECK(Swallow(g, true, true, true, true));
        CHECK(Swallow(g, true, false, true, true));
        CHECK(Swallow(g, false, false, true, true));
        CHECK(g.state == Gate::State::kIdle);
    }
    {   // Fists or a melee weapon: it blocks, so all of it passes.
        Gate g;
        CHECK(!Swallow(g, true, true, false, true));
        CHECK(!Swallow(g, true, false, false, true));
        CHECK(!Swallow(g, false, false, false, true));
    }
    {   // The setting off: a gun aims as the game has it.
        Gate g;
        CHECK(!Swallow(g, true, true, true, false));
        CHECK(!Swallow(g, false, false, true, false));
    }
    {   // A gun drawn mid-hold: the hold that passed goes on passing, and its release reaches the game.
        Gate g;
        CHECK(!Swallow(g, true, true, false, true));
        CHECK(!Swallow(g, true, false, true, true));
        CHECK(!Swallow(g, false, false, true, true));
        CHECK(Swallow(g, true, true, true, true));   // the next press is a gun's
    }
    {   // Put away mid-hold: the swallowed hold stays swallowed to its release.
        Gate g;
        CHECK(Swallow(g, true, true, true, true));
        CHECK(Swallow(g, true, false, false, true));
        CHECK(Swallow(g, false, false, false, true));
        CHECK(!Swallow(g, true, true, false, true));
    }
    {   // A release lost to a menu: the next fresh press starts again.
        Gate g;
        CHECK(Swallow(g, true, true, true, true));
        CHECK(!Swallow(g, true, true, false, true));
        CHECK(g.state == Gate::State::kPassing);
    }
    {   // A release with nothing before it passes.
        Gate g;
        CHECK(!Swallow(g, false, false, true, true));
    }
    std::printf("AimBlockTests passed\n");
    return 0;
}
