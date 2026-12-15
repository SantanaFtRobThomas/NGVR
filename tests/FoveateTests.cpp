#include "FoveateLogic.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    using namespace ngvr::foveate;

    void Encoding()
    {
        // as Vulkan encodes rates: (log2 width << 2) | log2 height
        static_assert(kRate1x1 == 0 && kRate2x2 == ((1 << 2) | 1) && kRate4x4 == ((2 << 2) | 2));
        CHECK(Tiles(16) == 1 && Tiles(17) == 2 && Tiles(2144) == 134 && Tiles(2337) == 147);
    }

    void Rings()
    {
        // distance 1 is the edge itself
        CHECK(RateAt(0.5f, 0.5f, 0.5f, 0.5f, 0.6f, 1.0f) == kRate1x1);
        CHECK(RateAt(0.75f, 0.5f, 0.5f, 0.5f, 0.6f, 1.0f) == kRate1x1);
        CHECK(RateAt(0.85f, 0.5f, 0.5f, 0.5f, 0.6f, 1.0f) == kRate2x2);
        CHECK(RateAt(0.0f, 0.0f, 0.5f, 0.5f, 0.6f, 1.0f) == kRate4x4);
        CHECK(RateAt(0.6f, 0.45f, 0.6f, 0.45f, 0.1f, 0.3f) == kRate1x1);
        CHECK(RateAt(0.5f, 0.5f, 0.6f, 0.45f, 0.1f, 0.3f) == kRate2x2);
        CHECK(RateAt(0.5f, 0.5f, 0.6f, 0.45f, 0.1f, 0.2f) == kRate4x4);
        CHECK(RateAt(0.0f, 0.0f, 0.5f, 0.5f, 0.6f, 2.0f) == kRate2x2);
        CHECK(RateAt(0.0f, 0.0f, 0.5f, 0.5f, 2.0f, 2.0f) == kRate1x1);
        CHECK(RateAt(0.5f, 0.5f, 0.5f, 0.5f, 0.0f, 1.0f) == kRate2x2);
    }
}

int main()
{
    Encoding();
    Rings();
    std::printf("FoveateTests passed\n");
    return 0;
}
