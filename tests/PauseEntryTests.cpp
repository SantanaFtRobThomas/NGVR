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
        CHECK(InsertAt({ "$SAVE", "$LOAD", "$QUIT" }) == 2);
        CHECK(InsertAt({ "$SAVE", "$LOAD" }) == 2);
        CHECK(InsertAt({ "$SETTINGS" }) == 1);
        CHECK(InsertAt({}) == -1);
        CHECK(InsertAt({ "MOD CONFIG", "$SETTINGS", "$QUIT" }) == 2);
    }

    void Wait()
    {
        CHECK(Next(0.0, false, true, 3) == Step::Wait);
        CHECK(Next(0.5, false, false, 3) == Step::Open);
        CHECK(Next(0.6, true, false, 3) == Step::Done);
        CHECK(Next(3.5, false, true, 3) == Step::GiveUp);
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
