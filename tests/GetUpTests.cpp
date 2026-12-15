#include "GetUpLogic.h"
#include <cstdio>
#include <cstdlib>
using namespace ngvr::getup;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    // a measured push: the root 55 under the road in states 5 and 6
    CHECK(Lifts(kQueued, 7772.4f, 7827.9f));
    CHECK(Lifts(kGetUp, 7772.4f, 7827.9f));
    CHECK(Lifts(kWaitForTaskQueue, 7800.0f, 7827.9f));
    CHECK(!Lifts(kExplode, 7772.4f, 7827.9f));
    CHECK(!Lifts(kOut, 7772.4f, 7827.9f));
    CHECK(!Lifts(0, 7772.4f, 7827.9f));
    CHECK(!Lifts(kGetUp, 7826.5f, 7827.9f));
    CHECK(!Lifts(kGetUp, 7840.0f, 7827.9f));
    CHECK(Lying(kExplode) && Lying(kOut) && Lying(kOutLeadIn) && Lying(kDown) && !Lying(kQueued) && !Lying(0));
    // 30 over where it lay is higher than 60 over the dropped root
    CHECK(RayFrom(7772.4f, true, 7840.8f) == 7870.8f);
    CHECK(RayFrom(7772.4f, false, 0.0f) == 7832.4f);
    CHECK(RayFrom(7900.0f, true, 7840.8f) == 7960.0f);
    std::printf("GetUpTests passed\n");
    return 0;
}
