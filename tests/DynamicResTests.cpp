// DynamicResTests.cpp - [DLSS] bDynamic's controller: down when the GPU holds the frame, back up with headroom, a step down undone
// when the frame isn't the GPU's, kept at the knee where the render thread takes over, hitches dropped, a hold ended by a heavier scene.
#include "DynamicResLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    using namespace ngvr::dynres;
    constexpr float kPeriod = 1000.0f / 90.0f;

    // A headset paced at 90 Hz: a frame whose GPU work or CPU work runs past the period is shown a period later.
    float FrameMs(float a_gpu, float a_cpu) { const float need = std::max(a_gpu, a_cpu); return need <= kPeriod ? kPeriod : 2 * kPeriod; }

    void GpuBound()
    {
        // GPU work: 4 ms that doesn't go with the pixels, 10 that does, at the whole target: 14 ms, late every frame at 1.0.
        Controller c;
        int late = 0;
        for (int i = 0; i < 4000; ++i) {
            const float gpu = 4.0f + 10.0f * c.ratio * c.ratio;
            const float f = FrameMs(gpu, 8.0f);
            if (i >= 3000 && f > kPeriod) ++late;
            c.Add(f, gpu, kPeriod);
        }
        // It settles where the GPU fits (4 + 10 r^2 <= 11.1: r <= 0.84), not at the floor.
        std::printf("gpu-bound: ratio %.2f, late %d of the last 1000\n", c.ratio, late);
        CHECK(c.ratio <= 0.85f && c.ratio >= 0.6f);
        CHECK(late < 60);
    }

    void CpuBound()
    {
        // The render thread takes 13 ms whatever the ratio; the GPU's span 10.5 (it waits on the CPU). Steps down are tried and undone.
        Controller c;
        int atWhole = 0;
        for (int i = 0; i < 6000; ++i) {
            const float gpu = 5.0f + 5.5f * c.ratio * c.ratio;   // 10.5 at the whole target: over the step-down share, under the period
            c.Add(FrameMs(gpu, 13.0f), gpu, kPeriod);
            if (c.ratio == 1.0f) ++atWhole;
        }
        // A try now and then, longer apart each time: at the whole target nearly always.
        std::printf("cpu-bound: ratio %.2f, at the whole target %d of 6000 frames\n", c.ratio, atWhole);
        CHECK(atWhole > 5700);
    }

    void Headroom()
    {
        // Started low with a light scene: back up to the whole target.
        Controller c;
        c.ratio = 0.5f;
        for (int i = 0; i < 2000; ++i) {
            const float gpu = 2.0f + 6.0f * c.ratio * c.ratio;
            c.Add(FrameMs(gpu, 8.0f), gpu, kPeriod);
        }
        CHECK(c.ratio == 1.0f);
    }

    void Floor()
    {
        // Never under the floor, however late. A GPU too slow at any ratio, its frames shown a period late each, gains nothing there:
        // it goes back to the whole size.
        Controller c;
        c.t.floor = 0.7f;
        float least = 1.0f;
        for (int i = 0; i < 3000; ++i) {
            const float gpu = 6.0f + 20.0f * c.ratio * c.ratio;
            c.Add(FrameMs(gpu, 8.0f), gpu, kPeriod);
            least = std::min(least, c.ratio);
        }
        CHECK(std::fabs(least - 0.7f) < 1e-4f);
        CHECK(c.ratio == 1.0f);
    }

    // The paced rig as batch-1205 found it: the frame the longer of the render thread's 12 ms and the GPU's span plus 0.8, the span
    // 5 ms that doesn't go with the pixels and 8.8 that does. Steps past where the render thread holds the frame buy nothing: it keeps
    // the ratio whose frames were shortest, not the whole size, and not the floor.
    float RigFrame(float a_gpu, float a_cpu) { return std::max({ kPeriod, a_cpu, a_gpu + 0.8f }); }
    void RigHeld()
    {
        Controller c;
        double sum = 0;
        for (int i = 0; i < 6000; ++i) {
            const float gpu = 5.0f + 8.8f * c.ratio * c.ratio;   // 13.8 at the whole size: frames 14.6
            const float f = RigFrame(gpu, 12.0f);
            if (i >= 5000) sum += f;
            c.Add(f, gpu, kPeriod);
        }
        std::printf("rig: ratio %.2f, %.2f ms a frame over the last 1000\n", c.ratio, sum / 1000);
        CHECK(c.ratio < 0.9f && c.ratio > 0.55f);
        CHECK(sum / 1000 < 12.5);
    }

    void BackUp()
    {
        // Held low as RigHeld, then the scene lightens: the GPU's span 3 + 4 r^2, the render thread still 12 ms, so frames stay late
        // whatever the ratio. Probes walk it back to the whole size.
        Controller c;
        for (int i = 0; i < 3000; ++i) { const float gpu = 5.0f + 8.8f * c.ratio * c.ratio; c.Add(RigFrame(gpu, 12.0f), gpu, kPeriod); }
        CHECK(c.ratio < 0.95f);
        for (int i = 0; i < 30000; ++i) { const float gpu = 3.0f + 4.0f * c.ratio * c.ratio; c.Add(RigFrame(gpu, 12.0f), gpu, kPeriod); }
        std::printf("back up: ratio %.2f\n", c.ratio);
        CHECK(c.ratio == 1.0f);
    }

    void Hitch()
    {
        // A load's frame of 600 ms in the first window, and one every 2000 frames: the windows with them are dropped, so the first
        // descent isn't measured from a 25 ms mean and kept after one step.
        Controller c;
        for (int i = 0; i < 6000; ++i) {
            const float gpu = 5.0f + 8.8f * c.ratio * c.ratio;
            const float f = i % 2000 == 10 ? 600.0f : RigFrame(gpu, 12.0f);
            c.Add(f, gpu, kPeriod);
            if (i == 400) { std::printf("hitch: ratio %.2f after 400 frames\n", c.ratio); CHECK(c.ratio < 0.85f); }
        }
        CHECK(c.ratio < 0.9f && c.ratio > 0.55f);
    }

    void Heavier()
    {
        // Held at the rig's knee, then the GPU's work grows 20% in a hold: the hold ends and it steps down within 3 s.
        Controller c;
        for (int i = 0; i < 3000; ++i) { const float gpu = 5.0f + 8.8f * c.ratio * c.ratio; c.Add(RigFrame(gpu, 12.0f), gpu, kPeriod); }
        const float held = c.ratio;
        CHECK(c.hold > 270);
        for (int i = 0; i < 270; ++i) { const float gpu = 1.2f * (5.0f + 8.8f * c.ratio * c.ratio); c.Add(RigFrame(gpu, 12.0f), gpu, kPeriod); }
        std::printf("heavier: ratio %.2f, was %.2f\n", c.ratio, held);
        CHECK(c.ratio < held - 0.01f);
    }

    void NoGpuTimes()
    {
        // Without the GPU's span no step is taken.
        Controller c;
        for (int i = 0; i < 1000; ++i) c.Add(2 * kPeriod, -1.0f, kPeriod);
        CHECK(c.ratio == 1.0f);
    }
}

int main()
{
    GpuBound();
    CpuBound();
    Headroom();
    Floor();
    NoGpuTimes();
    RigHeld();
    BackUp();
    Hitch();
    Heavier();
    std::printf("DynamicResTests: all passed\n");
    return 0;
}
