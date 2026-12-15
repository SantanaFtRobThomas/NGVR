// ThreadTrace.cpp - see ThreadTrace.h.
//
// Waits: the game's imports of the kernel's wait functions, timed on the render thread only and grouped by return address, so each wait can
// be found in the disassembly. Calls: one small generated thunk per slot of the immediate context's vtable, which adds one to a counter and
// jumps on, so it needs no knowledge of a method's arguments. Map gets a typed hook on top, as how it's mapped decides whether a call could
// be queued for another thread.
#include "ThreadTrace.h"

#include "Config.h"

#include <windows.h>
#include <d3d11.h>
#include <psapi.h>
#include <tlhelp32.h>
#undef ERROR
#include <intrin.h>

#include <atomic>
#include <thread>
#include <map>
#include <unordered_map>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <format>
#include <string>
#include <vector>

namespace ngvr::threadtrace
{
    namespace
    {
        constexpr int kLogEvery = 600;

        bool  g_waitsOn = false;
        bool  g_callsOn = false;
        DWORD g_thread = 0;   // set by the first FrameDone; nothing is counted before that
        int   g_frames = 0;

        // Waits
        // [Debug] bTraceWaits, iSampleRenderThread: whether the render thread is on the frame's path now, from the pose wait's end to the
        // right eye's last copy (SetPath): what it does then is what a frame's time is made of, while its time outside can go to the pose wait.
        std::atomic<int> g_path{ 0 };
        struct Site { void* ret; int path; std::uint32_t calls; LONGLONG ticks; };
        std::array<Site, 64> g_sites{};
        int      g_siteCount = 0;
        LONGLONG g_ticksPerSecond = 1;

        LONGLONG Now() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }

        void Note(void* a_ret, LONGLONG a_ticks)
        {
            const int path = g_path.load(std::memory_order_relaxed);
            for (int i = 0; i < g_siteCount; ++i) {
                if (g_sites[i].ret == a_ret && g_sites[i].path == path) { ++g_sites[i].calls; g_sites[i].ticks += a_ticks; return; }
            }
            if (g_siteCount < static_cast<int>(g_sites.size())) g_sites[g_siteCount++] = { a_ret, path, 1, a_ticks };
        }

        using WaitOneFn = DWORD (WINAPI*)(HANDLE, DWORD);
        using WaitOneExFn = DWORD (WINAPI*)(HANDLE, DWORD, BOOL);
        using WaitManyFn = DWORD (WINAPI*)(DWORD, const HANDLE*, BOOL, DWORD);
        using SleepFn = void (WINAPI*)(DWORD);
        using SleepExFn = DWORD (WINAPI*)(DWORD, BOOL);
        WaitOneFn   g_waitOne = nullptr;
        WaitOneExFn g_waitOneEx = nullptr;
        WaitManyFn  g_waitMany = nullptr;
        SleepFn     g_sleep = nullptr;
        SleepExFn   g_sleepEx = nullptr;

        DWORD WINAPI HookedWaitOne(HANDLE a_handle, DWORD a_ms)
        {
            if (GetCurrentThreadId() != g_thread) return g_waitOne(a_handle, a_ms);
            const auto t = Now();
            const auto r = g_waitOne(a_handle, a_ms);
            Note(_ReturnAddress(), Now() - t);
            return r;
        }
        DWORD WINAPI HookedWaitOneEx(HANDLE a_handle, DWORD a_ms, BOOL a_alertable)
        {
            if (GetCurrentThreadId() != g_thread) return g_waitOneEx(a_handle, a_ms, a_alertable);
            const auto t = Now();
            const auto r = g_waitOneEx(a_handle, a_ms, a_alertable);
            Note(_ReturnAddress(), Now() - t);
            return r;
        }
        DWORD WINAPI HookedWaitMany(DWORD a_count, const HANDLE* a_handles, BOOL a_all, DWORD a_ms)
        {
            if (GetCurrentThreadId() != g_thread) return g_waitMany(a_count, a_handles, a_all, a_ms);
            const auto t = Now();
            const auto r = g_waitMany(a_count, a_handles, a_all, a_ms);
            Note(_ReturnAddress(), Now() - t);
            return r;
        }
        void WINAPI HookedSleep(DWORD a_ms)
        {
            if (GetCurrentThreadId() != g_thread) { g_sleep(a_ms); return; }
            const auto t = Now();
            g_sleep(a_ms);
            Note(_ReturnAddress(), Now() - t);
        }
        DWORD WINAPI HookedSleepEx(DWORD a_ms, BOOL a_alertable)
        {
            if (GetCurrentThreadId() != g_thread) return g_sleepEx(a_ms, a_alertable);
            const auto t = Now();
            const auto r = g_sleepEx(a_ms, a_alertable);
            Note(_ReturnAddress(), Now() - t);
            return r;
        }

        template <class Fn>
        void HookImport(const char* a_name, Fn& a_old, Fn a_hook)
        {
            a_old = reinterpret_cast<Fn>(REX::FModule::GetExecutingModule().SetImportFunctionPointer(a_name, "KERNEL32.dll", reinterpret_cast<void*>(a_hook)));
            REX::INFO("threadtrace: {} {}", a_name, a_old ? "hooked" : "not imported");
        }

        void LogWaits()
        {
            std::sort(g_sites.begin(), g_sites.begin() + g_siteCount, [](const Site& a, const Site& b) { return a.ticks > b.ticks; });
            const auto base = REX::FModule::GetExecutingModule().GetBaseAddress();
            LONGLONG total = 0, onPath = 0;
            std::string sites;
            for (int i = 0; i < g_siteCount; ++i) {
                total += g_sites[i].ticks;
                if (g_sites[i].path) onPath += g_sites[i].ticks;
                if (i < 14) {
                    const auto ms = 1000.0 * static_cast<double>(g_sites[i].ticks) / static_cast<double>(g_ticksPerSecond) / kLogEvery;
                    const auto rva = reinterpret_cast<std::uintptr_t>(g_sites[i].ret) - base;
                    sites += std::format(" {:#x}{} {:.2f} ms x{:.1f};", 0x140000000ull + rva, g_sites[i].path ? " (path)" : "", ms, static_cast<double>(g_sites[i].calls) / kLogEvery);
                }
            }
            const auto perFrame = [](LONGLONG a_ticks) { return 1000.0 * static_cast<double>(a_ticks) / static_cast<double>(g_ticksPerSecond) / kLogEvery; };
            REX::INFO("threadtrace: render thread waits {:.2f} ms a frame, {:.2f} on the frame's path (the pose wait's end to the right eye's last copy; \"(path)\"):{}", perFrame(total),
                perFrame(onPath), sites);
            g_siteCount = 0;
        }

        // Calls
        constexpr int kSlots = 115;
        constexpr const char* kNames[kSlots]{
            "QueryInterface", "AddRef", "Release", "GetDevice", "GetPrivateData", "SetPrivateData", "SetPrivateDataInterface",
            "VSSetConstantBuffers", "PSSetShaderResources", "PSSetShader", "PSSetSamplers", "VSSetShader", "DrawIndexed", "Draw", "Map", "Unmap",
            "PSSetConstantBuffers", "IASetInputLayout", "IASetVertexBuffers", "IASetIndexBuffer", "DrawIndexedInstanced", "DrawInstanced",
            "GSSetConstantBuffers", "GSSetShader", "IASetPrimitiveTopology", "VSSetShaderResources", "VSSetSamplers", "Begin", "End", "GetData",
            "SetPredication", "GSSetShaderResources", "GSSetSamplers", "OMSetRenderTargets", "OMSetRenderTargetsAndUAVs", "OMSetBlendState",
            "OMSetDepthStencilState", "SOSetTargets", "DrawAuto", "DrawIndexedInstancedIndirect", "DrawInstancedIndirect", "Dispatch", "DispatchIndirect",
            "RSSetState", "RSSetViewports", "RSSetScissorRects", "CopySubresourceRegion", "CopyResource", "UpdateSubresource", "CopyStructureCount",
            "ClearRenderTargetView", "ClearUAVUint", "ClearUAVFloat", "ClearDepthStencilView", "GenerateMips", "SetResourceMinLOD", "GetResourceMinLOD",
            "ResolveSubresource", "ExecuteCommandList", "HSSetShaderResources", "HSSetShader", "HSSetSamplers", "HSSetConstantBuffers",
            "DSSetShaderResources", "DSSetShader", "DSSetSamplers", "DSSetConstantBuffers", "CSSetShaderResources", "CSSetUAVs", "CSSetShader",
            "CSSetSamplers", "CSSetConstantBuffers", "VSGetConstantBuffers", "PSGetShaderResources", "PSGetShader", "PSGetSamplers", "VSGetShader",
            "PSGetConstantBuffers", "IAGetInputLayout", "IAGetVertexBuffers", "IAGetIndexBuffer", "GSGetConstantBuffers", "GSGetShader",
            "IAGetPrimitiveTopology", "VSGetShaderResources", "VSGetSamplers", "GetPredication", "GSGetShaderResources", "GSGetSamplers",
            "OMGetRenderTargets", "OMGetRenderTargetsAndUAVs", "OMGetBlendState", "OMGetDepthStencilState", "SOGetTargets", "RSGetState", "RSGetViewports",
            "RSGetScissorRects", "HSGetShaderResources", "HSGetShader", "HSGetSamplers", "HSGetConstantBuffers", "DSGetShaderResources", "DSGetShader",
            "DSGetSamplers", "DSGetConstantBuffers", "CSGetShaderResources", "CSGetUAVs", "CSGetShader", "CSGetSamplers", "CSGetConstantBuffers",
            "ClearState", "Flush", "GetType", "GetContextFlags", "FinishCommandList"
        };

        volatile std::uint64_t* g_counts = nullptr;   // kSlots of them, written by the thunks

        using MapFn = HRESULT (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT, D3D11_MAP, UINT, D3D11_MAPPED_SUBRESOURCE*);
        MapFn g_map = nullptr;
        std::array<std::uint64_t, 6> g_mapTypes{};   // by D3D11_MAP, 1 to 5
        std::uint64_t g_discardBytes = 0, g_noOverwriteBytes = 0, g_mapsOffThread = 0;

        // [Debug] bTraceSameDiscards: each constant buffer the render thread maps with discard is written by the game into a copy of
        // NGVR's, filled with kFill first so bytes it leaves alone match too; at the unmap the copy is compared with what the buffer
        // last took, then copied into the buffer. Unwritten bytes of a discarded buffer are undefined in D3D11, so a buffer whose copy
        // matches could have kept its last contents without the discard.
        using UnmapFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT);
        UnmapFn g_unmap = nullptr;
        bool g_sameOn = false;
        struct SameEntry { std::vector<std::uint8_t> last, copy; void* real = nullptr; bool open = false; };
        std::unordered_map<ID3D11Resource*, SameEntry> g_same;
        std::uint64_t g_sameMaps = 0, g_sameHits = 0, g_sameBytes = 0, g_sameHitBytes = 0;
        constexpr std::uint8_t kFill = 0xA5;

        // [Debug] sFindConstantFloats: where floats in the ranges asked turn up in those buffers.
        struct FloatRange { float lo, hi; };
        std::vector<FloatRange> g_findRanges;
        struct FoundKey {
            int range, eye; UINT width, offset; const char* stage;
            bool operator==(const FoundKey&) const = default;
        };
        struct FoundHash { std::size_t operator()(const FoundKey& k) const { return std::hash<std::uint64_t>{}((std::uint64_t(k.range) << 56) ^ (std::uint64_t(k.eye + 1) << 52) ^ (std::uint64_t(k.width) << 32) ^ k.offset ^ reinterpret_cast<std::uintptr_t>(k.stage)); } };
        struct Found { std::uint64_t count = 0; float last = 0; };
        std::unordered_map<FoundKey, Found, FoundHash> g_found;
        const char* g_stage = "outside";
        int         g_traceEye = -1;

        void FindFloats(const std::vector<std::uint8_t>& a_bytes)
        {
            const std::size_t n = a_bytes.size() / 4;
            for (std::size_t i = 0; i < n; ++i) {
                float v;
                std::memcpy(&v, a_bytes.data() + 4 * i, 4);
                for (int r = 0; r < static_cast<int>(g_findRanges.size()); ++r) {
                    if (v >= g_findRanges[r].lo && v <= g_findRanges[r].hi) {
                        auto& f = g_found[{ r, g_traceEye, static_cast<UINT>(a_bytes.size()), static_cast<UINT>(4 * i), g_stage }];
                        ++f.count;
                        f.last = v;
                    }
                }
            }
        }

        void STDMETHODCALLTYPE HookedUnmap(ID3D11DeviceContext* a_this, ID3D11Resource* a_resource, UINT a_sub)
        {
            if (a_sub == 0 && g_thread != 0 && GetCurrentThreadId() == g_thread) {
                const auto it = g_same.find(a_resource);
                if (it != g_same.end() && it->second.open) {
                    auto& e = it->second;
                    e.open = false;
                    ++g_sameMaps;
                    g_sameBytes += e.copy.size();
                    if (e.last.size() == e.copy.size() && std::memcmp(e.last.data(), e.copy.data(), e.copy.size()) == 0) {
                        ++g_sameHits;
                        g_sameHitBytes += e.copy.size();
                    }
                    if (!g_findRanges.empty()) FindFloats(e.copy);
                    std::memcpy(e.real, e.copy.data(), e.copy.size());
                    e.last.swap(e.copy);
                }
            }
            g_unmap(a_this, a_resource, a_sub);
        }

        HRESULT STDMETHODCALLTYPE HookedMap(ID3D11DeviceContext* a_this, ID3D11Resource* a_resource, UINT a_sub, D3D11_MAP a_type, UINT a_flags, D3D11_MAPPED_SUBRESOURCE* a_out)
        {
            if (g_thread != 0 && GetCurrentThreadId() != g_thread) ++g_mapsOffThread;
            const auto type = static_cast<int>(a_type);
            if (type >= 1 && type <= 5) ++g_mapTypes[type];
            if ((a_type == D3D11_MAP_WRITE_DISCARD || a_type == D3D11_MAP_WRITE_NO_OVERWRITE) && a_resource) {
                D3D11_RESOURCE_DIMENSION dimension{};
                a_resource->GetType(&dimension);
                if (dimension == D3D11_RESOURCE_DIMENSION_BUFFER) {
                    D3D11_BUFFER_DESC desc{};
                    static_cast<ID3D11Buffer*>(a_resource)->GetDesc(&desc);
                    (a_type == D3D11_MAP_WRITE_DISCARD ? g_discardBytes : g_noOverwriteBytes) += desc.ByteWidth;
                    if (g_sameOn && a_type == D3D11_MAP_WRITE_DISCARD && (desc.BindFlags & D3D11_BIND_CONSTANT_BUFFER) && a_sub == 0 && a_out &&
                        g_thread != 0 && GetCurrentThreadId() == g_thread) {
                        const HRESULT hr = g_map(a_this, a_resource, a_sub, a_type, a_flags, a_out);
                        if (SUCCEEDED(hr) && a_out->pData) {
                            auto& e = g_same[a_resource];
                            e.copy.assign(desc.ByteWidth, kFill);
                            e.real = a_out->pData;
                            e.open = true;
                            a_out->pData = e.copy.data();
                        }
                        return hr;
                    }
                    if (a_type == D3D11_MAP_WRITE_NO_OVERWRITE) {   // each no-overwrite buffer described once, the first 16
                        static std::array<ID3D11Resource*, 16> s_seen{};
                        static std::size_t s_count = 0;
                        if (s_count < s_seen.size() && std::find(s_seen.begin(), s_seen.begin() + s_count, a_resource) == s_seen.begin() + s_count) {
                            s_seen[s_count++] = a_resource;
                            REX::INFO("threadtrace: a buffer mapped no-overwrite: {} bytes, usage {}, bind flags {:#x}, CPU access {:#x}, misc {:#x}, stride {}; from {:#x}",
                                desc.ByteWidth, static_cast<int>(desc.Usage), desc.BindFlags, desc.CPUAccessFlags, desc.MiscFlags, desc.StructureByteStride,
                                reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)) + 0x140000000);
                        }
                    }
                }
            }
            return g_map(a_this, a_resource, a_sub, a_type, a_flags, a_out);
        }

        // Depth states: which one each stage's draws use, for [Debug] bTraceDepth.
        using SetDepthFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11DepthStencilState*, UINT);
        using DrawIndexedFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, INT);
        using DrawFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT);
        SetDepthFn    g_setDepth = nullptr;
        DrawIndexedFn g_drawIndexed = nullptr;
        DrawFn        g_draw = nullptr;
        bool          g_depthOn = false;
        ID3D11DepthStencilState* g_depthState = nullptr;
        using SetBlendFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11BlendState*, const FLOAT*, UINT);
        SetBlendFn    g_setBlend = nullptr;
        ID3D11BlendState* g_blendState = nullptr;
        struct DepthRow { const char* stage; ID3D11DepthStencilState* state; ID3D11BlendState* blend; std::uint64_t draws; };
        std::vector<DepthRow> g_depthRows;

        void CountDraw()
        {
            if (GetCurrentThreadId() != g_thread) return;
            for (auto& row : g_depthRows) {
                if (row.stage == g_stage && row.state == g_depthState && row.blend == g_blendState) { ++row.draws; return; }
            }
            g_depthRows.push_back({ g_stage, g_depthState, g_blendState, 1 });
        }
        void STDMETHODCALLTYPE HookedSetDepth(ID3D11DeviceContext* a_this, ID3D11DepthStencilState* a_state, UINT a_ref)
        {
            if (GetCurrentThreadId() == g_thread) g_depthState = a_state;
            g_setDepth(a_this, a_state, a_ref);
        }
        void STDMETHODCALLTYPE HookedSetBlend(ID3D11DeviceContext* a_this, ID3D11BlendState* a_state, const FLOAT* a_factor, UINT a_mask)
        {
            if (GetCurrentThreadId() == g_thread) g_blendState = a_state;
            g_setBlend(a_this, a_state, a_factor, a_mask);
        }
        void STDMETHODCALLTYPE HookedDrawIndexed(ID3D11DeviceContext* a_this, UINT a_count, UINT a_start, INT a_base)
        {
            CountDraw();
            g_drawIndexed(a_this, a_count, a_start, a_base);
        }
        void STDMETHODCALLTYPE HookedDraw(ID3D11DeviceContext* a_this, UINT a_count, UINT a_start)
        {
            CountDraw();
            g_draw(a_this, a_count, a_start);
        }

        void InstallDepthTrace(ID3D11DeviceContext* a_context)
        {
            auto** table = *reinterpret_cast<void***>(a_context);
            DWORD protect = 0;
            if (!VirtualProtect(table + 12, 25 * sizeof(void*), PAGE_READWRITE, &protect)) { REX::ERROR("threadtrace: the vtable can't be written"); return; }
            g_drawIndexed = reinterpret_cast<DrawIndexedFn>(table[12]);
            table[12] = reinterpret_cast<void*>(&HookedDrawIndexed);
            g_draw = reinterpret_cast<DrawFn>(table[13]);
            table[13] = reinterpret_cast<void*>(&HookedDraw);
            g_setBlend = reinterpret_cast<SetBlendFn>(table[35]);
            table[35] = reinterpret_cast<void*>(&HookedSetBlend);
            g_setDepth = reinterpret_cast<SetDepthFn>(table[36]);
            table[36] = reinterpret_cast<void*>(&HookedSetDepth);
            VirtualProtect(table + 12, 25 * sizeof(void*), protect, &protect);
            g_depthOn = true;
        }

        void LogDepth()
        {
            std::sort(g_depthRows.begin(), g_depthRows.end(), [](const DepthRow& a_l, const DepthRow& a_r) { return a_l.draws > a_r.draws; });
            for (const auto& row : g_depthRows) {
                if (row.draws < kLogEvery / 2) continue;
                D3D11_DEPTH_STENCIL_DESC desc{};
                if (row.state) row.state->GetDesc(&desc);
                D3D11_BLEND_DESC blend{};
                if (row.blend) row.blend->GetDesc(&blend);
                REX::INFO("threadtrace: depth in {}: {:.0f} draws a frame, test {} write {} func {} stencil {} blend {} mask {:x} a2c {}", row.stage, static_cast<double>(row.draws) / kLogEvery,
                    desc.DepthEnable ? 1 : 0, desc.DepthWriteMask == D3D11_DEPTH_WRITE_MASK_ALL ? 1 : 0, static_cast<int>(desc.DepthFunc), desc.StencilEnable ? 1 : 0,
                    blend.RenderTarget[0].BlendEnable ? 1 : 0, row.blend ? blend.RenderTarget[0].RenderTargetWriteMask : 15, blend.AlphaToCoverageEnable ? 1 : 0);
            }
            g_depthRows.clear();
        }

        void InstallCallCounters(ID3D11DeviceContext* a_context)
        {
            constexpr std::size_t kThunk = 16, kData = 0x1000;
            auto* page = static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 0x2000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
            if (!page) { REX::ERROR("threadtrace: no memory for the thunks"); return; }
            auto** table = *reinterpret_cast<void***>(a_context);
            auto* counts = reinterpret_cast<std::uint64_t*>(page + kData);
            auto* originals = counts + kSlots;
            DWORD protect = 0;
            if (!VirtualProtect(table, kSlots * sizeof(void*), PAGE_READWRITE, &protect)) { REX::ERROR("threadtrace: the vtable can't be written"); return; }
            for (int i = 0; i < kSlots; ++i) {
                originals[i] = reinterpret_cast<std::uint64_t>(table[i]);
                auto* code = page + i * kThunk;
                // inc qword ptr [rip + count]; jmp qword ptr [rip + original]
                const auto toCount = static_cast<std::int32_t>(reinterpret_cast<std::uint8_t*>(&counts[i]) - (code + 7));
                const auto toOriginal = static_cast<std::int32_t>(reinterpret_cast<std::uint8_t*>(&originals[i]) - (code + 13));
                code[0] = 0x48; code[1] = 0xFF; code[2] = 0x05; std::memcpy(code + 3, &toCount, 4);
                code[7] = 0xFF; code[8] = 0x25; std::memcpy(code + 9, &toOriginal, 4);
                table[i] = code;
            }
            g_map = reinterpret_cast<MapFn>(table[14]);
            table[14] = reinterpret_cast<void*>(&HookedMap);
            if (g_sameOn) {
                g_unmap = reinterpret_cast<UnmapFn>(table[15]);
                table[15] = reinterpret_cast<void*>(&HookedUnmap);
            }
            VirtualProtect(table, kSlots * sizeof(void*), protect, &protect);
            FlushInstructionCache(GetCurrentProcess(), page, kSlots * kThunk);
            g_counts = counts;
            REX::INFO("threadtrace: counting calls on {} slots of the immediate context", kSlots);
        }

        void LogCalls()
        {
            std::vector<std::pair<std::uint64_t, int>> slots;
            std::uint64_t total = 0;
            for (int i = 0; i < kSlots; ++i) {
                const std::uint64_t n = g_counts[i];
                g_counts[i] = 0;
                if (n) { slots.emplace_back(n, i); total += n; }
            }
            std::sort(slots.rbegin(), slots.rend());
            std::string list;
            for (std::size_t i = 0; i < slots.size() && i < 30; ++i) {
                list += std::format(" {} {:.0f};", kNames[slots[i].second], static_cast<double>(slots[i].first) / kLogEvery);
            }
            REX::INFO("threadtrace: {:.0f} D3D calls a frame:{}", static_cast<double>(total) / kLogEvery, list);
            const auto perFrame = [](std::uint64_t a_n) { return static_cast<double>(a_n) / kLogEvery; };
            const auto average = [](std::uint64_t a_bytes, std::uint64_t a_n) { return a_n ? static_cast<double>(a_bytes) / static_cast<double>(a_n) : 0.0; };
            REX::INFO("threadtrace: maps a frame: read {:.1f}, write {:.1f}, read-write {:.1f}, discard {:.0f} (buffer width {:.0f} on average), no-overwrite {:.0f} (buffer width {:.0f} on average); {} off the render thread",
                perFrame(g_mapTypes[1]), perFrame(g_mapTypes[2]), perFrame(g_mapTypes[3]),
                perFrame(g_mapTypes[4]), average(g_discardBytes, g_mapTypes[4]), perFrame(g_mapTypes[5]), average(g_noOverwriteBytes, g_mapTypes[5]), g_mapsOffThread);
            g_mapTypes.fill(0);
            g_discardBytes = g_noOverwriteBytes = g_mapsOffThread = 0;
            if (g_sameOn) {
                REX::INFO("threadtrace: constant buffers discarded a frame on the render thread {:.0f} ({:.0f} bytes on average), with the bytes the buffer last "
                          "took {:.0f} ({:.1f}%, {:.1f}% of the bytes); {} buffers seen ([Debug] bTraceSameDiscards)",
                    perFrame(g_sameMaps), average(g_sameBytes, g_sameMaps), perFrame(g_sameHits), g_sameMaps ? 100.0 * g_sameHits / g_sameMaps : 0.0,
                    g_sameBytes ? 100.0 * g_sameHitBytes / g_sameBytes : 0.0, g_same.size());
                g_sameMaps = g_sameHits = g_sameBytes = g_sameHitBytes = 0;
                if (!g_findRanges.empty()) {
                    std::vector<std::pair<FoundKey, Found>> found(g_found.begin(), g_found.end());
                    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.second.count > b.second.count; });
                    std::string places;
                    for (std::size_t i = 0; i < found.size() && i < 400; ++i) {
                        const auto& [k, f] = found[i];
                        places += std::format(" [{}] e{} {}+{} {} {:.4f} x{:.1f};", k.range, k.eye, k.width, k.offset, k.stage, f.last, static_cast<double>(f.count) / kLogEvery);
                        if ((i + 1) % 80 == 0 || i + 1 == found.size() || i + 1 == 400) {
                            REX::INFO("threadtrace: floats found in constant buffers ([range] eye width+offset stage last value, a frame), {} of {}:{}", i + 1, found.size(), places);
                            places.clear();
                        }
                    }
                    g_found.clear();
                }
            }
        }
    }

    // [Debug] iSampleRenderThread: a thread of its own suspends the render thread at the rate asked, reads its instruction pointer and
    // lets it go. Each sample counts against its module and its 64-byte block there. Under Wine a thread inside a system call is seen at
    // the call's entry (ntdll, win32u), so waits show as those.
    namespace
    {
        struct Module { std::uintptr_t base, end; std::string name; };

        std::vector<Module> Modules()
        {
            std::vector<Module> out;
            HMODULE mods[512];
            DWORD bytes = 0;
            HANDLE self = GetCurrentProcess();
            if (!EnumProcessModules(self, mods, sizeof mods, &bytes)) return out;
            for (DWORD i = 0; i < bytes / sizeof(HMODULE) && i < 512; ++i) {
                MODULEINFO info{};
                char name[MAX_PATH]{};
                if (!GetModuleInformation(self, mods[i], &info, sizeof info)) continue;
                GetModuleBaseNameA(self, mods[i], name, MAX_PATH);
                const auto base = reinterpret_cast<std::uintptr_t>(info.lpBaseOfDll);
                out.push_back({ base, base + info.SizeOfImage, name });
            }
            return out;
        }

        // [Debug] iSampleOtherThreads: the threads, other than the render thread and this one, that used the most processor time since the
        // last look, at most a_count, opened to sample.
        struct Other { DWORD id; HANDLE handle; ULONGLONG cpu; };
        ULONGLONG CpuTime(HANDLE a_thread)
        {
            FILETIME c{}, e{}, k{}, u{};
            if (!GetThreadTimes(a_thread, &c, &e, &k, &u)) return 0;
            return (static_cast<ULONGLONG>(k.dwHighDateTime) << 32 | k.dwLowDateTime) + (static_cast<ULONGLONG>(u.dwHighDateTime) << 32 | u.dwLowDateTime);
        }
        void PickBusiest(std::vector<Other>& a_all, std::vector<Other*>& a_picked, DWORD a_skip, int a_count)
        {
            HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
            if (snap != INVALID_HANDLE_VALUE) {
                THREADENTRY32 te{ sizeof te };
                const DWORD pid = GetCurrentProcessId(), self = GetCurrentThreadId();
                for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
                    if (te.th32OwnerProcessID != pid || te.th32ThreadID == a_skip || te.th32ThreadID == self) continue;
                    if (std::any_of(a_all.begin(), a_all.end(), [&](const Other& o) { return o.id == te.th32ThreadID; })) continue;
                    if (HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID))
                        a_all.push_back({ te.th32ThreadID, h, CpuTime(h) });
                }
                CloseHandle(snap);
            }
            std::vector<std::pair<ULONGLONG, Other*>> grown;
            for (auto& o : a_all) { const ULONGLONG now = CpuTime(o.handle); grown.emplace_back(now - std::min(now, o.cpu), &o); o.cpu = now; }
            std::sort(grown.begin(), grown.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
            a_picked.clear();
            for (int i = 0; i < a_count && i < static_cast<int>(grown.size()); ++i) if (grown[i].first > 0) a_picked.push_back(grown[i].second);
        }

        // Whether a_address follows a call instruction: E8 rel32, or FF /2 with no displacement, an 8-bit one or a 32-bit one (a REX
        // or SIB byte before them allowed for by the longer forms). Enough to tell a return address from data on the stack.
        bool AfterCall(std::uintptr_t a_address)
        {
            std::uint8_t b[8]{};
            SIZE_T read = 0;
            if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(a_address - 8), b, sizeof b, &read) || read != sizeof b) return false;
            const auto callModRm = [](std::uint8_t a_modRm) { return (a_modRm & 0x38) == 0x10; };
            return b[3] == 0xE8 || (b[6] == 0xFF && callModRm(b[7])) || (b[5] == 0xFF && callModRm(b[6])) || (b[4] == 0xFF && callModRm(b[5])) ||
                   (b[2] == 0xFF && callModRm(b[3])) || (b[1] == 0xFF && callModRm(b[2]));
        }

        void Sampler(DWORD a_thread, int a_rate)
        {
            HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, a_thread);
            if (!thread) { REX::ERROR("threadtrace: the render thread can't be opened to sample"); return; }
            REX::INFO("threadtrace: sampling the render thread {} times a second", a_rate);
            std::vector<Module> mods = Modules();
            std::unordered_map<std::uintptr_t, std::uint32_t> blocks;   // 64-byte block's address, samples
            std::unordered_map<std::uintptr_t, std::uint32_t> callers;  // NGVR's samples: the word at the stack's top, a leaf's caller
            // The path's samples inside ucrtbase (Wine's memmove and the like, leaves): the first word up the stack that is a return
            // address into another module, read while the thread is held.
            std::uintptr_t ucrtBase = 0, ucrtEnd = 0;
            for (const auto& m : mods) if (_stricmp(m.name.c_str(), "ucrtbase.dll") == 0) { ucrtBase = m.base; ucrtEnd = m.end; }
            std::map<std::pair<std::uintptr_t, std::uintptr_t>, std::uint32_t> ucrtCallers;   // the first two return addresses outside it
            std::uint32_t ucrtPath = 0;
            const auto inModule = [&](std::uintptr_t a) {
                for (const auto& m : mods) if (a >= m.base && a < m.end) return true;
                return false;
            };
            const auto self = reinterpret_cast<std::uintptr_t>(&Sampler);
            std::uintptr_t selfBase = 0, selfEnd = 0;
            for (const auto& m : mods) if (self >= m.base && self < m.end) { selfBase = m.base; selfEnd = m.end; }
            std::uint32_t total = 0;
            std::unordered_map<std::uintptr_t, std::uint32_t> pathBlocks;   // the samples taken on the frame's path (SetPath)
            std::uint32_t pathTotal = 0;
            const int otherCount = GetSettings().sampleOtherThreads;
            std::vector<Other> others;
            std::vector<Other*> picked;
            std::unordered_map<std::uintptr_t, std::uint32_t> otherBlocks;
            std::uint32_t otherTotal = 0;
            LARGE_INTEGER pickedAt{};
            LARGE_INTEGER freq{}, last{}, now{};
            QueryPerformanceFrequency(&freq);
            QueryPerformanceCounter(&last);
            const LONGLONG gap = freq.QuadPart / a_rate;
            LARGE_INTEGER next = last;
            for (;;) {
                next.QuadPart += gap;
                for (;;) {
                    QueryPerformanceCounter(&now);
                    if (now.QuadPart >= next.QuadPart) break;
                    if (next.QuadPart - now.QuadPart > freq.QuadPart / 500) Sleep(1); else YieldProcessor();
                }
                if (now.QuadPart - next.QuadPart > 4 * gap) next = now;   // fell behind: no burst to catch up
                if (SuspendThread(thread) == static_cast<DWORD>(-1)) continue;
                CONTEXT c{};
                c.ContextFlags = CONTEXT_CONTROL;
                const bool got = GetThreadContext(thread, &c) != 0;
                const bool onPath = g_path.load(std::memory_order_relaxed) != 0;
                if (got && onPath && c.Rip >= ucrtBase && c.Rip < ucrtEnd) {
                    ++ucrtPath;
                    std::uintptr_t words[32]{};
                    SIZE_T read = 0;
                    ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(c.Rsp), words, sizeof words, &read);
                    std::uintptr_t found[2]{};
                    int k = 0;
                    for (std::size_t i = 0; i < read / sizeof words[0] && k < 2; ++i) {
                        const auto w = words[i];
                        if ((w >= ucrtBase && w < ucrtEnd) || !inModule(w) || !AfterCall(w)) continue;
                        found[k++] = w;
                    }
                    if (k) ++ucrtCallers[{ found[0], found[1] }];
                }
                ResumeThread(thread);
                if (otherCount > 0) {
                    if (now.QuadPart - pickedAt.QuadPart > freq.QuadPart) { pickedAt = now; PickBusiest(others, picked, a_thread, otherCount); }
                    for (auto* o : picked) {
                        if (SuspendThread(o->handle) == static_cast<DWORD>(-1)) continue;
                        CONTEXT oc{};
                        oc.ContextFlags = CONTEXT_CONTROL;
                        const bool ogot = GetThreadContext(o->handle, &oc) != 0;
                        ResumeThread(o->handle);
                        if (ogot) { ++otherBlocks[static_cast<std::uintptr_t>(oc.Rip) & ~std::uintptr_t{ 63 }]; ++otherTotal; }
                    }
                }
                if (got) {
                    ++blocks[static_cast<std::uintptr_t>(c.Rip) & ~std::uintptr_t{ 63 }];
                    ++total;
                    if (onPath) { ++pathBlocks[static_cast<std::uintptr_t>(c.Rip) & ~std::uintptr_t{ 63 }]; ++pathTotal; }
                    if (c.Rip >= selfBase && c.Rip < selfEnd) {
                        std::uintptr_t top = 0;
                        SIZE_T read = 0;
                        if (ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(c.Rsp), &top, sizeof top, &read) && read == sizeof top) ++callers[top];
                    }
                }
                if (now.QuadPart - last.QuadPart < 10 * freq.QuadPart || !total) continue;
                last = now;
                auto where = [&](std::uintptr_t a) -> std::pair<int, std::uintptr_t> {
                    for (int pass = 0; pass < 2; ++pass) {
                        for (int i = 0; i < static_cast<int>(mods.size()); ++i)
                            if (a >= mods[i].base && a < mods[i].end) return { i, a - mods[i].base };
                        if (pass == 0) mods = Modules();
                    }
                    return { -1, a };
                };
                std::unordered_map<std::string, std::uint32_t> modCount;
                std::vector<std::pair<std::uint32_t, std::string>> top;
                for (const auto& [a, n] : blocks) {
                    const auto [m, off] = where(a);
                    const std::string name = m >= 0 ? mods[m].name : std::string("?");
                    modCount[name] += n;
                    top.emplace_back(n, std::format("{}+{:x}", name, off));
                }
                std::vector<std::pair<std::string, std::uint32_t>> byMod(modCount.begin(), modCount.end());
                std::sort(byMod.begin(), byMod.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
                std::sort(top.begin(), top.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
                std::string line;
                for (std::size_t i = 0; i < byMod.size() && i < 12; ++i) line += std::format(" {} {:.1f}%", byMod[i].first, 100.0 * byMod[i].second / total);
                REX::INFO("threadtrace: render thread samples {}, by module:{}", total, line);
                // [Debug] iSampleBlocks: the busiest this many, a line for each 100 after the first's
                const std::size_t shown = static_cast<std::size_t>(GetSettings().sampleBlocks);
                for (std::size_t from = 0; from < top.size() && from < shown; from += 100) {
                    line.clear();
                    for (std::size_t i = from; i < top.size() && i < shown && i < from + 100; ++i) line += std::format(" {} {:.2f}%", top[i].second, 100.0 * top[i].first / total);
                    if (from == 0) REX::INFO("threadtrace: render thread's busiest 64-byte blocks:{}", line);
                    else REX::INFO("threadtrace: render thread's busiest 64-byte blocks, more:{}", line);
                }
                std::vector<std::pair<std::uint32_t, std::string>> up;
                for (const auto& [a, n] : callers) {
                    const auto [m, off] = where(a);
                    if (m >= 0) up.emplace_back(n, std::format("{}+{:x}", mods[m].name, off));
                }
                std::sort(up.begin(), up.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
                line.clear();
                for (std::size_t i = 0; i < up.size() && i < 30; ++i) line += std::format(" {} {:.2f}%", up[i].second, 100.0 * up[i].first / total);
                REX::INFO("threadtrace: in NGVR, the word at the stack's top (a leaf's return address):{}", line);
                if (pathTotal) {
                    std::unordered_map<std::string, std::uint32_t> pathMods;
                    std::vector<std::pair<std::uint32_t, std::string>> pathTop;
                    for (const auto& [a, n] : pathBlocks) {
                        const auto [m, off] = where(a);
                        const std::string name = m >= 0 ? mods[m].name : std::string("?");
                        pathMods[name] += n;
                        pathTop.emplace_back(n, std::format("{}+{:x}", name, off));
                    }
                    std::vector<std::pair<std::string, std::uint32_t>> pm(pathMods.begin(), pathMods.end());
                    std::sort(pm.begin(), pm.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
                    std::sort(pathTop.begin(), pathTop.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
                    line.clear();
                    for (std::size_t i = 0; i < pm.size() && i < 12; ++i) line += std::format(" {} {:.1f}%", pm[i].first, 100.0 * pm[i].second / pathTotal);
                    REX::INFO("threadtrace: path samples {} ({:.1f}% of the render thread's: the pose wait's end to the right eye's last copy), by module:{}", pathTotal,
                        100.0 * pathTotal / total, line);
                    for (std::size_t from = 0; from < pathTop.size() && from < shown; from += 100) {
                        line.clear();
                        for (std::size_t i = from; i < pathTop.size() && i < shown && i < from + 100; ++i) line += std::format(" {} {:.2f}%", pathTop[i].second, 100.0 * pathTop[i].first / pathTotal);
                        if (from == 0) REX::INFO("threadtrace: path's busiest 64-byte blocks:{}", line);
                        else REX::INFO("threadtrace: path's busiest 64-byte blocks, more:{}", line);
                    }
                    pathBlocks.clear();
                    if (ucrtPath) {
                        std::vector<std::pair<std::uint32_t, std::string>> uc;
                        std::uint32_t found = 0;
                        for (const auto& [ab, n] : ucrtCallers) {
                            const auto [m, off] = where(ab.first);
                            const auto [m2, off2] = where(ab.second);
                            if (m >= 0) uc.emplace_back(n, std::format("{}+{:x} < {}+{:x}", mods[m].name, off, m2 >= 0 ? mods[m2].name : std::string("?"), off2));
                            found += n;
                        }
                        std::sort(uc.begin(), uc.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
                        line.clear();
                        for (std::size_t i = 0; i < uc.size() && i < 40; ++i) line += std::format(" {} {:.2f}%", uc[i].second, 100.0 * uc[i].first / pathTotal);
                        REX::INFO("threadtrace: path samples in ucrtbase {} ({:.1f}% of the path), {} with a caller found; the first return address up the stack "
                                  "outside it and the one above that, as a share of the path:{}", ucrtPath, 100.0 * ucrtPath / pathTotal, found, line);
                        ucrtCallers.clear();
                        ucrtPath = 0;
                    }
                    pathTotal = 0;
                }
                if (otherTotal) {
                    std::unordered_map<std::string, std::uint32_t> otherMods;
                    std::vector<std::pair<std::uint32_t, std::string>> otherTop;
                    for (const auto& [a, n] : otherBlocks) {
                        const auto [m, off] = where(a);
                        const std::string name = m >= 0 ? mods[m].name : std::string("?");
                        otherMods[name] += n;
                        otherTop.emplace_back(n, std::format("{}+{:x}", name, off));
                    }
                    std::vector<std::pair<std::string, std::uint32_t>> om(otherMods.begin(), otherMods.end());
                    std::sort(om.begin(), om.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
                    std::sort(otherTop.begin(), otherTop.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
                    line.clear();
                    for (std::size_t i = 0; i < om.size() && i < 12; ++i) line += std::format(" {} {:.1f}%", om[i].first, 100.0 * om[i].second / otherTotal);
                    std::string ids;
                    for (const auto* o : picked) ids += std::format(" {}", o->id);
                    REX::INFO("threadtrace: other threads samples {} (the {} busiest each second; now{}), by module:{}", otherTotal, otherCount, ids, line);
                    for (std::size_t from = 0; from < otherTop.size() && from < shown; from += 100) {
                        line.clear();
                        for (std::size_t i = from; i < otherTop.size() && i < shown && i < from + 100; ++i) line += std::format(" {} {:.2f}%", otherTop[i].second, 100.0 * otherTop[i].first / otherTotal);
                        if (from == 0) REX::INFO("threadtrace: other threads' busiest 64-byte blocks:{}", line);
                        else REX::INFO("threadtrace: other threads' busiest 64-byte blocks, more:{}", line);
                    }
                    otherBlocks.clear();
                    otherTotal = 0;
                }
                callers.clear();
                blocks.clear();
                total = 0;
            }
        }
    }

    void Install(ID3D11DeviceContext* a_context)
    {
        const auto& s = GetSettings();
        g_waitsOn = s.traceWaits;
        g_callsOn = s.traceD3dCalls;
        g_sameOn = s.traceD3dCalls && s.traceSameDiscards;
        if (g_sameOn) {
            for (std::string_view rest = s.findConstantFloats; !rest.empty();) {
                const auto comma = rest.find(',');
                const std::string item(rest.substr(0, comma));
                rest = comma == std::string_view::npos ? std::string_view{} : rest.substr(comma + 1);
                FloatRange r{};
                if (std::sscanf(item.c_str(), "%f:%f", &r.lo, &r.hi) == 2) g_findRanges.push_back(r);
            }
            if (!g_findRanges.empty()) REX::INFO("threadtrace: looking for {} float ranges in constant buffers ([Debug] sFindConstantFloats)", g_findRanges.size());
        }
        if (g_waitsOn) {
            LARGE_INTEGER f;
            QueryPerformanceFrequency(&f);
            g_ticksPerSecond = f.QuadPart;
            HookImport("WaitForSingleObject", g_waitOne, static_cast<WaitOneFn>(&HookedWaitOne));
            HookImport("WaitForSingleObjectEx", g_waitOneEx, static_cast<WaitOneExFn>(&HookedWaitOneEx));
            HookImport("WaitForMultipleObjects", g_waitMany, static_cast<WaitManyFn>(&HookedWaitMany));
            HookImport("Sleep", g_sleep, static_cast<SleepFn>(&HookedSleep));
            HookImport("SleepEx", g_sleepEx, static_cast<SleepExFn>(&HookedSleepEx));
        }
        if (g_callsOn && a_context) InstallCallCounters(a_context);
        if (s.traceDepth && a_context) InstallDepthTrace(a_context);
    }

    const char* CurrentStage() { return g_stage; }
    void SetEye(int a_eye) { g_traceEye = a_eye; }

    void SetPath(bool a_on) { g_path.store(a_on ? 1 : 0, std::memory_order_relaxed); }

    const char* EnterStage(const char* a_name)
    {
        const char* previous = g_stage;
        g_stage = a_name;
        return previous;
    }

    void FrameDone()
    {
        static bool sampling = false;
        if (!sampling && GetSettings().sampleRenderThread > 0) {
            sampling = true;
            std::thread(Sampler, GetCurrentThreadId(), GetSettings().sampleRenderThread).detach();
        }
        if (!g_waitsOn && !g_callsOn && !g_depthOn) return;
        if (g_thread == 0) g_thread = GetCurrentThreadId();
        if (++g_frames < kLogEvery) return;
        g_frames = 0;
        if (g_waitsOn) LogWaits();
        if (g_callsOn && g_counts) LogCalls();
        if (g_depthOn) LogDepth();
    }
}
