// PauseEntryTests.cpp - [Menu] bPauseMenuEntry: where the entry goes in the pause menu's list, and the wait for the menu to go.
#include "PauseEntryLogic.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

using namespace ngvr::pauseentry;

namespace
{
    void Place()
    {
        // the pause menu's list as InitList makes it in a game
        CHECK(InsertAt({ "$QUICKSAVE", "$SAVE", "$LOAD", "$HELP", "$SETTINGS", "$QUIT" }) == 5);
        CHECK(InsertAt({ "$QUICKSAVE", "$SAVE", "$LOAD", "$CREATION CLUB", "$HELP", "$SETTINGS", "$QUIT" }) == 6);
        CHECK(InsertAt({ "$SAVE", "$LOAD", "$QUIT" }) == 2);         // no settings: before quit
        CHECK(InsertAt({ "$SAVE", "$LOAD" }) == 2);                  // neither: last
        CHECK(InsertAt({ "$SETTINGS" }) == 1);
        CHECK(InsertAt({}) == -1);                                   // not filled yet
        CHECK(InsertAt({ "MOD CONFIG", "$SETTINGS", "$QUIT" }) == 2);   // another mod's entry before it
    }

    void Wait()
    {
        CHECK(Next(0.0, false, true, 3) == Step::Wait);     // the pause menu still on the panel
        CHECK(Next(0.5, false, false, 3) == Step::Open);    // gone
        CHECK(Next(0.6, true, false, 3) == Step::Done);     // opened
        CHECK(Next(3.5, false, true, 3) == Step::GiveUp);   // another menu came up
        CHECK(Next(3.5, true, true, 3) == Step::Done);
    }
}

int main()
{
    Place();
    Wait();
    std::printf("PauseEntryTests: all passed\n");
    return 0;
}
