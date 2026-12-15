// 1.11.240: kick id 2317367, wait id 2317368, job 0x1421b3b70 via 0x141688350, 0x19220-byte blocks at +0x108 (id 2317361), freed by 0x1421b7230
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
#include <format>
#include <thread>

namespace ngvr::visquery
{
    namespace
    {
        constexpr std::uintptr_t kImage = 0x140000000;
        std::uintptr_t At(std::uintptr_t a_va) { return REL::Offset{ a_va - kImage }.address(); }

        constexpr std::size_t kBlock = 0x19220;
        constexpr std::uintptr_t kKick = 0x1421b1c00, kWait = 0x1421b1f80, kAddJob = 0x141688350, kJob = 0x1421b3b70;
        constexpr std::uintptr_t kKickSites[2]{ 0x140c3410c, 0x140c376da }, kAddSites[2]{ 0x1421b1d9f, 0x1421b1f11 }, kWaitSites[2]{ 0x1421f230f, 0x1421f9e10 };

        struct Count { std::uintptr_t at; std::uint8_t bytes[8]; std::size_t length; std::size_t number; int minus; };
        constexpr Count kCounts[4]{
            { 0x1421b1cae, { 0x45, 0x8D, 0x6E, 0x04 }, 4, 3, 0 },                           // lea r13d,[r14+4]: the kick's loop
            { 0x1421b1e15, { 0x45, 0x8D, 0x6E, 0x04 }, 4, 3, 0 },                           // the same, its other branch
            { 0x1421b3c02, { 0xC7, 0x44, 0x24, 0x40, 0x04, 0x00, 0x00, 0x00 }, 8, 4, 0 },   // mov dword [rsp+0x40],4: the job's count
            { 0x1421b218c, { 0x41, 0xBE, 0x03, 0x00, 0x00, 0x00 }, 6, 2, 1 },               // mov r14d,3: the blocks merged into block 0
        };

        using KickFn = void(void*, void*);
        using AddJobFn = void(void*, void*, void*, void*);
        using WaitFn = std::uintptr_t(void*, void*, void*, void*, std::uint8_t, void*, float, void*, void*);
        using JobFn = void(void*, void*);
        using AllocFn = void*(void*, std::size_t, std::uint32_t, bool);
        using CtorFn = void*(void*);
        using ArrayDeleteFn = void*(void*, std::uint32_t);

        REL::THook<KickFn>* g_kick = nullptr;
        REL::THook<AddJobFn>* g_addJob = nullptr;
        REL::THook<WaitFn>* g_wait = nullptr;
        int g_jobs = 4;
        int g_counts = 4;
        bool g_trace = false;

        bool WriteCounts(int a_jobs)
        {
            for (const auto& c : kCounts) {
                std::uint8_t bytes[8];
                std::memcpy(bytes, c.bytes, c.length);
                bytes[c.number] = static_cast<std::uint8_t>(a_jobs - c.minus);
                if (!REL::WriteSafe(At(c.at), bytes, c.length)) return false;
            }
            g_counts = a_jobs;
            return true;
        }

        // made as id 2317361 makes its four (0x1421b1391 to 0x1421b146b)
        std::uint8_t* MakeBlocks(int a_jobs)
        {
            if (*reinterpret_cast<const int*>(At(0x143e75c90)) != 2) return nullptr;   // the memory manager's once-flag, set long before
            auto* const alloc = reinterpret_cast<AllocFn*>(At(0x141657de0));
            void* const manager = reinterpret_cast<void*>(At(0x143e74ab0));
            auto* const mem = static_cast<std::uint8_t*>(alloc(manager, 8 + a_jobs * kBlock, 0, false));
            if (!mem) return nullptr;
            *reinterpret_cast<std::uint64_t*>(mem) = static_cast<std::uint64_t>(a_jobs);
            std::uint8_t* const blocks = mem + 8;
            for (int i = 0; i < a_jobs; ++i) {
                std::uint8_t* const b = blocks + i * kBlock;
                reinterpret_cast<CtorFn*>(At(0x1422623f0))(b);
                reinterpret_cast<CtorFn*>(At(0x142261330))(b + 0x19000);
                *reinterpret_cast<std::uint64_t*>(b + 0x19200) = 0;
                *reinterpret_cast<std::uint32_t*>(b + 0x19218) = 0;
                void* const lists = alloc(manager, 0x10800, 0, false);
                if (lists) reinterpret_cast<CtorFn*>(At(0x142261fc0))(lists);
                *reinterpret_cast<void**>(b + 0x19208) = lists;
                *reinterpret_cast<std::uint32_t*>(b + 0x19210) = 0;
                *reinterpret_cast<std::uint32_t*>(b + 0x19214) = static_cast<std::uint32_t>(i);
            }
            return blocks;
        }

        // on the render thread before the game's kick, while no job runs
        void Widen(std::uint8_t* a_query)
        {
            auto*& blocks = *reinterpret_cast<std::uint8_t**>(a_query + 0x108);
            if (!blocks) return;
            const auto have = *reinterpret_cast<const std::uint64_t*>(blocks - 8);
            if (have == static_cast<std::uint64_t>(g_jobs)) {
                if (g_counts != g_jobs && !WriteCounts(g_jobs)) WriteCounts(4);
                return;
            }
            static int s_warned = 0;
            if (have != 4) {
                if (s_warned++ < 3) REX::WARN("visquery: the query object's array has {} blocks, not 4; left, its counts four", have);
                if (g_counts != 4) WriteCounts(4);
                return;
            }
            std::uint8_t* const fresh = MakeBlocks(g_jobs);
            if (!fresh) {
                if (s_warned++ < 3) REX::WARN("visquery: couldn't make {} blocks; the game's four kept", g_jobs);
                if (g_counts != 4) WriteCounts(4);
                return;
            }
            std::uint8_t* const old = blocks;
            blocks = fresh;
            reinterpret_cast<ArrayDeleteFn*>(At(0x1421b7230))(old, 3);
            const bool written = g_counts == g_jobs || WriteCounts(g_jobs);
            if (!written) WriteCounts(4);
            static int s_said = 0;
            if (s_said++ < 3) REX::INFO("visquery: the query object {} split into {} jobs ([Game] iVisQueryJobs){}", static_cast<void*>(a_query), g_jobs,
                written ? "" : ", but the counts couldn't be written: four");
        }

        double g_msPerTick = 0.0;
        JobFn* g_jobFn = nullptr;
        struct Slot { std::atomic<void*> block{ nullptr }; std::atomic<std::int64_t> start{ 0 }, end{ 0 }; };
        Slot g_slots[16];
        std::int64_t g_kickStart = 0, g_kickEnd = 0;   // render thread only
        int g_frames = 0;
        struct Sums { double kick = 0, gap = 0, wait = 0, jobs = 0, jobLongest = 0, firstStart = 0, lastStart = 0, lastEnd = 0, found = 0; int kicks = 0, waits = 0, timed = 0, jobCount = 0, foundMin = INT_MAX, foundMax = 0, hashes = 0; std::uint64_t hash = 0; } g_sums;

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

        // g_left holds one extra for the kick while it queues, so g_done can't fire before all are given out
        struct Work { void* block = nullptr; void* arg = nullptr; };
        int g_workers = 0;
        Work g_work[12];
        HANDLE g_go[12]{};
        HANDLE g_done = nullptr;
        std::atomic<int> g_left{ 0 };
        bool g_kicked = false;   // render thread only: a kick gave out blocks that the wait hasn't waited for yet

        void Worker(int a_index)
        {
            for (;;) {
                WaitForSingleObject(g_go[a_index], INFINITE);
                const Work w = g_work[a_index];
                if (g_trace) Job(w.block, w.arg);
                else g_jobFn(w.block, w.arg);
                if (g_left.fetch_sub(1) == 1) SetEvent(g_done);
            }
        }

        void AddJob(void* a_list, void* a_fn, void* a_block, void* a_d)
        {
            const bool ours = a_fn == reinterpret_cast<void*>(At(kJob));
            if (ours && g_workers) {
                const auto index = *reinterpret_cast<const std::uint32_t*>(static_cast<const std::uint8_t*>(a_block) + 0x19214);
                if (index >= 4 && static_cast<int>(index - 4) < g_workers) {
                    g_left.fetch_add(1);
                    g_work[index - 4] = { a_block, a_d };
                    SetEvent(g_go[index - 4]);
                    return;
                }
            }
            (*g_addJob)(a_list, ours && g_trace ? reinterpret_cast<void*>(&Job) : a_fn, a_block, a_d);
        }

        void Kick(void* a_query, void* a_b)
        {
            if (g_jobs != 4 && a_query) Widen(static_cast<std::uint8_t*>(a_query));
            if (g_workers) {
                if (g_kicked) WaitForSingleObject(g_done, INFINITE);   // kicked again with no wait between: the blocks are still being worked
                ResetEvent(g_done);
                g_left.store(1);
                g_kicked = true;
            }
            const std::int64_t t0 = g_trace ? Now() : 0;
            (*g_kick)(a_query, a_b);
            if (g_workers && g_left.fetch_sub(1) == 1) SetEvent(g_done);
            if (!g_trace) return;
            g_kickStart = t0;
            g_kickEnd = Now();
            ++g_sums.kicks;
            g_sums.kick += (g_kickEnd - t0) * g_msPerTick;
        }

        std::uintptr_t Wait(void* a, void* b, void* c, void* d, std::uint8_t e, void* f, float g, void* h, void* i)
        {
            if (g_kicked) {
                WaitForSingleObject(g_done, INFINITE);   // the game's merge reads NGVR's blocks, so they must be done first
                g_kicked = false;
            }
            if (!g_trace) return (*g_wait)(a, b, c, d, e, f, g, h, i);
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
                // block 0's bit set after the merge: words at +0x19200, bit count at +0x19218, as the wait reads them
                if (const auto* blocks = *reinterpret_cast<std::uint8_t* const*>(static_cast<std::uint8_t*>(a) + 0x108)) {
                    const auto* bits = *reinterpret_cast<const std::uint32_t* const*>(blocks + 0x19200);
                    const int count = *reinterpret_cast<const int*>(blocks + 0x19218);
                    if (bits && count > 0) {
                        int found = 0;
                        std::uint64_t hash = 0xcbf29ce484222325ull;   // the same set, the same hash: FNV-1a over the set's words
                        for (int w = 0; w < (count + 31) / 32; ++w) {
                            found += std::popcount(bits[w]);
                            hash = (hash ^ bits[w]) * 0x100000001b3ull;
                        }
                        if (g_sums.hashes == 0 || hash != g_sums.hash) ++g_sums.hashes;
                        g_sums.hash = hash;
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
        const auto& s = GetSettings();
        g_trace = s.traceVisQuery;
        const int jobs = s.visQueryJobs <= 0 ? 4 : std::clamp(s.visQueryJobs, 4, 16);
        if (!g_trace && jobs == 4) return;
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
        for (const auto& c : kCounts) ok = ok && std::memcmp(reinterpret_cast<const void*>(At(c.at)), c.bytes, c.length) == 0;
        if (!ok) { REX::WARN("visquery: the game's code isn't as expected; off"); return; }
        g_jobs = jobs;
        g_jobFn = reinterpret_cast<JobFn*>(At(kJob));
        if (jobs > 4) {
            g_done = CreateEventW(nullptr, TRUE, TRUE, nullptr);
            for (int i = 0; g_done && i < jobs - 4; ++i) {
                g_go[i] = CreateEventW(nullptr, FALSE, FALSE, nullptr);
                if (!g_go[i]) break;
                std::thread(Worker, i).detach();
                g_workers = i + 1;
            }
            if (g_workers != jobs - 4) { REX::WARN("visquery: {} of {} threads made; the game's four jobs kept", g_workers, jobs - 4); g_workers = 0; g_jobs = 4; }
        }
        int n = 0;
        g_kick = Hook<KickFn>("vis query kick", kKickSites, &Kick, n);
        if (g_trace) {
            LARGE_INTEGER f;
            QueryPerformanceFrequency(&f);
            g_msPerTick = 1000.0 / static_cast<double>(f.QuadPart);
        }
        if (g_trace || g_workers) {
            g_addJob = Hook<AddJobFn>("vis query job", kAddSites, &AddJob, n);
            g_wait = Hook<WaitFn>("vis query wait", kWaitSites, &Wait, n);
        }
        REX::INFO("visquery: [Game] iVisQueryJobs {} ({}), [Debug] bTraceVisQuery {}: {} of {} sites hooked", s.visQueryJobs, g_jobs == 4 ? std::string("the game's four") :
            std::format("split at the first kick, the jobs past the game's four on {} of NGVR's threads", g_workers), g_trace ? 1 : 0, n, g_trace || g_workers ? 6 : 2);
    }

    void FrameDone()
    {
        if (!g_trace || !g_wait || ++g_frames < 600) return;
        const auto& m = g_sums;
        const double t = m.timed ? m.timed : 1;
        REX::INFO("threadtrace: vis query over {} frames: kicks {}, waits {}, {} timed; kick {:.3f} ms, then {:.3f} ms to the wait, the wait {:.3f} ms; "
            "jobs {:.2f} a frame, {:.3f} ms each, the longest {:.3f}; first job started {:.3f} ms after the kick, the last {:.3f}; the last ended {:.3f} ms "
            "after the wait began; found {:.1f} a frame ({} to {}), the set's hash {:#018x} at the end, {} runs of one set", g_frames, m.kicks, m.waits, m.timed, m.kicks ? m.kick / m.kicks : 0.0, m.gap / t, m.wait / t,
            m.jobCount / t, m.jobCount ? m.jobs / m.jobCount : 0.0, m.jobLongest / t, m.firstStart / t, m.lastStart / t, m.lastEnd / t, m.found / t,
            m.foundMin == INT_MAX ? 0 : m.foundMin, m.foundMax, m.hash, m.hashes);
        g_sums = {};
        g_frames = 0;
    }
}
