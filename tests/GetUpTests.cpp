// GetUpTests.cpp - a knocked NPC getting up is put on the ground, and only then.
#include "GetUpLogic.h"
#include <cstdio>
#include <cstdlib>
using namespace ngvr::getup;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    // kgu1's push: the root 55 under the road in states 5 and 6 is lifted; lying, standing or just under it isn't.
    CHECK(Lifts(kQueued, 7772.4f, 7827.9f));
    CHECK(Lifts(kGetUp, 7772.4f, 7827.9f));
    CHECK(Lifts(kWaitForTaskQueue, 7800.0f, 7827.9f));
    CHECK(!Lifts(kExplode, 7772.4f, 7827.9f));
    CHECK(!Lifts(kOut, 7772.4f, 7827.9f));
    CHECK(!Lifts(0, 7772.4f, 7827.9f));
    CHECK(!Lifts(kGetUp, 7826.5f, 7827.9f));
    CHECK(!Lifts(kGetUp, 7840.0f, 7827.9f));
    CHECK(Lying(kExplode) && Lying(kOut) && Lying(kOutLeadIn) && Lying(kDown) && !Lying(kQueued) && !Lying(0));
    // The ray starts over the ground: from 30 over where it lay (13 over the ground) when that's higher than 60 over the dropped root.
    CHECK(RayFrom(7772.4f, true, 7840.8f) == 7870.8f);
    CHECK(RayFrom(7772.4f, false, 0.0f) == 7832.4f);
    CHECK(RayFrom(7900.0f, true, 7840.8f) == 7960.0f);
    std::printf("GetUpTests passed\n");
    return 0;
}
