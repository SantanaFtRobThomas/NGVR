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

    float FrameMs(float a_gpu, float a_cpu) { const float need = std::max(a_gpu, a_cpu); return need <= kPeriod ? kPeriod : 2 * kPeriod; }

    void GpuBound()
    {
        Controller c;
        int late = 0;
        for (int i = 0; i < 4000; ++i) {
            const float gpu = 4.0f + 10.0f * c.ratio * c.ratio;
            const float f = FrameMs(gpu, 8.0f);
            if (i >= 3000 && f > kPeriod) ++late;
            c.Add(f, gpu, kPeriod);
        }
        // it settles where the GPU fits: 4 + 10 r^2 <= 11.1 gives r <= 0.84, not the floor
        std::printf("gpu-bound: ratio %.2f, late %d of the last 1000\n", c.ratio, late);
        CHECK(c.ratio <= 0.85f && c.ratio >= 0.6f);
        CHECK(late < 60);
    }

    void CpuBound()
    {
        Controller c;
        int atWhole = 0;
        for (int i = 0; i < 6000; ++i) {
            const float gpu = 5.0f + 5.5f * c.ratio * c.ratio;   // 10.5 at the whole target: over the step-down share, under the period
            c.Add(FrameMs(gpu, 13.0f), gpu, kPeriod);
            if (i >= 3000 && c.ratio == 1.0f) ++atWhole;
        }
        // a try now and then, longer apart each time: nearly always at the whole target once the holds have grown
        std::printf("cpu-bound: ratio %.2f, at the whole target %d of the last 3000 frames\n", c.ratio, atWhole);
        CHECK(atWhole > 2850);
    }

    void Headroom()
    {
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
        // a GPU too slow at any ratio gains nothing at the floor, so it goes back to the whole size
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

    // the paced rig as batch-1205 found it; steps past where the render thread holds the frame buy nothing
    float RigFrame(float a_gpu, float a_cpu) { return std::max({ kPeriod, a_cpu, a_gpu + 0.8f }); }
    void RigHeld()
    {
        Controller c;
        double sum = 0;
        for (int i = 0; i < 6000; ++i) {
            const float gpu = 5.0f + 8.8f * c.ratio * c.ratio;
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
        // the 12 ms render thread keeps frames late whatever the ratio; probes walk it back to the whole size
        Controller c;
        for (int i = 0; i < 3000; ++i) { const float gpu = 5.0f + 8.8f * c.ratio * c.ratio; c.Add(RigFrame(gpu, 12.0f), gpu, kPeriod); }
        CHECK(c.ratio < 0.95f);
        for (int i = 0; i < 30000; ++i) { const float gpu = 3.0f + 4.0f * c.ratio * c.ratio; c.Add(RigFrame(gpu, 12.0f), gpu, kPeriod); }
        std::printf("back up: ratio %.2f\n", c.ratio);
        CHECK(c.ratio == 1.0f);
    }

    void Hitch()
    {
        // hitch windows are dropped, so the first descent isn't measured from a 25 ms mean and kept after one step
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
        // steps down within 5 s of the GPU's work growing 20%, in a hold or not
        Controller c;
        for (int i = 0; i < 3000; ++i) { const float gpu = 5.0f + 8.8f * c.ratio * c.ratio; c.Add(RigFrame(gpu, 12.0f), gpu, kPeriod); }
        const float held = c.ratio;
        for (int i = 0; i < 450; ++i) { const float gpu = 1.2f * (5.0f + 8.8f * c.ratio * c.ratio); c.Add(RigFrame(gpu, 12.0f), gpu, kPeriod); }
        std::printf("heavier: ratio %.2f, was %.2f\n", c.ratio, held);
        CHECK(c.ratio < held - 0.01f);
    }

    // model a is the rig as batches 1205 to 1207 found it (knee 0.56); b is RigHeld's (knee 0.84)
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
        Controller c;
        for (int i = 0; i < 1000; ++i) c.Add(2 * kPeriod, -1.0f, kPeriod);
        CHECK(c.ratio == 1.0f);
    }
}

namespace
{
    void Ultra()
    {
        Controller c;
        c.t.floor = 0.5f;
        c.t.ultra = 1.0f / 3.0f;
        int late = 0, atUltra = 0;
        float least = 1.0f;
        for (int i = 0; i < 8000; ++i) {
            const float gpu = 4.0f + 40.0f * c.ratio * c.ratio;
            const float f = FrameMs(gpu, 8.0f);
            if (i >= 6000) { late += f > kPeriod; atUltra += c.AtUltra(); }
            c.Add(f, gpu, kPeriod);
            least = std::min(least, c.ratio);
        }
        std::printf("ultra: ratio %.2f, least %.2f, at the ultra rung %d and late %d of the last 2000\n", c.ratio, least, atUltra, late);
        CHECK(std::fabs(least - 1.0f / 3.0f) < 1e-4f);
        CHECK(atUltra > 1900 && late < 100);
        // 2 + 12 r^2 fits at 0.87 a side: a step up to the floor to see, then usual steps
        for (int i = 0; i < 20000; ++i) {
            const float gpu = 2.0f + 12.0f * c.ratio * c.ratio;
            c.Add(FrameMs(gpu, 8.0f), gpu, kPeriod);
        }
        std::printf("ultra, then lighter: ratio %.2f\n", c.ratio);
        CHECK(!c.AtUltra() && c.ratio >= 0.75f);
        Controller d;
        d.t.floor = 0.3f;
        d.t.ultra = 1.0f / 3.0f;
        CHECK(!d.HasUltra());
        // with the render thread holding the frame the ultra rung gains nothing, so it's undone as any step is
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
        // a floor a little over half keeps it: DLSS's least input rounds up a pixel, 1169 of 2337
        Controller h;
        h.t.floor = 1169.0f / 2337.0f;
        h.t.ultra = 1.0f / 3.0f;
        CHECK(h.HasUltra());
    }

    // rungs are tried once a hold, holds doubling: the 3 December play test switched every 1.5 to 3 s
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

    // 4 ms is M's extra over K; it ends at the ultra rung, not crossing 0.667 back and forth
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
        // a frame in 15 late is over the late share and the floor too heavy: no tries up
        int tries = 0;
        for (int i = 0; i < 12000; ++i) {
            const float gpu = 6.0f + 12.0f * c.ratio * c.ratio + (c.Rung() == 1 ? 4.0f : 0.0f);
            c.Add(i % 15 == 0 ? 2 * kPeriod : FrameMs(gpu, 8.0f), gpu, kPeriod);
            tries += c.Rung() != lastRung;
            lastRung = c.Rung();
        }
        std::printf("ladder, a third a little late: rung %d, %d switches\n", c.Rung(), tries);
        CHECK(c.Rung() == 2 && tries == 0);
        // the step up's estimate grows M's 4 ms with the pixels, which must not leave it stuck at M's 0.5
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
        // here K fits at 0.70 and M is late at 0.5: straight from the ultra rung into K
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
        // the ratio is a share of the ask, so the third moves with it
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
        const bool wasUltra2 = u.AtUltra();
        u.t = c.t;
        u.NewAsk(wasUltra2);
        u.Fit();
        CHECK(Near(u.ratio, 1.0f / 3.0f) && u.Rung() == 2);
        // floor 1 stands for sMode switched live from Quality to DLAA, whose floor is the whole eye
        const bool wasUltra3 = u.AtUltra();
        u.t.floor = 1.0f;
        u.NewAsk(wasUltra3);
        u.Fit();
        std::printf("ladder, DLAA asked at the ultra rung: ratio %.2f, rung %d\n", u.ratio, u.Rung());
        CHECK(wasUltra3 && Near(u.ratio, 1.0f) && u.Rung() == 0);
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
        // 6 + 3 = 9 ms fits at the floor, so no ultra rung without the dearer model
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
