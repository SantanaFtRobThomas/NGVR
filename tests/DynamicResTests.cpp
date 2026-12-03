// DynamicResTests.cpp - [DLSS] bDynamic's controller: down when the GPU holds the frame, back up with headroom, a step down undone
// when the frame isn't the GPU's, kept at the knee where the render thread takes over, hitches dropped, a hold ended by a heavier scene.
#include "DynamicResLogic.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>

#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

namespace
{
    using namespace ngvr::dynres;
    constexpr float kPeriod = 1000.0f / 90.0f;
    bool Near(float a_a, float a_b) { return a_a > a_b - 1e-3f && a_a < a_b + 1e-3f; }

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
            if (i >= 3000 && c.ratio == 1.0f) ++atWhole;
        }
        // A try now and then, longer apart each time: at the whole target nearly always once the holds have grown.
        std::printf("cpu-bound: ratio %.2f, at the whole target %d of the last 3000 frames\n", c.ratio, atWhole);
        CHECK(atWhole > 2850);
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
        for (int i = 0; i < 4000; ++i) {
            const float gpu = 6.0f + 20.0f * c.ratio * c.ratio;
            c.Add(FrameMs(gpu, 8.0f), gpu, kPeriod);
            least = std::min(least, c.ratio);
        }
        CHECK(std::fabs(least - 0.7f) < 1e-4f);
        CHECK(c.ratio == 1.0f);
        // Frames that shorten all the way down: it keeps the floor, never under.
        Controller d;
        d.t.floor = 0.7f;
        least = 1.0f;
        int atFloor = 0;
        for (int i = 0; i < 6000; ++i) {
            const float gpu = 6.0f + 20.0f * d.ratio * d.ratio;
            d.Add(std::max(kPeriod, gpu + 0.8f), gpu, kPeriod);
            least = std::min(least, d.ratio);
            if (i >= 3000 && std::fabs(d.ratio - 0.7f) < 1e-4f) ++atFloor;
        }
        std::printf("floor: least %.2f, at it %d of the last 3000 frames\n", least, atFloor);
        CHECK(std::fabs(least - 0.7f) < 1e-4f);
        CHECK(atFloor > 2500);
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
            if (i == 600) { std::printf("hitch: ratio %.2f after 600 frames\n", c.ratio); CHECK(c.ratio < 0.85f); }
        }
        CHECK(c.ratio < 0.9f && c.ratio > 0.55f);
    }

    void Heavier()
    {
        // Held at the rig's knee, then the GPU's work grows 20%, in a hold or not: it steps down within 5 s.
        Controller c;
        for (int i = 0; i < 3000; ++i) { const float gpu = 5.0f + 8.8f * c.ratio * c.ratio; c.Add(RigFrame(gpu, 12.0f), gpu, kPeriod); }
        const float held = c.ratio;
        for (int i = 0; i < 450; ++i) { const float gpu = 1.2f * (5.0f + 8.8f * c.ratio * c.ratio); c.Add(RigFrame(gpu, 12.0f), gpu, kPeriod); }
        std::printf("heavier: ratio %.2f, was %.2f\n", c.ratio, held);
        CHECK(c.ratio < held - 0.01f);
    }

    // The rig with its noise: each frame jittered (sd 0.15 ms), each 2 s window of the scene drifting (sd 0.5%), and one frame in a
    // thousand 20 to 40 ms long. a: as batches 1205 to 1207 found it, the GPU's work 9.95 + 2.75 r^2 ms, its span never under 10.75,
    // the render thread 11.65, the frame the longer of that and the GPU's work plus 0.85: the knee at 0.56, and the floor no shorter.
    // b: RigHeld's, the knee at 0.84. Over 60000 frames it stays about the knee: not the floor for nothing, not long frames.
    void Noisy(char a_model, unsigned a_seed)
    {
        Controller c;
        std::mt19937 rng(a_seed);
        std::normal_distribution<float> jitter(0.0f, 0.15f), drift(0.0f, 0.005f);
        std::uniform_real_distribution<float> u(0.0f, 1.0f);
        float scene = 1.0f;
        double sum = 0, ratioSum = 0;
        std::map<int, int> at;
        for (int i = 0; i < 60000; ++i) {
            if (i % 180 == 0) scene = 1.0f + drift(rng);
            const float r2 = c.ratio * c.ratio;
            float work, span, f;
            if (a_model == 'a') { work = scene * (9.95f + 2.75f * r2); span = std::max(work, 10.75f); f = std::max({ kPeriod, 11.65f * scene, work + 0.85f }); }
            else { work = scene * (5.0f + 8.8f * r2); span = work; f = std::max({ kPeriod, 12.0f * scene, work + 0.8f }); }
            f += jitter(rng);
            if (u(rng) < 0.001f) f += 20.0f + 20.0f * u(rng);
            if (i >= 30000) { sum += f; ratioSum += c.ratio; ++at[static_cast<int>(std::lround(c.ratio * 100))]; }
            c.Add(f, span + 0.5f * jitter(rng), kPeriod);
        }
        const double knee = a_model == 'a' ? 11.65 : 12.0;
        std::printf("noisy %c/%u: %.2f ms a frame (the knee's %.2f), ratio %.3f on average; at:", a_model, a_seed, sum / 30000, knee, ratioSum / 30000);
        for (const auto& [r, k] : at) std::printf(" %.2f %d%%", r / 100.0, k * 100 / 30000);
        std::printf("\n");
        CHECK(sum / 30000 < knee * 1.035 + 0.04);   // the spikes add 0.03
        const int atFloor = at.count(50) ? at[50] : 0;
        if (a_model == 'a') { CHECK(atFloor < 30000 / 4); CHECK(ratioSum / 30000 > 0.52 && ratioSum / 30000 < 0.68); }
        else { CHECK(atFloor == 0); CHECK(ratioSum / 30000 > 0.72 && ratioSum / 30000 < 0.92); }
    }

    void NoGpuTimes()
    {
        // Without the GPU's span no step is taken.
        Controller c;
        for (int i = 0; i < 1000; ++i) c.Add(2 * kPeriod, -1.0f, kPeriod);
        CHECK(c.ratio == 1.0f);
    }
}

namespace
{
    // [DLSS] bDynamicUltra: a GPU too slow at the floor (half a side) goes on to UltraPerformance's third and stays there while the GPU is
    // heavy; a lighter scene brings it back up through the floor.
    void Ultra()
    {
        Controller c;
        c.t.floor = 0.5f;
        c.t.ultra = 1.0f / 3.0f;
        int late = 0, atUltra = 0;
        float least = 1.0f;
        for (int i = 0; i < 8000; ++i) {
            const float gpu = 4.0f + 40.0f * c.ratio * c.ratio;   // 14 ms at the floor, 8.4 at a third
            const float f = FrameMs(gpu, 8.0f);
            if (i >= 6000) { late += f > kPeriod; atUltra += c.AtUltra(); }
            c.Add(f, gpu, kPeriod);
            least = std::min(least, c.ratio);
        }
        std::printf("ultra: ratio %.2f, least %.2f, at the ultra rung %d and late %d of the last 2000\n", c.ratio, least, atUltra, late);
        CHECK(std::fabs(least - 1.0f / 3.0f) < 1e-4f);
        CHECK(atUltra > 1900 && late < 100);
        // Lighter: 2 + 12 r^2 fits at 0.87 a side. A step up to the floor to see, then the usual steps up.
        for (int i = 0; i < 20000; ++i) {
            const float gpu = 2.0f + 12.0f * c.ratio * c.ratio;
            c.Add(FrameMs(gpu, 8.0f), gpu, kPeriod);
        }
        std::printf("ultra, then lighter: ratio %.2f\n", c.ratio);
        CHECK(!c.AtUltra() && c.ratio >= 0.75f);
        // No rung under a floor already at a third or less, and none at 0.
        Controller d;
        d.t.floor = 0.3f;
        d.t.ultra = 1.0f / 3.0f;
        CHECK(!d.HasUltra());
        // The render thread's frames: the ultra rung gains nothing, so it's undone as any step is.
        Controller e;
        e.t.ultra = 1.0f / 3.0f;
        int atWhole = 0;
        for (int i = 0; i < 6000; ++i) {
            const float gpu = 5.0f + 5.5f * e.ratio * e.ratio;
            e.Add(FrameMs(gpu, 13.0f), gpu, kPeriod);
            if (i >= 3000 && e.ratio == 1.0f) ++atWhole;
        }
        std::printf("ultra, cpu-bound: at the whole target %d of the last 3000 frames\n", atWhole);
        CHECK(atWhole > 2850);
    }
}

namespace
{
    // No ultra rung under a floor above about half the eye (sMode=DLAA's whole size, a high fDynamicMin): a third would be a cliff from it,
    // and back up from a third to the whole eye a jump no span can be judged for.
    void UltraOnlyFromHalf()
    {
        for (const float fl : { 1.0f, 0.8f }) {
            Controller h;
            h.t.floor = fl;
            h.t.ultra = 1.0f / 3.0f;
            for (int i = 0; i < 6000; ++i) { const float g = 6.0f + 12.0f * h.ratio * h.ratio; h.Add(FrameMs(g, 6.0f), g, kPeriod); }
            std::printf("ultra from a floor of %.2f: ratio %.2f, rung %d\n", fl, h.ratio, h.Rung());
            CHECK(h.Rung() == 0 && h.ratio >= fl - 1e-4f);
        }
        // A floor a little over half (DLSS's least input rounds up a pixel: 1169 of 2337) keeps it.
        Controller h;
        h.t.floor = 1169.0f / 2337.0f;
        h.t.ultra = 1.0f / 3.0f;
        CHECK(h.HasUltra());
    }

    // The rung above dearer at any ratio (the play test of 3 December: Default, M in Performance, made at the whole input, 15.3 ms at
    // 0.70 as at 1.0; M's rung made at half 8.5 at 0.65): the descent ends in the lower rung, and the way back up is a try once a hold,
    // the holds doubling, not a crossing every judgement (it switched every 1.5 to 3 s). A lighter scene later: back in the top rung.
    void LadderDearerAbove()
    {
        Controller c;
        c.t.floor = 0.5f;
        c.t.modelBelow = 0.667f;
        int switches = 0, late = 0, lastRung = c.Rung();
        auto gpuOf = [&](float a_base) { return a_base + 4.0f * c.ratio * c.ratio + (c.Rung() == 0 ? 6.0f : 1.0f); };
        for (int i = 0; i < 12000; ++i) {
            const float gpu = gpuOf(4.0f);   // rung 0: 10 + 4 r^2, late at any ratio; rung 1: 5 + 4 r^2
            const float f = FrameMs(gpu, 6.0f);
            c.Add(f, gpu, kPeriod);
            if (i >= 3000) { switches += c.Rung() != lastRung; late += f > kPeriod; }
            lastRung = c.Rung();
        }
        std::printf("ladder, the rung above dearer: ratio %.2f, rung %d, %d rung switches and %d late in the last 9000 frames\n", c.ratio, c.Rung(), switches, late);
        CHECK((c.Rung() == 1 || c.probing) && switches <= 8 && late < 500);   // a try may be under way at the end
        int back = -1;
        for (int i = 0; i < 20000 && back < 0; ++i) {
            const float gpu = gpuOf(0.5f);   // rung 0 now fits at 0.70 (6.5 + 1.96)
            c.Add(FrameMs(gpu, 6.0f), gpu, kPeriod);
            if (c.Rung() == 0 && !c.probing) back = i;
        }
        std::printf("ladder, the rung above dearer, then lighter: back in rung 0 after %d frames\n", back);
        CHECK(back >= 0);
    }

    // [DLSS] fDynamicModelBelow: a model under 0.667 that costs 4 ms more than the one above (M against K, lad1). K at 0.70 is late, M late
    // to the floor, the ultra rung fits. It goes on down to the ultra rung, not back and forth across 0.667 (lad1: every 15 s).
    void Ladder()
    {
        Controller c;
        c.t.floor = 0.5f;
        c.t.ultra = 1.0f / 3.0f;
        c.t.modelBelow = 0.667f;
        int switches = 0, late = 0, lastRung = c.Rung();
        for (int i = 0; i < 12000; ++i) {
            const float gpu = 6.0f + 12.0f * c.ratio * c.ratio + (c.Rung() == 1 ? 4.0f : 0.0f);
            const float f = FrameMs(gpu, 8.0f);
            c.Add(f, gpu, kPeriod);
            if (i >= 6000) { switches += c.Rung() != lastRung; late += f > kPeriod; }
            lastRung = c.Rung();
        }
        std::printf("ladder: ratio %.2f, rung %d, %d rung switches and %d late in the last 6000 frames\n", c.ratio, c.Rung(), switches, late);
        CHECK(c.Rung() == 2 && switches <= 2 && late < 300);
        // At the ultra rung a frame in 15 late (over the late share), the GPU too heavy for the floor: no tries up (lad3 tried every hold).
        int tries = 0;
        for (int i = 0; i < 12000; ++i) {
            const float gpu = 6.0f + 12.0f * c.ratio * c.ratio + (c.Rung() == 1 ? 4.0f : 0.0f);
            c.Add(i % 15 == 0 ? 2 * kPeriod : FrameMs(gpu, 8.0f), gpu, kPeriod);
            tries += c.Rung() != lastRung;
            lastRung = c.Rung();
        }
        std::printf("ladder, a third a little late: rung %d, %d switches\n", c.Rung(), tries);
        CHECK(c.Rung() == 2 && tries == 0);
        // Then lighter: K fits at 0.75 (2 + 6.75 ms), M at 0.5 (9 ms) but no higher (0.55: 9.6, over the step up's 85%). Out of the ultra
        // rung to M's floor, then up into K over M's extra, not stuck at M's 0.5 (the step up's estimate grows M's 4 ms with the pixels).
        int lateLight = 0, switchesLight = 0;
        for (int i = 0; i < 12000; ++i) {
            const float gpu = 2.0f + 12.0f * c.ratio * c.ratio + (c.Rung() == 1 ? 4.0f : 0.0f);
            const float f = FrameMs(gpu, 6.0f);
            c.Add(f, gpu, kPeriod);
            if (i >= 6000) { lateLight += f > kPeriod; switchesLight += c.Rung() != lastRung; }
            lastRung = c.Rung();
        }
        std::printf("ladder, lighter: ratio %.2f, rung %d, %d rung switches and %d late in the last 6000 frames\n", c.ratio, c.Rung(), switchesLight, lateLight);
        CHECK(c.Rung() == 0 && c.ratio >= 0.7f - 1e-4f && switchesLight == 0 && lateLight < 300);
        // Down to the ultra rung, then a load where K fits at 0.70 (4.2 + 5.9 ms) but M's least ratio doesn't (4.2 + 3 + 4 = 11.2, late):
        // straight from the ultra rung into K, not tries at M every hold (lad4: M at 0.50 16.3 ms, K at 0.70 13.5).
        Controller e;
        e.t = c.t;
        int eRung = e.Rung();
        for (int i = 0; i < 6000; ++i) { const float g = 6.0f + 12.0f * e.ratio * e.ratio + (e.Rung() == 1 ? 4.0f : 0.0f); e.Add(FrameMs(g, 6.0f), g, kPeriod); }
        CHECK(e.Rung() == 2);
        int lateBand = 0, switchesBand = 0;
        for (int i = 0; i < 12000; ++i) {
            const float gpu = 4.2f + 12.0f * e.ratio * e.ratio + (e.Rung() == 1 ? 4.0f : 0.0f);
            const float f = FrameMs(gpu, 6.0f);
            e.Add(f, gpu, kPeriod);
            if (i >= 6000) { lateBand += f > kPeriod; switchesBand += e.Rung() != eRung; }
            eRung = e.Rung();
        }
        std::printf("ladder, K fits but not M: ratio %.2f, rung %d, %d rung switches and %d late in the last 6000 frames\n", e.ratio, e.Rung(), switchesBand, lateBand);
        CHECK(e.Rung() == 0 && e.ratio >= 0.7f - 1e-4f && switchesBand == 0 && lateBand < 300);
        // A new ask live at the ultra rung (fRenderFraction 1 to 0.67): the ratio is a share of the ask, so the third moves with it.
        Controller u;
        u.t = c.t;
        for (int i = 0; i < 6000; ++i) { const float g = 6.0f + 12.0f * u.ratio * u.ratio + (u.Rung() == 1 ? 4.0f : 0.0f); u.Add(FrameMs(g, 6.0f), g, kPeriod); }
        CHECK(u.Rung() == 2 && u.crossGpu >= 0);
        const float asked = 0.67f;
        const bool wasUltra = u.AtUltra();
        u.t.floor = 0.5f / asked;
        u.t.ultra = (1.0f / 3.0f) / asked;
        u.t.modelBelow = 0.667f / asked;
        u.NewAsk(wasUltra);
        u.Fit();
        std::printf("ladder, a new ask at the ultra rung: %.3f of the eye drawn, rung %d\n", u.ratio * asked, u.Rung());
        CHECK(Near(u.ratio * asked, 1.0f / 3.0f) && u.Rung() == 2 && u.crossGpu < 0 && u.modelCost < 0);
        // And back to 1 asked: the third again.
        const bool wasUltra2 = u.AtUltra();
        u.t = c.t;
        u.NewAsk(wasUltra2);
        u.Fit();
        CHECK(Near(u.ratio, 1.0f / 3.0f) && u.Rung() == 2);
        // sMode Quality to DLAA live at the ultra rung, the same share asked: DLAA's floor is the whole eye, so no ultra rung, and the whole.
        const bool wasUltra3 = u.AtUltra();
        u.t.floor = 1.0f;
        u.NewAsk(wasUltra3);
        u.Fit();
        std::printf("ladder, DLAA asked at the ultra rung: ratio %.2f, rung %d\n", u.ratio, u.Rung());
        CHECK(wasUltra3 && Near(u.ratio, 1.0f) && u.Rung() == 0);
        // Away from it: a ratio under the new floor goes up to the floor, not down to the third (half the eye drawn: M's rung).
        Controller v;
        v.t = c.t;
        v.SetRatio(0.6f);
        const bool vUltra = v.AtUltra();
        v.t.floor = 0.5f / asked;
        v.t.ultra = (1.0f / 3.0f) / asked;
        v.t.modelBelow = 0.667f / asked;
        v.NewAsk(vUltra);
        v.Fit();
        std::printf("ladder, a new ask at 0.60: ratio %.3f, rung %d\n", v.ratio, v.Rung());
        CHECK(Near(v.ratio, 0.5f / asked) && v.Rung() == 1);
        // Without the dearer model's rung the cheaper one goes to the floor (6 + 3 = 9 ms fits): no ultra rung needed.
        Controller d;
        d.t.floor = 0.5f;
        d.t.ultra = 1.0f / 3.0f;
        for (int i = 0; i < 12000; ++i) { const float gpu = 6.0f + 12.0f * d.ratio * d.ratio; d.Add(FrameMs(gpu, 8.0f), gpu, kPeriod); }
        std::printf("ladder, one model: ratio %.2f, rung %d\n", d.ratio, d.Rung());
        CHECK(d.Rung() == 0 && d.ratio >= 0.5f && d.ratio < 0.7f);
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
    Ultra();
    Ladder();
    LadderDearerAbove();
    UltraOnlyFromHalf();
    for (unsigned seed : { 1u, 2u, 3u }) { Noisy('a', seed); Noisy('b', seed); }
    std::printf("DynamicResTests: all passed\n");
    return 0;
}
