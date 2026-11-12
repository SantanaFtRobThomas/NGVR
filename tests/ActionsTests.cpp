// ActionsTests.cpp - [Input] bSendActions: a button's events as the game's own pad makes them.
#include "ActionsLogic.h"
#include "InputLogic.h"
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <string>
using namespace ngvr::actions;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    bool Near(float a, float b) { return std::fabs(a - b) < 1e-4f; }
    std::string Lower(std::string_view a) { std::string s(a); for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; }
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
    {   // The actions a control can be: each once, and none of them a pad button's name or None, which the INI reads first.
        constexpr std::size_t n = std::size(kGameplayActions);
        static_assert(n == 39);
        for (std::size_t i = 0; i < n; ++i) {
            CHECK(!kGameplayActions[i].empty() && kGameplayActions[i].find(',') == std::string_view::npos);
            CHECK(ngvr::input::PadBitOf(Lower(kGameplayActions[i])) == 0 && Lower(kGameplayActions[i]) != "none");
            for (std::size_t j = i + 1; j < n; ++j) CHECK(Lower(kGameplayActions[i]) != Lower(kGameplayActions[j]));
        }
    }
    {   // bJetpackOnHold: a held Jump on the ground shows down; once off the ground, one frame up, then down for good; let go, up; the
        // next hold gets its own. A hold begun in the air shows up for its first frame, then down: a fresh press either way.
        Repress r;
        CHECK(!StepRepress(r, false, false));
        CHECK(StepRepress(r, true, false));
        CHECK(StepRepress(r, true, false));
        CHECK(!StepRepress(r, true, true));
        CHECK(StepRepress(r, true, true));
        CHECK(StepRepress(r, true, true));
        CHECK(StepRepress(r, true, false));   // landed, still held: no second one
        CHECK(!StepRepress(r, false, false));
        CHECK(StepRepress(r, true, false));
        CHECK(!StepRepress(r, true, true));
        CHECK(StepRepress(r, true, true));
        CHECK(!StepRepress(r, false, true));
        CHECK(!StepRepress(r, true, true));   // pressed in the air
        CHECK(StepRepress(r, true, true));
        // Through StepTrack: the frame up is a let-go event, the next a press at 0 held.
        Track t;
        Repress q;
        CHECK(StepTrack(t, StepRepress(q, true, false), 1.0).held == 0.0f);
        const Step up = StepTrack(t, StepRepress(q, true, true), 1.2);
        CHECK(up.emit && up.value == 0.0f && Near(up.held, 0.2f));
        const Step again = StepTrack(t, StepRepress(q, true, true), 1.211);
        CHECK(again.emit && again.value == 1.0f && again.held == 0.0f);
    }
    std::printf("Actions tests passed\n");
    return 0;
}
