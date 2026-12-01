// DlssTests.cpp - the temporal jitter.
#include "DlssLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)
static bool Near(float a, float b, float eps = 1e-5f) { return std::fabs(a - b) < eps; }

int main()
{
    using namespace ngvr::dlss;
    CHECK(Near(HalfToFloat(0x0000), 0.0f));
    CHECK(Near(HalfToFloat(0x3C00), 1.0f));
    CHECK(Near(HalfToFloat(0xC000), -2.0f));
    CHECK(Near(HalfToFloat(0x3800), 0.5f));
    CHECK(Near(HalfToFloat(0x0001) * 16777216.0f, 1.0f));   // the smallest value, below the normal range
    CHECK(Near(Halton(1, 2), 0.5f));
    CHECK(Near(Halton(2, 2), 0.25f));
    CHECK(Near(Halton(3, 2), 0.75f));
    CHECK(Near(Halton(1, 3), 1.0f / 3.0f));
    CHECK(Near(Halton(2, 3), 2.0f / 3.0f));
    CHECK(Near(Halton(3, 3), 1.0f / 9.0f));
    CHECK(Near(Halton(4, 3), 4.0f / 9.0f));

    // The first phase: the pixel's centre in x, a sixth up in y, and the clip offset agreeing with it.
    const auto a = JitterFor(0, 32, 1000, 2000);
    CHECK(Near(a.pixelX, 0.0f));
    CHECK(Near(a.pixelY, 1.0f / 3.0f - 0.5f));
    CHECK(Near(a.clipX, 0.0f));
    CHECK(Near(a.clipY, -2.0f * a.pixelY / 2000.0f));

    // x keeps its sign into clip space, y flips: clip space's y points up, pixels' down.
    const auto b = JitterFor(1, 32, 1000, 2000);
    CHECK(b.pixelX < 0 && b.clipX < 0);
    CHECK(b.pixelY > 0 && b.clipY < 0);

    // It wraps, and stays inside the pixel on every phase, with a mean near the pixel's centre.
    CHECK(Near(JitterFor(32, 32, 1000, 2000).pixelY, a.pixelY));
    float sumX = 0, sumY = 0;
    for (std::uint64_t i = 0; i < 32; ++i) {
        const auto j = JitterFor(i, 32, 1000, 2000);
        CHECK(j.pixelX >= -0.5f && j.pixelX < 0.5f && j.pixelY >= -0.5f && j.pixelY < 0.5f);
        sumX += j.pixelX; sumY += j.pixelY;
    }
    CHECK(std::fabs(sumX / 32) < 0.05f && std::fabs(sumY / 32) < 0.05f);

    // Each mode's share of the output, as NVIDIA's numbers have it for a 2144 wide eye, and the override.
    CHECK(Near(RenderFraction("DLAA", 0), 1.0f));
    CHECK(static_cast<int>(2144 * RenderFraction("Quality", 0) + 0.5f) == 1429);
    CHECK(static_cast<int>(2144 * RenderFraction("Balanced", 0) + 0.5f) == 1244);
    CHECK(static_cast<int>(2144 * RenderFraction("Performance", 0) + 0.5f) == 1072);
    CHECK(Near(RenderFraction("Quality", 0.75f), 0.75f));
    // The override kept to what each mode takes: an input outside it fails every evaluate.
    CHECK(Near(RenderFraction("Quality", 1.0f), 1.0f));
    CHECK(Near(RenderFraction("Quality", 0.3f), 0.5f));
    CHECK(Near(RenderFraction("Performance", 1.0f), 1.0f));
    CHECK(Near(RenderFraction("UltraPerformance", 1.0f), 1.0f / 3.0f));
    CHECK(Near(RenderFraction("UltraPerformance", 0.2f), 1.0f / 3.0f));
    CHECK(Near(RenderFraction("DLAA", 0.8f), 1.0f));

    // [DLSS] fRenderFractionMax: the targets made at the start's share, or the key's; never under what the start's mode takes, nor over 1.
    CHECK(Near(TargetShare("Performance", 0.67f, 0), 0.67f));
    CHECK(Near(TargetShare("Quality", 0, 0), 2.0f / 3.0f));
    CHECK(Near(TargetShare("Performance", 0.5f, 1.0f), 1.0f));
    CHECK(Near(TargetShare("DLAA", 0, 0.5f), 1.0f));
    CHECK(Near(TargetShare("Quality", 0, 1.5f), 1.0f));
    CHECK(Near(TargetShare("UltraPerformance", 0, 0), 1.0f / 3.0f));
    // A frame's share, live: what sMode and fRenderFraction ask, kept under the targets; 0 for a mode that can't run on them.
    CHECK(Near(FrameShare("Performance", 0.5f, 0.67f), 0.5f));
    CHECK(Near(FrameShare("Performance", 0.8f, 0.67f), 0.67f));
    CHECK(Near(FrameShare("Quality", 0, 1.0f), 2.0f / 3.0f));
    CHECK(Near(FrameShare("UltraPerformance", 0, 0.67f), 1.0f / 3.0f));
    CHECK(FrameShare("DLAA", 0, 0.67f) == 0);
    CHECK(Near(FrameShare("DLAA", 0, 1.0f), 1.0f));
    CHECK(Near(FrameShare("Performance", 0.3f, 0.67f), 0.5f));
    // The corner's ratio: at least the share's pixels on both sides once the game drops the part pixel (floor).
    for (const float share : { 0.5f, 1.0f / 3.0f, 0.6f, 0.55f }) {
        const float r = CornerRatio(share, 2144, 2337, 1436, 1566);
        CHECK(static_cast<int>(r * 1436) >= static_cast<int>(std::ceil(share * 2144 - 1e-3f)));
        CHECK(static_cast<int>(r * 1566) >= static_cast<int>(std::ceil(share * 2337 - 1e-3f)));
        CHECK(static_cast<int>(r * 1436) <= static_cast<int>(std::ceil(share * 2144)) + 1);
    }
    CHECK(static_cast<int>(CornerRatio(0.5f, 2144, 2337, 1436, 1566) * 1436) == 1072);
    CHECK(static_cast<int>(CornerRatio(0.5f, 2144, 2337, 1436, 1566) * 1566) == 1169);
    CHECK(static_cast<int>(CornerRatio(1.0f / 3.0f, 2144, 2337, 1436, 1566) * 1436) == 715);
    CHECK(static_cast<int>(CornerRatio(1.0f / 3.0f, 2144, 2337, 1436, 1566) * 1566) == 779);
    CHECK(Near(CornerRatio(0.5f, 0, 0, 0, 0), 0.5f));
    // A whole-size guard's rung: the mode's own where it takes the targets, Quality's where only it does, none under half.
    CHECK(WholeRung("Performance", 0.67f) == 0);
    CHECK(WholeRung("Performance", 1.0f) == 0);
    CHECK(WholeRung("DLAA", 1.0f) == 0);
    CHECK(WholeRung("UltraPerformance", 1.0f / 3.0f) == 0);
    CHECK(WholeRung("UltraPerformance", 0.67f) == 3);
    CHECK(WholeRung("UltraPerformance", 1.0f) == 3);
    CHECK(WholeRung("UltraPerformance", 0.4f) == -1);

    // NVIDIA's mip bias: one level sharper than the render fraction alone, DLAA included, and the override.
    CHECK(Near(MipBias(1.0f, 0), -1.0f));
    CHECK(Near(MipBias(0.5f, 0), -2.0f));
    CHECK(Near(MipBias(RenderFraction("Quality", 0), 0), std::log2(2.0f / 3.0f) - 1.0f));
    CHECK(Near(MipBias(1.0f, -0.5f), -0.5f));
    CHECK(MipBias(0.0f, 0) == 0);

    // Nothing to divide by gives no jitter.
    CHECK(JitterFor(5, 32, 0, 0).clipX == 0);
    CHECK(JitterFor(5, 0, 1000, 1000).pixelX == 0);
    std::printf("DlssTests passed\n");
    return 0;
}
