#include "AimBlockLogic.h"
#include <cstdio>
#include <cstdlib>
using namespace ngvr::aimblock;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    {
        Gate g;
        CHECK(Swallow(g, true, true, true));
        CHECK(Swallow(g, true, false, true));
        CHECK(Swallow(g, false, false, true));
        CHECK(g.state == Gate::State::kIdle);
    }
    {
        Gate g;
        CHECK(!Swallow(g, true, true, false));
        CHECK(!Swallow(g, true, false, false));
        CHECK(!Swallow(g, false, false, false));
    }
    {
        Gate g;
        CHECK(!Swallow(g, true, true, false));
        CHECK(!Swallow(g, false, false, false));
    }
    {
        Gate g;
        CHECK(!Swallow(g, true, true, false));
        CHECK(!Swallow(g, true, false, true));
        CHECK(!Swallow(g, false, false, true));
        CHECK(Swallow(g, true, true, true));
    }
    {
        Gate g;
        CHECK(Swallow(g, true, true, true));
        CHECK(Swallow(g, true, false, false));
        CHECK(Swallow(g, false, false, false));
        CHECK(!Swallow(g, true, true, false));
    }
    {
        Gate g;
        CHECK(Swallow(g, true, true, true));
        CHECK(!Swallow(g, true, true, false));
        CHECK(g.state == Gate::State::kPassing);
    }
    {
        Gate g;
        CHECK(!Swallow(g, false, false, true));
    }
    std::printf("AimBlockTests passed\n");
    return 0;
}
