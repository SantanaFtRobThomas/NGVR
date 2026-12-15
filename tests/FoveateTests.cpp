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

    void NvapiTable()
    {
        CHECK(NvRateAt(kRate1x1) == kNvX1PerPixel && NvRateAt(kRate2x2) == kNvX1Per2x2 && NvRateAt(kRate4x4) == kNvX1Per4x4);
        CHECK(NvRateAt(1) == kNvX1PerPixel && NvRateAt(15) == kNvX1PerPixel);
    }

    void Passes()
    {
        PassSize none;
        CHECK(!PassTakesImage(none, 2144, 2337));
        PassSize eye;
        AddTarget(eye, 2144, 2337, 1);
        AddTarget(eye, 2144, 2337, 1);
        CHECK(PassTakesImage(eye, 2144, 2337));
        CHECK(!PassTakesImage(eye, 4288, 2337));
        // a larger depth beside an eye-sized colour target still makes an eye-sized pass, as in DXVK
        PassSize bigDepth;
        AddTarget(bigDepth, 2144, 2337, 1);
        AddTarget(bigDepth, 2160, 2400, 1);
        CHECK(PassTakesImage(bigDepth, 2144, 2337));
        PassSize half;
        AddTarget(half, 1072, 1169, 1);
        CHECK(!PassTakesImage(half, 2144, 2337));
        PassSize layered;
        AddTarget(layered, 2144, 2337, 2);
        CHECK(!PassTakesImage(layered, 2144, 2337));
        PassSize sideBySide;
        AddTarget(sideBySide, 4288, 2337, 1);
        CHECK(PassTakesImage(sideBySide, 4288, 2337));
    }
}

int main()
{
    Encoding();
    Rings();
    NvapiTable();
    Passes();
    std::printf("FoveateTests passed\n");
    return 0;
}
