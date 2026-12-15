// does DXVK's D3D11 share textures and fences with vkd3d-proton's D3D12, and what do inline ray queries cost
#include <windows.h>
#include <d3d11_4.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <fstream>
#include <functional>
#include <iterator>
#include <random>
#include <vector>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")

using Microsoft::WRL::ComPtr;

#define CHECK(x) do { const HRESULT hr_ = (x); if (FAILED(hr_)) { std::printf("FAILED 0x%08lx: %s (line %d)\n", static_cast<unsigned long>(hr_), #x, __LINE__); std::fflush(stdout); return 1; } } while (0)

namespace
{
    ComPtr<ID3D12Device5> g_dev;
    ComPtr<ID3D12CommandQueue> g_queue;
    ComPtr<ID3D12CommandAllocator> g_alloc;
    ComPtr<ID3D12GraphicsCommandList4> g_list;
    ComPtr<ID3D12Fence> g_cpuFence;
    UINT64 g_cpuValue = 0;
    HANDLE g_event = nullptr;

    ComPtr<ID3D12Resource> Buffer(UINT64 a_size, D3D12_HEAP_TYPE a_heap, D3D12_RESOURCE_FLAGS a_flags, D3D12_RESOURCE_STATES a_state)
    {
        D3D12_HEAP_PROPERTIES hp{ a_heap };
        D3D12_RESOURCE_DESC d{};
        d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        d.Width = std::max<UINT64>(a_size, 256);
        d.Height = 1;
        d.DepthOrArraySize = 1;
        d.MipLevels = 1;
        d.SampleDesc.Count = 1;
        d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        d.Flags = a_flags;
        ComPtr<ID3D12Resource> r;
        if (FAILED(g_dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, a_state, nullptr, IID_PPV_ARGS(&r)))) return nullptr;
        return r;
    }

    ComPtr<ID3D12Resource> Upload(const void* a_data, UINT64 a_size)
    {
        auto r = Buffer(a_size, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_GENERIC_READ);
        void* p = nullptr;
        if (r && SUCCEEDED(r->Map(0, nullptr, &p))) {
            std::memcpy(p, a_data, static_cast<size_t>(a_size));
            r->Unmap(0, nullptr);
        }
        return r;
    }

    void Submit()
    {
        g_list->Close();
        ID3D12CommandList* lists[]{ g_list.Get() };
        g_queue->ExecuteCommandLists(1, lists);
        g_queue->Signal(g_cpuFence.Get(), ++g_cpuValue);
        g_cpuFence->SetEventOnCompletion(g_cpuValue, g_event);
        WaitForSingleObject(g_event, INFINITE);
        g_alloc->Reset();
        g_list->Reset(g_alloc.Get(), nullptr);
    }

    void UavBarrier()
    {
        D3D12_RESOURCE_BARRIER b{};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
        g_list->ResourceBarrier(1, &b);
    }

    void Transition(ID3D12Resource* a_res, D3D12_RESOURCE_STATES a_from, D3D12_RESOURCE_STATES a_to)
    {
        D3D12_RESOURCE_BARRIER b{};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition.pResource = a_res;
        b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        b.Transition.StateBefore = a_from;
        b.Transition.StateAfter = a_to;
        g_list->ResourceBarrier(1, &b);
    }

    double Median(std::vector<double> a_v)
    {
        std::sort(a_v.begin(), a_v.end());
        return a_v.empty() ? 0.0 : a_v[a_v.size() / 2];
    }

    struct Constants
    {
        UINT w, h, mode, seed;
        float cam[3];
        float aoRange;
        float sun[3];
        UINT grid;
        UINT vertsPerBlas;
        UINT pad[3];
    };
    static_assert(sizeof(Constants) == 64);
}

int main(int a_argc, char** a_argv)
{
    const char* csoPath = a_argc > 1 ? a_argv[1] : "rq.cso";
    const UINT kInstances = a_argc > 2 ? static_cast<UINT>(std::atoi(a_argv[2])) : 8192;
    setvbuf(stdout, nullptr, _IONBF, 0);

    ComPtr<IDXGIFactory1> factory;
    CHECK(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
    ComPtr<IDXGIAdapter1> adapter;
    for (UINT i = 0;; ++i) {
        ComPtr<IDXGIAdapter1> a;
        if (factory->EnumAdapters1(i, &a) == DXGI_ERROR_NOT_FOUND) break;
        DXGI_ADAPTER_DESC1 d{};
        a->GetDesc1(&d);
        std::printf("adapter %u: %ls\n", i, d.Description);
        if (!adapter && std::wcsstr(d.Description, L"NVIDIA")) adapter = a;
    }
    if (!adapter) { std::printf("no NVIDIA adapter\n"); return 1; }

    // the game's side: D3D11, through DXVK under Proton
    ComPtr<ID3D11Device> dev11;
    ComPtr<ID3D11DeviceContext> ctx11;
    const D3D_FEATURE_LEVEL fl11 = D3D_FEATURE_LEVEL_11_1;
    CHECK(D3D11CreateDevice(adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, &fl11, 1, D3D11_SDK_VERSION, &dev11, nullptr, &ctx11));
    ComPtr<ID3D11Device5> dev11b;
    ComPtr<ID3D11DeviceContext4> ctx11b;
    CHECK(dev11.As(&dev11b));
    CHECK(ctx11.As(&ctx11b));

    // the side device: D3D12, through vkd3d-proton under Proton
    CHECK(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_12_1, IID_PPV_ARGS(&g_dev)));
    D3D12_FEATURE_DATA_D3D12_OPTIONS5 o5{};
    g_dev->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5, &o5, sizeof(o5));
    D3D12_FEATURE_DATA_SHADER_MODEL sm{ D3D_SHADER_MODEL_6_6 };
    g_dev->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &sm, sizeof(sm));
    std::printf("d3d12: raytracing tier %d (10 = 1.0, 11 = 1.1), shader model 0x%x\n", static_cast<int>(o5.RaytracingTier), static_cast<unsigned>(sm.HighestShaderModel));

    D3D12_COMMAND_QUEUE_DESC qd{ D3D12_COMMAND_LIST_TYPE_DIRECT };
    CHECK(g_dev->CreateCommandQueue(&qd, IID_PPV_ARGS(&g_queue)));
    CHECK(g_dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&g_alloc)));
    CHECK(g_dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_alloc.Get(), nullptr, IID_PPV_ARGS(&g_list)));
    CHECK(g_dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&g_cpuFence)));
    g_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);

    // interop: a fence made in D3D12 and opened in D3D11, as Community Shaders does it
    bool interopOk = true;
    ComPtr<ID3D12Fence> fence12;
    ComPtr<ID3D11Fence> fence11;
    HANDLE fenceHandle = nullptr;
    CHECK(g_dev->CreateFence(0, D3D12_FENCE_FLAG_SHARED, IID_PPV_ARGS(&fence12)));
    CHECK(g_dev->CreateSharedHandle(fence12.Get(), nullptr, GENERIC_ALL, nullptr, &fenceHandle));
    CHECK(dev11b->OpenSharedFence(fenceHandle, IID_PPV_ARGS(&fence11)));
    std::printf("interop: fence shared D3D12 to D3D11\n");

    // a texture made in D3D11 and opened in D3D12
    D3D11_TEXTURE2D_DESC td{};
    td.Width = td.Height = 256;
    td.MipLevels = td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    td.MiscFlags = D3D11_RESOURCE_MISC_SHARED | D3D11_RESOURCE_MISC_SHARED_NTHANDLE;
    ComPtr<ID3D11Texture2D> tex11;
    CHECK(dev11->CreateTexture2D(&td, nullptr, &tex11));
    ComPtr<ID3D11RenderTargetView> rtv;
    CHECK(dev11->CreateRenderTargetView(tex11.Get(), nullptr, &rtv));
    const float colour[4]{ 0.25f, 0.5f, 0.75f, 1.0f };
    ctx11->ClearRenderTargetView(rtv.Get(), colour);
    ComPtr<IDXGIResource1> dxgiRes;
    CHECK(tex11.As(&dxgiRes));
    HANDLE texHandle = nullptr;
    CHECK(dxgiRes->CreateSharedHandle(nullptr, DXGI_SHARED_RESOURCE_READ | DXGI_SHARED_RESOURCE_WRITE, nullptr, &texHandle));
    ComPtr<ID3D12Resource> tex12;
    CHECK(g_dev->OpenSharedHandle(texHandle, IID_PPV_ARGS(&tex12)));
    std::printf("interop: texture shared D3D11 to D3D12\n");

    // a D3D11 clear crosses to D3D12, which waits on the D3D11 signal first
    CHECK(ctx11b->Signal(fence11.Get(), 1));
    ctx11->Flush();
    CHECK(g_queue->Wait(fence12.Get(), 1));
    const D3D12_RESOURCE_DESC texDesc = tex12->GetDesc();
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};
    UINT64 total = 0;
    g_dev->GetCopyableFootprints(&texDesc, 0, 1, 0, &fp, nullptr, nullptr, &total);
    auto readback = Buffer(total, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST);
    Transition(tex12.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_SOURCE);
    D3D12_TEXTURE_COPY_LOCATION dst{ readback.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
    dst.PlacedFootprint = fp;
    D3D12_TEXTURE_COPY_LOCATION src{ tex12.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
    g_list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    Transition(tex12.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COMMON);
    Submit();
    {
        std::uint8_t* p = nullptr;
        readback->Map(0, nullptr, reinterpret_cast<void**>(&p));
        const auto* mid = p + fp.Footprint.RowPitch * 200 + 4 * 200;
        std::printf("interop: D3D12 read D3D11's clear as %u %u %u %u at 0,0 and %u %u %u %u at 200,200 (64 127 or 128 191 255 expected)\n", p[0], p[1], p[2], p[3], mid[0], mid[1], mid[2], mid[3]);
        interopOk = interopOk && p[0] == 64 && (p[1] == 127 || p[1] == 128) && p[2] == 191 && mid[0] == 64;
        readback->Unmap(0, nullptr);
    }

    // a D3D12 copy crosses back, the D3D11 context waiting on the D3D12 signal
    std::vector<std::uint8_t> fill(static_cast<size_t>(total));
    for (UINT y = 0; y < 256; ++y)
        for (UINT x = 0; x < 256; ++x) {
            auto* q = fill.data() + fp.Footprint.RowPitch * y + 4 * x;
            q[0] = 10; q[1] = 20; q[2] = 30; q[3] = 40;
        }
    auto up = Upload(fill.data(), total);
    Transition(tex12.Get(), D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST);
    D3D12_TEXTURE_COPY_LOCATION from{ up.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
    from.PlacedFootprint = fp;
    D3D12_TEXTURE_COPY_LOCATION to{ tex12.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
    g_list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
    Transition(tex12.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COMMON);
    g_list->Close();
    {
        ID3D12CommandList* lists[]{ g_list.Get() };
        g_queue->ExecuteCommandLists(1, lists);
    }
    CHECK(g_queue->Signal(fence12.Get(), 2));
    CHECK(ctx11b->Wait(fence11.Get(), 2));
    D3D11_TEXTURE2D_DESC sd = td;
    sd.Usage = D3D11_USAGE_STAGING;
    sd.BindFlags = 0;
    sd.MiscFlags = 0;
    sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    CHECK(dev11->CreateTexture2D(&sd, nullptr, &staging));
    ctx11->CopyResource(staging.Get(), tex11.Get());
    D3D11_MAPPED_SUBRESOURCE m{};
    CHECK(ctx11->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &m));
    {
        const auto* p = static_cast<const std::uint8_t*>(m.pData);
        const auto* mid = p + m.RowPitch * 200 + 4 * 200;
        std::printf("interop: D3D11 read D3D12's copy as %u %u %u %u at 0,0 and %u %u %u %u at 200,200 (10 20 30 40 expected)\n", p[0], p[1], p[2], p[3], mid[0], mid[1], mid[2], mid[3]);
        interopOk = interopOk && p[0] == 10 && p[3] == 40 && mid[1] == 20;
    }
    ctx11->Unmap(staging.Get(), 0);
    // the queue's own fence, so later CPU waits don't race the shared one
    g_queue->Signal(g_cpuFence.Get(), ++g_cpuValue);
    g_cpuFence->SetEventOnCompletion(g_cpuValue, g_event);
    WaitForSingleObject(g_event, INFINITE);
    g_alloc->Reset();
    g_list->Reset(g_alloc.Get(), nullptr);
    std::printf("interop: %s\n", interopOk ? "both ways OK" : "MISMATCH");

    // a fence-only run times each leg, then the probe's order, by polling: an event wait adds its own timeout
    if (a_argc > 2 && std::strcmp(a_argv[2], "fence") == 0) {
        LARGE_INTEGER hz{};
        QueryPerformanceFrequency(&hz);
        const auto now = [] { LARGE_INTEGER t{}; QueryPerformanceCounter(&t); return t.QuadPart; };
        const auto ms = [&](LONGLONG a, LONGLONG b) { return 1000.0 * static_cast<double>(b - a) / static_cast<double>(hz.QuadPart); };
        const auto until = [&](ID3D12Fence* f12, ID3D11Fence* f11, UINT64 target) {
            const auto t0 = now();
            while ((f12 ? f12->GetCompletedValue() : f11->GetCompletedValue()) < target)
                if (ms(t0, now()) > 3000) return false;
            return true;
        };
        UINT64 v = 100;
        // a few ms of D3D11 copies before the signal, as the game's frame is when the probe signals
        D3D11_TEXTURE2D_DESC bd{};
        bd.Width = bd.Height = 4096;
        bd.MipLevels = bd.ArraySize = 1;
        bd.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
        bd.SampleDesc.Count = 1;
        bd.Usage = D3D11_USAGE_DEFAULT;
        bd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        ComPtr<ID3D11Texture2D> bigA, bigB;
        CHECK(dev11->CreateTexture2D(&bd, nullptr, &bigA));
        CHECK(dev11->CreateTexture2D(&bd, nullptr, &bigB));
        const auto busy = [&](int n = 24) { for (int i = 0; i < n; ++i) ctx11->CopyResource((i & 1) ? bigA.Get() : bigB.Get(), (i & 1) ? bigB.Get() : bigA.Get()); };
        struct Test { const char* name; std::function<double()> run; };
        const Test tests[]{
            { "d3d12 own fence, signal to seen", [&] { const auto t0 = now(); g_queue->Signal(g_cpuFence.Get(), ++g_cpuValue);
                return until(g_cpuFence.Get(), nullptr, g_cpuValue) ? ms(t0, now()) : -1; } },
            { "d3d11 signal, seen by d3d12", [&] { const auto t0 = now(); ctx11b->Signal(fence11.Get(), ++v);
                return until(fence12.Get(), nullptr, v) ? ms(t0, now()) : -1; } },
            { "d3d12 signal, seen by d3d11", [&] { const auto t0 = now(); g_queue->Signal(fence12.Get(), ++v);
                return until(nullptr, fence11.Get(), v) ? ms(t0, now()) : -1; } },
            { "d3d12 waits, then d3d11 signals", [&] { const UINT64 a = ++v, b = ++v; g_queue->Wait(fence12.Get(), a); g_queue->Signal(fence12.Get(), b);
                const auto t0 = now(); ctx11b->Signal(fence11.Get(), a); return until(fence12.Get(), nullptr, b) ? ms(t0, now()) : -1; } },
            { "d3d12 waits, d3d11 signals 1 ms later", [&] { const UINT64 a = ++v, b = ++v; g_queue->Wait(fence12.Get(), a); g_queue->Signal(fence12.Get(), b);
                Sleep(1); const auto t0 = now(); ctx11b->Signal(fence11.Get(), a); return until(fence12.Get(), nullptr, b) ? ms(t0, now()) : -1; } },
            { "d3d11 waits, d3d12 signals 1 ms later", [&] { const UINT64 a = ++v, b = ++v; ctx11b->Wait(fence11.Get(), a); ctx11b->Signal(fence11.Get(), b);
                Sleep(1); const auto t0 = now(); g_queue->Signal(fence12.Get(), a); return until(fence12.Get(), nullptr, b) ? ms(t0, now()) : -1; } },
            { "d3d12 waits on a reached value", [&] { const UINT64 a = ++v, b = ++v; ctx11b->Signal(fence11.Get(), a); until(fence12.Get(), nullptr, a);
                const auto t0 = now(); g_queue->Wait(fence12.Get(), a); g_queue->Signal(fence12.Get(), b); return until(fence12.Get(), nullptr, b) ? ms(t0, now()) : -1; } },
            { "d3d11 waits, then d3d12 signals", [&] { const UINT64 a = ++v, b = ++v; ctx11b->Wait(fence11.Get(), a); ctx11b->Signal(fence11.Get(), b);
                const auto t0 = now(); g_queue->Signal(fence12.Get(), a); return until(fence12.Get(), nullptr, b) ? ms(t0, now()) : -1; } },
            { "d3d11 waits on a reached value", [&] { const UINT64 a = ++v, b = ++v; g_queue->Signal(fence12.Get(), a); until(nullptr, fence11.Get(), a);
                const auto t0 = now(); ctx11b->Wait(fence11.Get(), a); ctx11b->Signal(fence11.Get(), b); return until(fence12.Get(), nullptr, b) ? ms(t0, now()) : -1; } },
            { "busy d3d11, signal seen by d3d12", [&] { const auto t0 = now(); busy(); ctx11b->Signal(fence11.Get(), ++v);
                return until(fence12.Get(), nullptr, v) ? ms(t0, now()) : -1; } },
            { "busy d3d11, signal, d3d12 waits", [&] { const UINT64 a = ++v, b = ++v; const auto t0 = now(); busy(); ctx11b->Signal(fence11.Get(), a);
                g_queue->Wait(fence12.Get(), a); g_queue->Signal(fence12.Get(), b); return until(fence12.Get(), nullptr, b) ? ms(t0, now()) : -1; } },
            { "busy d3d11, the probe's order", [&] { const UINT64 a = ++v, b = ++v, c = ++v; const auto t0 = now(); busy(); ctx11b->Signal(fence11.Get(), a);
                g_queue->Wait(fence12.Get(), a); g_queue->Signal(fence12.Get(), b); ctx11b->Wait(fence11.Get(), b); ctx11b->Signal(fence11.Get(), c);
                return until(fence12.Get(), nullptr, c) ? ms(t0, now()) : -1; } },
            { "busy d3d11 and 3 ms more, signal seen", [&] { const auto t0 = now(); busy(); busy(4); ctx11b->Signal(fence11.Get(), ++v);
                return until(fence12.Get(), nullptr, v) ? ms(t0, now()) : -1; } },
            { "busy d3d11, hand-off, 3 ms more, d3d11 waits", [&] { const UINT64 a = ++v, b = ++v, c = ++v; const auto t0 = now(); busy(); ctx11b->Signal(fence11.Get(), a);
                g_queue->Wait(fence12.Get(), a); g_queue->Signal(fence12.Get(), b); busy(4); ctx11b->Wait(fence11.Get(), b); ctx11b->Signal(fence11.Get(), c);
                return until(fence12.Get(), nullptr, c) ? ms(t0, now()) : -1; } },
            { "busy d3d11, hand-off, 0.7 ms more, d3d11 waits", [&] { const UINT64 a = ++v, b = ++v, c = ++v; const auto t0 = now(); busy(); ctx11b->Signal(fence11.Get(), a);
                g_queue->Wait(fence12.Get(), a); g_queue->Signal(fence12.Get(), b); busy(1); ctx11b->Wait(fence11.Get(), b); ctx11b->Signal(fence11.Get(), c);
                return until(fence12.Get(), nullptr, c) ? ms(t0, now()) : -1; } },
            { "busy d3d11, d3d12 submits once reached", [&] { const UINT64 a = ++v, b = ++v; const auto t0 = now(); busy(); ctx11b->Signal(fence11.Get(), a);
                until(fence12.Get(), nullptr, a); g_queue->Wait(fence12.Get(), a); g_queue->Signal(fence12.Get(), b); return until(fence12.Get(), nullptr, b) ? ms(t0, now()) : -1; } },
            { "the probe's order, empty", [&] { const UINT64 a = ++v, b = ++v, c = ++v; const auto t0 = now(); ctx11b->Signal(fence11.Get(), a);
                g_queue->Wait(fence12.Get(), a); g_queue->Signal(fence12.Get(), b); ctx11b->Wait(fence11.Get(), b); ctx11b->Signal(fence11.Get(), c);
                return until(fence12.Get(), nullptr, c) ? ms(t0, now()) : -1; } },
        };
        for (const auto& t : tests) {
            std::vector<double> got;
            int lost = 0;
            for (int i = 0; i < 60; ++i) {
                const double m = t.run();
                if (m < 0) { ++lost; v += 10; } else got.push_back(m);
                Sleep(2);
            }
            std::sort(got.begin(), got.end());
            const auto slow = std::count_if(got.begin(), got.end(), [](double m) { return m > 1.0; });
            std::printf("fence: %-40s %.3f ms median, %.3f to %.3f (%zu runs, %lld over 1 ms, %d over 3 s)\n", t.name, Median(got), got.empty() ? 0.0 : got.front(),
                got.empty() ? 0.0 : got.back(), got.size(), static_cast<long long>(slow), lost);
        }
        return 0;
    }

    if (o5.RaytracingTier < D3D12_RAYTRACING_TIER_1_1) { std::printf("no inline ray tracing (tier 1.1)\n"); return 0; }

    // a synthetic scene: kBlas displaced grids, kInstances rotated, scaled copies over about five by five FO4 cells
    constexpr UINT kBlas = 64, kGrid = 128, kVerts = (kGrid + 1) * (kGrid + 1), kTris = 2 * kGrid * kGrid;
    constexpr float kSize = 1000.0f, kField = 24000.0f;
    std::mt19937 rng(1234);
    std::uniform_real_distribution<float> u01(0.0f, 1.0f);
    std::vector<float> verts(static_cast<size_t>(kBlas) * kVerts * 3);
    for (UINT b = 0; b < kBlas; ++b) {
        const float f1 = 0.002f + 0.02f * u01(rng), f2 = 0.002f + 0.02f * u01(rng), amp = 20.0f + 300.0f * u01(rng), ph = 6.28f * u01(rng);
        for (UINT j = 0; j <= kGrid; ++j)
            for (UINT i = 0; i <= kGrid; ++i) {
                const float x = kSize * i / kGrid, y = kSize * j / kGrid;
                float* v = verts.data() + (static_cast<size_t>(b) * kVerts + j * (kGrid + 1) + i) * 3;
                v[0] = x - kSize / 2;
                v[1] = y - kSize / 2;
                v[2] = amp * std::sin(f1 * x + ph) * std::cos(f2 * y) + 8.0f * u01(rng);
            }
    }
    std::vector<std::uint32_t> idx;
    idx.reserve(kTris * 3);
    for (UINT j = 0; j < kGrid; ++j)
        for (UINT i = 0; i < kGrid; ++i) {
            const UINT v00 = j * (kGrid + 1) + i, v10 = v00 + 1, v01 = v00 + kGrid + 1, v11 = v01 + 1;
            idx.insert(idx.end(), { v00, v10, v11, v00, v11, v01 });
        }
    auto vb = Upload(verts.data(), verts.size() * 4);
    auto ib = Upload(idx.data(), idx.size() * 4);

    D3D12_RAYTRACING_GEOMETRY_DESC geo{};
    geo.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
    geo.Flags = D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
    geo.Triangles.IndexFormat = DXGI_FORMAT_R32_UINT;
    geo.Triangles.IndexCount = kTris * 3;
    geo.Triangles.IndexBuffer = ib->GetGPUVirtualAddress();
    geo.Triangles.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT;
    geo.Triangles.VertexCount = kVerts;
    geo.Triangles.VertexBuffer.StrideInBytes = 12;
    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS bin{};
    bin.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
    bin.Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
    bin.NumDescs = 1;
    bin.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
    bin.pGeometryDescs = &geo;
    D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO bpre{};
    g_dev->GetRaytracingAccelerationStructurePrebuildInfo(&bin, &bpre);
    const UINT64 blasStride = (bpre.ResultDataMaxSizeInBytes + 255) & ~255ull;
    auto blasBuf = Buffer(blasStride * kBlas, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE);
    auto scratch = Buffer(std::max<UINT64>(bpre.ScratchDataSizeInBytes, 64ull << 20), D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    if (!blasBuf || !scratch) { std::printf("acceleration structure buffers FAILED\n"); return 1; }

    ComPtr<ID3D12QueryHeap> qh;
    D3D12_QUERY_HEAP_DESC qhd{ D3D12_QUERY_HEAP_TYPE_TIMESTAMP, 512 };
    CHECK(g_dev->CreateQueryHeap(&qhd, IID_PPV_ARGS(&qh)));
    auto tsBuf = Buffer(512 * 8, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST);
    UINT64 hz = 1;
    g_queue->GetTimestampFrequency(&hz);
    auto ticks = [&](UINT a_n) {
        g_list->ResolveQueryData(qh.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0, a_n, tsBuf.Get(), 0);
        Submit();
        std::vector<UINT64> t(a_n);
        UINT64* p = nullptr;
        tsBuf->Map(0, nullptr, reinterpret_cast<void**>(&p));
        std::copy(p, p + a_n, t.begin());
        tsBuf->Unmap(0, nullptr);
        return t;
    };
    auto ms = [&](UINT64 a, UINT64 b) { return 1000.0 * static_cast<double>(b - a) / static_cast<double>(hz); };

    g_list->EndQuery(qh.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0);
    for (UINT b = 0; b < kBlas; ++b) {
        geo.Triangles.VertexBuffer.StartAddress = vb->GetGPUVirtualAddress() + static_cast<UINT64>(b) * kVerts * 12;
        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC bd{};
        bd.Inputs = bin;
        bd.DestAccelerationStructureData = blasBuf->GetGPUVirtualAddress() + blasStride * b;
        bd.ScratchAccelerationStructureData = scratch->GetGPUVirtualAddress();
        g_list->BuildRaytracingAccelerationStructure(&bd, 0, nullptr);
        UavBarrier();
    }
    g_list->EndQuery(qh.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 1);
    {
        const auto t = ticks(2);
        std::printf("blas: %u of %u triangles, %.1f MB each, %.1f MB in all, built in %.2f ms\n", kBlas, kTris, bpre.ResultDataMaxSizeInBytes / 1048576.0,
            blasStride * kBlas / 1048576.0, ms(t[0], t[1]));
    }

    std::vector<D3D12_RAYTRACING_INSTANCE_DESC> inst(kInstances);
    // instance 0 is the ground, the rest stand up as walls or lie as floors and rubble
    for (UINT i = 0; i < kInstances; ++i) {
        const bool ground = i == 0, standing = !ground && (i & 1);
        const float yaw = 6.283f * u01(rng), pitch = ground ? 0.0f : standing ? 1.5708f : 0.3f * (u01(rng) - 0.5f);
        const float s = ground ? 1.0f : 0.1f + 0.5f * u01(rng);
        const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
        const float r[3][3]{ { cy, -sy * cp, sy * sp }, { sy, cy * cp, -cy * sp }, { 0, sp, cp } };
        const float sc[3]{ ground ? kField / kSize : s, ground ? kField / kSize : s, ground ? 0.3f : s };
        auto& d = inst[i];
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 3; ++col) d.Transform[row][col] = r[row][col] * sc[col];
        d.Transform[0][3] = ground ? 0.0f : (u01(rng) - 0.5f) * kField;
        d.Transform[1][3] = ground ? 0.0f : (u01(rng) - 0.5f) * kField;
        d.Transform[2][3] = ground ? -100.0f : standing ? kSize * s * 0.5f - 50.0f : 30.0f * u01(rng);
        const UINT b = i % kBlas;
        d.InstanceID = b;
        d.InstanceMask = 0xff;
        d.AccelerationStructure = blasBuf->GetGPUVirtualAddress() + blasStride * b;
    }
    auto instBuf = Upload(inst.data(), inst.size() * sizeof(inst[0]));
    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS tin{};
    tin.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
    tin.Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
    tin.NumDescs = kInstances;
    tin.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
    tin.InstanceDescs = instBuf->GetGPUVirtualAddress();
    D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO tpre{};
    g_dev->GetRaytracingAccelerationStructurePrebuildInfo(&tin, &tpre);
    if (tpre.ScratchDataSizeInBytes > std::max<UINT64>(bpre.ScratchDataSizeInBytes, 64ull << 20)) { std::printf("tlas scratch too small\n"); return 1; }
    auto tlas = Buffer(tpre.ResultDataMaxSizeInBytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE);
    constexpr UINT kTlasBuilds = 20;
    for (UINT k = 0; k < kTlasBuilds; ++k) {
        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC td2{};
        td2.Inputs = tin;
        td2.DestAccelerationStructureData = tlas->GetGPUVirtualAddress();
        td2.ScratchAccelerationStructureData = scratch->GetGPUVirtualAddress();
        // vkd3d-proton batches builds till a barrier, so the barrier goes inside the timed span
        g_list->EndQuery(qh.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 2 * k);
        g_list->BuildRaytracingAccelerationStructure(&td2, 0, nullptr);
        UavBarrier();
        g_list->EndQuery(qh.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 2 * k + 1);
    }
    {
        const auto t = ticks(2 * kTlasBuilds);
        std::vector<double> v;
        for (UINT k = 0; k < kTlasBuilds; ++k) v.push_back(ms(t[2 * k], t[2 * k + 1]));
        std::printf("tlas: %u instances, %.1f MB, rebuilt in %.3f ms (median of %u)\n", kInstances, tpre.ResultDataMaxSizeInBytes / 1048576.0, Median(v), kTlasBuilds);
    }

    // the compute pipeline
    std::ifstream f(csoPath, std::ios::binary);
    const std::vector<char> cso((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (cso.empty()) { std::printf("no %s\n", csoPath); return 1; }
    D3D12_ROOT_PARAMETER rp[7]{};
    rp[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    rp[0].Descriptor.ShaderRegister = 0;
    rp[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    rp[1].Descriptor.ShaderRegister = 1;
    for (UINT i = 0; i < 4; ++i) {
        rp[2 + i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV;
        rp[2 + i].Descriptor.ShaderRegister = i;
    }
    rp[6].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    rp[6].Constants.Num32BitValues = 16;
    D3D12_ROOT_SIGNATURE_DESC rsd{ 7, rp };
    ComPtr<ID3DBlob> rsBlob, rsErr;
    CHECK(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &rsBlob, &rsErr));
    ComPtr<ID3D12RootSignature> rs;
    CHECK(g_dev->CreateRootSignature(0, rsBlob->GetBufferPointer(), rsBlob->GetBufferSize(), IID_PPV_ARGS(&rs)));
    D3D12_COMPUTE_PIPELINE_STATE_DESC pd{};
    pd.pRootSignature = rs.Get();
    pd.CS = { cso.data(), cso.size() };
    ComPtr<ID3D12PipelineState> pso;
    CHECK(g_dev->CreateComputePipelineState(&pd, IID_PPV_ARGS(&pso)));

    constexpr UINT kMaxW = 2144, kMaxH = 2337;
    const UINT64 px = static_cast<UINT64>(kMaxW) * kMaxH;
    auto gpos = Buffer(px * 16, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
    auto gnrm = Buffer(px * 16, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
    auto outv = Buffer(px * 4, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
    auto counts = Buffer(256, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
    const std::uint32_t zeros[64]{};
    auto zeroBuf = Upload(zeros, sizeof(zeros));
    auto countBack = Buffer(256, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST);

    const float sun[3]{ 0.30f, 0.40f, 0.866f };
    const float sl = std::sqrt(sun[0] * sun[0] + sun[1] * sun[1] + sun[2] * sun[2]);
    auto bind = [&](UINT a_w, UINT a_h, UINT a_mode, UINT a_seed) {
        g_list->SetComputeRootSignature(rs.Get());
        g_list->SetPipelineState(pso.Get());
        g_list->SetComputeRootShaderResourceView(0, tlas->GetGPUVirtualAddress());
        g_list->SetComputeRootShaderResourceView(1, vb->GetGPUVirtualAddress());
        g_list->SetComputeRootUnorderedAccessView(2, gpos->GetGPUVirtualAddress());
        g_list->SetComputeRootUnorderedAccessView(3, gnrm->GetGPUVirtualAddress());
        g_list->SetComputeRootUnorderedAccessView(4, outv->GetGPUVirtualAddress());
        g_list->SetComputeRootUnorderedAccessView(5, counts->GetGPUVirtualAddress());
        Constants c{ a_w, a_h, a_mode, a_seed, { 0.0f, 0.0f, 130.0f }, 140.0f, { sun[0] / sl, sun[1] / sl, sun[2] / sl }, kGrid, kVerts, {} };
        g_list->SetComputeRoot32BitConstants(6, 16, &c, 0);
        g_list->Dispatch((a_w + 7) / 8, (a_h + 7) / 8, 1);
        UavBarrier();
    };

    const UINT sizes[][2]{ { 1430, 1559 }, { kMaxW, kMaxH } };
    const char* names[3]{ "primary hit", "ao ray (2 m)", "sun shadow ray" };
    for (const auto& s : sizes) {
        g_list->CopyBufferRegion(counts.Get(), 0, zeroBuf.Get(), 0, 256);
        Transition(counts.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        for (UINT mode = 0; mode < 3; ++mode) bind(s[0], s[1], mode, 0);
        Transition(counts.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
        g_list->CopyBufferRegion(countBack.Get(), 0, counts.Get(), 0, 256);
        Transition(counts.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COMMON);
        Submit();
        std::uint32_t got[3]{};
        {
            std::uint32_t* p = nullptr;
            countBack->Map(0, nullptr, reinterpret_cast<void**>(&p));
            std::copy(p, p + 3, got);
            countBack->Unmap(0, nullptr);
        }
        const double all = static_cast<double>(s[0]) * s[1];
        std::printf("%ux%u: %.0f%% of pixels hit; of those, %.0f%% ao rays and %.0f%% sun rays blocked\n", s[0], s[1], 100.0 * got[0] / all,
            got[0] ? 100.0 * got[1] / got[0] : 0.0, got[0] ? 100.0 * got[2] / got[0] : 0.0);

        constexpr UINT kRuns = 30;
        for (UINT r = 0; r < kRuns; ++r)
            for (UINT mode = 0; mode < 3; ++mode) {
                g_list->EndQuery(qh.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 2 * (r * 3 + mode));
                bind(s[0], s[1], mode, r + 1);
                g_list->EndQuery(qh.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 2 * (r * 3 + mode) + 1);
            }
        const auto t = ticks(2 * kRuns * 3);
        for (UINT mode = 0; mode < 3; ++mode) {
            std::vector<double> v;
            for (UINT r = 0; r < kRuns; ++r) v.push_back(ms(t[2 * (r * 3 + mode)], t[2 * (r * 3 + mode) + 1]));
            std::sort(v.begin(), v.end());
            std::printf("%ux%u: %-15s %.3f ms median, %.3f to %.3f (%u runs)\n", s[0], s[1], names[mode], Median(v), v.front(), v.back(), kRuns);
        }
    }
    return 0;
}
