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
    {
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
        const Step e = StepTrack(t, true, 3.0);
        CHECK(e.emit && e.held == 0.0f);
    }
    {
        constexpr std::size_t n = std::size(kGameplayActions);
        static_assert(n == 39);
        for (std::size_t i = 0; i < n; ++i) {
            CHECK(!kGameplayActions[i].empty() && kGameplayActions[i].find(',') == std::string_view::npos);
            CHECK(ngvr::input::PadBitOf(Lower(kGameplayActions[i])) == 0 && Lower(kGameplayActions[i]) != "none");
            for (std::size_t j = i + 1; j < n; ++j) CHECK(Lower(kGameplayActions[i]) != Lower(kGameplayActions[j]));
        }
    }
    {   // the flight's pad buttons are A (Land) and Y (BailOut)
        constexpr std::uint32_t kLandAndBailOut = 0x1000 | 0x8000;
        CHECK(FlightSends(0x20000, kLandAndBailOut));
        CHECK(FlightSends(0x2000, kLandAndBailOut));
        CHECK(FlightSends(0, kLandAndBailOut));
        CHECK(!FlightSends(0x1000, kLandAndBailOut));
        CHECK(!FlightSends(0x8000, kLandAndBailOut));
        CHECK(FlightSends(0x1000, 0));
    }
    {
        Repress r;
        CHECK(!StepRepress(r, false, false));
        CHECK(StepRepress(r, true, false));
        CHECK(StepRepress(r, true, false));
        CHECK(!StepRepress(r, true, true));
        CHECK(StepRepress(r, true, true));
        CHECK(StepRepress(r, true, true));
        CHECK(StepRepress(r, true, false));
        CHECK(!StepRepress(r, false, false));
        CHECK(StepRepress(r, true, false));
        CHECK(!StepRepress(r, true, true));
        CHECK(StepRepress(r, true, true));
        CHECK(!StepRepress(r, false, true));
        CHECK(!StepRepress(r, true, true));
        CHECK(StepRepress(r, true, true));
        Track t;
        Repress q;
        CHECK(StepTrack(t, StepRepress(q, true, false), 1.0).held == 0.0f);
        const Step up = StepTrack(t, StepRepress(q, true, true), 1.2);
        CHECK(up.emit && up.value == 0.0f && Near(up.held, 0.2f));
        const Step again = StepTrack(t, StepRepress(q, true, true), 1.211);
        CHECK(again.emit && again.value == 1.0f && again.held == 0.0f);
    }
    {
        Seen p, m;
        CHECK(StepSeen(m, true, false, false, 1.000).held == 0.0f);
        const Step pFirst = StepSeen(p, true, false, false, 1.007);
        CHECK(pFirst.emit && pFirst.value == 1.0f && pFirst.held == 0.0f);
        CHECK(Near(StepSeen(m, true, false, false, 1.007).held, 0.007f));
        CHECK(Near(StepSeen(p, true, false, false, 1.014).held, 0.007f));
        const Step mUp = StepSeen(m, false, false, false, 1.500);
        CHECK(mUp.emit && mUp.value == 0.0f && Near(mUp.held, 0.5f));
        const Step pUp = StepSeen(p, false, false, false, 1.507);
        CHECK(pUp.emit && pUp.value == 0.0f && Near(pUp.held, 0.5f));
        CHECK(!StepSeen(p, false, false, false, 1.514).emit);
        Seen idle;
        CHECK(StepSeen(idle, true, false, false, 5.0).held == 0.0f);
        const Step late = StepSeen(idle, false, false, false, 9.0);
        CHECK(late.emit && late.value == 0.0f && Near(late.held, 4.0f));
        Seen pj, mj;
        bool up = false;
        CHECK(StepSeen(mj, true, true, false, 2.000, &up).held == 0.0f && !up);
        CHECK(StepSeen(pj, true, true, false, 2.000, &up).held == 0.0f && !up);
        const Step mjUp = StepSeen(mj, true, true, true, 2.300, &up);
        CHECK(up && mjUp.emit && mjUp.value == 0.0f);
        const Step mjAgain = StepSeen(mj, true, true, true, 2.307, &up);
        CHECK(!up && mjAgain.value == 1.0f && mjAgain.held == 0.0f);
        const Step pjUp = StepSeen(pj, true, true, true, 2.307, &up);
        CHECK(up && pjUp.emit && pjUp.value == 0.0f && Near(pjUp.held, 0.307f));
        const Step pjAgain = StepSeen(pj, true, true, true, 2.314, &up);
        CHECK(!up && pjAgain.value == 1.0f && pjAgain.held == 0.0f);
        CHECK(StepSeen(pj, true, true, true, 2.321, &up).value == 1.0f && !up);
        Seen off;
        CHECK(StepSeen(off, true, false, true, 3.0, &up).held == 0.0f && !up);
        CHECK(StepSeen(off, true, false, true, 3.1, &up).value == 1.0f && !up);
    }
    std::printf("Actions tests passed\n");
    return 0;
}
