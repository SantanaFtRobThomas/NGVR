// SubmitQueue.cpp - [Game] iSubmitThread: the immediate context's calls queued for a thread of NGVR's own (SubmitQueue.h).
//
// The render thread is the one that presents. Its calls that only set state, copy or draw are written into a command buffer as records,
// their arguments copied and their objects held for the frame, and replayed in order on DXVK by whoever holds the context's lock: NGVR's
// thread (stage 3), or the render thread itself when it next needs the queue empty (stage 2, for proving the replay). Calls that return
// something empty the queue first and go straight to DXVK under the lock. So do calls from any other thread.
//
// Buffers mapped with DISCARD get memory of the queue's own, copied into DXVK's fresh memory when the queue reaches the unmap. A buffer
// mapped with NO_OVERWRITE (the game's ring of vertices) is mapped on DXVK once, the queue empty, and DXVK's pointer is handed out after
// that, as DXVK's own NO_OVERWRITE does; its DISCARD empties the queue and maps on DXVK, which moves the pointer.
#include "SubmitQueue.h"
#include "Config.h"

#include <windows.h>
#include <d3d11_4.h>
#include <psapi.h>
#include <intrin.h>
#include <cstring>
#include <tuple>

#pragma comment(lib, "synchronization.lib")

namespace ngvr::submitq
{
    namespace
    {
        constexpr int kSlots = 149;               // ID3D11DeviceContext4's vtable, d3d11_3.h's order
        constexpr int kRun = kSlots, kEpoch = kSlots + 1, kFull = kSlots + 2, kDirectWhy = kSlots + 8, kWhys = kSlots + 16;
        constexpr int kLogEvery = 600;
        constexpr const char* kNames[kSlots]{
            "QueryInterface", "AddRef", "Release", "GetDevice", "GetPrivateData", "SetPrivateData", "SetPrivateDataInterface", "VSSetConstantBuffers",
            "PSSetShaderResources", "PSSetShader", "PSSetSamplers", "VSSetShader", "DrawIndexed", "Draw", "Map", "Unmap",
            "PSSetConstantBuffers", "IASetInputLayout", "IASetVertexBuffers", "IASetIndexBuffer", "DrawIndexedInstanced", "DrawInstanced", "GSSetConstantBuffers", "GSSetShader",
            "IASetPrimitiveTopology", "VSSetShaderResources", "VSSetSamplers", "Begin", "End", "GetData", "SetPredication", "GSSetShaderResources",
            "GSSetSamplers", "OMSetRenderTargets", "OMSetRenderTargetsAndUAVs", "OMSetBlendState", "OMSetDepthStencilState", "SOSetTargets", "DrawAuto", "DrawIndexedInstancedIndirect",
            "DrawInstancedIndirect", "Dispatch", "DispatchIndirect", "RSSetState", "RSSetViewports", "RSSetScissorRects", "CopySubresourceRegion", "CopyResource",
            "UpdateSubresource", "CopyStructureCount", "ClearRenderTargetView", "ClearUnorderedAccessViewUint", "ClearUnorderedAccessViewFloat", "ClearDepthStencilView", "GenerateMips", "SetResourceMinLOD",
            "GetResourceMinLOD", "ResolveSubresource", "ExecuteCommandList", "HSSetShaderResources", "HSSetShader", "HSSetSamplers", "HSSetConstantBuffers", "DSSetShaderResources",
            "DSSetShader", "DSSetSamplers", "DSSetConstantBuffers", "CSSetShaderResources", "CSSetUnorderedAccessViews", "CSSetShader", "CSSetSamplers", "CSSetConstantBuffers",
            "VSGetConstantBuffers", "PSGetShaderResources", "PSGetShader", "PSGetSamplers", "VSGetShader", "PSGetConstantBuffers", "IAGetInputLayout", "IAGetVertexBuffers",
            "IAGetIndexBuffer", "GSGetConstantBuffers", "GSGetShader", "IAGetPrimitiveTopology", "VSGetShaderResources", "VSGetSamplers", "GetPredication", "GSGetShaderResources",
            "GSGetSamplers", "OMGetRenderTargets", "OMGetRenderTargetsAndUAVs", "OMGetBlendState", "OMGetDepthStencilState", "SOGetTargets", "RSGetState", "RSGetViewports",
            "RSGetScissorRects", "HSGetShaderResources", "HSGetShader", "HSGetSamplers", "HSGetConstantBuffers", "DSGetShaderResources", "DSGetShader", "DSGetSamplers",
            "DSGetConstantBuffers", "CSGetShaderResources", "CSGetUnorderedAccessViews", "CSGetShader", "CSGetSamplers", "CSGetConstantBuffers", "ClearState", "Flush",
            "GetType", "GetContextFlags", "FinishCommandList", "CopySubresourceRegion1", "UpdateSubresource1", "DiscardResource", "DiscardView", "VSSetConstantBuffers1",
            "HSSetConstantBuffers1", "DSSetConstantBuffers1", "GSSetConstantBuffers1", "PSSetConstantBuffers1", "CSSetConstantBuffers1", "VSGetConstantBuffers1", "HSGetConstantBuffers1", "DSGetConstantBuffers1",
            "GSGetConstantBuffers1", "PSGetConstantBuffers1", "CSGetConstantBuffers1", "SwapDeviceContextState", "ClearView", "DiscardView1", "UpdateTileMappings", "CopyTileMappings",
            "CopyTiles", "UpdateTiles", "ResizeTilePool", "TiledResourceBarrier", "IsAnnotationEnabled", "SetMarkerInt", "BeginEventInt", "EndEvent",
            "Flush1", "SetHardwareProtectionState", "GetHardwareProtectionState", "Signal", "Wait",
        };
        constexpr const char* kDirectNames[]{ "present", "submit", "dlss", "other" };
        const char* WhyName(int a_why)
        {
            if (a_why < kSlots) return kNames[a_why];
            if (a_why == kRun) return "run";
            if (a_why == kEpoch) return "epoch";
            if (a_why == kFull) return "full";
            if (a_why >= kDirectWhy && a_why < kDirectWhy + 4) return kDirectNames[a_why - kDirectWhy];
            return "?";
        }
        // DXVK's extension context (d3d11_interfaces.h in DXVK, zlib licence): answers QueryInterface only on DXVK.
        constexpr GUID kIIDDxvkExtContext{ 0xfd0bca13, 0x5cb6, 0x4c3a, { 0x98, 0x7e, 0x47, 0x50, 0xde, 0x2c, 0xa7, 0x91 } };

        int g_stage = 0;
        ID3D11DeviceContext* g_ctx = nullptr;
        void* g_orig[kSlots]{};
        DWORD g_render = 0;                       // the thread that presents
        int g_directDepth = 0;                    // the render thread's own
        int g_directWhy = kDirectWhy + 3;
        std::uint64_t g_frames = 0;
        std::int64_t g_tickHz = 1;

        std::string Where(void* a_at);           // a code address as module+offset, the game's as its address
        inline DWORD Tid() { return __readgsdword(0x48); }   // the TEB's thread id, as GetCurrentThreadId reads it
        inline std::int64_t Ticks() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
        template <class Fn> inline Fn Orig(int a_slot) { return reinterpret_cast<Fn>(g_orig[a_slot]); }

        // The render thread's time in the queued calls by kind: every 16th call of each timed with the processor's counter, in the log.
        enum : int { kCostPlain, kCostArray, kCostShader, kCostBuffers1, kCostMap, kCostUnmap, kCostVb, kCostOm, kCostBlend, kCostHold, kCosts };
        constexpr const char* kCostNames[kCosts]{ "plain", "arrays", "shaders", "constant buffers 1", "map", "unmap", "vertex buffers", "targets", "blend", "hold" };
        std::uint64_t g_costSeen[kCosts]{}, g_costTimed[kCosts]{}, g_costCycles[kCosts]{};
        std::uint64_t g_tscAt = 0;
        std::int64_t g_qpcAt = 0;
        struct Timed
        {
            int k;
            std::uint64_t t0 = 0;
            explicit Timed(int a_k, bool a_on = true) : k(a_k) { if (a_on && (++g_costSeen[a_k] & 15) == 0) t0 = __rdtsc(); }
            ~Timed() { if (t0) { g_costCycles[k] += __rdtsc() - t0; ++g_costTimed[k]; } }
            Timed(const Timed&) = delete;
            Timed& operator=(const Timed&) = delete;
        };

        // ---- counts, the render thread's unless said
        std::uint64_t g_calls[kWhys]{};           // a call to each slot, queued or not
        std::uint64_t g_inDirect = 0;
        std::uint64_t g_inDirectBy[4]{};
        std::atomic<std::uint64_t> g_otherCalls[kSlots]{};
        std::atomic<DWORD> g_otherTid[8]{};
        std::atomic<std::uint64_t> g_otherTidCalls[8]{};
        std::uint64_t g_drains[kWhys]{};
        std::uint64_t g_drainTicks = 0, g_drainTicksBy[kWhys]{};
        std::uint64_t g_behind = 0, g_behindBy[kWhys]{}, g_drainWaitTicks = 0;   // NGVR's thread at a drain: bytes of records not made yet, the wait for it to stop
        std::uint64_t g_sinceDrain = 0;
        std::uint64_t g_seg[7]{}, g_segCalls[7]{};   // stretches between drains of 0, 1-15, 16-63, 64-255, 256-1023, 1024-4095, more calls
        std::uint64_t g_records = 0, g_bytes = 0, g_holds = 0, g_shadowMaps = 0, g_shadowBytes = 0, g_ringHits = 0, g_ringChecks = 0, g_ringMoved = 0;
        std::uint64_t g_bigDiscards = 0, g_otherMaps = 0, g_texUpdates = 0, g_bufUpdates = 0, g_notReady = 0;
        std::atomic<std::uint64_t> g_foreign{ 0 };
        struct Caller { void* at; int why; std::uint64_t n; };
        Caller g_callers[2048]{};

        void NoteCaller(int a_why, void* a_at)
        {
            const auto key = reinterpret_cast<std::uintptr_t>(a_at) ^ (static_cast<std::uintptr_t>(a_why) << 52);
            for (std::size_t i = 0, h = (key * 0x9E3779B97F4A7C15ull) >> 53; i < 16; ++i) {
                auto& c = g_callers[(h + i) & 2047];
                if (c.n && c.at == a_at && c.why == a_why) { ++c.n; return; }
                if (!c.n) { c = { a_at, a_why, 1 }; return; }
            }
        }
        void NoteDrain(int a_why, void* a_at)
        {
            const std::uint64_t n = g_sinceDrain;
            const int b = n == 0 ? 0 : n < 16 ? 1 : n < 64 ? 2 : n < 256 ? 3 : n < 1024 ? 4 : n < 4096 ? 5 : 6;
            ++g_seg[b];
            g_segCalls[b] += n;
            g_sinceDrain = 0;
            ++g_drains[a_why];
            NoteCaller(a_why, a_at);
        }
        void CountOther(int a_slot, DWORD a_tid)
        {
            g_otherCalls[a_slot].fetch_add(1, std::memory_order_relaxed);
            for (int i = 0; i < 8; ++i) {
                DWORD seen = g_otherTid[i].load(std::memory_order_relaxed);
                if (seen == 0 && g_otherTid[i].compare_exchange_strong(seen, a_tid)) seen = a_tid;
                if (seen == a_tid) { g_otherTidCalls[i].fetch_add(1, std::memory_order_relaxed); return; }
            }
        }

        // ---- the queue
        struct Rec
        {
            void (*exec)(Rec*);
            std::uint32_t size;
            std::uint32_t slot;
        };
        constexpr std::size_t kCmdBytes = 64ull << 20, kArenaBytes = 64ull << 20, kShadowMax = 1u << 20, kInlineMax = 4u << 20;
        constexpr std::uint64_t kPosMask = (1ull << 40) - 1;
        std::uint8_t* g_cmd = nullptr;
        std::size_t g_cmdPos = 0;
        std::uint8_t* g_arena = nullptr;
        std::size_t g_arenaPos = 0;
        std::uint64_t g_gen = 1;
        int g_unpublished = 0;
        alignas(64) std::atomic<std::uint64_t> g_published{ 1ull << 40 };
        alignas(64) std::atomic<std::uint64_t> g_consumed{ 1ull << 40 };
        alignas(64) std::atomic<int> g_sleeping{ 0 };
        alignas(64) std::atomic<bool> g_wantDrain{ false };
        alignas(64) std::atomic<std::uint64_t> g_endDone{ 0 };
        // What both threads write sits on lines of its own, so neither thread's writes take the other's lines away on every record.
        struct alignas(64) ReadLine { std::uint64_t gen = 1, pos = 0; };   // under the lock: how far the queue's been made
        ReadLine g_read;
        struct alignas(64) LockLine { SRWLOCK lock = SRWLOCK_INIT; std::atomic<DWORD> owner{ 0 }; };   // owner: DXVK's calls on itself from there go straight to it
        LockLine g_lockLine;
        struct alignas(64) ConsumerLine { std::atomic<std::uint64_t> ticks{ 0 }, batches{ 0 }, sleeps{ 0 }; };   // NGVR's thread's counts
        ConsumerLine g_cons;
        HANDLE g_thread = nullptr;

        void Publish()
        {
            g_unpublished = 0;
            g_published.store((g_gen << 40) | g_cmdPos, std::memory_order_seq_cst);
            if (g_sleeping.load(std::memory_order_seq_cst)) WakeByAddressSingle(&g_published);
        }
        inline void Commit()
        {
            ++g_records;
            ++g_sinceDrain;
            if (g_stage == 3 && ++g_unpublished >= 32) Publish();
        }
        void Lock()
        {
            bool got = false;
            for (int i = 0; i < 20000 && !got; ++i) {
                got = TryAcquireSRWLockExclusive(&g_lockLine.lock);
                if (!got) _mm_pause();
            }
            if (!got) AcquireSRWLockExclusive(&g_lockLine.lock);
            g_lockLine.owner.store(Tid(), std::memory_order_relaxed);
        }
        bool TryLock()
        {
            if (!TryAcquireSRWLockExclusive(&g_lockLine.lock)) return false;
            g_lockLine.owner.store(Tid(), std::memory_order_relaxed);
            return true;
        }
        void Unlock()
        {
            g_lockLine.owner.store(0, std::memory_order_relaxed);
            ReleaseSRWLockExclusive(&g_lockLine.lock);
        }

        // Under the lock: the records published so far, in order. a_yield: NGVR's thread, which stops early when the render thread wants them.
        void Consume(bool a_yield)
        {
            const std::uint64_t p = g_published.load(std::memory_order_acquire);
            const std::uint64_t gen = p >> 40, end = p & kPosMask;
            if (gen != g_read.gen) { g_read.gen = gen; g_read.pos = 0; }
            std::uint64_t pos = g_read.pos;
            int n = 0;
            while (pos < end) {
                auto* r = reinterpret_cast<Rec*>(g_cmd + pos);
                if (r->size == 0 || (r->size & 15) || pos + r->size > end) [[unlikely]] {
                    REX::CRITICAL("submitq: a record at {} of {} reads size {} (call {}): the queue is broken", pos, end, r->size, r->slot);
                    pos = end;
                    break;
                }
                pos += r->size;
                r->exec(r);
                if (a_yield && (++n & 31) == 0 && g_wantDrain.load(std::memory_order_relaxed)) break;
            }
            g_read.pos = pos;
            g_consumed.store((g_read.gen << 40) | pos, std::memory_order_release);
        }

        struct Pending { ID3D11Resource* res; void* data; UINT size; };
        alignas(64) Pending g_pending[16]{};                  // buffers mapped with DISCARD into the arena, not unmapped yet
        int g_pendingCount = 0;
        // The game maps a few big rings so and a buffer of its own for each of some hundreds of things it draws (241 at Diamond City). Each is
        // held while in the table, so its address can't come back as another buffer's; one not mapped for 600 frames is let go.
        struct Ring { ID3D11Resource* res; D3D11_MAPPED_SUBRESOURCE m; std::uint64_t used; };
        constexpr std::size_t kRings = 1024;
        Ring g_rings[kRings]{};
        int g_ringCount = 0;
        Ring* g_ringIndex[kRings * 2]{};
        inline std::size_t RingHash(ID3D11Resource* a_r) { return (reinterpret_cast<std::uintptr_t>(a_r) * 0x9E3779B97F4A7C15ull) >> 53; }
        Ring* FindRing(ID3D11Resource* a_r)
        {
            if (!g_ringCount) return nullptr;
            for (std::size_t i = RingHash(a_r);; i = (i + 1) & (kRings * 2 - 1)) {
                Ring* ring = g_ringIndex[i];
                if (!ring || ring->res == a_r) return ring;
            }
        }
        void IndexRing(Ring* a_ring)
        {
            std::size_t i = RingHash(a_ring->res);
            while (g_ringIndex[i]) i = (i + 1) & (kRings * 2 - 1);
            g_ringIndex[i] = a_ring;
        }
        Ring* AddRing(ID3D11Resource* a_r)
        {
            if (g_ringCount == static_cast<int>(kRings)) return nullptr;
            a_r->AddRef();
            Ring* ring = &g_rings[g_ringCount++];
            ring->res = a_r;
            ring->used = 0;
            IndexRing(ring);
            return ring;
        }
        std::uint64_t g_ringsLetGo = 0;
        void LetRingsGo(std::uint64_t a_since)   // the render thread, between calls
        {
            int kept = 0;
            for (int i = 0; i < g_ringCount; ++i) {
                if (g_rings[i].used >= a_since) g_rings[kept++] = g_rings[i];
                else { g_rings[i].res->Release(); ++g_ringsLetGo; }
            }
            if (kept == g_ringCount) return;
            g_ringCount = kept;
            std::fill(std::begin(g_ringIndex), std::end(g_ringIndex), nullptr);
            for (int i = 0; i < g_ringCount; ++i) IndexRing(&g_rings[i]);
        }
        std::uint64_t g_ringDiscards = 0, g_ringFirsts = 0;

        using MapFn = HRESULT(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT, D3D11_MAP, UINT, D3D11_MAPPED_SUBRESOURCE*);
        using UnmapFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT);

        // Under the lock with the queue empty, now and then: a ring's pointer as DXVK has it, against the one handed out.
        void CheckRing()
        {
            if (!g_ringCount) return;
            static std::uint64_t s_n = 0;
            if (++s_n % 64) return;
            auto& ring = g_rings[(s_n / 64) % g_ringCount];
            D3D11_MAPPED_SUBRESOURCE m{};
            if (FAILED(Orig<MapFn>(14)(g_ctx, ring.res, 0, D3D11_MAP_WRITE_NO_OVERWRITE, 0, &m))) return;
            Orig<UnmapFn>(15)(g_ctx, ring.res, 0);
            ++g_ringChecks;
            if (m.pData != ring.m.pData) {
                if (g_ringMoved++ < 4) REX::WARN("submitq: DXVK moved a ring buffer's memory without a DISCARD the queue saw ({} to {})", ring.m.pData, m.pData);
                ring.m = m;
            }
        }

        // The render thread: the queue emptied, by NGVR's thread or this one, and left locked.
        void DrainLocked(int a_why, void* a_at)
        {
            const auto t0 = Ticks();
            NoteDrain(a_why, a_at);
            if (g_cmdPos == 0) {                  // nothing queued since the last drain, which left it all done
                Lock();
                g_drainTicks += static_cast<std::uint64_t>(Ticks() - t0);
                return;
            }
            if (g_stage == 3) {
                const std::uint64_t c = g_consumed.load(std::memory_order_acquire);
                const std::uint64_t behind = (c >> 40) == g_gen ? g_cmdPos - (c & kPosMask) : g_cmdPos;
                g_behind += behind;
                g_behindBy[a_why] += behind;
                Publish();
                g_wantDrain.store(true, std::memory_order_relaxed);
                const auto tw = Ticks();
                Lock();
                g_drainWaitTicks += static_cast<std::uint64_t>(Ticks() - tw);
                g_wantDrain.store(false, std::memory_order_relaxed);
            } else {
                g_published.store((g_gen << 40) | g_cmdPos, std::memory_order_relaxed);
                Lock();
            }
            ++g_directDepth;                      // a call DXVK makes on itself while this thread replays goes straight to it
            Consume(false);
            --g_directDepth;
            ++g_gen;                              // empty: the buffers again from their start
            g_cmdPos = 0;
            if (!g_pendingCount) g_arenaPos = 0;
            CheckRing();
            const auto dt = static_cast<std::uint64_t>(Ticks() - t0);
            g_drainTicks += dt;
            g_drainTicksBy[a_why] += dt;
        }

        // ---- holding the objects records name, once a frame each
        struct HoldSlot { IUnknown* p; std::uint32_t epoch; };
        HoldSlot g_hold[8192]{};
        std::uint32_t g_epoch = 1;
        std::vector<IUnknown*> g_held[4];
        inline void Hold(IUnknown* a_p)
        {
            if (!a_p) return;
            Timed timed(kCostHold);
            const std::size_t h = (reinterpret_cast<std::uintptr_t>(a_p) * 0x9E3779B97F4A7C15ull) >> 51;
            for (std::size_t i = 0; i < 8; ++i) {
                auto& s = g_hold[(h + i) & 8191];
                if (s.epoch == g_epoch) {
                    if (s.p == a_p) return;
                    continue;
                }
                s = { a_p, g_epoch };
                break;
            }
            a_p->AddRef();
            g_held[g_epoch & 3].push_back(a_p);
            ++g_holds;
        }
        template <class T> inline void HoldAll(T* const* a_pp, UINT a_n)
        {
            if (a_pp)
                for (UINT i = 0; i < a_n; ++i) Hold(a_pp[i]);
        }

        template <class R>
        R* Alloc(int a_slot, void (*a_exec)(Rec*), std::size_t a_extra)
        {
            const std::size_t size = (sizeof(R) + a_extra + 15) & ~std::size_t{ 15 };
            if (g_cmdPos + size > kCmdBytes) { DrainLocked(kFull, nullptr); Unlock(); }
            auto* r = reinterpret_cast<R*>(g_cmd + g_cmdPos);
            g_cmdPos += size;
            Rec* const h = r;                     // the header's own fields, whatever names R has
            h->exec = a_exec;
            h->size = static_cast<std::uint32_t>(size);
            h->slot = static_cast<std::uint32_t>(a_slot);
            g_bytes += size;
            ++g_calls[a_slot];
            return r;
        }
        template <class T> inline std::size_t Bytes(const T* a_p, std::size_t a_n) { return a_p ? (a_n * sizeof(T) + 7) & ~std::size_t{ 7 } : 0; }
        template <class T> T* Put(std::uint8_t*& a_at, const T* a_src, std::size_t a_n)
        {
            if (!a_src) return nullptr;
            auto* d = reinterpret_cast<T*>(a_at);
            std::memcpy(static_cast<void*>(d), a_src, a_n * sizeof(T));
            a_at += (a_n * sizeof(T) + 7) & ~std::size_t{ 7 };
            return const_cast<T*>(d);
        }

        // The render thread's call, to be queued: stage 2 or 3, not in a Direct scope.
        inline bool Queue(ID3D11DeviceContext* a_c) { return g_stage >= 2 && Tid() == g_render && !g_directDepth && a_c == g_ctx; }

        // A call that goes straight to DXVK: counted; the render thread's empties the queue first, another thread's takes what's published
        // to DXVK first; both under the lock until the call returns. a_drainKind (the census): a call that will empty the queue.
        struct Outside
        {
            bool locked = false, deep = false;
            Outside(int a_slot, void* a_at, bool a_drainKind)
            {
                if (g_stage < 1) return;
                const DWORD t = Tid();
                if (t == g_lockLine.owner.load(std::memory_order_relaxed)) return;   // DXVK calling itself: OMGetRenderTargets is its OMGetRenderTargetsAndUAVs
                if (t != g_render) {
                    CountOther(a_slot, t);
                    if (g_stage >= 2) {
                        g_foreign.fetch_add(1, std::memory_order_relaxed);
                        Lock();
                        Consume(false);
                        locked = true;
                    }
                    return;
                }
                ++g_calls[a_slot];
                if (g_directDepth) {
                    ++g_inDirect;
                    ++g_inDirectBy[g_directWhy - kDirectWhy];
                    return;
                }
                if (g_stage == 1) {
                    if (a_drainKind) NoteDrain(a_slot, a_at);
                    else ++g_sinceDrain;
                    return;
                }
                DrainLocked(a_slot, a_at);
                locked = deep = true;
                ++g_directDepth;                  // so DXVK's calls on itself inside this one aren't queued
            }
            ~Outside()
            {
                if (deep) --g_directDepth;
                if (locked) Unlock();
            }
            Outside(const Outside&) = delete;
            Outside& operator=(const Outside&) = delete;
        };

        // ---- hooks by kind
        template <class T> constexpr bool kValueOrObject = std::is_arithmetic_v<T> || std::is_enum_v<T> || (std::is_pointer_v<T> && std::is_base_of_v<IUnknown, std::remove_cv_t<std::remove_pointer_t<T>>>);
        template <class T> inline void HoldArg(T a_v)
        {
            if constexpr (std::is_pointer_v<T>) Hold(a_v);
        }

        // Every argument a number or an object.
        template <int S, class M> struct Plain;
        template <int S, class C, class... A>
        struct Plain<S, void (C::*)(A...)>
        {
            static_assert((kValueOrObject<A> && ...));
            using Fn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, A...);
            struct R : Rec { std::tuple<A...> args; };
            static void Exec(Rec* a_r) { std::apply([](A... a) { Orig<Fn>(S)(g_ctx, a...); }, static_cast<R*>(a_r)->args); }
            static void STDMETHODCALLTYPE Hook(ID3D11DeviceContext* a_c, A... a)
            {
                if (Queue(a_c)) {
                    Timed timed(kCostPlain);
                    auto* r = Alloc<R>(S, &Exec, 0);
                    new (&r->args) std::tuple<A...>(a...);
                    (HoldArg(a), ...);
                    Commit();
                    return;
                }
                Outside o(S, _ReturnAddress(), false);
                Orig<Fn>(S)(a_c, a...);
            }
        };

        // (start slot, count, objects)
        template <int S, class M> struct Array;
        template <int S, class C, class T>
        struct Array<S, void (C::*)(UINT, UINT, T* const*)>
        {
            using Fn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, T* const*);
            struct R : Rec { UINT start, n; T** p; };
            static void Exec(Rec* a_r) { auto* r = static_cast<R*>(a_r); Orig<Fn>(S)(g_ctx, r->start, r->n, r->p); }
            static void STDMETHODCALLTYPE Hook(ID3D11DeviceContext* a_c, UINT a_start, UINT a_n, T* const* a_pp)
            {
                if (a_n <= 128 && Queue(a_c)) {
                    Timed timed(kCostArray);
                    auto* r = Alloc<R>(S, &Exec, Bytes(a_pp, a_n));
                    auto* at = reinterpret_cast<std::uint8_t*>(r + 1);
                    r->start = a_start;
                    r->n = a_n;
                    r->p = Put(at, a_pp, a_n);
                    HoldAll(a_pp, a_n);
                    Commit();
                    return;
                }
                Outside o(S, _ReturnAddress(), false);
                Orig<Fn>(S)(a_c, a_start, a_n, a_pp);
            }
        };

        // (shader, class instances, count): queued without class instances
        template <int S, class M> struct Shader;
        template <int S, class C, class T>
        struct Shader<S, void (C::*)(T*, ID3D11ClassInstance* const*, UINT)>
        {
            using Fn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, T*, ID3D11ClassInstance* const*, UINT);
            struct R : Rec { T* shader; };
            static void Exec(Rec* a_r) { Orig<Fn>(S)(g_ctx, static_cast<R*>(a_r)->shader, nullptr, 0); }
            static void STDMETHODCALLTYPE Hook(ID3D11DeviceContext* a_c, T* a_s, ID3D11ClassInstance* const* a_ci, UINT a_n)
            {
                if (a_n == 0 && Queue(a_c)) {
                    Timed timed(kCostShader);
                    auto* r = Alloc<R>(S, &Exec, 0);
                    r->shader = a_s;
                    Hold(a_s);
                    Commit();
                    return;
                }
                Outside o(S, _ReturnAddress(), a_n != 0);
                Orig<Fn>(S)(a_c, a_s, a_ci, a_n);
            }
        };

        // (start slot, count, buffers, first constants, constant counts)
        template <int S, class M> struct Buffers1;
        template <int S, class C>
        struct Buffers1<S, void (C::*)(UINT, UINT, ID3D11Buffer* const*, const UINT*, const UINT*)>
        {
            using Fn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, ID3D11Buffer* const*, const UINT*, const UINT*);
            struct R : Rec { UINT start, n; ID3D11Buffer** p; UINT* first; UINT* count; };
            static void Exec(Rec* a_r) { auto* r = static_cast<R*>(a_r); Orig<Fn>(S)(g_ctx, r->start, r->n, r->p, r->first, r->count); }
            static void STDMETHODCALLTYPE Hook(ID3D11DeviceContext* a_c, UINT a_start, UINT a_n, ID3D11Buffer* const* a_pp, const UINT* a_first, const UINT* a_count)
            {
                if (a_n <= 16 && Queue(a_c)) {
                    Timed timed(kCostBuffers1);
                    auto* r = Alloc<R>(S, &Exec, Bytes(a_pp, a_n) + Bytes(a_first, a_n) + Bytes(a_count, a_n));
                    auto* at = reinterpret_cast<std::uint8_t*>(r + 1);
                    r->start = a_start;
                    r->n = a_n;
                    r->p = Put(at, a_pp, a_n);
                    r->first = Put(at, a_first, a_n);
                    r->count = Put(at, a_count, a_n);
                    HoldAll(a_pp, a_n);
                    Commit();
                    return;
                }
                Outside o(S, _ReturnAddress(), false);
                Orig<Fn>(S)(a_c, a_start, a_n, a_pp, a_first, a_count);
            }
        };

        // Straight to DXVK, the queue emptied first.
        template <int S, class M> struct Drain;
        template <int S, class C, class Ret, class... A>
        struct Drain<S, Ret (C::*)(A...)>
        {
            using Fn = Ret(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, A...);
            static Ret STDMETHODCALLTYPE Hook(ID3D11DeviceContext* a_c, A... a)
            {
                Outside o(S, _ReturnAddress(), true);
                return Orig<Fn>(S)(a_c, a...);
            }
        };

        // ---- the rest, one by one
        bool IsBuffer(ID3D11Resource* a_r)
        {
            D3D11_RESOURCE_DIMENSION d{};
            a_r->GetType(&d);
            return d == D3D11_RESOURCE_DIMENSION_BUFFER;
        }

        struct MapCopyRec : Rec { ID3D11Resource* res; const void* data; UINT bytes; };
        void ExecMapCopy(Rec* a_r)
        {
            auto* r = static_cast<MapCopyRec*>(a_r);
            D3D11_MAPPED_SUBRESOURCE m{};
            if (SUCCEEDED(Orig<MapFn>(14)(g_ctx, r->res, 0, D3D11_MAP_WRITE_DISCARD, 0, &m)) && m.pData) {
                std::memcpy(m.pData, r->data, r->bytes);
                Orig<UnmapFn>(15)(g_ctx, r->res, 0);
            }
        }
        void* Shadow(ID3D11Resource* a_r, UINT a_size)
        {
            if (g_pendingCount == static_cast<int>(std::size(g_pending))) return nullptr;
            const std::size_t need = (static_cast<std::size_t>(a_size) + 63) & ~std::size_t{ 63 };
            if (g_arenaPos + need > kArenaBytes) {
                if (g_pendingCount) return nullptr;
                DrainLocked(kFull, nullptr);
                Unlock();
            }
            void* p = g_arena + g_arenaPos;
            g_arenaPos += need;
            g_pending[g_pendingCount++] = { a_r, p, a_size };
            return p;
        }
        HRESULT STDMETHODCALLTYPE HookMap(ID3D11DeviceContext* a_c, ID3D11Resource* a_r, UINT a_sub, D3D11_MAP a_type, UINT a_flags, D3D11_MAPPED_SUBRESOURCE* a_out)
        {
            void* const at = _ReturnAddress();
            const bool onRender = g_stage >= 1 && Tid() == g_render && !g_directDepth && a_c == g_ctx;
            const bool mine = onRender && a_r && a_out && a_sub == 0;
            const bool write = a_type == D3D11_MAP_WRITE_DISCARD || a_type == D3D11_MAP_WRITE_NO_OVERWRITE;
            if (Timed timed(kCostMap, mine && write); mine && write && IsBuffer(a_r)) {
                Ring* ring = FindRing(a_r);
                if (ring) ring->used = g_frames;
                if (a_type == D3D11_MAP_WRITE_NO_OVERWRITE && ring) {
                    ++g_ringHits;
                    if (g_stage == 1) {
                        ++g_calls[14];
                        ++g_sinceDrain;
                        const HRESULT hr = Orig<MapFn>(14)(a_c, a_r, a_sub, a_type, a_flags, a_out);
                        if (SUCCEEDED(hr)) ring->m = *a_out;
                        return hr;
                    }
                    ++g_calls[14];
                    ++g_sinceDrain;
                    *a_out = ring->m;
                    return S_OK;
                }
                if (a_type == D3D11_MAP_WRITE_DISCARD && !ring) {
                    D3D11_BUFFER_DESC d{};
                    static_cast<ID3D11Buffer*>(a_r)->GetDesc(&d);
                    if (d.ByteWidth <= kShadowMax) {
                        if (g_stage == 1) {
                            ++g_calls[14];
                            ++g_sinceDrain;
                            ++g_shadowMaps;
                            g_shadowBytes += d.ByteWidth;
                            return Orig<MapFn>(14)(a_c, a_r, a_sub, a_type, a_flags, a_out);
                        }
                        if (void* p = Shadow(a_r, d.ByteWidth)) {
                            ++g_calls[14];
                            ++g_sinceDrain;
                            ++g_shadowMaps;
                            g_shadowBytes += d.ByteWidth;
                            a_out->pData = p;
                            a_out->RowPitch = a_out->DepthPitch = d.ByteWidth;
                            return S_OK;
                        }
                    } else {
                        ++g_bigDiscards;
                    }
                }
                // A ring's first map or its DISCARD: DXVK's pointer, the queue empty, kept for the NO_OVERWRITE maps after.
                if (ring) ++g_ringDiscards;
                else if (a_type == D3D11_MAP_WRITE_NO_OVERWRITE) ++g_ringFirsts;
                HRESULT hr;
                {
                    Outside o(14, at, true);
                    hr = Orig<MapFn>(14)(a_c, a_r, a_sub, a_type, a_flags, a_out);
                }
                if (SUCCEEDED(hr)) {
                    if (!ring && a_type == D3D11_MAP_WRITE_NO_OVERWRITE && (ring = AddRing(a_r)) != nullptr) {
                        D3D11_BUFFER_DESC d{};
                        static_cast<ID3D11Buffer*>(a_r)->GetDesc(&d);
                        if (g_ringCount <= 16 || g_ringCount % 128 == 0)
                            REX::INFO("submitq: ring buffer {} of {} bytes, bind {:#x} ({} so far, from {})", static_cast<void*>(a_r), d.ByteWidth, d.BindFlags, g_ringCount, Where(at));
                    }
                    if (ring) { ring->m = *a_out; ring->used = g_frames; }
                }
                return hr;
            }
            if (onRender) ++g_otherMaps;
            HRESULT hr;
            {
                Outside o(14, at, true);
                hr = Orig<MapFn>(14)(a_c, a_r, a_sub, a_type, a_flags, a_out);
            }
            // A ring mapped in a Direct scope still moves DXVK's pointer.
            if (SUCCEEDED(hr) && a_r && a_out && write && Tid() == g_render)
                if (Ring* ring = FindRing(a_r)) ring->m = *a_out;
            return hr;
        }
        struct UnmapRec : Rec { ID3D11Resource* res; UINT sub; };
        void ExecUnmap(Rec* a_r) { auto* r = static_cast<UnmapRec*>(a_r); Orig<UnmapFn>(15)(g_ctx, r->res, r->sub); }
        void STDMETHODCALLTYPE HookUnmap(ID3D11DeviceContext* a_c, ID3D11Resource* a_r, UINT a_sub)
        {
            if (Queue(a_c)) {
                Timed timed(kCostUnmap);
                for (int i = 0; i < g_pendingCount; ++i) {
                    if (g_pending[i].res != a_r) continue;
                    const Pending p = g_pending[i];
                    g_pending[i] = g_pending[--g_pendingCount];
                    auto* r = Alloc<MapCopyRec>(15, &ExecMapCopy, 0);
                    r->res = a_r;
                    r->data = p.data;
                    r->bytes = p.size;
                    Hold(a_r);
                    Commit();
                    return;
                }
                if (FindRing(a_r)) {
                    auto* r = Alloc<UnmapRec>(15, &ExecUnmap, 0);
                    r->res = a_r;
                    r->sub = a_sub;
                    Hold(a_r);
                    Commit();
                    return;
                }
            }
            Outside o(15, _ReturnAddress(), g_stage == 1 ? (a_r && !IsBuffer(a_r)) : true);
            Orig<UnmapFn>(15)(a_c, a_r, a_sub);
        }

        // End and GetData: with NGVR's thread, a query whose End the queue hasn't reached isn't ready, without emptying the queue.
        struct EndSlot { ID3D11Asynchronous* a; std::uint64_t seq; };
        EndSlot g_ends[512]{};
        std::uint64_t g_endSeq = 0;
        using EndFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Asynchronous*);
        struct EndRec : Rec { ID3D11Asynchronous* a; std::uint64_t seq; };
        void ExecEnd(Rec* a_r)
        {
            auto* r = static_cast<EndRec*>(a_r);
            Orig<EndFn>(28)(g_ctx, r->a);
            g_endDone.store(r->seq, std::memory_order_release);
        }
        void STDMETHODCALLTYPE HookEnd(ID3D11DeviceContext* a_c, ID3D11Asynchronous* a_a)
        {
            if (Queue(a_c)) {
                auto* r = Alloc<EndRec>(28, &ExecEnd, 0);
                r->a = a_a;
                r->seq = ++g_endSeq;
                Hold(a_a);
                const std::size_t h = (reinterpret_cast<std::uintptr_t>(a_a) * 0x9E3779B97F4A7C15ull) >> 55;
                for (std::size_t i = 0; i < 8; ++i) {
                    auto& e = g_ends[(h + i) & 511];
                    if (!e.a || e.a == a_a || e.seq <= g_endDone.load(std::memory_order_relaxed)) { e = { a_a, r->seq }; break; }
                }
                Commit();
                return;
            }
            Outside o(28, _ReturnAddress(), false);
            Orig<EndFn>(28)(a_c, a_a);
        }
        bool EndQueued(ID3D11Asynchronous* a_a)
        {
            const std::size_t h = (reinterpret_cast<std::uintptr_t>(a_a) * 0x9E3779B97F4A7C15ull) >> 55;
            const std::uint64_t done = g_endDone.load(std::memory_order_acquire);
            for (std::size_t i = 0; i < 8; ++i) {
                const auto& e = g_ends[(h + i) & 511];
                if (e.a == a_a) return e.seq > done;
            }
            return false;
        }
        using GetDataFn = HRESULT(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Asynchronous*, void*, UINT, UINT);
        HRESULT STDMETHODCALLTYPE HookGetData(ID3D11DeviceContext* a_c, ID3D11Asynchronous* a_a, void* a_data, UINT a_size, UINT a_flags)
        {
            if (g_stage == 3 && a_a && Tid() == g_render && !g_directDepth && a_c == g_ctx && EndQueued(a_a)) {
                ++g_notReady;
                ++g_calls[29];
                return S_FALSE;
            }
            Outside o(29, _ReturnAddress(), true);
            return Orig<GetDataFn>(29)(a_c, a_a, a_data, a_size, a_flags);
        }

        // DiscardResource can move a ring's memory on DXVK.
        using DiscardFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*);
        void STDMETHODCALLTYPE HookDiscardResource(ID3D11DeviceContext* a_c, ID3D11Resource* a_r)
        {
            Outside o(117, _ReturnAddress(), true);
            Orig<DiscardFn>(117)(a_c, a_r);
            if (Tid() != g_render) return;
            if (Ring* ring = FindRing(a_r)) {
                D3D11_MAPPED_SUBRESOURCE m{};
                if (SUCCEEDED(Orig<MapFn>(14)(a_c, a_r, 0, D3D11_MAP_WRITE_NO_OVERWRITE, 0, &m))) {
                    ring->m = m;
                    Orig<UnmapFn>(15)(a_c, a_r, 0);
                }
            }
        }

        using VbFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, ID3D11Buffer* const*, const UINT*, const UINT*);
        struct VbRec : Rec { UINT start, n; ID3D11Buffer** p; UINT* strides; UINT* offsets; };
        void ExecVb(Rec* a_r) { auto* r = static_cast<VbRec*>(a_r); Orig<VbFn>(18)(g_ctx, r->start, r->n, r->p, r->strides, r->offsets); }
        void STDMETHODCALLTYPE HookVb(ID3D11DeviceContext* a_c, UINT a_start, UINT a_n, ID3D11Buffer* const* a_pp, const UINT* a_strides, const UINT* a_offsets)
        {
            if (a_n <= 32 && Queue(a_c)) {
                Timed timed(kCostVb);
                auto* r = Alloc<VbRec>(18, &ExecVb, Bytes(a_pp, a_n) + Bytes(a_strides, a_n) + Bytes(a_offsets, a_n));
                auto* at = reinterpret_cast<std::uint8_t*>(r + 1);
                r->start = a_start;
                r->n = a_n;
                r->p = Put(at, a_pp, a_n);
                r->strides = Put(at, a_strides, a_n);
                r->offsets = Put(at, a_offsets, a_n);
                HoldAll(a_pp, a_n);
                Commit();
                return;
            }
            Outside o(18, _ReturnAddress(), false);
            Orig<VbFn>(18)(a_c, a_start, a_n, a_pp, a_strides, a_offsets);
        }

        using OmFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, ID3D11RenderTargetView* const*, ID3D11DepthStencilView*);
        struct OmRec : Rec { UINT n; ID3D11RenderTargetView** rtv; ID3D11DepthStencilView* dsv; };
        void ExecOm(Rec* a_r) { auto* r = static_cast<OmRec*>(a_r); Orig<OmFn>(33)(g_ctx, r->n, r->rtv, r->dsv); }
        void STDMETHODCALLTYPE HookOm(ID3D11DeviceContext* a_c, UINT a_n, ID3D11RenderTargetView* const* a_rtv, ID3D11DepthStencilView* a_dsv)
        {
            if (a_n <= 8 && Queue(a_c)) {
                Timed timed(kCostOm);
                auto* r = Alloc<OmRec>(33, &ExecOm, Bytes(a_rtv, a_n));
                auto* at = reinterpret_cast<std::uint8_t*>(r + 1);
                r->n = a_n;
                r->rtv = Put(at, a_rtv, a_n);
                r->dsv = a_dsv;
                HoldAll(a_rtv, a_n);
                Hold(a_dsv);
                Commit();
                return;
            }
            Outside o(33, _ReturnAddress(), false);
            Orig<OmFn>(33)(a_c, a_n, a_rtv, a_dsv);
        }

        using OmUavFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, ID3D11RenderTargetView* const*, ID3D11DepthStencilView*, UINT, UINT, ID3D11UnorderedAccessView* const*, const UINT*);
        struct OmUavRec : Rec { UINT n; ID3D11RenderTargetView** rtv; ID3D11DepthStencilView* dsv; UINT uavStart, uavN; ID3D11UnorderedAccessView** uav; UINT* counts; };
        void ExecOmUav(Rec* a_r)
        {
            auto* r = static_cast<OmUavRec*>(a_r);
            Orig<OmUavFn>(34)(g_ctx, r->n, r->rtv, r->dsv, r->uavStart, r->uavN, r->uav, r->counts);
        }
        void STDMETHODCALLTYPE HookOmUav(ID3D11DeviceContext* a_c, UINT a_n, ID3D11RenderTargetView* const* a_rtv, ID3D11DepthStencilView* a_dsv, UINT a_uavStart, UINT a_uavN,
            ID3D11UnorderedAccessView* const* a_uav, const UINT* a_counts)
        {
            const bool keepRt = a_n == D3D11_KEEP_RENDER_TARGETS_AND_DEPTH_STENCIL, keepUav = a_uavN == D3D11_KEEP_UNORDERED_ACCESS_VIEWS;
            if ((keepRt || a_n <= 8) && (keepUav || a_uavN <= 64) && Queue(a_c)) {
                const UINT rtN = keepRt ? 0 : a_n, uavN = keepUav ? 0 : a_uavN;
                auto* r = Alloc<OmUavRec>(34, &ExecOmUav, Bytes(keepRt ? nullptr : a_rtv, rtN) + Bytes(keepUav ? nullptr : a_uav, uavN) + Bytes(keepUav ? nullptr : a_counts, uavN));
                auto* at = reinterpret_cast<std::uint8_t*>(r + 1);
                r->n = a_n;
                r->rtv = keepRt ? nullptr : Put(at, a_rtv, rtN);
                r->dsv = keepRt ? nullptr : a_dsv;
                r->uavStart = a_uavStart;
                r->uavN = a_uavN;
                r->uav = keepUav ? nullptr : Put(at, a_uav, uavN);
                r->counts = keepUav ? nullptr : Put(at, a_counts, uavN);
                if (!keepRt) { HoldAll(a_rtv, rtN); Hold(a_dsv); }
                if (!keepUav) HoldAll(a_uav, uavN);
                Commit();
                return;
            }
            Outside o(34, _ReturnAddress(), false);
            Orig<OmUavFn>(34)(a_c, a_n, a_rtv, a_dsv, a_uavStart, a_uavN, a_uav, a_counts);
        }

        using BlendFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11BlendState*, const FLOAT*, UINT);
        struct BlendRec : Rec { ID3D11BlendState* state; UINT mask; bool hasFactor; FLOAT factor[4]; };
        void ExecBlend(Rec* a_r) { auto* r = static_cast<BlendRec*>(a_r); Orig<BlendFn>(35)(g_ctx, r->state, r->hasFactor ? r->factor : nullptr, r->mask); }
        void STDMETHODCALLTYPE HookBlend(ID3D11DeviceContext* a_c, ID3D11BlendState* a_s, const FLOAT* a_factor, UINT a_mask)
        {
            if (Queue(a_c)) {
                Timed timed(kCostBlend);
                auto* r = Alloc<BlendRec>(35, &ExecBlend, 0);
                r->state = a_s;
                r->mask = a_mask;
                r->hasFactor = a_factor != nullptr;
                if (a_factor) std::memcpy(r->factor, a_factor, sizeof(r->factor));
                Hold(a_s);
                Commit();
                return;
            }
            Outside o(35, _ReturnAddress(), false);
            Orig<BlendFn>(35)(a_c, a_s, a_factor, a_mask);
        }

        using SoFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, ID3D11Buffer* const*, const UINT*);
        struct SoRec : Rec { UINT n; ID3D11Buffer** p; UINT* offsets; };
        void ExecSo(Rec* a_r) { auto* r = static_cast<SoRec*>(a_r); Orig<SoFn>(37)(g_ctx, r->n, r->p, r->offsets); }
        void STDMETHODCALLTYPE HookSo(ID3D11DeviceContext* a_c, UINT a_n, ID3D11Buffer* const* a_pp, const UINT* a_offsets)
        {
            if (a_n <= 4 && Queue(a_c)) {
                auto* r = Alloc<SoRec>(37, &ExecSo, Bytes(a_pp, a_n) + Bytes(a_offsets, a_n));
                auto* at = reinterpret_cast<std::uint8_t*>(r + 1);
                r->n = a_n;
                r->p = Put(at, a_pp, a_n);
                r->offsets = Put(at, a_offsets, a_n);
                HoldAll(a_pp, a_n);
                Commit();
                return;
            }
            Outside o(37, _ReturnAddress(), false);
            Orig<SoFn>(37)(a_c, a_n, a_pp, a_offsets);
        }

        // (count, items): viewports 44, scissor rectangles 45
        template <int S, class T>
        struct Items
        {
            using Fn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, const T*);
            struct R : Rec { UINT n; T* p; };
            static void Exec(Rec* a_r) { auto* r = static_cast<R*>(a_r); Orig<Fn>(S)(g_ctx, r->n, r->p); }
            static void STDMETHODCALLTYPE Hook(ID3D11DeviceContext* a_c, UINT a_n, const T* a_p)
            {
                if (a_n <= 16 && Queue(a_c)) {
                    auto* r = Alloc<R>(S, &Exec, Bytes(a_p, a_n));
                    auto* at = reinterpret_cast<std::uint8_t*>(r + 1);
                    r->n = a_n;
                    r->p = Put(at, a_p, a_n);
                    Commit();
                    return;
                }
                Outside o(S, _ReturnAddress(), false);
                Orig<Fn>(S)(a_c, a_n, a_p);
            }
        };

        // CopySubresourceRegion 46, and 115 with its flags
        template <int S, bool Flags>
        struct CopyRegion
        {
            using Fn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT, UINT, UINT, UINT, ID3D11Resource*, UINT, const D3D11_BOX*);
            using Fn1 = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT, UINT, UINT, UINT, ID3D11Resource*, UINT, const D3D11_BOX*, UINT);
            struct R : Rec { ID3D11Resource* dst; ID3D11Resource* src; UINT dstSub, x, y, z, srcSub, flags; bool hasBox; D3D11_BOX box; };
            static void Call(ID3D11DeviceContext* a_c, ID3D11Resource* a_dst, UINT a_dstSub, UINT a_x, UINT a_y, UINT a_z, ID3D11Resource* a_src, UINT a_srcSub, const D3D11_BOX* a_box, UINT a_flags)
            {
                if constexpr (Flags) Orig<Fn1>(S)(a_c, a_dst, a_dstSub, a_x, a_y, a_z, a_src, a_srcSub, a_box, a_flags);
                else Orig<Fn>(S)(a_c, a_dst, a_dstSub, a_x, a_y, a_z, a_src, a_srcSub, a_box);
            }
            static void Exec(Rec* a_r)
            {
                auto* r = static_cast<R*>(a_r);
                Call(g_ctx, r->dst, r->dstSub, r->x, r->y, r->z, r->src, r->srcSub, r->hasBox ? &r->box : nullptr, r->flags);
            }
            static void Queued(ID3D11DeviceContext* a_c, ID3D11Resource* a_dst, UINT a_dstSub, UINT a_x, UINT a_y, UINT a_z, ID3D11Resource* a_src, UINT a_srcSub, const D3D11_BOX* a_box, UINT a_flags, void* a_at)
            {
                if (Queue(a_c)) {
                    auto* r = Alloc<R>(S, &Exec, 0);
                    r->dst = a_dst;
                    r->src = a_src;
                    r->dstSub = a_dstSub;
                    r->x = a_x;
                    r->y = a_y;
                    r->z = a_z;
                    r->srcSub = a_srcSub;
                    r->flags = a_flags;
                    r->hasBox = a_box != nullptr;
                    if (a_box) r->box = *a_box;
                    Hold(a_dst);
                    Hold(a_src);
                    Commit();
                    return;
                }
                Outside o(S, a_at, false);
                Call(a_c, a_dst, a_dstSub, a_x, a_y, a_z, a_src, a_srcSub, a_box, a_flags);
            }
            static void STDMETHODCALLTYPE Hook(ID3D11DeviceContext* a_c, ID3D11Resource* a_dst, UINT a_dstSub, UINT a_x, UINT a_y, UINT a_z, ID3D11Resource* a_src, UINT a_srcSub, const D3D11_BOX* a_box)
            {
                Queued(a_c, a_dst, a_dstSub, a_x, a_y, a_z, a_src, a_srcSub, a_box, 0, _ReturnAddress());
            }
            static void STDMETHODCALLTYPE Hook1(ID3D11DeviceContext* a_c, ID3D11Resource* a_dst, UINT a_dstSub, UINT a_x, UINT a_y, UINT a_z, ID3D11Resource* a_src, UINT a_srcSub, const D3D11_BOX* a_box, UINT a_flags)
            {
                Queued(a_c, a_dst, a_dstSub, a_x, a_y, a_z, a_src, a_srcSub, a_box, a_flags, _ReturnAddress());
            }
        };

        // UpdateSubresource 48, and 116 with its flags: buffers queued with their bytes, textures straight to DXVK
        template <int S, bool Flags>
        struct Update
        {
            using Fn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT, const D3D11_BOX*, const void*, UINT, UINT);
            using Fn1 = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT, const D3D11_BOX*, const void*, UINT, UINT, UINT);
            struct R : Rec { ID3D11Resource* dst; UINT sub, rowPitch, depthPitch, flags; bool hasBox; D3D11_BOX box; void* data; };
            static void Call(ID3D11DeviceContext* a_c, ID3D11Resource* a_dst, UINT a_sub, const D3D11_BOX* a_box, const void* a_data, UINT a_rp, UINT a_dp, UINT a_flags)
            {
                if constexpr (Flags) Orig<Fn1>(S)(a_c, a_dst, a_sub, a_box, a_data, a_rp, a_dp, a_flags);
                else Orig<Fn>(S)(a_c, a_dst, a_sub, a_box, a_data, a_rp, a_dp);
            }
            static void Exec(Rec* a_r)
            {
                auto* r = static_cast<R*>(a_r);
                Call(g_ctx, r->dst, r->sub, r->hasBox ? &r->box : nullptr, r->data, r->rowPitch, r->depthPitch, r->flags);
            }
            static void Queued(ID3D11DeviceContext* a_c, ID3D11Resource* a_dst, UINT a_sub, const D3D11_BOX* a_box, const void* a_data, UINT a_rp, UINT a_dp, UINT a_flags, void* a_at)
            {
                bool buffer = false;
                std::size_t bytes = 0;
                if (g_stage >= 1 && a_dst && a_data && Tid() == g_render && !g_directDepth) {
                    buffer = IsBuffer(a_dst);
                    if (buffer) {
                        D3D11_BUFFER_DESC d{};
                        static_cast<ID3D11Buffer*>(a_dst)->GetDesc(&d);
                        bytes = a_box ? (a_box->right > a_box->left ? a_box->right - a_box->left : 0) : d.ByteWidth;
                        ++g_bufUpdates;
                    } else {
                        ++g_texUpdates;
                    }
                }
                if (buffer && bytes <= kInlineMax && Queue(a_c)) {
                    auto* r = Alloc<R>(S, &Exec, bytes);
                    r->dst = a_dst;
                    r->sub = a_sub;
                    r->rowPitch = a_rp;
                    r->depthPitch = a_dp;
                    r->flags = a_flags;
                    r->hasBox = a_box != nullptr;
                    if (a_box) r->box = *a_box;
                    r->data = r + 1;
                    std::memcpy(r->data, a_data, bytes);
                    Hold(a_dst);
                    Commit();
                    return;
                }
                Outside o(S, a_at, !buffer || bytes > kInlineMax);
                Call(a_c, a_dst, a_sub, a_box, a_data, a_rp, a_dp, a_flags);
            }
            static void STDMETHODCALLTYPE Hook(ID3D11DeviceContext* a_c, ID3D11Resource* a_dst, UINT a_sub, const D3D11_BOX* a_box, const void* a_data, UINT a_rp, UINT a_dp)
            {
                Queued(a_c, a_dst, a_sub, a_box, a_data, a_rp, a_dp, 0, _ReturnAddress());
            }
            static void STDMETHODCALLTYPE Hook1(ID3D11DeviceContext* a_c, ID3D11Resource* a_dst, UINT a_sub, const D3D11_BOX* a_box, const void* a_data, UINT a_rp, UINT a_dp, UINT a_flags)
            {
                Queued(a_c, a_dst, a_sub, a_box, a_data, a_rp, a_dp, a_flags, _ReturnAddress());
            }
        };

        // (view, four values): ClearRenderTargetView 50, ClearUnorderedAccessViewUint 51, ClearUnorderedAccessViewFloat 52
        template <int S, class V, class T>
        struct Clear4
        {
            using Fn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, V*, const T*);
            struct R : Rec { V* view; T v[4]; };
            static void Exec(Rec* a_r) { auto* r = static_cast<R*>(a_r); Orig<Fn>(S)(g_ctx, r->view, r->v); }
            static void STDMETHODCALLTYPE Hook(ID3D11DeviceContext* a_c, V* a_view, const T* a_v)
            {
                if (a_v && Queue(a_c)) {
                    auto* r = Alloc<R>(S, &Exec, 0);
                    r->view = a_view;
                    std::memcpy(r->v, a_v, sizeof(r->v));
                    Hold(a_view);
                    Commit();
                    return;
                }
                Outside o(S, _ReturnAddress(), false);
                Orig<Fn>(S)(a_c, a_view, a_v);
            }
        };

        using CsUavFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, ID3D11UnorderedAccessView* const*, const UINT*);
        struct CsUavRec : Rec { UINT start, n; ID3D11UnorderedAccessView** p; UINT* counts; };
        void ExecCsUav(Rec* a_r) { auto* r = static_cast<CsUavRec*>(a_r); Orig<CsUavFn>(68)(g_ctx, r->start, r->n, r->p, r->counts); }
        void STDMETHODCALLTYPE HookCsUav(ID3D11DeviceContext* a_c, UINT a_start, UINT a_n, ID3D11UnorderedAccessView* const* a_pp, const UINT* a_counts)
        {
            if (a_n <= 64 && Queue(a_c)) {
                auto* r = Alloc<CsUavRec>(68, &ExecCsUav, Bytes(a_pp, a_n) + Bytes(a_counts, a_n));
                auto* at = reinterpret_cast<std::uint8_t*>(r + 1);
                r->start = a_start;
                r->n = a_n;
                r->p = Put(at, a_pp, a_n);
                r->counts = Put(at, a_counts, a_n);
                HoldAll(a_pp, a_n);
                Commit();
                return;
            }
            Outside o(68, _ReturnAddress(), false);
            Orig<CsUavFn>(68)(a_c, a_start, a_n, a_pp, a_counts);
        }

        using ClearViewFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11View*, const FLOAT*, const D3D11_RECT*, UINT);
        struct ClearViewRec : Rec { ID3D11View* view; UINT n; D3D11_RECT* rects; FLOAT v[4]; };
        void ExecClearView(Rec* a_r) { auto* r = static_cast<ClearViewRec*>(a_r); Orig<ClearViewFn>(132)(g_ctx, r->view, r->v, r->rects, r->n); }
        void STDMETHODCALLTYPE HookClearView(ID3D11DeviceContext* a_c, ID3D11View* a_view, const FLOAT* a_v, const D3D11_RECT* a_rects, UINT a_n)
        {
            if (a_v && a_n <= 64 && Queue(a_c)) {
                auto* r = Alloc<ClearViewRec>(132, &ExecClearView, Bytes(a_rects, a_n));
                auto* at = reinterpret_cast<std::uint8_t*>(r + 1);
                r->view = a_view;
                r->n = a_n;
                r->rects = Put(at, a_rects, a_n);
                std::memcpy(r->v, a_v, sizeof(r->v));
                Hold(a_view);
                Commit();
                return;
            }
            Outside o(132, _ReturnAddress(), false);
            Orig<ClearViewFn>(132)(a_c, a_view, a_v, a_rects, a_n);
        }

        using DiscardView1Fn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11View*, const D3D11_RECT*, UINT);
        struct DiscardView1Rec : Rec { ID3D11View* view; UINT n; D3D11_RECT* rects; };
        void ExecDiscardView1(Rec* a_r) { auto* r = static_cast<DiscardView1Rec*>(a_r); Orig<DiscardView1Fn>(133)(g_ctx, r->view, r->rects, r->n); }
        void STDMETHODCALLTYPE HookDiscardView1(ID3D11DeviceContext* a_c, ID3D11View* a_view, const D3D11_RECT* a_rects, UINT a_n)
        {
            if (a_n <= 64 && Queue(a_c)) {
                auto* r = Alloc<DiscardView1Rec>(133, &ExecDiscardView1, Bytes(a_rects, a_n));
                auto* at = reinterpret_cast<std::uint8_t*>(r + 1);
                r->view = a_view;
                r->n = a_n;
                r->rects = Put(at, a_rects, a_n);
                Hold(a_view);
                Commit();
                return;
            }
            Outside o(133, _ReturnAddress(), false);
            Orig<DiscardView1Fn>(133)(a_c, a_view, a_rects, a_n);
        }

        // SetMarkerInt 141, BeginEventInt 142: the label copied
        template <int S>
        struct Marker
        {
            using Fn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, LPCWSTR, INT);
            struct R : Rec { INT data; bool hasLabel; wchar_t label[64]; };
            static void Exec(Rec* a_r) { auto* r = static_cast<R*>(a_r); Orig<Fn>(S)(g_ctx, r->hasLabel ? r->label : nullptr, r->data); }
            static void STDMETHODCALLTYPE Hook(ID3D11DeviceContext* a_c, LPCWSTR a_label, INT a_data)
            {
                if (Queue(a_c)) {
                    auto* r = Alloc<R>(S, &Exec, 0);
                    r->data = a_data;
                    r->hasLabel = a_label != nullptr;
                    if (a_label) wcsncpy_s(r->label, a_label, _TRUNCATE);
                    Commit();
                    return;
                }
                Outside o(S, _ReturnAddress(), false);
                Orig<Fn>(S)(a_c, a_label, a_data);
            }
        };

        // The previous frame's held objects let go once the queue reaches this frame's start.
        struct EpochRec : Rec { std::uint32_t list; };
        void ExecEpoch(Rec* a_r)
        {
            auto& held = g_held[static_cast<EpochRec*>(a_r)->list];
            for (auto* p : held) p->Release();
            held.clear();
        }

        struct RunRec : Rec { void (*call)(void*); std::uint64_t pad; };
        static_assert(sizeof(RunRec) % 16 == 0);
        void ExecRun(Rec* a_r) { auto* r = static_cast<RunRec*>(a_r); r->call(r + 1); }

        // ---- NGVR's thread
        DWORD WINAPI ConsumerMain(void*)
        {
            SetThreadDescription(GetCurrentThread(), L"NGVR submit");
            std::uint32_t idle = 0;
            for (;;) {
                const std::uint64_t p = g_published.load(std::memory_order_acquire);
                if (p != g_consumed.load(std::memory_order_relaxed) && !g_wantDrain.load(std::memory_order_relaxed) && TryLock()) {
                    const auto t0 = Ticks();
                    Consume(true);
                    g_cons.ticks.fetch_add(static_cast<std::uint64_t>(Ticks() - t0), std::memory_order_relaxed);
                    g_cons.batches.fetch_add(1, std::memory_order_relaxed);
                    Unlock();
                    idle = 0;
                    continue;
                }
                ++idle;
                if (idle < 40000) { _mm_pause(); continue; }                // the render thread publishes every 32 records
                g_sleeping.store(1, std::memory_order_seq_cst);
                if (g_published.load(std::memory_order_seq_cst) == p) {
                    std::uint64_t seen = p;
                    WaitOnAddress(&g_published, &seen, sizeof(seen), 1);
                    g_cons.sleeps.fetch_add(1, std::memory_order_relaxed);
                }
                g_sleeping.store(0, std::memory_order_relaxed);
                idle = 0;
            }
        }

        std::string Where(void* a_at)
        {
            if (!a_at) return "-";
            HMODULE m = nullptr;
            if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(a_at), &m) || !m)
                return std::format("{}", a_at);
            wchar_t path[MAX_PATH]{};
            GetModuleFileNameW(m, path, MAX_PATH);
            std::wstring_view w(path);
            w = w.substr(w.find_last_of(L"\\/") + 1);
            std::string name;
            for (wchar_t c : w) name += static_cast<char>(c);
            const auto off = reinterpret_cast<std::uintptr_t>(a_at) - reinterpret_cast<std::uintptr_t>(m);
            if (_stricmp(name.c_str(), "Fallout4.exe") == 0) return std::format("{:#x}", 0x140000000ull + off);
            return std::format("{}+{:#x}", name, off);
        }

        void Log()
        {
            const auto f = [](std::uint64_t a_n) { return static_cast<double>(a_n) / kLogEvery; };
            const auto ms = [](std::uint64_t a_t) { return 1000.0 * static_cast<double>(a_t) / static_cast<double>(g_tickHz) / kLogEvery; };
            std::uint64_t render = 0, other = 0, drains = 0;
            for (int i = 0; i < kSlots; ++i) { render += g_calls[i]; other += g_otherCalls[i].load(std::memory_order_relaxed); }
            for (int i = 0; i < kWhys; ++i) drains += g_drains[i];
            std::string threads;
            for (int i = 0; i < 8; ++i)
                if (const DWORD t = g_otherTid[i].load(std::memory_order_relaxed)) threads += std::format(" {}:{:.1f}", t, f(g_otherTidCalls[i].exchange(0, std::memory_order_relaxed)));
            std::string segs;
            constexpr const char* kSeg[7]{ "0", "1-15", "16-63", "64-255", "256-1023", "1024-4095", "4096+" };
            for (int i = 0; i < 7; ++i) segs += std::format(" {} {:.1f} ({:.0f} calls);", kSeg[i], f(g_seg[i]), f(g_segCalls[i]));
            REX::INFO("submitq: stage {}, a frame over {} frames: render thread {:.0f} calls, {:.0f} of them in Direct scopes (present {:.0f}, submit {:.0f}, dlss {:.0f}, other {:.0f}); "
                      "other threads {:.1f} calls ({}); {:.1f} drains, stretches between them:{}",
                g_stage, kLogEvery, f(render), f(g_inDirect), f(g_inDirectBy[0]), f(g_inDirectBy[1]), f(g_inDirectBy[2]), f(g_inDirectBy[3]), f(other), threads, f(drains), segs);
            REX::INFO("submitq: maps a frame: DISCARD into the queue's memory {:.0f} ({:.0f} bytes on average), ring NO_OVERWRITE {:.1f}, ring DISCARD {:.1f}, "
                      "NO_OVERWRITE on a new ring {:.1f}, big DISCARD {:.1f}, other {:.1f}; UpdateSubresource buffers {:.1f}, textures {:.1f}; {} ring buffers",
                f(g_shadowMaps), g_shadowMaps ? static_cast<double>(g_shadowBytes) / static_cast<double>(g_shadowMaps) : 0.0, f(g_ringHits), f(g_ringDiscards), f(g_ringFirsts),
                f(g_bigDiscards), f(g_otherMaps), f(g_bufUpdates), f(g_texUpdates), g_ringCount);
            if (g_ringsLetGo) REX::INFO("submitq: {} ring buffers let go so far, unmapped for 600 frames", g_ringsLetGo);
            if (g_stage >= 2) {
                REX::INFO("submitq: queue a frame: {:.0f} records, {:.0f} KB, {:.0f} objects held; {:.3f} ms in drains on the render thread; GetData not ready {:.1f}; "
                          "other threads' calls {:.1f}; NGVR's thread {:.3f} ms in {:.1f} batches, slept {:.1f} times; rings checked {} moved {}",
                    f(g_records), f(g_bytes) / 1024.0, f(g_holds), ms(g_drainTicks), f(g_notReady), f(g_foreign.exchange(0, std::memory_order_relaxed)),
                    ms(g_cons.ticks.exchange(0, std::memory_order_relaxed)), f(g_cons.batches.exchange(0, std::memory_order_relaxed)),
                    f(g_cons.sleeps.exchange(0, std::memory_order_relaxed)), g_ringChecks, g_ringMoved);
                const std::uint64_t tsc = __rdtsc();
                LARGE_INTEGER q;
                QueryPerformanceCounter(&q);
                const double tscPerNs = g_qpcAt && q.QuadPart > g_qpcAt
                    ? static_cast<double>(tsc - g_tscAt) / (1e9 * static_cast<double>(q.QuadPart - g_qpcAt) / static_cast<double>(g_tickHz)) : 0.0;
                g_tscAt = tsc;
                g_qpcAt = q.QuadPart;
                std::string costs;
                double total = 0;
                for (int i = 0; i < kCosts; ++i) {
                    if (!g_costTimed[i] || tscPerNs <= 0) continue;
                    const double ns = static_cast<double>(g_costCycles[i]) / static_cast<double>(g_costTimed[i]) / tscPerNs;
                    const double msFrame = ns * f(g_costSeen[i]) / 1e6;
                    if (i != kCostHold) total += msFrame;
                    costs += std::format(" {} {:.0f} x {:.1f} ns = {:.3f} ms;", kCostNames[i], f(g_costSeen[i]), ns, msFrame);
                }
                REX::INFO("submitq: the render thread's queued calls a frame (every 16th timed; hold is inside the others): {:.3f} ms in all;{} "
                          "at drains NGVR's thread was {:.0f} KB behind, {:.3f} ms waiting for it to stop", total, costs, f(g_behind) / 1024.0, ms(g_drainWaitTicks));
                std::fill(std::begin(g_costSeen), std::end(g_costSeen), 0);
                std::fill(std::begin(g_costTimed), std::end(g_costTimed), 0);
                std::fill(std::begin(g_costCycles), std::end(g_costCycles), 0);
                g_behind = g_drainWaitTicks = 0;
            }
            std::vector<std::pair<std::uint64_t, int>> top;
            for (int i = 0; i < kSlots; ++i)
                if (g_calls[i]) top.emplace_back(g_calls[i], i);
            std::sort(top.rbegin(), top.rend());
            std::string list;
            for (std::size_t i = 0; i < top.size() && i < 40; ++i) list += std::format(" {} {:.1f};", kNames[top[i].second], f(top[i].first));
            REX::INFO("submitq: render thread calls a frame:{}", list);
            list.clear();
            for (int i = 0; i < kSlots; ++i)
                if (const auto n = g_otherCalls[i].exchange(0, std::memory_order_relaxed)) list += std::format(" {} {:.2f};", kNames[i], f(n));
            if (!list.empty()) REX::INFO("submitq: other threads' calls a frame:{}", list);
            top.clear();
            for (int i = 0; i < kWhys; ++i)
                if (g_drains[i]) top.emplace_back(g_drains[i], i);
            std::sort(top.rbegin(), top.rend());
            list.clear();
            for (std::size_t i = 0; i < top.size() && i < 30; ++i)
                list += g_stage == 3 ? std::format(" {} {:.1f} ({:.3f} ms, {:.0f} KB behind);", WhyName(top[i].second), f(top[i].first), ms(g_drainTicksBy[top[i].second]), f(g_behindBy[top[i].second]) / 1024.0)
                      : g_stage == 2 ? std::format(" {} {:.1f} ({:.3f} ms);", WhyName(top[i].second), f(top[i].first), ms(g_drainTicksBy[top[i].second]))
                                     : std::format(" {} {:.1f};", WhyName(top[i].second), f(top[i].first));
            REX::INFO("submitq: drains a frame by call:{}", list);
            std::vector<const Caller*> callers;
            for (const auto& c : g_callers)
                if (c.n) callers.push_back(&c);
            std::sort(callers.begin(), callers.end(), [](const Caller* a, const Caller* b) { return a->n > b->n; });
            list.clear();
            for (std::size_t i = 0; i < callers.size() && i < 40; ++i) list += std::format(" {} {} {:.1f};", WhyName(callers[i]->why), Where(callers[i]->at), f(callers[i]->n));
            REX::INFO("submitq: drains a frame by caller:{}", list);
            std::fill(std::begin(g_calls), std::end(g_calls), 0);
            std::fill(std::begin(g_drains), std::end(g_drains), 0);
            std::fill(std::begin(g_drainTicksBy), std::end(g_drainTicksBy), 0);
            std::fill(std::begin(g_behindBy), std::end(g_behindBy), 0);
            std::fill(std::begin(g_seg), std::end(g_seg), 0);
            std::fill(std::begin(g_segCalls), std::end(g_segCalls), 0);
            std::fill(std::begin(g_inDirectBy), std::end(g_inDirectBy), 0);
            for (auto& c : g_callers) c = {};
            g_inDirect = g_drainTicks = g_records = g_bytes = g_holds = g_shadowMaps = g_shadowBytes = g_ringHits = 0;
            g_bigDiscards = g_otherMaps = g_texUpdates = g_bufUpdates = g_notReady = g_ringDiscards = g_ringFirsts = 0;
        }

        void* g_hooks[kSlots]{};
        template <int S, template <int, class> class K, class M> void Set(M) { g_hooks[S] = reinterpret_cast<void*>(&K<S, M>::Hook); }
#define NGVR_SQ(K, S, N) Set<S, K>(&ID3D11DeviceContext4::N)
        void BuildHooks()
        {
            NGVR_SQ(Array, 7, VSSetConstantBuffers);
            NGVR_SQ(Array, 8, PSSetShaderResources);
            NGVR_SQ(Shader, 9, PSSetShader);
            NGVR_SQ(Array, 10, PSSetSamplers);
            NGVR_SQ(Shader, 11, VSSetShader);
            NGVR_SQ(Plain, 12, DrawIndexed);
            NGVR_SQ(Plain, 13, Draw);
            g_hooks[14] = reinterpret_cast<void*>(&HookMap);
            g_hooks[15] = reinterpret_cast<void*>(&HookUnmap);
            NGVR_SQ(Array, 16, PSSetConstantBuffers);
            NGVR_SQ(Plain, 17, IASetInputLayout);
            g_hooks[18] = reinterpret_cast<void*>(&HookVb);
            NGVR_SQ(Plain, 19, IASetIndexBuffer);
            NGVR_SQ(Plain, 20, DrawIndexedInstanced);
            NGVR_SQ(Plain, 21, DrawInstanced);
            NGVR_SQ(Array, 22, GSSetConstantBuffers);
            NGVR_SQ(Shader, 23, GSSetShader);
            NGVR_SQ(Plain, 24, IASetPrimitiveTopology);
            NGVR_SQ(Array, 25, VSSetShaderResources);
            NGVR_SQ(Array, 26, VSSetSamplers);
            NGVR_SQ(Plain, 27, Begin);
            g_hooks[28] = reinterpret_cast<void*>(&HookEnd);
            g_hooks[29] = reinterpret_cast<void*>(&HookGetData);
            NGVR_SQ(Plain, 30, SetPredication);
            NGVR_SQ(Array, 31, GSSetShaderResources);
            NGVR_SQ(Array, 32, GSSetSamplers);
            g_hooks[33] = reinterpret_cast<void*>(&HookOm);
            g_hooks[34] = reinterpret_cast<void*>(&HookOmUav);
            g_hooks[35] = reinterpret_cast<void*>(&HookBlend);
            NGVR_SQ(Plain, 36, OMSetDepthStencilState);
            g_hooks[37] = reinterpret_cast<void*>(&HookSo);
            NGVR_SQ(Plain, 38, DrawAuto);
            NGVR_SQ(Plain, 39, DrawIndexedInstancedIndirect);
            NGVR_SQ(Plain, 40, DrawInstancedIndirect);
            NGVR_SQ(Plain, 41, Dispatch);
            NGVR_SQ(Plain, 42, DispatchIndirect);
            NGVR_SQ(Plain, 43, RSSetState);
            g_hooks[44] = reinterpret_cast<void*>(&Items<44, D3D11_VIEWPORT>::Hook);
            g_hooks[45] = reinterpret_cast<void*>(&Items<45, D3D11_RECT>::Hook);
            g_hooks[46] = reinterpret_cast<void*>(&CopyRegion<46, false>::Hook);
            NGVR_SQ(Plain, 47, CopyResource);
            g_hooks[48] = reinterpret_cast<void*>(&Update<48, false>::Hook);
            NGVR_SQ(Plain, 49, CopyStructureCount);
            g_hooks[50] = reinterpret_cast<void*>(&Clear4<50, ID3D11RenderTargetView, FLOAT>::Hook);
            g_hooks[51] = reinterpret_cast<void*>(&Clear4<51, ID3D11UnorderedAccessView, UINT>::Hook);
            g_hooks[52] = reinterpret_cast<void*>(&Clear4<52, ID3D11UnorderedAccessView, FLOAT>::Hook);
            NGVR_SQ(Plain, 53, ClearDepthStencilView);
            NGVR_SQ(Plain, 54, GenerateMips);
            NGVR_SQ(Plain, 55, SetResourceMinLOD);
            NGVR_SQ(Drain, 56, GetResourceMinLOD);
            NGVR_SQ(Plain, 57, ResolveSubresource);
            NGVR_SQ(Drain, 58, ExecuteCommandList);
            NGVR_SQ(Array, 59, HSSetShaderResources);
            NGVR_SQ(Shader, 60, HSSetShader);
            NGVR_SQ(Array, 61, HSSetSamplers);
            NGVR_SQ(Array, 62, HSSetConstantBuffers);
            NGVR_SQ(Array, 63, DSSetShaderResources);
            NGVR_SQ(Shader, 64, DSSetShader);
            NGVR_SQ(Array, 65, DSSetSamplers);
            NGVR_SQ(Array, 66, DSSetConstantBuffers);
            NGVR_SQ(Array, 67, CSSetShaderResources);
            g_hooks[68] = reinterpret_cast<void*>(&HookCsUav);
            NGVR_SQ(Shader, 69, CSSetShader);
            NGVR_SQ(Array, 70, CSSetSamplers);
            NGVR_SQ(Array, 71, CSSetConstantBuffers);
            NGVR_SQ(Drain, 72, VSGetConstantBuffers);
            NGVR_SQ(Drain, 73, PSGetShaderResources);
            NGVR_SQ(Drain, 74, PSGetShader);
            NGVR_SQ(Drain, 75, PSGetSamplers);
            NGVR_SQ(Drain, 76, VSGetShader);
            NGVR_SQ(Drain, 77, PSGetConstantBuffers);
            NGVR_SQ(Drain, 78, IAGetInputLayout);
            NGVR_SQ(Drain, 79, IAGetVertexBuffers);
            NGVR_SQ(Drain, 80, IAGetIndexBuffer);
            NGVR_SQ(Drain, 81, GSGetConstantBuffers);
            NGVR_SQ(Drain, 82, GSGetShader);
            NGVR_SQ(Drain, 83, IAGetPrimitiveTopology);
            NGVR_SQ(Drain, 84, VSGetShaderResources);
            NGVR_SQ(Drain, 85, VSGetSamplers);
            NGVR_SQ(Drain, 86, GetPredication);
            NGVR_SQ(Drain, 87, GSGetShaderResources);
            NGVR_SQ(Drain, 88, GSGetSamplers);
            NGVR_SQ(Drain, 89, OMGetRenderTargets);
            NGVR_SQ(Drain, 90, OMGetRenderTargetsAndUnorderedAccessViews);
            NGVR_SQ(Drain, 91, OMGetBlendState);
            NGVR_SQ(Drain, 92, OMGetDepthStencilState);
            NGVR_SQ(Drain, 93, SOGetTargets);
            NGVR_SQ(Drain, 94, RSGetState);
            NGVR_SQ(Drain, 95, RSGetViewports);
            NGVR_SQ(Drain, 96, RSGetScissorRects);
            NGVR_SQ(Drain, 97, HSGetShaderResources);
            NGVR_SQ(Drain, 98, HSGetShader);
            NGVR_SQ(Drain, 99, HSGetSamplers);
            NGVR_SQ(Drain, 100, HSGetConstantBuffers);
            NGVR_SQ(Drain, 101, DSGetShaderResources);
            NGVR_SQ(Drain, 102, DSGetShader);
            NGVR_SQ(Drain, 103, DSGetSamplers);
            NGVR_SQ(Drain, 104, DSGetConstantBuffers);
            NGVR_SQ(Drain, 105, CSGetShaderResources);
            NGVR_SQ(Drain, 106, CSGetUnorderedAccessViews);
            NGVR_SQ(Drain, 107, CSGetShader);
            NGVR_SQ(Drain, 108, CSGetSamplers);
            NGVR_SQ(Drain, 109, CSGetConstantBuffers);
            NGVR_SQ(Plain, 110, ClearState);
            NGVR_SQ(Plain, 111, Flush);
            NGVR_SQ(Drain, 114, FinishCommandList);
            g_hooks[115] = reinterpret_cast<void*>(&CopyRegion<115, true>::Hook1);
            g_hooks[116] = reinterpret_cast<void*>(&Update<116, true>::Hook1);
            g_hooks[117] = reinterpret_cast<void*>(&HookDiscardResource);
            NGVR_SQ(Plain, 118, DiscardView);
            NGVR_SQ(Buffers1, 119, VSSetConstantBuffers1);
            NGVR_SQ(Buffers1, 120, HSSetConstantBuffers1);
            NGVR_SQ(Buffers1, 121, DSSetConstantBuffers1);
            NGVR_SQ(Buffers1, 122, GSSetConstantBuffers1);
            NGVR_SQ(Buffers1, 123, PSSetConstantBuffers1);
            NGVR_SQ(Buffers1, 124, CSSetConstantBuffers1);
            NGVR_SQ(Drain, 125, VSGetConstantBuffers1);
            NGVR_SQ(Drain, 126, HSGetConstantBuffers1);
            NGVR_SQ(Drain, 127, DSGetConstantBuffers1);
            NGVR_SQ(Drain, 128, GSGetConstantBuffers1);
            NGVR_SQ(Drain, 129, PSGetConstantBuffers1);
            NGVR_SQ(Drain, 130, CSGetConstantBuffers1);
            NGVR_SQ(Drain, 131, SwapDeviceContextState);
            g_hooks[132] = reinterpret_cast<void*>(&HookClearView);
            g_hooks[133] = reinterpret_cast<void*>(&HookDiscardView1);
            NGVR_SQ(Drain, 134, UpdateTileMappings);
            NGVR_SQ(Drain, 135, CopyTileMappings);
            NGVR_SQ(Drain, 136, CopyTiles);
            NGVR_SQ(Drain, 137, UpdateTiles);
            NGVR_SQ(Drain, 138, ResizeTilePool);
            NGVR_SQ(Drain, 139, TiledResourceBarrier);
            g_hooks[141] = reinterpret_cast<void*>(&Marker<141>::Hook);
            g_hooks[142] = reinterpret_cast<void*>(&Marker<142>::Hook);
            NGVR_SQ(Plain, 143, EndEvent);
            NGVR_SQ(Drain, 144, Flush1);
            NGVR_SQ(Drain, 145, SetHardwareProtectionState);
            NGVR_SQ(Drain, 146, GetHardwareProtectionState);
            NGVR_SQ(Drain, 147, Signal);
            NGVR_SQ(Drain, 148, Wait);
        }
#undef NGVR_SQ
    }

    void Install(ID3D11Device* a_device, ID3D11DeviceContext* a_context)
    {
        (void)a_device;
        const auto& s = GetSettings();
        const int stage = std::clamp(s.submitThread, 0, 3);
        if (!stage || !a_context || g_stage) return;
        if (s.traceD3dCalls || !s.pixelTrace.empty()) {
            REX::WARN("submitq: [Game] iSubmitThread={} left off: [Debug] bTraceD3dCalls and sPixelTrace hook the same calls", stage);
            return;
        }
        IUnknown* ext = nullptr;
        if (FAILED(a_context->QueryInterface(kIIDDxvkExtContext, reinterpret_cast<void**>(&ext))) || !ext) {
            REX::WARN("submitq: [Game] iSubmitThread={} left off: the D3D11 isn't DXVK's", stage);
            return;
        }
        ext->Release();
        HMODULE d3d = GetModuleHandleW(L"d3d11.dll");
        MODULEINFO mi{};
        if (!d3d || !GetModuleInformation(GetCurrentProcess(), d3d, &mi, sizeof(mi))) {
            REX::WARN("submitq: [Game] iSubmitThread={} left off: d3d11.dll not found", stage);
            return;
        }
        BuildHooks();
        auto** table = *reinterpret_cast<void***>(a_context);
        const auto lo = reinterpret_cast<std::uintptr_t>(mi.lpBaseOfDll), hi = lo + mi.SizeOfImage;
        for (int i = 0; i < kSlots; ++i) {
            if (!g_hooks[i]) continue;
            const auto at = reinterpret_cast<std::uintptr_t>(table[i]);
            if (at < lo || at >= hi) {
                REX::WARN("submitq: [Game] iSubmitThread={} left off: the context's {} is already hooked ({})", stage, kNames[i], Where(table[i]));
                return;
            }
        }
        if (stage >= 2) {
            g_cmd = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, kCmdBytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
            g_arena = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, kArenaBytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
            if (!g_cmd || !g_arena) {
                REX::WARN("submitq: [Game] iSubmitThread={} left off: no memory for the queue", stage);
                return;
            }
            for (auto& h : g_held) h.reserve(16384);
        }
        LARGE_INTEGER hz;
        QueryPerformanceFrequency(&hz);
        g_tickHz = hz.QuadPart;
        g_ctx = a_context;
        DWORD protect = 0;
        if (!VirtualProtect(table, kSlots * sizeof(void*), PAGE_READWRITE, &protect)) {
            REX::WARN("submitq: [Game] iSubmitThread={} left off: the context's vtable can't be written", stage);
            return;
        }
        int hooked = 0;
        for (int i = 0; i < kSlots; ++i) {
            g_orig[i] = table[i];
            if (g_hooks[i]) { table[i] = g_hooks[i]; ++hooked; }
        }
        VirtualProtect(table, kSlots * sizeof(void*), protect, &protect);
        g_stage = stage;
        REX::INFO("submitq: stage {} ([Game] iSubmitThread) on {} of the immediate context's {} calls; {}", stage, hooked, kSlots,
            stage == 1 ? "counting only" : stage == 2 ? "queued, replayed on the render thread" : "queued for NGVR's thread");
    }

    bool Queuing() { return g_stage >= 2; }

    void OnPresent()
    {
        if (!g_stage) return;
        const DWORD t = Tid();
        if (!g_render) {
            g_render = t;
            REX::INFO("submitq: the render thread is {}", t);
            if (g_stage == 3) {
                g_thread = CreateThread(nullptr, 0, &ConsumerMain, nullptr, 0, nullptr);
                if (!g_thread) {
                    REX::WARN("submitq: NGVR's thread couldn't start ({}); the queue replays on the render thread", GetLastError());
                    g_stage = 2;
                }
            }
        } else if (t != g_render) {
            static bool s_warned = false;
            if (!s_warned) { s_warned = true; REX::WARN("submitq: a present from thread {}, not the render thread {}", t, g_render); }
            return;
        }
        if (g_stage >= 2) {
            auto* r = Alloc<EpochRec>(kEpoch, &ExecEpoch, 0);
            r->list = g_epoch & 3;
            Commit();
            if (++g_epoch == 0) g_epoch = 1;
        }
        if (++g_frames % kLogEvery == 0) {
            Log();
            if (g_frames > kLogEvery) LetRingsGo(g_frames - kLogEvery);
        }
    }

    Direct::Direct(const char* a_why) : m_on(false)
    {
        if (!g_stage || Tid() != g_render) return;
        m_on = true;
        if (g_directDepth++ != 0) return;
        int why = 3;
        for (int i = 0; i < 3; ++i)
            if (std::strcmp(a_why, kDirectNames[i]) == 0) why = i;
        g_directWhy = kDirectWhy + why;
        if (g_stage == 1) {
            NoteDrain(g_directWhy, nullptr);
            return;
        }
        DrainLocked(g_directWhy, nullptr);
        Unlock();
    }

    Direct::~Direct()
    {
        if (m_on) --g_directDepth;
    }

    void* RunSlot(void (*a_call)(void*), std::size_t a_size)
    {
        if (!Queue(g_ctx)) return nullptr;
        auto* r = Alloc<RunRec>(kRun, &ExecRun, a_size);
        r->call = a_call;
        return r + 1;
    }

    void RunCommit() { Commit(); }
}
