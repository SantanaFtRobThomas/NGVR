// WorkshopTests.cpp - [Workshop]'s pure logic (WorkshopLogic.h).
#include "WorkshopLogic.h"
#include <cstdio>
#include <cstdlib>
using namespace ngvr::workshop;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    {   // The names follow PlacementStatusValue's order.
        CHECK(StatusName(1) == "Valid");
        CHECK(StatusName(3) == "Intersecting");
        CHECK(StatusName(7) == "OutsideBuildArea");
        CHECK(StatusName(12) == "RadiusOverlap");
        CHECK(StatusName(13) == "Timer");
        CHECK(StatusName(14) == "unknown");
        CHECK(StatusName(-1) == "unknown");
    }
    {   // The list: case and spaces don't matter; what can't be let through is set aside.
        std::vector<std::string> ignored;
        const auto mask = ReasonsOf(" floating, Intersecting ,MUSTSNAP,,Timer,Valid,SplineTooLong,Wobbly", &ignored);
        CHECK(mask == ((1u << 2) | (1u << 3) | (1u << 11)));
        CHECK(ignored.size() == 4);
        CHECK(ignored[0] == "Timer" && ignored[1] == "Valid" && ignored[2] == "SplineTooLong" && ignored[3] == "Wobbly");
        CHECK(ReasonsOf("") == 0);
        CHECK(ReasonsOf("Floating,Intersecting,Unsupported,MustSnap,RadiusOverlap") == ((1u << 2) | (1u << 3) | (1u << 10) | (1u << 11) | (1u << 12)));
        CHECK(ReasonsOf("OutsideBuildArea,TerrainOnly,Water") == ((1u << 7) | (1u << 4) | (1u << 5)));
        CHECK(ReasonsOf("Floating,Floating") == (1u << 2));
    }
    {   // The solver's status at the end of its frame.
        const auto mask = ReasonsOf("Floating,Intersecting,Unsupported,MustSnap,RadiusOverlap");
        CHECK(StatusAfterSolver(3, true, mask) == kValid);
        CHECK(StatusAfterSolver(3, false, mask) == 3);
        CHECK(StatusAfterSolver(7, true, mask) == 7);       // outside the build area isn't in this list
        CHECK(StatusAfterSolver(13, true, ~0u) == 13);      // the timer never
        CHECK(StatusAfterSolver(6, true, ~0u) == 6);        // nor wires
        CHECK(StatusAfterSolver(0, true, ~0u) == 0);
        CHECK(StatusAfterSolver(1, true, mask) == 1);
        CHECK(StatusAfterSolver(-1, true, ~0u) == -1);
        CHECK(StatusAfterSolver(40, true, ~0u) == 40);
    }
    {   // PlaceCurrentReference's test: its own write first, then the solver's reason.
        CHECK(TestRefusal(1, 7, 3) == 7);       // it found the spot outside the build area
        CHECK(TestRefusal(1, 1, 3) == 3);       // the solver's intersecting
        CHECK(TestRefusal(1, 1, 2) == 2);       // the solver's floating
        CHECK(TestRefusal(1, 1, 1) == -1);      // the solver had it valid: no reason to let through
        CHECK(TestRefusal(1, 1, 0) == -1);
        CHECK(TestRefusal(1, 5, 1) == 5);
    }
    std::printf("WorkshopTests passed\n");
    return 0;
}
