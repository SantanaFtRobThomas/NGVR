// ActionsTests.cpp - [Input] bSendActions: a button's events as the game's own pad makes them.
#include "ActionsLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace ngvr::actions;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a, float b) { return std::fabs(a - b) < 1e-4f; }
}

int main()
{
    {   // Up: nothing. Down: an event each frame, the first at 0 held. Let go: one event, value 0, the whole time. Up again: nothing.
        Track t;
        CHECK(!StepTrack(t, false, 1.0).emit);
        const Step a = StepTrack(t, true, 2.0);
        CHECK(a.emit && a.value == 1.0f && a.held == 0.0f);
        const Step b = StepTrack(t, true, 2.006);
        CHECK(b.emit && b.value == 1.0f && Near(b.held, 0.006f));
        const Step c = StepTrack(t, true, 2.25);
        CHECK(c.emit && Near(c.held, 0.25f));
        const Step d = StepTrack(t, false, 2.291);
        CHECK(d.emit && d.value == 0.0f && Near(d.held, 0.291f));
        CHECK(!StepTrack(t, false, 2.3).emit);
        const Step e = StepTrack(t, true, 3.0);   // a second press starts its own count
        CHECK(e.emit && e.held == 0.0f);
    }
    std::printf("Actions tests passed\n");
    return 0;
}
