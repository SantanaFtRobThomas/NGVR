// VisQuery.cpp - see VisQuery.h.
//
// The game's code (1.11.240, read in the disassembly, every site's bytes checked before a hook goes in):
// - The kick, ID 2317367 (0x1421b1c00), called at 0x140c3410c and 0x140c376da with the query object [0x1430e8b40]. Its two loops
//   (`lea r13d,[r14+4]` at 0x1421b1cae and 0x1421b1e15) queue one job per block of the array at the object's +0x108 (`new Block[4]`
//   by ID 2317361, 0x19220 bytes a block) through 0x141688350 (at 0x1421b1d9f and 0x1421b1f11): the job function 0x1421b3b70, the
//   block its argument.
// - The job calls the query (0x14226b5f0) with its block's index (+0x19214) and the count (`mov dword [rsp+0x40],4` at 0x1421b3c02).
//   The query takes counts 1 to 16 and an index below the count (0x14226b67d to 0x14226b6a2) and does that share.
// - The wait, ID 2317368 (0x1421b1f80), called at 0x1421f230f and 0x1421f9e10 (Render_PreUI): it waits for the jobs (0x1421b216e),
//   then merges blocks 1 to 3 into block 0 (`mov r14d,3` at 0x1421b218c): their visibility (0x142265860), their bit sets, their status.
// - The game's job threads that take this list are six (0x141688821: threads 0 to 5 wait on 0x143422448, the rest on 0x143437350),
//   and about two are busy with DuringMainRenderJobList's jobs then, so about four take the culling.
// More jobs were tried, queued with the game's (batch-1249) and with the ones past four on NGVR's own threads (batches 1250 to 1253;
// the code in shots/work/s1112/visquery-b253): the render thread's wait went, the same 1490 things were found, but no frame was
// shorter, as the culling comes before the pose wait in both of the user's modes. HANDOFF, 25 November afternoon.
#include "VisQuery.h"
#include "CallSite.h"
#include "Config.h"

#include <windows.h>
#undef ERROR

#include <algorithm>
#include <atomic>
#include <bit>
#include <climits>
#include <cstdint>
#include <cstring>

namespace ngvr::visquery
{
    namespace
    {
        constexpr std::uintptr_t kImage = 0x140000000;
        std::uintptr_t At(std::uintptr_t a_va) { return REL::Offset{ a_va - kImage }.address(); }

        constexpr std::uintptr_t kKick = 0x1421b1c00, kWait = 0x1421b1f80, kAddJob = 0x141688350, kJob = 0x1421b3b70;
        constexpr std::uintptr_t kKickSites[2]{ 0x140c3410c, 0x140c376da }, kAddSites[2]{ 0x1421b1d9f, 0x1421b1f11 }, kWaitSites[2]{ 0x1421f230f, 0x1421f9e10 };

        using KickFn = void(void*, void*);
        using AddJobFn = void(void*, void*, void*, void*);
        using WaitFn = std::uintptr_t(void*, void*, void*, void*, std::uint8_t, void*, float, void*, void*);
        using JobFn = void(void*, void*);

        REL::THook<KickFn>* g_kick = nullptr;
        REL::THook<AddJobFn>* g_addJob = nullptr;
        REL::THook<WaitFn>* g_wait = nullptr;
        bool g_trace = false;

        // [Debug] bTraceVisQuery
        double g_msPerTick = 0.0;
        JobFn* g_jobFn = nullptr;
        struct Slot { std::atomic<void*> block{ nullptr }; std::atomic<std::int64_t> start{ 0 }, end{ 0 }; };
        Slot g_slots[16];
        std::int64_t g_kickStart = 0, g_kickEnd = 0;   // render thread only
        int g_frames = 0;
        struct Sums { double kick = 0, gap = 0, wait = 0, jobs = 0, jobLongest = 0, firstStart = 0, lastStart = 0, lastEnd = 0, found = 0; int kicks = 0, waits = 0, timed = 0, jobCount = 0, foundMin = INT_MAX, foundMax = 0; } g_sums;

        std::int64_t Now() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }

        void Job(void* a_block, void* a_b)
        {
            const std::int64_t t0 = Now();
            g_jobFn(a_block, a_b);
            const std::int64_t t1 = Now();
            for (auto& slot : g_slots) {
                void* expected = nullptr;
                if (slot.block.load() == a_block || slot.block.compare_exchange_strong(expected, a_block) || expected == a_block) {
                    slot.start.store(t0);
                    slot.end.store(t1);
                    return;
                }
            }
        }

        void AddJob(void* a_list, void* a_fn, void* a_block, void* a_d)
        {
            const bool ours = a_fn == reinterpret_cast<void*>(At(kJob));
            (*g_addJob)(a_list, ours ? reinterpret_cast<void*>(&Job) : a_fn, a_block, a_d);
        }

        void Kick(void* a_query, void* a_b)
        {
            const std::int64_t t0 = Now();
            (*g_kick)(a_query, a_b);
            g_kickStart = t0;
            g_kickEnd = Now();
            ++g_sums.kicks;
            g_sums.kick += (g_kickEnd - t0) * g_msPerTick;
        }

        std::uintptr_t Wait(void* a, void* b, void* c, void* d, std::uint8_t e, void* f, float g, void* h, void* i)
        {
            const std::int64_t t0 = Now();
            const std::uintptr_t r = (*g_wait)(a, b, c, d, e, f, g, h, i);
            const std::int64_t t1 = Now();
            ++g_sums.waits;
            if (g_kickEnd) {
                std::int64_t first = INT64_MAX, last = 0, lastEnd = 0, longest = 0;
                int n = 0;
                for (auto& slot : g_slots) {
                    const std::int64_t s0 = slot.start.load(), s1 = slot.end.load();
                    if (!slot.block.load() || s0 < g_kickStart) continue;
                    ++n;
                    first = std::min(first, s0);
                    last = std::max(last, s0);
                    lastEnd = std::max(lastEnd, s1);
                    longest = std::max(longest, s1 - s0);
                    g_sums.jobs += (s1 - s0) * g_msPerTick;
                }
                if (n) {
                    ++g_sums.timed;
                    g_sums.jobCount += n;
                    g_sums.gap += (t0 - g_kickEnd) * g_msPerTick;
                    g_sums.wait += (t1 - t0) * g_msPerTick;
                    g_sums.jobLongest += longest * g_msPerTick;
                    g_sums.firstStart += (first - g_kickEnd) * g_msPerTick;
                    g_sums.lastStart += (last - g_kickEnd) * g_msPerTick;
                    g_sums.lastEnd += (lastEnd - t0) * g_msPerTick;
                }
                // What the merge found: the bits set in block 0's set (+0x19200, +0x19218 bits), which the wait reads after the merge.
                if (const auto* blocks = *reinterpret_cast<std::uint8_t* const*>(static_cast<std::uint8_t*>(a) + 0x108)) {
                    const auto* bits = *reinterpret_cast<const std::uint32_t* const*>(blocks + 0x19200);
                    const int count = *reinterpret_cast<const int*>(blocks + 0x19218);
                    if (bits && count > 0) {
                        int found = 0;
                        for (int w = 0; w < (count + 31) / 32; ++w) found += std::popcount(bits[w]);
                        g_sums.found += found;
                        g_sums.foundMin = std::min(g_sums.foundMin, found);
                        g_sums.foundMax = std::max(g_sums.foundMax, found);
                    }
                }
                g_kickEnd = 0;
            }
            return r;
        }

        template <class Fn>
        REL::THook<Fn>* Hook(const char* a_name, const std::uintptr_t (&a_sites)[2], Fn* a_thunk, int& a_count)
        {
            REL::THook<Fn>* first = nullptr;
            for (const auto site : a_sites) {
                auto* h = new REL::THook<Fn>(a_name, REL::Offset{ site - kImage }, 0, a_thunk);
                if (h->Init() && h->Enable()) ++a_count;
                if (!first) first = h;   // both sites call the same function, so either hook's original serves
            }
            return first;
        }
    }

    void Install()
    {
        if (!GetSettings().traceVisQuery) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) { REX::INFO("visquery: not 1.11.240; off"); return; }
        bool ok = true;
        for (int i = 0; i < 2; ++i) ok = ok && callsite::Is(At(kKickSites[i]), At(kKick)) && callsite::Is(At(kAddSites[i]), At(kAddJob)) && callsite::Is(At(kWaitSites[i]), At(kWait));
        const auto lea = [](std::uintptr_t a_va) {
            const auto* p = reinterpret_cast<const std::uint8_t*>(At(a_va));
            std::int32_t d;
            std::memcpy(&d, p + 3, 4);
            return p[0] == 0x48 && p[1] == 0x8D && p[2] == 0x15 && At(a_va) + 7 + d == At(kJob);
        };
        ok = ok && lea(0x1421b1d87) && lea(0x1421b1ef9);
        if (!ok) { REX::WARN("visquery: the game's code isn't as expected; off"); return; }
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        g_msPerTick = 1000.0 / static_cast<double>(f.QuadPart);
        g_jobFn = reinterpret_cast<JobFn*>(At(kJob));
        g_trace = true;
        int n = 0;
        g_kick = Hook<KickFn>("vis query kick", kKickSites, &Kick, n);
        g_addJob = Hook<AddJobFn>("vis query job", kAddSites, &AddJob, n);
        g_wait = Hook<WaitFn>("vis query wait", kWaitSites, &Wait, n);
        REX::INFO("visquery: [Debug] bTraceVisQuery: {} of 6 sites hooked", n);
    }

    void FrameDone()
    {
        if (!g_trace || !g_wait || ++g_frames < 600) return;
        const auto& m = g_sums;
        const double t = m.timed ? m.timed : 1;
        REX::INFO("threadtrace: vis query over {} frames: kicks {}, waits {}, {} timed; kick {:.3f} ms, then {:.3f} ms to the wait, the wait {:.3f} ms; "
            "jobs {:.2f} a frame, {:.3f} ms each, the longest {:.3f}; first job started {:.3f} ms after the kick, the last {:.3f}; the last ended {:.3f} ms "
            "after the wait began; found {:.1f} a frame ({} to {})", g_frames, m.kicks, m.waits, m.timed, m.kicks ? m.kick / m.kicks : 0.0, m.gap / t, m.wait / t,
            m.jobCount / t, m.jobCount ? m.jobs / m.jobCount : 0.0, m.jobLongest / t, m.firstStart / t, m.lastStart / t, m.lastEnd / t, m.found / t,
            m.foundMin == INT_MAX ? 0 : m.foundMin, m.foundMax);
        g_sums = {};
        g_frames = 0;
    }
}
