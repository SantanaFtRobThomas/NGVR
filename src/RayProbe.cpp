#include "RayProbe.h"
#include "RayProbeLogic.h"
#include "RayScene.h"
#include "Config.h"
#include "SavedDraw.h"
#include "ShaderCompile.h"
#include "SubmitQueue.h"

#include <d3d11_4.h>
#include <d3d12.h>
#include <dxgi1_2.h>
#include <d3dcompiler.h>
#undef ERROR
#include <algorithm>
#include <chrono>
#include <cstring>
#include <format>
#include <string>
#include <vector>

#if defined(NGVR_HAVE_DXIL)
#    include "RayProbeCS.h"
#endif

namespace ngvr::rayprobe
{
    namespace
    {
        using d3d::Drop;

        const char* kCopyHlsl = R"(
cbuffer Size : register(b0) { uint4 size; };   // z: the first person left out; w: the depth inverted
Texture2D<float> src : register(t0);
Texture2D<float> first : register(t1);   // the depth right after the first person's group: 1 (0 inverted) where it didn't draw
RWTexture2D<float> dst : register(u0);
[numthreads(8, 8, 1)]
void CSCopy(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= size.xy)) return;
    float d = src.Load(int3(id.xy, 0));
    if (size.z != 0) {
        // the first person reads as sky, as [Stereo] iAoFirstPerson makes it for the game's AO
        const float f = first.Load(int3(id.xy, 0));
        if (f > 0 && f < 1 && (size.w != 0 ? f >= d : f <= d)) d = size.w != 0 ? 0 : 1;
    }
    dst[id.xy] = d;
}
)";
        const char* kShowHlsl = R"(
Texture2D<float> result : register(t0);
float4 VSMain(uint id : SV_VertexID) : SV_Position
{
    float2 uv = float2((id << 1) & 2, id & 2);
    return float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
}
float4 PSShow(float4 pos : SV_Position) : SV_Target { float r = result.Load(int3(pos.xy, 0)); return float4(r, r, r, 1); }
)";
        // the AO's rays smoothed over neighbours at a like depth, then blended with the eye's last frame where it reprojects
        const char* kResolveHlsl = R"(
cbuffer Resolve : register(b0)
{
    float4 r0, r1, r2, r3;
    float4 p0, p1, p2, p3;
    float4 move;
    float4 size;
    float4 params;
    float4 was;   // last frame's size, as size has this one's
    float4 more;  // x how unlike in distance a lending neighbour may be, 0 for none; y 1 to write geo
};
Texture2D<float> depth : register(t0);
Texture2D<float> raw : register(t1);
Texture2D<float2> past : register(t2);
RWTexture2D<TARGET> target : register(u0);
RWTexture2D<float2> history : register(u1);
RWTexture2D<float4> geo : register(u2);   // for [RayTracing] iAoFilterPasses, when more.y is 1

int2 Clamp(int2 a_px) { return clamp(a_px, int2(0, 0), int2(size.xy) - 1); }
bool Sky(int2 a_px) { const float d = depth.Load(int3(Clamp(a_px), 0)); return params.z > 0 ? d <= 0 : d >= 1; }
float3 Rel(int2 a_px)
{
    const int2 px = Clamp(a_px);
    const float2 uv = (px + 0.5) / size.xy;
    const float4 p = (uv.x * 2 - 1) * r0 + (1 - uv.y * 2) * r1 + depth.Load(int3(px, 0)) * r2 + r3;
    return p.xyz / p.w;
}

[numthreads(8, 8, 1)]
void CSResolve(uint3 a_id : SV_DispatchThreadID)
{
    const int2 h = int2(a_id.xy);
    if (any(h >= int2(size.zw))) return;
    if (Sky(h * 2)) {
        target[h] = (TARGET)1;
        history[h] = float2(1, -1);
        if (more.y > 0) geo[h] = float4(0, 0, 0, -2);
        return;
    }
    const float3 p = Rel(h * 2);
    const float seen = length(p), slack = 2 + 0.02 * seen;
    float ao = 1;
    bool fresh = false;
    if (params.w == 0) {
        // this frame's rays, smoothed among neighbours at a like distance
        float sum = 0, weight = 0;
        [unroll] for (int y = -1; y <= 1; ++y)
            [unroll] for (int x = -1; x <= 1; ++x) {
                const int2 q = clamp(h + int2(x, y), int2(0, 0), int2(size.zw) - 1);
                if (Sky(q * 2)) continue;
                const float w = exp(-abs(length(Rel(q * 2)) - seen) / slack) * (x == 0 && y == 0 ? 2 : 1);
                sum += raw.Load(int3(q, 0)) * w;
                weight += w;
            }
        ao = sum / max(weight, 1e-4);
        fresh = true;
    }
    bool kept = false;
    float kept0 = 1;
    if (move.w > 0) {
        const float3 v = p + move.xyz;
        const float4 c = v.x * p0 + v.y * p1 + v.z * p2 + p3;
        const float2 uv = c.xy / max(c.w, 1e-4) * float2(0.5, -0.5) + 0.5;
        const float2 spot = uv * was.xy * 0.5 - 0.25;   // half the drawn size, which is 1168.5 rows for 2337, not the grid's 1168
        const int2 at = int2(floor(spot + 0.5)), low = int2(floor(spot));
        if (c.w > 0 && all(at >= 0) && all(at < int2(was.zw))) {
            const float far = length(v), farSlack = 2 + 0.02 * far;
            // between its four texels: the nearest alone stuck to the screen while the head moved slowly, so the shade swam
            const float2 part = spot - low;
            float held = 0, holds = 0;
            [unroll] for (int k = 0; k < 4; ++k) {
                const int2 step = int2(k & 1, k >> 1);
                const float2 old = past.Load(int3(clamp(low + step, int2(0, 0), int2(was.zw) - 1), 0));
                if (old.x < 0 || old.y <= 0 || abs(old.y - far) >= 2 + 0.03 * far) continue;
                const float2 share = lerp(1 - part, part, float2(step));
                held += old.x * share.x * share.y;
                holds += share.x * share.y;
            }
            kept = holds > 0.05;
            kept0 = held / max(holds, 1e-4);
            if (!kept && more.x > 0) {
                // a blade in the wind has no past here, and its one ray is all dark or all light
                float lent = 0, lends = 0;
                [unroll] for (int y = -2; y <= 2; ++y)
                    [unroll] for (int x = -2; x <= 2; ++x) {
                        const float2 old = past.Load(int3(clamp(at + int2(x, y) * 2, int2(0, 0), int2(was.zw) - 1), 0));
                        if (old.x < 0 || old.y <= 0) continue;
                        const float w = exp(-abs(old.y - far) / more.x);
                        lent += old.x * w;
                        lends += w;
                    }
                kept = lends > 0.5;
                if (kept) kept0 = lent / lends;
            }
            if (params.w > 0) {
                // bAoLate: last frame's rays where this point was, among neighbours that were at a like distance
                float sum = 0, weight = 0;
                [unroll] for (int y = -1; y <= 1; ++y)
                    [unroll] for (int x = -1; x <= 1; ++x) {
                        const int2 q = clamp(at + int2(x, y), int2(0, 0), int2(was.zw) - 1);
                        const float d = past.Load(int3(q, 0)).y;
                        if (d <= 0) continue;
                        const float2 off = 2 - abs(at + int2(x, y) - spot);
                        const float w = exp(-abs(d - far) / farSlack) * off.x * off.y;
                        sum += raw.Load(int3(q, 0)) * w;
                        weight += w;
                    }
                if (weight > 0.05) {
                    ao = sum / weight;
                    fresh = true;
                }
            }
        }
    }
    if (kept) ao = fresh ? lerp(ao, kept0, params.y) : kept0;
    if (!fresh && !kept) {
        // newly in view with no rays yet: open, not kept, but its distance lets next frame's late rays land here
        history[h] = float2(-1, seen);
        target[h] = (TARGET)1;
        if (more.y > 0) geo[h] = float4(p / 64, -1);
        return;
    }
    history[h] = float2(ao, seen);
    target[h] = (TARGET)lerp(1, ao, params.x);
    if (more.y > 0) geo[h] = float4(p / 64, ao);
}
)";

        // [RayTracing] iAoFilterPasses: the resolved AO smoothed over its own surface's plane, each pass twice as wide
        const char* kFilterHlsl = R"(
cbuffer Filter : register(b0)
{
    float4 size;     // the traced half
    float4 params;   // x strength, y step in half pixels, w 1 on the last pass
};
Texture2D<float4> src : register(t0);   // xyz the point less the eye over 64, w its shade: -1 no rays yet, -2 sky
RWTexture2D<float4> dst : register(u0);
RWTexture2D<TARGET> target : register(u1);

float3 At(int2 a_q) { return src.Load(int3(clamp(a_q, int2(0, 0), int2(size.zw) - 1), 0)).xyz; }
static const float kTap[5] = { 0.0625, 0.25, 0.375, 0.25, 0.0625 };

[numthreads(8, 8, 1)]
void CSFilter(uint3 a_id : SV_DispatchThreadID)
{
    const int2 h = int2(a_id.xy);
    if (any(h >= int2(size.zw))) return;
    float4 c = src.Load(int3(h, 0));
    if (c.w > -1.5) {
        // the plane from the nearer neighbour each way, so an edge doesn't bend it
        const float3 l = c.xyz - At(h - int2(1, 0)), r = At(h + int2(1, 0)) - c.xyz;
        const float3 u = c.xyz - At(h - int2(0, 1)), d = At(h + int2(0, 1)) - c.xyz;
        const float3 n = normalize(cross(dot(l, l) < dot(r, r) ? l : r, dot(u, u) < dot(d, d) ? u : d));
        const float slack = (1 + 0.64 * length(c.xyz)) / 64;
        const int step = int(params.y);
        float sum = 0, weight = 0;
        [unroll] for (int y = -2; y <= 2; ++y)
            [unroll] for (int x = -2; x <= 2; ++x) {
                const int2 q = h + int2(x, y) * step;
                if (any(q < 0) || any(q >= int2(size.zw))) continue;
                const float4 o = src.Load(int3(q, 0));
                if (o.w < 0) continue;
                const float w = kTap[x + 2] * kTap[y + 2] * exp(-abs(dot(o.xyz - c.xyz, n)) / slack);
                sum += o.w * w;
                weight += w;
            }
        // a point with no rays yet takes its plane's shade
        if (weight > 1e-4) c.w = sum / weight;
    }
    dst[h] = c;
    if (params.w > 0) target[h] = (TARGET)(c.w < 0 ? 1 : lerp(1, c.w, params.x));
}
)";

        constexpr int  kRing = 8;     // submissions in flight before the oldest's allocator is waited for
        constexpr UINT kStamps = 4;   // a list's start, after its top-level build, after each eye's rays
        constexpr int  kWindow = 600;
        constexpr int  kCountEvery = 60;
        constexpr UINT kCountBytes = 32 + 32 + 64 * 8;   // both eyes' counts, then sAskHits' start, normal and rays

        struct Span
        {
            ID3D11Query* disjoint = nullptr;
            ID3D11Query* start = nullptr;
            ID3D11Query* end = nullptr;
            bool         pending = false;
        };

        struct EyeRes
        {
            UINT                       w = 0, h = 0;
            ID3D11Texture2D*           depth11 = nullptr;
            ID3D11UnorderedAccessView* depthUav = nullptr;
            ID3D11Texture2D*           result11 = nullptr;
            ID3D11ShaderResourceView*  resultSrv = nullptr;
            ID3D12Resource*            depth12 = nullptr;
            ID3D12Resource*            result12 = nullptr;
            bool                       described = false;
            ID3D11Texture2D*           game = nullptr;   // the game's depth the view below reads
            ID3D11ShaderResourceView*  gameSrv = nullptr;
            ID3D11Texture2D*           gameCopy = nullptr;
            ID3D11Texture2D*           colour = nullptr;
            ID3D11RenderTargetView*    colourRtv = nullptr;
            bool                       traced = false;
            bool                       said = false;
            ID3D11ShaderResourceView*  depthSrv = nullptr;   // the resolve's read of the shared depth
            // [RayTracing] bAmbientOcclusion: the rays' half-size result, and each eye's last two smoothed frames
            UINT                       aoW = 0, aoH = 0;
            ID3D11Texture2D*           aoRaw11[2]{};   // two, so with bAoLate the rays write one while the composites read the other
            ID3D11ShaderResourceView*  aoRawSrv[2]{};
            ID3D12Resource*            aoRaw12[2]{};
            int                        rawRead = 0;       // the raw the resolve reads
            bool                       rawReady = false;  // bAoLate: last frame's rays covered this eye
            ID3D11Texture2D*           hist[2]{};
            ID3D11ShaderResourceView*  histSrv[2]{};
            ID3D11UnorderedAccessView* histUav[2]{};
            int                        histAt = 0;
            bool                       histValid = false;
            bool                       aoDescribed[2]{};
            bool                       aoPending = false;   // traced this eye, the resolve still to run
            ID3D11UnorderedAccessView* targetUav = nullptr; // the game's, not held
            UINT                       drawnW = 0, drawnH = 0, pastHalfW = 0, pastHalfH = 0;
            float                      viewW = 0, viewH = 0, pastViewW = 0, pastViewH = 0;   // the viewport, not always whole
            float                      clipToRel[16]{};
            float                      viewProj[16]{};
            float                      pastViewProj[16]{};
            double                     eye[3]{}, pastEye[3]{};
            bool                       inverted = false;
            UINT64                     waitFor = 0;   // the D3D12 signal D3D11 still has to wait for
            Span*                      span = nullptr;
        };

        struct Slot
        {
            ID3D12CommandAllocator* alloc = nullptr;
            UINT64                  done = 0;   // g_cpuFence's value once its work is through
            int                     eye = -1;   // 2 when it holds both eyes' rays
            bool                    stamped = false, counted = false;
        };

        int  g_frameLevel = 0;
        bool g_failed = false;
        bool g_tried12 = false;
        bool g_rays = false;

        ID3D11Device*         g_dev11 = nullptr;
        ID3D11Device5*        g_dev11b = nullptr;
        ID3D11DeviceContext4* g_ctx11b = nullptr;
        ID3D12Device5*        g_dev = nullptr;
        ID3D12CommandQueue*   g_queue = nullptr;
        ID3D12GraphicsCommandList4* g_list = nullptr;
        ID3D12Fence*          g_fence12 = nullptr;   // shared: D3D11 and D3D12 take turns raising it
        ID3D11Fence*          g_fence11 = nullptr;
        UINT64                g_shared = 0;
        ID3D12Fence*          g_cpuFence = nullptr;  // the queue's own, so a CPU wait never lowers the shared one
        UINT64                g_cpuValue = 0;
        HANDLE                g_event = nullptr;
        Slot                  g_slots[kRing];
        int                   g_next = 0;

        ID3D11ComputeShader*     g_copyCs = nullptr;
        ID3D11Buffer*            g_copyCb = nullptr;
        ID3D11VertexShader*      g_showVs = nullptr;
        ID3D11PixelShader*       g_showPs = nullptr;
        ID3D11BlendState*        g_multiply = nullptr;
        ID3D11RasterizerState*   g_raster = nullptr;
        ID3D11DepthStencilState* g_depthOff = nullptr;
        ID3D11ComputeShader*     g_resolveCs[2]{};   // the game's AO target as one channel, or as four
        ID3D11Buffer*            g_resolveCb = nullptr;
        ID3D11ComputeShader*     g_filterCs[2]{};   // as g_resolveCs
        ID3D11Buffer*            g_filterCb = nullptr;
        ID3D11Texture2D*           g_filter[2]{};   // the passes' ping-pong, shared by the eyes
        ID3D11ShaderResourceView*  g_filterSrv[2]{};
        ID3D11UnorderedAccessView* g_filterUav[2]{};
        UINT                       g_filterW = 0, g_filterH = 0;
        bool                     g_shaders11 = false;
        bool                     g_aoOff = false;     // bAmbientOcclusion found it can't run, so the game's AO setting applies
        std::uint32_t            g_aoFrame = 0;
        EyeRes                   g_eyes[2];
        Span                     g_spans[2][kRing];
        int                      g_spanNext[2]{};

        ID3D12RootSignature*  g_root = nullptr;
        ID3D12PipelineState*  g_pso = nullptr;
        ID3D12DescriptorHeap* g_heap = nullptr;
        UINT                  g_heapStep = 0;
        ID3D12Resource*       g_vb = nullptr;
        ID3D12Resource*       g_ib = nullptr;
        ID3D12Resource*       g_blas = nullptr;
        ID3D12Resource*       g_tlas = nullptr;
        ID3D12Resource*       g_scratch = nullptr;
        ID3D12Resource*       g_instances = nullptr;
        ID3D12Resource*       g_counts = nullptr;
        ID3D12Resource*       g_zero = nullptr;
        ID3D12Resource*       g_countsBack = nullptr;
        ID3D12Resource*       g_askBack = nullptr;
        ID3D12Resource*       g_stampsBack = nullptr;
        ID3D12QueryHeap*      g_stampHeap = nullptr;
        UINT64                g_hz = 1;
        UINT                  g_boxes = 0;
        bool                  g_blasBuilt = false;
        bool                  g_tlasBuilt = false;
        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS g_tlasIn{};
        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS g_blasIn{};
        D3D12_RAYTRACING_GEOMETRY_DESC g_geometry{};
        float                 g_anchor[3]{};
        bool                  g_anchored = false;

        // [RayTracing] bAoLate: the left eye's rays wait for the right eye's AO pass, and both are shown the next frame
        Constants g_late0{};
        rayscene::View g_lateView0{};
        UINT      g_lateW0 = 0, g_lateH0 = 0;
        float     g_lateAnchor[3]{};
        bool      g_lateHave0 = false;   // the left eye's rays are waiting
        bool      g_leftRan = false;     // this frame's left AO pass came, so its reads were set
        bool      g_saidFirst = false;   // the first person's place in the AO logged once
        UINT64    g_lateWait = 0;        // the signal D3D12 gives after the last rays
        int       g_lateParity = 0;      // the raws those rays wrote
        bool      g_lateTraced[2]{};

        // the window's samples, in ms
        std::vector<double> g_cpu[2], g_span11[2], g_rayMs[2], g_tlasMs, g_reprojX[2], g_reprojY[2], g_moved[2];
        int    g_presents = 0, g_calls = 0, g_slotWaits = 0, g_counted = 0;
        UINT   g_counts3[2][3]{};
        bool   g_saidNoAo = false;

        void Fail(const std::string& a_why)
        {
            if (!g_failed) REX::WARN("ray probe: off: {} ([RayTracing] iProbe)", a_why);
            g_failed = true;
        }

        bool Ok(HRESULT a_hr, const char* a_what)
        {
            if (SUCCEEDED(a_hr)) return true;
            Fail(std::format("{} failed {:#x}", a_what, static_cast<unsigned>(a_hr)));
            return false;
        }

        std::string Narrow(const wchar_t* a_w)
        {
            char out[512]{};
            WideCharToMultiByte(CP_UTF8, 0, a_w, -1, out, sizeof out - 1, nullptr, nullptr);
            return out;
        }

        double Median(std::vector<double>& a_v)
        {
            if (a_v.empty()) return 0.0;
            std::sort(a_v.begin(), a_v.end());
            return a_v[a_v.size() / 2];
        }

        // a cost that hides a timeout or a poll reads as a tight or a wide spread
        std::string Spread(std::vector<double>& a_v)
        {
            if (a_v.empty()) return "-";
            const double m = Median(a_v);
            return std::format("{:.3f} ({:.3f} to {:.3f})", m, a_v.front(), a_v.back());
        }

        ID3D12Resource* Buffer(UINT64 a_size, D3D12_HEAP_TYPE a_heap, D3D12_RESOURCE_FLAGS a_flags, D3D12_RESOURCE_STATES a_state, const char* a_what)
        {
            D3D12_HEAP_PROPERTIES hp{};
            hp.Type = a_heap;
            D3D12_RESOURCE_DESC d{};
            d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
            d.Width = std::max<UINT64>(a_size, 256);
            d.Height = 1;
            d.DepthOrArraySize = 1;
            d.MipLevels = 1;
            d.SampleDesc.Count = 1;
            d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
            d.Flags = a_flags;
            ID3D12Resource* r = nullptr;
            return Ok(g_dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, a_state, nullptr, IID_PPV_ARGS(&r)), a_what) ? r : nullptr;
        }

        ID3D12Resource* Upload(const void* a_data, UINT64 a_size, const char* a_what)
        {
            auto* r = Buffer(a_size, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_GENERIC_READ, a_what);
            void* p = nullptr;
            if (r && Ok(r->Map(0, nullptr, &p), a_what)) {
                if (a_data) std::memcpy(p, a_data, static_cast<std::size_t>(a_size));
                else std::memset(p, 0, static_cast<std::size_t>(a_size));
                r->Unmap(0, nullptr);
            }
            return r;
        }

        void Barrier(ID3D12Resource* a_res, D3D12_RESOURCE_STATES a_from, D3D12_RESOURCE_STATES a_to)
        {
            D3D12_RESOURCE_BARRIER b{};
            b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b.Transition.pResource = a_res;
            b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            b.Transition.StateBefore = a_from;
            b.Transition.StateAfter = a_to;
            g_list->ResourceBarrier(1, &b);
        }

        void UavBarrier()
        {
            D3D12_RESOURCE_BARRIER b{};
            b.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
            g_list->ResourceBarrier(1, &b);
        }

        bool WaitCpu(UINT64 a_value)
        {
            if (g_cpuFence->GetCompletedValue() >= a_value) return true;
            ++g_slotWaits;
            g_cpuFence->SetEventOnCompletion(a_value, g_event);
            if (WaitForSingleObject(g_event, 2000) == WAIT_OBJECT_0) return true;
            Fail("the D3D12 queue stopped: two seconds without finishing");
            return false;
        }

        bool Shaders11(ID3D11Device* a_dev)
        {
            if (g_shaders11) return true;
            auto* lib = LoadLibraryW(L"d3dcompiler_47.dll");
            auto compile = lib ? reinterpret_cast<shader::D3DCompileFn>(GetProcAddress(lib, "D3DCompile")) : nullptr;
            if (!compile) { Fail("d3dcompiler_47.dll or its D3DCompile not found"); return false; }
            auto* cs = shader::Compile(compile, kCopyHlsl, "ngvr_rayprobe_copy", "CSCopy", "cs_5_0", "ray probe");
            auto* vs = shader::Compile(compile, kShowHlsl, "ngvr_rayprobe_show", "VSMain", "vs_5_0", "ray probe");
            auto* ps = shader::Compile(compile, kShowHlsl, "ngvr_rayprobe_show", "PSShow", "ps_5_0", "ray probe");
            bool ok = cs && vs && ps &&
                      SUCCEEDED(a_dev->CreateComputeShader(cs->GetBufferPointer(), cs->GetBufferSize(), nullptr, &g_copyCs)) &&
                      SUCCEEDED(a_dev->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &g_showVs)) &&
                      SUCCEEDED(a_dev->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &g_showPs));
            for (auto* b : { cs, vs, ps }) if (b) b->Release();
            for (int i = 0; i < 2 && ok; ++i) {
                const std::string source = std::string(i == 0 ? "#define TARGET float\n" : "#define TARGET float4\n") + kResolveHlsl;
                auto* const r = shader::Compile(compile, source.c_str(), "ngvr_rayprobe_resolve", "CSResolve", "cs_5_0", "ray probe");
                ok = r && SUCCEEDED(a_dev->CreateComputeShader(r->GetBufferPointer(), r->GetBufferSize(), nullptr, &g_resolveCs[i]));
                if (r) r->Release();
                const std::string filter = std::string(i == 0 ? "#define TARGET float\n" : "#define TARGET float4\n") + kFilterHlsl;
                auto* const f = ok ? shader::Compile(compile, filter.c_str(), "ngvr_rayprobe_filter", "CSFilter", "cs_5_0", "ray probe") : nullptr;
                ok = f && SUCCEEDED(a_dev->CreateComputeShader(f->GetBufferPointer(), f->GetBufferSize(), nullptr, &g_filterCs[i]));
                if (f) f->Release();
            }
            D3D11_BUFFER_DESC bd{};
            bd.ByteWidth = 16; bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            ok = ok && SUCCEEDED(a_dev->CreateBuffer(&bd, nullptr, &g_copyCb));
            bd.ByteWidth = 256;
            ok = ok && SUCCEEDED(a_dev->CreateBuffer(&bd, nullptr, &g_resolveCb));
            bd.ByteWidth = 32;
            ok = ok && SUCCEEDED(a_dev->CreateBuffer(&bd, nullptr, &g_filterCb));
            D3D11_BLEND_DESC bl{};
            auto& rt = bl.RenderTarget[0];
            rt.BlendEnable = TRUE;
            rt.SrcBlend = D3D11_BLEND_ZERO; rt.DestBlend = D3D11_BLEND_SRC_COLOR; rt.BlendOp = D3D11_BLEND_OP_ADD;
            rt.SrcBlendAlpha = D3D11_BLEND_ZERO; rt.DestBlendAlpha = D3D11_BLEND_ONE; rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
            rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN | D3D11_COLOR_WRITE_ENABLE_BLUE;
            ok = ok && SUCCEEDED(a_dev->CreateBlendState(&bl, &g_multiply));
            D3D11_RASTERIZER_DESC rd{};
            rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
            ok = ok && SUCCEEDED(a_dev->CreateRasterizerState(&rd, &g_raster));
            D3D11_DEPTH_STENCIL_DESC dd{};
            dd.DepthEnable = FALSE; dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO; dd.DepthFunc = D3D11_COMPARISON_ALWAYS;
            ok = ok && SUCCEEDED(a_dev->CreateDepthStencilState(&dd, &g_depthOff));
            for (auto& eye : g_spans)
                for (auto& s : eye) {
                    D3D11_QUERY_DESC qd{ D3D11_QUERY_TIMESTAMP_DISJOINT, 0 };
                    ok = ok && SUCCEEDED(a_dev->CreateQuery(&qd, &s.disjoint));
                    qd.Query = D3D11_QUERY_TIMESTAMP;
                    ok = ok && SUCCEEDED(a_dev->CreateQuery(&qd, &s.start)) && SUCCEEDED(a_dev->CreateQuery(&qd, &s.end));
                }
            if (!ok) { Fail("its D3D11 shaders, states or queries couldn't be made"); return false; }
            g_shaders11 = true;
            return true;
        }

        bool Rays()
        {
#if defined(NGVR_HAVE_DXIL)
            if (!Ok(g_dev->CreateRootSignature(0, kRayProbeCS, sizeof kRayProbeCS, IID_PPV_ARGS(&g_root)), "the rays' root signature")) return false;
            D3D12_COMPUTE_PIPELINE_STATE_DESC pd{};
            pd.pRootSignature = g_root;
            pd.CS = { kRayProbeCS, sizeof kRayProbeCS };
            if (!Ok(g_dev->CreateComputePipelineState(&pd, IID_PPV_ARGS(&g_pso)), "the rays' pipeline")) return false;
#else
            Fail("this build has no ray shader: DXC wasn't found when it was built");
            return false;
#endif
            // each eye's probe pair, then an AO pair for each raw
            D3D12_DESCRIPTOR_HEAP_DESC hd{ D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 12, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0 };
            if (!Ok(g_dev->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&g_heap)), "the descriptor heap")) return false;
            g_heapStep = g_dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

            const auto& v = CubeVertices();
            const auto& ix = CubeIndices();
            g_vb = Upload(v.data(), sizeof v, "the cube's vertices");
            g_ib = Upload(ix.data(), sizeof ix, "the cube's indices");
            if (!g_vb || !g_ib) return false;
            g_geometry.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
            g_geometry.Flags = D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
            g_geometry.Triangles.IndexFormat = DXGI_FORMAT_R16_UINT;
            g_geometry.Triangles.IndexCount = static_cast<UINT>(ix.size());
            g_geometry.Triangles.IndexBuffer = g_ib->GetGPUVirtualAddress();
            g_geometry.Triangles.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT;
            g_geometry.Triangles.VertexCount = static_cast<UINT>(v.size() / 3);
            g_geometry.Triangles.VertexBuffer = { g_vb->GetGPUVirtualAddress(), 12 };
            g_blasIn.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
            g_blasIn.Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
            g_blasIn.NumDescs = 1;
            g_blasIn.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
            g_blasIn.pGeometryDescs = &g_geometry;
            D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO bpre{};
            g_dev->GetRaytracingAccelerationStructurePrebuildInfo(&g_blasIn, &bpre);
            g_blas = Buffer(bpre.ResultDataMaxSizeInBytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE, "the bottom level");
            if (!g_blas) return false;

            const auto boxes = ProbeBoxes();
            g_boxes = static_cast<UINT>(boxes.size());
            std::vector<D3D12_RAYTRACING_INSTANCE_DESC> inst(boxes.size());
            for (std::size_t i = 0; i < boxes.size(); ++i) {
                const auto rows = InstanceRows(boxes[i]);
                std::memcpy(inst[i].Transform, rows.data(), sizeof inst[i].Transform);
                inst[i].InstanceID = static_cast<UINT>(i);
                inst[i].InstanceMask = 0xff;
                inst[i].AccelerationStructure = g_blas->GetGPUVirtualAddress();
            }
            g_instances = Upload(inst.data(), inst.size() * sizeof inst[0], "the instances");
            if (!g_instances) return false;
            g_tlasIn.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
            g_tlasIn.Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
            g_tlasIn.NumDescs = g_boxes;
            g_tlasIn.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
            g_tlasIn.InstanceDescs = g_instances->GetGPUVirtualAddress();
            D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO tpre{};
            g_dev->GetRaytracingAccelerationStructurePrebuildInfo(&g_tlasIn, &tpre);
            g_tlas = Buffer(tpre.ResultDataMaxSizeInBytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE, "the top level");
            g_scratch = Buffer(std::max(bpre.ScratchDataSizeInBytes, tpre.ScratchDataSizeInBytes), D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,
                D3D12_RESOURCE_STATE_UNORDERED_ACCESS, "the build's scratch");
            g_counts = Buffer(kCountBytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, "the counts");
            g_zero = Upload(nullptr, 256, "the counts' zeros");
            g_countsBack = Buffer(32ull * kRing, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, "the counts' read-back");
            g_stampsBack = Buffer(8ull * kStamps * kRing, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, "the timestamps' read-back");
            D3D12_QUERY_HEAP_DESC qd{ D3D12_QUERY_HEAP_TYPE_TIMESTAMP, kStamps * kRing, 0 };
            if (!g_tlas || !g_scratch || !g_counts || !g_zero || !g_countsBack || !g_stampsBack || !Ok(g_dev->CreateQueryHeap(&qd, IID_PPV_ARGS(&g_stampHeap)), "the timestamp heap")) return false;
            g_queue->GetTimestampFrequency(&g_hz);
            REX::INFO("ray probe: rays ready: {} boxes, the bottom level {} bytes, the top level {}, scratch {}", g_boxes, bpre.ResultDataMaxSizeInBytes, tpre.ResultDataMaxSizeInBytes,
                std::max(bpre.ScratchDataSizeInBytes, tpre.ScratchDataSizeInBytes));
            return true;
        }

        bool Init12(ID3D11Device* a_dev)
        {
            if (g_tried12) return g_dev && !g_failed;
            g_tried12 = true;
            g_dev11 = a_dev;
            if (!Ok(a_dev->QueryInterface(IID_PPV_ARGS(&g_dev11b)), "asking the D3D11 device for ID3D11Device5")) return false;
            ID3D11DeviceContext* imm = nullptr;
            a_dev->GetImmediateContext(&imm);
            const HRESULT ctxHr = imm ? imm->QueryInterface(IID_PPV_ARGS(&g_ctx11b)) : E_NOINTERFACE;
            if (imm) imm->Release();
            if (!Ok(ctxHr, "asking the D3D11 context for ID3D11DeviceContext4")) return false;
            HMODULE dll = LoadLibraryW(L"d3d12.dll");
            const auto create = dll ? reinterpret_cast<PFN_D3D12_CREATE_DEVICE>(GetProcAddress(dll, "D3D12CreateDevice")) : nullptr;
            if (!create) { Fail("d3d12.dll or its D3D12CreateDevice not found"); return false; }
            wchar_t path[MAX_PATH]{};
            GetModuleFileNameW(dll, path, MAX_PATH);
            IDXGIDevice* dxgi = nullptr;
            IDXGIAdapter* adapter = nullptr;
            if (!Ok(a_dev->QueryInterface(IID_PPV_ARGS(&dxgi)), "asking the D3D11 device for its DXGI device")) return false;
            const HRESULT adHr = dxgi->GetAdapter(&adapter);
            dxgi->Release();
            if (!Ok(adHr, "the D3D11 device's adapter")) return false;
            DXGI_ADAPTER_DESC ad{};
            adapter->GetDesc(&ad);
            const HRESULT devHr = create(adapter, D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&g_dev));
            adapter->Release();
            if (!Ok(devHr, std::format("D3D12CreateDevice on {} ({})", Narrow(ad.Description), Narrow(path)).c_str())) return false;
            D3D12_FEATURE_DATA_D3D12_OPTIONS5 o5{};
            g_dev->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5, &o5, sizeof o5);
            D3D12_FEATURE_DATA_SHADER_MODEL sm{ D3D_SHADER_MODEL_6_6 };
            g_dev->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &sm, sizeof sm);
            const int tier = static_cast<int>(o5.RaytracingTier);
            REX::INFO("ray probe: D3D12 device on {} from {}: ray tracing tier {}.{}, shader model {}.{}", Narrow(ad.Description), Narrow(path), tier / 10, tier % 10,
                static_cast<int>(sm.HighestShaderModel) >> 4, static_cast<int>(sm.HighestShaderModel) & 0xf);

            D3D12_COMMAND_QUEUE_DESC qd{};
            qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
            if (!Ok(g_dev->CreateCommandQueue(&qd, IID_PPV_ARGS(&g_queue)), "the D3D12 queue")) return false;
            for (auto& s : g_slots)
                if (!Ok(g_dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&s.alloc)), "a command allocator")) return false;
            if (!Ok(g_dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_slots[0].alloc, nullptr, IID_PPV_ARGS(&g_list)), "the command list")) return false;
            g_list->Close();
            if (!Ok(g_dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&g_cpuFence)), "the CPU fence")) return false;
            g_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
            // made in D3D12 and opened in D3D11, as Community Shaders does it
            if (!Ok(g_dev->CreateFence(0, D3D12_FENCE_FLAG_SHARED, IID_PPV_ARGS(&g_fence12)), "the shared fence")) return false;
            HANDLE handle = nullptr;
            if (!Ok(g_dev->CreateSharedHandle(g_fence12, nullptr, GENERIC_ALL, nullptr, &handle), "the shared fence's handle")) return false;
            const HRESULT openHr = g_dev11b->OpenSharedFence(handle, IID_PPV_ARGS(&g_fence11));
            CloseHandle(handle);
            if (!Ok(openHr, "opening the shared fence in D3D11")) return false;
            REX::INFO("ray probe: the D3D12 queue and a fence shared with D3D11 are ready");
            g_rays = o5.RaytracingTier >= D3D12_RAYTRACING_TIER_1_1 && sm.HighestShaderModel >= D3D_SHADER_MODEL_6_5;
            if (!g_rays) REX::WARN("ray probe: no inline ray tracing here (tier 1.1 and shader model 6.5 needed), so levels 4 and 5 do level 3");
            return true;
        }

        DXGI_FORMAT ReadFormat(DXGI_FORMAT a_f)
        {
            switch (a_f) {
            case DXGI_FORMAT_R24G8_TYPELESS:
            case DXGI_FORMAT_D24_UNORM_S8_UINT: return DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
            case DXGI_FORMAT_R32_TYPELESS:
            case DXGI_FORMAT_D32_FLOAT:
            case DXGI_FORMAT_R32_FLOAT: return DXGI_FORMAT_R32_FLOAT;
            case DXGI_FORMAT_R32G8X24_TYPELESS:
            case DXGI_FORMAT_D32_FLOAT_S8X24_UINT: return DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
            default: return DXGI_FORMAT_UNKNOWN;
            }
        }

        DXGI_FORMAT Typeless(DXGI_FORMAT a_f)
        {
            switch (a_f) {
            case DXGI_FORMAT_D24_UNORM_S8_UINT: return DXGI_FORMAT_R24G8_TYPELESS;
            case DXGI_FORMAT_D32_FLOAT: return DXGI_FORMAT_R32_TYPELESS;
            case DXGI_FORMAT_D32_FLOAT_S8X24_UINT: return DXGI_FORMAT_R32G8X24_TYPELESS;
            default: return a_f;
            }
        }

        void DropAo(EyeRes& a_e)
        {
            for (int i = 0; i < 2; ++i) {
                Drop(a_e.aoRawSrv[i]); Drop(a_e.aoRaw11[i]); Drop(a_e.aoRaw12[i]);
                Drop(a_e.histSrv[i]); Drop(a_e.histUav[i]); Drop(a_e.hist[i]);
                a_e.aoDescribed[i] = false;
            }
            a_e.aoW = a_e.aoH = 0;
            a_e.histValid = a_e.aoPending = a_e.rawReady = false;
        }

        void DropEye(EyeRes& a_e)
        {
            Drop(a_e.depthUav); Drop(a_e.depthSrv); Drop(a_e.depth11); Drop(a_e.resultSrv); Drop(a_e.result11);
            Drop(a_e.depth12); Drop(a_e.result12);
            a_e.w = a_e.h = 0;
            a_e.described = a_e.traced = false;
            a_e.aoDescribed[0] = a_e.aoDescribed[1] = false;   // its depth view was the old depth's
        }

        ID3D12Resource* Open(ID3D11Texture2D* a_tex, const char* a_what)
        {
            IDXGIResource1* r = nullptr;
            if (!Ok(a_tex->QueryInterface(IID_PPV_ARGS(&r)), a_what)) return nullptr;
            HANDLE h = nullptr;
            const HRESULT hr = r->CreateSharedHandle(nullptr, DXGI_SHARED_RESOURCE_READ | DXGI_SHARED_RESOURCE_WRITE, nullptr, &h);
            r->Release();
            if (!Ok(hr, a_what)) return nullptr;
            ID3D12Resource* out = nullptr;
            const HRESULT openHr = g_dev->OpenSharedHandle(h, IID_PPV_ARGS(&out));
            CloseHandle(h);
            return Ok(openHr, a_what) ? out : nullptr;
        }

        // at the game depth's full size; a new size first waits for D3D12 to let go of the old
        bool EnsureEye(int a_eye, UINT a_w, UINT a_h)
        {
            auto& e = g_eyes[a_eye];
            if (e.depth11 && e.w == a_w && e.h == a_h) return true;
            if (e.depth11) {
                g_queue->Signal(g_cpuFence, ++g_cpuValue);
                if (!WaitCpu(g_cpuValue)) return false;
                DropEye(e);
            }
            D3D11_TEXTURE2D_DESC td{};
            td.Width = a_w; td.Height = a_h; td.MipLevels = td.ArraySize = 1;
            td.Format = DXGI_FORMAT_R32_FLOAT; td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT;
            td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
            td.MiscFlags = D3D11_RESOURCE_MISC_SHARED | D3D11_RESOURCE_MISC_SHARED_NTHANDLE;
            if (!Ok(g_dev11->CreateTexture2D(&td, nullptr, &e.depth11), "the shared depth texture") ||
                !Ok(g_dev11->CreateUnorderedAccessView(e.depth11, nullptr, &e.depthUav), "the shared depth's view") ||
                !Ok(g_dev11->CreateShaderResourceView(e.depth11, nullptr, &e.depthSrv), "the shared depth's read view") ||
                !Ok(g_dev11->CreateTexture2D(&td, nullptr, &e.result11), "the shared result texture") ||
                !Ok(g_dev11->CreateShaderResourceView(e.result11, nullptr, &e.resultSrv), "the shared result's view"))
                return false;
            e.depth12 = Open(e.depth11, "opening the shared depth in D3D12");
            e.result12 = e.depth12 ? Open(e.result11, "opening the shared result in D3D12") : nullptr;
            if (!e.result12) return false;
            e.w = a_w;
            e.h = a_h;
            REX::INFO("ray probe: eye {}: depth and result shared with D3D12 at {}x{}", a_eye, a_w, a_h);
            return true;
        }

        // at the game's AO target's size, half the eye's
        bool EnsureAo(int a_eye, UINT a_w, UINT a_h)
        {
            auto& e = g_eyes[a_eye];
            if (e.aoRaw11[0] && e.aoW == a_w && e.aoH == a_h) return true;
            if (e.aoRaw11[0]) {
                g_queue->Signal(g_cpuFence, ++g_cpuValue);
                if (!WaitCpu(g_cpuValue)) return false;
                DropAo(e);
                g_lateTraced[a_eye] = false;   // last frame's rays wrote the textures just dropped
            }
            D3D11_TEXTURE2D_DESC td{};
            td.Width = a_w; td.Height = a_h; td.MipLevels = td.ArraySize = 1;
            td.Format = DXGI_FORMAT_R32_FLOAT; td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT;
            td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
            td.MiscFlags = D3D11_RESOURCE_MISC_SHARED | D3D11_RESOURCE_MISC_SHARED_NTHANDLE;
            for (int i = 0; i < 2; ++i)
                if (!Ok(g_dev11->CreateTexture2D(&td, nullptr, &e.aoRaw11[i]), "the AO's shared texture") ||
                    !Ok(g_dev11->CreateShaderResourceView(e.aoRaw11[i], nullptr, &e.aoRawSrv[i]), "the AO's shared texture's view"))
                    return false;
            td.Format = DXGI_FORMAT_R32G32_FLOAT;
            td.MiscFlags = 0;
            for (int i = 0; i < 2; ++i)
                if (!Ok(g_dev11->CreateTexture2D(&td, nullptr, &e.hist[i]), "the AO's history") || !Ok(g_dev11->CreateShaderResourceView(e.hist[i], nullptr, &e.histSrv[i]), "the AO history's view") ||
                    !Ok(g_dev11->CreateUnorderedAccessView(e.hist[i], nullptr, &e.histUav[i]), "the AO history's write view"))
                    return false;
            for (int i = 0; i < 2; ++i)
                if (!(e.aoRaw12[i] = Open(e.aoRaw11[i], "opening the AO's shared texture in D3D12"))) return false;
            e.aoW = a_w;
            e.aoH = a_h;
            REX::INFO("ray probe: eye {}: ray-traced AO at {}x{} ([RayTracing] bAmbientOcclusion)", a_eye, a_w, a_h);
            return true;
        }

        bool GameView(EyeRes& a_e, ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth)
        {
            D3D11_TEXTURE2D_DESC d{};
            a_depth->GetDesc(&d);
            const bool copy = !(d.BindFlags & D3D11_BIND_SHADER_RESOURCE);
            if (a_e.game != a_depth || !a_e.gameSrv) {
                Drop(a_e.gameSrv); Drop(a_e.gameCopy);
                a_e.game = nullptr;
                const DXGI_FORMAT read = ReadFormat(d.Format);
                if (read == DXGI_FORMAT_UNKNOWN || d.SampleDesc.Count != 1) { Fail(std::format("the game's depth has format {}, {} samples", static_cast<int>(d.Format), d.SampleDesc.Count)); return false; }
                ID3D11Texture2D* source = a_depth;
                if (copy) {
                    D3D11_TEXTURE2D_DESC c = d;
                    c.Format = Typeless(d.Format); c.BindFlags = D3D11_BIND_SHADER_RESOURCE; c.MiscFlags = 0; c.CPUAccessFlags = 0; c.Usage = D3D11_USAGE_DEFAULT;
                    if (!Ok(g_dev11->CreateTexture2D(&c, nullptr, &a_e.gameCopy), "a readable copy of the game's depth")) return false;
                    source = a_e.gameCopy;
                }
                D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
                sd.Format = read; sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sd.Texture2D.MipLevels = 1;
                if (!Ok(g_dev11->CreateShaderResourceView(source, &sd, &a_e.gameSrv), "a view of the game's depth")) return false;
                a_e.game = a_depth;
            }
            if (copy) a_ctx->CopyResource(a_e.gameCopy, a_depth);
            return true;
        }

        // the game's compute bindings are its own cache, so every slot used here goes back as it was
        void CopyDepth(ID3D11DeviceContext* a_ctx, EyeRes& a_e, UINT a_w, UINT a_h, ID3D11ShaderResourceView* a_first, bool a_inverted)
        {
            ID3D11ComputeShader* cs = nullptr;
            ID3D11Buffer* cb = nullptr;
            ID3D11ShaderResourceView* srv[2]{};
            ID3D11UnorderedAccessView* uav = nullptr;
            a_ctx->CSGetShader(&cs, nullptr, nullptr);
            a_ctx->CSGetConstantBuffers(0, 1, &cb);
            a_ctx->CSGetShaderResources(0, 2, srv);
            a_ctx->CSGetUnorderedAccessViews(0, 1, &uav);
            // a depth still bound for drawing would void the read
            ID3D11RenderTargetView* rtv[8]{};
            ID3D11DepthStencilView* dsv = nullptr;
            a_ctx->OMGetRenderTargets(8, rtv, &dsv);
            if (dsv) a_ctx->OMSetRenderTargets(8, rtv, nullptr);
            D3D11_MAPPED_SUBRESOURCE m{};
            if (SUCCEEDED(a_ctx->Map(g_copyCb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
                const UINT size[4]{ a_w, a_h, a_first ? 1u : 0u, a_inverted ? 1u : 0u };
                std::memcpy(m.pData, size, sizeof size);
                a_ctx->Unmap(g_copyCb, 0);
            }
            a_ctx->CSSetShader(g_copyCs, nullptr, 0);
            a_ctx->CSSetConstantBuffers(0, 1, &g_copyCb);
            ID3D11ShaderResourceView* const reads[2]{ a_e.gameSrv, a_first };
            a_ctx->CSSetShaderResources(0, 2, reads);
            a_ctx->CSSetUnorderedAccessViews(0, 1, &a_e.depthUav, nullptr);
            a_ctx->Dispatch((a_w + 7) / 8, (a_h + 7) / 8, 1);
            ID3D11UnorderedAccessView* noUav = nullptr;
            ID3D11ShaderResourceView* const noSrv[2]{};
            a_ctx->CSSetUnorderedAccessViews(0, 1, &noUav, nullptr);
            a_ctx->CSSetShaderResources(0, 2, noSrv);
            if (dsv) a_ctx->OMSetRenderTargets(8, rtv, dsv);
            a_ctx->CSSetShader(cs, nullptr, 0);
            a_ctx->CSSetConstantBuffers(0, 1, &cb);
            a_ctx->CSSetShaderResources(0, 2, srv);
            a_ctx->CSSetUnorderedAccessViews(0, 1, &uav, nullptr);
            Drop(cs); Drop(cb); Drop(uav); Drop(dsv);
            for (auto*& r : srv) Drop(r);
            for (auto*& r : rtv) Drop(r);
        }

        void Harvest(Slot& a_s)
        {
            if (a_s.stamped) {
                UINT64* p = nullptr;
                const UINT at = static_cast<UINT>(&a_s - g_slots) * kStamps;
                D3D12_RANGE range{ at * 8ull, (at + kStamps) * 8ull };
                if (SUCCEEDED(g_stampsBack->Map(0, &range, reinterpret_cast<void**>(&p)))) {
                    const UINT64* t = p + at;
                    const auto ms = [](UINT64 a, UINT64 b) { return b >= a ? 1000.0 * static_cast<double>(b - a) / static_cast<double>(g_hz) : 0.0; };
                    if (a_s.eye != 1 || g_frameLevel >= kScene) g_tlasMs.push_back(ms(t[0], t[1]));   // the scene's builds run in both eyes
                    if (a_s.eye == 2) {
                        g_rayMs[0].push_back(ms(t[1], t[2]));
                        g_rayMs[1].push_back(ms(t[2], t[3]));
                    } else g_rayMs[a_s.eye].push_back(ms(t[1], t[2]));
                    D3D12_RANGE none{ 0, 0 };
                    g_stampsBack->Unmap(0, &none);
                }
            }
            if (a_s.counted) {
                UINT* p = nullptr;
                const UINT at = static_cast<UINT>(&a_s - g_slots) * 32;
                D3D12_RANGE range{ at, at + 32ull };
                if (SUCCEEDED(g_countsBack->Map(0, &range, reinterpret_cast<void**>(&p)))) {
                    const UINT* c = reinterpret_cast<const UINT*>(reinterpret_cast<const char*>(p) + at);
                    for (int eye = 0; eye < 2; ++eye)
                        for (int k = 0; k < 3; ++k) g_counts3[eye][k] = c[eye * 4 + k];
                    ++g_counted;
                    D3D12_RANGE none{ 0, 0 };
                    g_countsBack->Unmap(0, &none);
                }
            }
            a_s.stamped = a_s.counted = false;
        }

        Slot* Acquire()
        {
            Slot& s = g_slots[g_next];
            if (s.done && !WaitCpu(s.done)) return nullptr;
            Harvest(s);
            if (!Ok(s.alloc->Reset(), "resetting a command allocator") || !Ok(g_list->Reset(s.alloc, g_pso), "resetting the command list")) return nullptr;
            g_next = (g_next + 1) % kRing;
            return &s;
        }

        SIZE_T AoTable(int a_eye, int a_parity) { return static_cast<SIZE_T>(4 + (a_eye * 2 + a_parity) * 2); }

        void Describe(int a_eye, int a_parity)
        {
            auto& e = g_eyes[a_eye];
            if (g_frameLevel >= kAo && !e.aoDescribed[a_parity]) {
                const auto at = g_heap->GetCPUDescriptorHandleForHeapStart().ptr + AoTable(a_eye, a_parity) * g_heapStep;
                D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
                sd.Format = DXGI_FORMAT_R32_FLOAT;
                sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
                sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
                sd.Texture2D.MipLevels = 1;
                g_dev->CreateShaderResourceView(e.depth12, &sd, { at });
                D3D12_UNORDERED_ACCESS_VIEW_DESC ud{};
                ud.Format = DXGI_FORMAT_R32_FLOAT;
                ud.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
                g_dev->CreateUnorderedAccessView(e.aoRaw12[a_parity], nullptr, &ud, { at + g_heapStep });
                e.aoDescribed[a_parity] = true;
            }
            if (e.described) return;
            const auto cpu = g_heap->GetCPUDescriptorHandleForHeapStart();
            D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
            sd.Format = DXGI_FORMAT_R32_FLOAT;
            sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            sd.Texture2D.MipLevels = 1;
            g_dev->CreateShaderResourceView(e.depth12, &sd, { cpu.ptr + static_cast<SIZE_T>(a_eye * 2) * g_heapStep });
            D3D12_UNORDERED_ACCESS_VIEW_DESC ud{};
            ud.Format = DXGI_FORMAT_R32_FLOAT;
            ud.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
            g_dev->CreateUnorderedAccessView(e.result12, nullptr, &ud, { cpu.ptr + static_cast<SIZE_T>(a_eye * 2 + 1) * g_heapStep });
            e.described = true;
        }

        struct EyeRays
        {
            int       eye = 0;
            Constants c{};
            UINT      w = 0, h = 0;
            rayscene::View view{};
        };
        rayscene::View ViewOf(const EyeInput& a_in, const Constants& a_c)
        {
            rayscene::View v{ PlanesOf(a_in.viewProj), { a_in.eyePos[0], a_in.eyePos[1], a_in.eyePos[2] } };
            std::copy(std::begin(a_c.clipToRel), std::end(a_c.clipToRel), v.clipToRel);
            return v;
        }

        // the eyes' rays after one top level, built on the first eye's list; false leaves the list unsubmitted
        bool RecordRays(Slot& a_s, const EyeRays* a_eyes, int a_n, int a_parity, bool a_count, const float* a_origin)
        {
            const bool ao = g_frameLevel >= kAo;
            const UINT q = static_cast<UINT>(&a_s - g_slots) * kStamps;
            g_list->EndQuery(g_stampHeap, D3D12_QUERY_TYPE_TIMESTAMP, q);
            D3D12_GPU_VIRTUAL_ADDRESS top = g_tlas->GetGPUVirtualAddress();
            if (g_frameLevel >= kScene) {
                std::array<rayscene::View, 2> views{};
                for (int i = 0; i < a_n; ++i) views[i] = a_eyes[i].view;
                const float radius = GetSettings().rtAoRadius;
                top = rayscene::Record(g_dev, g_list, static_cast<int>(&a_s - g_slots), a_origin, ao ? GetSettings().rtAoDistance + radius : 0.0f,
                    ao ? std::span<const rayscene::View>(views.data(), a_n) : std::span<const rayscene::View>(), radius);
            }
            else if (!g_blasBuilt) {
                D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC b{};
                b.Inputs = g_blasIn;
                b.DestAccelerationStructureData = g_blas->GetGPUVirtualAddress();
                b.ScratchAccelerationStructureData = g_scratch->GetGPUVirtualAddress();
                g_list->BuildRaytracingAccelerationStructure(&b, 0, nullptr);
                UavBarrier();
                g_blasBuilt = true;
            }
            if (g_frameLevel < kScene && (a_eyes[0].eye == 0 || !g_tlasBuilt)) {
                D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC b{};
                b.Inputs = g_tlasIn;
                b.DestAccelerationStructureData = g_tlas->GetGPUVirtualAddress();
                b.ScratchAccelerationStructureData = g_scratch->GetGPUVirtualAddress();
                g_list->BuildRaytracingAccelerationStructure(&b, 0, nullptr);
                UavBarrier();
                g_tlasBuilt = true;
            }
            g_list->EndQuery(g_stampHeap, D3D12_QUERY_TYPE_TIMESTAMP, q + 1);
            if (a_count && a_eyes[0].eye == 0) {
                Barrier(g_counts, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_DEST);
                g_list->CopyBufferRegion(g_counts, 0, g_zero, 0, 32);
                Barrier(g_counts, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            }
            const auto gpu = g_heap->GetGPUDescriptorHandleForHeapStart();
            for (int i = 0; i < a_n; ++i) {
                const int eye = a_eyes[i].eye;
                auto& e = g_eyes[eye];
                ID3D12Resource* const out = ao ? e.aoRaw12[a_parity] : e.result12;
                Constants c = a_eyes[i].c;
                Describe(eye, a_parity);
                D3D12_GPU_VIRTUAL_ADDRESS at = top;
                // the AO target is never left unwritten: with no scene yet the rays are skipped and it reads open
                if (ao && !at) {
                    c.mode[0] = 3;
                    at = g_tlas->GetGPUVirtualAddress();
                }
                Barrier(e.depth12, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                Barrier(out, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                float asked[2];
                if (ao && eye == 0 && rayscene::Asking(asked))
                    c.eyeFromAnchor[3] = 1 + std::floor(asked[0] * c.info[0] * 0.5f) + 4096 * std::floor(asked[1] * c.info[1] * 0.5f);
                g_list->SetComputeRootSignature(g_root);
                g_list->SetDescriptorHeaps(1, &g_heap);
                g_list->SetComputeRoot32BitConstants(0, static_cast<UINT>(sizeof(Constants) / 4), &c, 0);
                g_list->SetComputeRootShaderResourceView(1, at);
                g_list->SetComputeRootUnorderedAccessView(2, g_counts->GetGPUVirtualAddress() + static_cast<UINT64>(eye) * 16);
                g_list->SetComputeRootDescriptorTable(3, { gpu.ptr + static_cast<UINT64>(ao ? AoTable(eye, a_parity) : static_cast<SIZE_T>(eye * 2)) * g_heapStep });
                if (at) g_list->Dispatch((a_eyes[i].w + 7) / 8, (a_eyes[i].h + 7) / 8, 1);   // the scene's first frames may hold nothing yet
                Barrier(e.depth12, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COMMON);
                Barrier(out, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
                g_list->EndQuery(g_stampHeap, D3D12_QUERY_TYPE_TIMESTAMP, q + 2 + i);
            }
            if (a_n == 1) g_list->EndQuery(g_stampHeap, D3D12_QUERY_TYPE_TIMESTAMP, q + 3);   // every stamp resolved below must be written
            g_list->ResolveQueryData(g_stampHeap, D3D12_QUERY_TYPE_TIMESTAMP, q, kStamps, g_stampsBack, q * 8ull);
            a_s.stamped = true;
            a_s.eye = a_n == 2 ? 2 : a_eyes[0].eye;
            if (a_count && a_eyes[a_n - 1].eye == 1) {
                Barrier(g_counts, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
                g_list->CopyBufferRegion(g_countsBack, static_cast<UINT64>(&a_s - g_slots) * 32, g_counts, 0, 32);
                Barrier(g_counts, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                a_s.counted = true;
            }
            if (float asked[2]; rayscene::Asking(asked)) {
                if (!g_askBack) g_askBack = Buffer(kCountBytes, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, "sAskHits' read-back");
                if (g_askBack) {
                    Barrier(g_counts, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
                    g_list->CopyBufferRegion(g_askBack, 0, g_counts, 0, kCountBytes);
                    Barrier(g_counts, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                }
            }
            return Ok(g_list->Close(), "closing the command list");
        }

        void HarvestSpan(Span& a_s, int a_eye)
        {
            if (!a_s.pending) return;
            D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj{};
            UINT64 t0 = 0, t1 = 0;
            ID3D11DeviceContext* imm = g_ctx11b;
            if (imm->GetData(a_s.disjoint, &dj, sizeof dj, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return;
            if (imm->GetData(a_s.start, &t0, sizeof t0, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return;
            if (imm->GetData(a_s.end, &t1, sizeof t1, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return;
            a_s.pending = false;
            if (!dj.Disjoint && dj.Frequency && t1 >= t0) g_span11[a_eye].push_back(1000.0 * static_cast<double>(t1 - t0) / static_cast<double>(dj.Frequency));
        }

        void EndSpan(ID3D11DeviceContext* a_ctx, int a_eye)
        {
            auto& e = g_eyes[a_eye];
            if (!e.span) return;
            a_ctx->End(e.span->end);
            a_ctx->End(e.span->disjoint);
            e.span->pending = true;
            e.span = nullptr;
            g_spanNext[a_eye] = (g_spanNext[a_eye] + 1) % kRing;
        }

        // a wait reached before D3D12's signal idles the card, and under Proton it then wakes about 10 ms late
        void WaitForRays(ID3D11DeviceContext* a_ctx, int a_eye)
        {
            auto& e = g_eyes[a_eye];
            if (!e.waitFor || g_failed) return;
            submitq::Direct direct("ray probe");
            Ok(g_ctx11b->Wait(g_fence11, e.waitFor), "D3D11's wait");
            e.waitFor = 0;
            EndSpan(a_ctx, a_eye);
        }

        // both eyes' rays at once need both eyes' AO passes
        bool Late() { return GetSettings().rtAoLate && !GetSettings().aoLeftEyeOnly; }

        bool FilterTextures(UINT a_w, UINT a_h)
        {
            if (g_filter[0] && g_filterW >= a_w && g_filterH >= a_h) return true;
            for (int i = 0; i < 2; ++i) { Drop(g_filterSrv[i]); Drop(g_filterUav[i]); Drop(g_filter[i]); }
            g_filterW = g_filterH = 0;
            D3D11_TEXTURE2D_DESC td{};
            td.Width = a_w; td.Height = a_h; td.MipLevels = td.ArraySize = 1;
            td.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DEFAULT;
            td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
            for (int i = 0; i < 2; ++i)
                if (!Ok(g_dev11->CreateTexture2D(&td, nullptr, &g_filter[i]), "the AO filter's texture") ||
                    !Ok(g_dev11->CreateShaderResourceView(g_filter[i], nullptr, &g_filterSrv[i]), "the AO filter's view") ||
                    !Ok(g_dev11->CreateUnorderedAccessView(g_filter[i], nullptr, &g_filterUav[i]), "the AO filter's write view"))
                    return false;
            g_filterW = a_w;
            g_filterH = a_h;
            REX::INFO("ray probe: the AO's filter at {}x{}, {} passes ([RayTracing] iAoFilterPasses)", a_w, a_h, GetSettings().rtAoFilterPasses);
            return true;
        }

        // after the resolve, which wrote the points to g_filter[1]; the history keeps the unfiltered shade
        void Filter(ID3D11DeviceContext* a_ctx, EyeRes& a_e, const ResolveConstants& a_rc, UINT a_halfW, UINT a_halfH, bool a_one)
        {
            const int passes = GetSettings().rtAoFilterPasses;
            if (passes <= 0 || a_rc.more[1] <= 0.0f) return;
            FilterConstants fc{};
            std::memcpy(fc.size, a_rc.size, sizeof fc.size);
            a_ctx->CSSetShader(g_filterCs[a_one ? 0 : 1], nullptr, 0);
            a_ctx->CSSetConstantBuffers(0, 1, &g_filterCb);
            ID3D11UnorderedAccessView* const noUav[2]{};
            ID3D11ShaderResourceView* const noSrv = nullptr;
            for (int i = 0; i < passes; ++i) {
                fc.params[0] = a_rc.params[0];
                fc.params[1] = static_cast<float>(1 << i);
                fc.params[3] = i == passes - 1 ? 1.0f : 0.0f;
                D3D11_MAPPED_SUBRESOURCE m{};
                if (FAILED(a_ctx->Map(g_filterCb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) break;
                std::memcpy(m.pData, &fc, sizeof fc);
                a_ctx->Unmap(g_filterCb, 0);
                a_ctx->CSSetShaderResources(0, 1, &g_filterSrv[(i & 1) ^ 1]);
                ID3D11UnorderedAccessView* const writes[2]{ g_filterUav[i & 1], a_e.targetUav };
                a_ctx->CSSetUnorderedAccessViews(0, 2, writes, nullptr);
                a_ctx->Dispatch((a_halfW + 7) / 8, (a_halfH + 7) / 8, 1);
                a_ctx->CSSetUnorderedAccessViews(0, 2, noUav, nullptr);
                a_ctx->CSSetShaderResources(0, 1, &noSrv);
            }
        }

        // the game's compute bindings are its own cache, so every slot used here goes back as it was
        void Resolve(ID3D11DeviceContext* a_ctx, int a_eye)
        {
            auto& e = g_eyes[a_eye];
            if (!e.aoPending || !e.targetUav) return;
            e.aoPending = false;
            ResolveConstants rc{};
            std::memcpy(rc.clipToRel, e.clipToRel, sizeof rc.clipToRel);
            bool past = e.histValid;
            double moved = 0;
            for (int k = 0; k < 3; ++k) {
                const double m = e.eye[k] - e.pastEye[k];
                rc.move[k] = static_cast<float>(m);
                moved += m * m;
            }
            past = past && moved < 300.0 * 300.0;   // a load or a fast travel
            if (past) {
                // the screen's middle, carried to last frame's picture as the resolve does, in pixels from where it was
                const double move[3]{ e.eye[0] - e.pastEye[0], e.eye[1] - e.pastEye[1], e.eye[2] - e.pastEye[2] };
                double wasX = 0, wasY = 0;
                if (Reproject(e.clipToRel, e.pastViewProj, move, 0, 0, 0.5, wasX, wasY)) {
                    g_reprojX[a_eye].push_back(0.5 * wasX * e.viewW);
                    g_reprojY[a_eye].push_back(-0.5 * wasY * e.viewH);
                }
                g_moved[a_eye].push_back(std::sqrt(moved));
            }
            std::memcpy(rc.relToPast, e.pastViewProj, sizeof rc.relToPast);
            rc.move[3] = past ? 1.0f : 0.0f;
            const UINT halfW = std::min(e.aoW, (e.drawnW + 1) / 2), halfH = std::min(e.aoH, (e.drawnH + 1) / 2);
            rc.size[0] = e.viewW;
            rc.size[1] = e.viewH;
            rc.size[2] = static_cast<float>(halfW);
            rc.size[3] = static_cast<float>(halfH);
            rc.was[0] = e.pastViewW;
            rc.was[1] = e.pastViewH;
            rc.was[2] = static_cast<float>(e.pastHalfW);
            rc.was[3] = static_cast<float>(e.pastHalfH);
            rc.more[0] = GetSettings().rtAoLend && GetSettings().aoOldEye != a_eye ? 0.25f * GetSettings().rtAoRadius : 0.0f;
            const bool filter = GetSettings().rtAoFilterPasses > 0 && g_filterCs[0] && g_filterCb && FilterTextures(e.aoW, e.aoH);
            rc.more[1] = filter ? 1.0f : 0.0f;
            rc.params[0] = GetSettings().aoOpenEye == a_eye ? 0.0f : GetSettings().rtAoStrength;
            rc.params[1] = GetSettings().rtAoHistory;
            rc.params[2] = e.inverted ? 1.0f : 0.0f;
            rc.params[3] = !Late() ? 0.0f : e.rawReady && past ? 1.0f : -1.0f;
            D3D11_MAPPED_SUBRESOURCE m{};
            if (FAILED(a_ctx->Map(g_resolveCb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
            std::memcpy(m.pData, &rc, sizeof rc);
            a_ctx->Unmap(g_resolveCb, 0);

            ID3D11ComputeShader* cs = nullptr;
            ID3D11Buffer* cb = nullptr;
            ID3D11ShaderResourceView* srv[3]{};
            ID3D11UnorderedAccessView* uav[3]{};
            a_ctx->CSGetShader(&cs, nullptr, nullptr);
            a_ctx->CSGetConstantBuffers(0, 1, &cb);
            a_ctx->CSGetShaderResources(0, 3, srv);
            a_ctx->CSGetUnorderedAccessViews(0, 3, uav);
            D3D11_UNORDERED_ACCESS_VIEW_DESC td{};
            e.targetUav->GetDesc(&td);
            const bool one = td.Format == DXGI_FORMAT_R8_UNORM || td.Format == DXGI_FORMAT_R16_FLOAT || td.Format == DXGI_FORMAT_R16_UNORM || td.Format == DXGI_FORMAT_R32_FLOAT;
            a_ctx->CSSetShader(g_resolveCs[one ? 0 : 1], nullptr, 0);
            a_ctx->CSSetConstantBuffers(0, 1, &g_resolveCb);
            ID3D11ShaderResourceView* const reads[3]{ e.depthSrv, e.aoRawSrv[e.rawRead], e.histSrv[e.histAt] };
            a_ctx->CSSetShaderResources(0, 3, reads);
            ID3D11UnorderedAccessView* const writes[3]{ e.targetUav, e.histUav[e.histAt ^ 1], filter ? g_filterUav[1] : nullptr };
            a_ctx->CSSetUnorderedAccessViews(0, 3, writes, nullptr);
            a_ctx->Dispatch((halfW + 7) / 8, (halfH + 7) / 8, 1);
            ID3D11UnorderedAccessView* const noUav[3]{};
            ID3D11ShaderResourceView* const noSrv[3]{};
            a_ctx->CSSetUnorderedAccessViews(0, 3, noUav, nullptr);
            a_ctx->CSSetShaderResources(0, 3, noSrv);
            Filter(a_ctx, e, rc, halfW, halfH, one);
            a_ctx->CSSetShader(cs, nullptr, 0);
            a_ctx->CSSetConstantBuffers(0, 1, &cb);
            a_ctx->CSSetShaderResources(0, 3, srv);
            a_ctx->CSSetUnorderedAccessViews(0, 3, uav, nullptr);
            Drop(cs); Drop(cb);
            for (auto*& r : srv) Drop(r);
            for (auto*& r : uav) Drop(r);
            e.histAt ^= 1;
            e.histValid = true;
            std::memcpy(e.pastViewProj, e.viewProj, sizeof e.pastViewProj);
            std::memcpy(e.pastEye, e.eye, sizeof e.pastEye);
            e.pastViewW = e.viewW;
            e.pastViewH = e.viewH;
            e.pastHalfW = halfW;
            e.pastHalfH = halfH;
        }

        void AoOff(const std::string& a_why)
        {
            if (!g_aoOff) REX::WARN("ray probe: ray-traced AO off: {}, so the game's own AO setting applies ([RayTracing] bAmbientOcclusion)", a_why);
            g_aoOff = true;
        }
    }

    bool AoOn() { return GetSettings().rtAo && !g_aoOff && !g_failed; }

    bool AoTraced(int a_eye) { return a_eye >= 0 && a_eye <= 1 && g_frameLevel >= kAo && g_eyes[a_eye].aoPending; }

    void AtAo(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx, int a_eye, const EyeInput& a_in)
    {
        if (a_eye == 0) ++g_aoFrame;   // both eyes' rays from one frame's seed
        const int level = FrameLevel(GetSettings().rtProbe, AoOn());
        g_frameLevel = level;
        rayscene::Capture(level >= kScene && !g_failed);
        if (level == kOff || g_failed || a_eye < 0 || a_eye > 1 || !a_device || !a_ctx) return;
        g_eyes[a_eye].aoPending = false;
        const auto t0 = std::chrono::steady_clock::now();
        ++g_calls;
        if (!Init12(a_device) || level < kDepthCopy || !a_in.depth || !a_in.viewProj || !a_in.eyePos) return;
        if (!Shaders11(a_device)) return;
        if (level >= kAo && !g_rays) { AoOff("no inline ray tracing here (tier 1.1 and shader model 6.5)"); return; }
        if (level >= kAo && (!a_in.aoTarget || !a_in.aoUav)) { AoOff("the game's AO target wasn't there"); return; }
        if (g_rays && !g_root && !g_failed && level >= kRays && !Rays()) return;

        WaitForRays(a_ctx, a_eye);   // [RayTracing] iProbeWait 2, or 1 when the eye's end never came
        D3D11_TEXTURE2D_DESC dd{};
        a_in.depth->GetDesc(&dd);
        auto& e = g_eyes[a_eye];
        if (!EnsureEye(a_eye, dd.Width, dd.Height) || !GameView(e, a_ctx, a_in.depth)) return;
        const float fullW = static_cast<float>(dd.Width), fullH = static_cast<float>(dd.Height);
        const float viewW = a_in.drawnW >= 1 && a_in.drawnW < fullW ? a_in.drawnW : fullW, viewH = a_in.drawnH >= 1 && a_in.drawnH < fullH ? a_in.drawnH : fullH;
        const UINT w = static_cast<UINT>(std::lround(viewW)), h = static_cast<UINT>(std::lround(viewH));
        UINT halfW = 0, halfH = 0;
        if (level >= kAo) {
            D3D11_TEXTURE2D_DESC td{};
            a_in.aoTarget->GetDesc(&td);
            if (!EnsureAo(a_eye, td.Width, td.Height)) return;
            halfW = std::min(td.Width, (w + 1) / 2);
            halfH = std::min(td.Height, (h + 1) / 2);
            static bool s_said = false;
            if (!s_said) {
                s_said = true;
                D3D11_UNORDERED_ACCESS_VIEW_DESC ud{};
                a_in.aoUav->GetDesc(&ud);
                REX::INFO("ray probe: the game's AO target {}x{}, format {}, written through a view of format {}; traced {}x{} of it", td.Width, td.Height, static_cast<int>(td.Format),
                    static_cast<int>(ud.Format), halfW, halfH);
            }
        }
        if (!e.said) {
            e.said = true;
            REX::INFO("ray probe: eye {}: the game's depth {}x{} (format {}), drawn {}x{}, level {}", a_eye, dd.Width, dd.Height, static_cast<int>(dd.Format), w, h, level);
        }

        Span& span = g_spans[a_eye][g_spanNext[a_eye]];
        HarvestSpan(span, a_eye);
        if (!span.pending) {
            a_ctx->Begin(span.disjoint);
            a_ctx->End(span.start);
            e.span = &span;
        }
        const bool late = level >= kAo && Late();
        if (!late) {
            // with bAoLate turned off, its last rays may still read the depth and the raws return to the first
            if (g_lateWait) {
                submitq::Direct direct("ray probe");
                Ok(g_ctx11b->Wait(g_fence11, g_lateWait), "D3D11's wait for last frame's rays");
                g_lateWait = 0;
            }
            e.rawRead = 0;
        }
        if (late && a_eye == 0) {
            // last frame's rays finished long ago, and the copy below reuses the depth they read
            if (g_lateWait) {
                submitq::Direct direct("ray probe");
                Ok(g_ctx11b->Wait(g_fence11, g_lateWait), "D3D11's wait for last frame's rays");
            }
            for (int k = 0; k < 2; ++k) {
                g_eyes[k].rawReady = g_lateWait && g_lateTraced[k];
                g_eyes[k].rawRead = g_lateParity;
            }
            g_lateWait = 0;
            g_lateHave0 = false;
            g_leftRan = true;
        }
        if (late && a_eye == 1 && !g_leftRan) {
            // no left pass waited this frame, and the copy below reuses the depth last frame's rays read
            if (g_lateWait) {
                submitq::Direct direct("ray probe");
                Ok(g_ctx11b->Wait(g_fence11, g_lateWait), "D3D11's wait for last frame's rays");
                g_lateWait = 0;
            }
            e.rawReady = false;   // its raw would be from before the history's frame
        }
        CopyDepth(a_ctx, e, w, h, level >= kAo ? a_in.firstPerson : nullptr, a_in.depthInverted);
        if (level >= kAo && !g_saidFirst) {
            g_saidFirst = true;
            REX::INFO("ray probe: the first person {} ([RayTracing] bAoSkipsFirstPerson, [Stereo] iAoFirstPerson)",
                a_in.firstPerson ? "left out of the AO's rays and read as open" : "in the AO's rays, as no depth of it alone was kept");
        }

        if (level >= kFenceTrip) {
            submitq::Direct direct("ray probe");   // [Game] iSubmitThread: the fence calls reach DXVK past the context's
            bool rays = g_rays && g_root && level >= kRays;
            Constants c{};
            if (rays) {
                if (!g_anchored) {
                    std::memcpy(g_anchor, a_in.eyePos, sizeof g_anchor);
                    g_anchored = true;
                    REX::INFO("ray probe: {} boxes around ({:.1f} {:.1f} {:.1f}), where the left eye first was", g_boxes, g_anchor[0], g_anchor[1], g_anchor[2]);
                }
                // the scene sits around each eye, so the rays start at 0; bAoLate's sits around the left eye
                const float* const anchor = late && a_eye == 1 && g_lateHave0 ? g_lateAnchor : level >= kScene ? a_in.eyePos : g_anchor;
                rays = Fill(c, a_in.viewProj, a_in.eyePos, anchor, viewW, viewH, a_in.depthInverted, (g_presents % kCountEvery) == 0);
                c.mode[0] = level >= kScene ? 1.0f : 0.0f;
                if (level >= kAo) FillAo(c, halfW, halfH, GetSettings().rtAoRadius, g_aoFrame, GetSettings().rtAoRays, GetSettings().rtAoDistance);
            }
            const auto pending = [&] {
                e.aoPending = true;
                e.targetUav = a_in.aoUav;
                e.drawnW = w;
                e.drawnH = h;
                e.viewW = viewW;
                e.viewH = viewH;
                e.inverted = a_in.depthInverted;
                std::memcpy(e.clipToRel, c.clipToRel, sizeof e.clipToRel);
                std::memcpy(e.viewProj, a_in.viewProj, sizeof e.viewProj);
                for (int k = 0; k < 3; ++k) e.eye[k] = a_in.eyePos[k];
            };
            if (late && a_eye == 0) {
                // the left eye's rays go with the right's, and its composite shows last frame's
                if (rays) {
                    g_late0 = c;
                    g_lateView0 = ViewOf(a_in, c);
                    g_lateW0 = halfW;
                    g_lateH0 = halfH;
                    std::memcpy(g_lateAnchor, a_in.eyePos, sizeof g_lateAnchor);
                    g_lateHave0 = true;
                    pending();
                }
                EndSpan(a_ctx, a_eye);
                g_cpu[a_eye].push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
                return;
            }
            if (rays && level >= kScene) rayscene::Prepare(a_device, a_ctx);
            Slot* slot = rays ? Acquire() : nullptr;
            EyeRays list[2];
            int n = 0;
            if (late && g_lateHave0) list[n++] = { 0, g_late0, g_lateW0, g_lateH0, g_lateView0 };
            list[n++] = { a_eye, c, level >= kAo ? halfW : w, level >= kAo ? halfH : h, ViewOf(a_in, c) };
            const int parity = late ? 1 - g_eyes[0].rawRead : 0;
            if (rays && (!slot || !RecordRays(*slot, list, n, parity, c.info[3] > 0, late && g_lateHave0 ? g_lateAnchor : a_in.eyePos))) return;
            const UINT64 fromD3d11 = ++g_shared;
            if (!Ok(g_ctx11b->Signal(g_fence11, fromD3d11), "D3D11's signal")) return;
            if (!Ok(g_queue->Wait(g_fence12, fromD3d11), "D3D12's wait")) return;
            if (slot) {
                ID3D12CommandList* lists[]{ g_list };
                g_queue->ExecuteCommandLists(1, lists);
            }
            const UINT64 fromD3d12 = ++g_shared;
            if (!Ok(g_queue->Signal(g_fence12, fromD3d12), "D3D12's signal")) return;
            if (slot) {
                g_queue->Signal(g_cpuFence, ++g_cpuValue);
                slot->done = g_cpuValue;
                if (float asked[2]; rayscene::Asking(asked)) {
                    void* p = nullptr;
                    const bool read = g_askBack && WaitCpu(slot->done) && SUCCEEDED(g_askBack->Map(0, nullptr, &p));
                    rayscene::Answered(read ? static_cast<const std::uint8_t*>(p) + 32 : nullptr);
                    if (read) g_askBack->Unmap(0, nullptr);
                }
            }
            if (late) {
                if (slot) {
                    g_lateWait = fromD3d12;
                    g_lateParity = parity;
                    g_lateTraced[0] = n == 2;
                    g_lateTraced[1] = true;
                    g_eyes[0].traced = g_eyes[0].traced || n == 2;
                    e.traced = true;
                    pending();
                }
                g_lateHave0 = g_leftRan = false;
            } else {
                e.waitFor = fromD3d12;
                e.traced = e.traced || slot != nullptr;
                if (slot && level >= kAo) pending();
            }
        }
        if (GetSettings().rtProbeWait == 0 && level < kAo) WaitForRays(a_ctx, a_eye);
        if (!e.waitFor) EndSpan(a_ctx, a_eye);
        g_cpu[a_eye].push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }

    void BeforeComposite(ID3D11DeviceContext* a_ctx, int a_eye)
    {
        if (g_frameLevel == kOff || g_failed || a_eye < 0 || a_eye > 1 || !a_ctx) return;
        if (g_frameLevel >= kAo) {
            if (!g_eyes[a_eye].aoPending) return;
            WaitForRays(a_ctx, a_eye);
            if (!g_failed) Resolve(a_ctx, a_eye);
            return;
        }
        if (GetSettings().rtProbeWait == 3) WaitForRays(a_ctx, a_eye);
    }

    void EyeDone(ID3D11DeviceContext* a_ctx, int a_eye, ID3D11Texture2D* a_colour, std::uint32_t a_drawnW, std::uint32_t a_drawnH)
    {
        if (g_frameLevel == kOff || g_failed || a_eye < 0 || a_eye > 1 || !a_ctx) return;
        if (g_frameLevel >= kAo) {
            if (!g_eyes[a_eye].aoPending) return;
            WaitForRays(a_ctx, a_eye);
            g_eyes[a_eye].aoPending = false;
            AoOff("the game's composite never came between the AO and the eye's end");
            return;
        }
        if (GetSettings().rtProbeWait == 1 || GetSettings().rtProbeWait == 3) WaitForRays(a_ctx, a_eye);   // 3 when the composite's hook missed
        if (g_frameLevel < kShown || !a_colour || !g_eyes[a_eye].traced || g_eyes[a_eye].waitFor) return;
        auto& e = g_eyes[a_eye];
        if (e.colour != a_colour || !e.colourRtv) {
            Drop(e.colourRtv);
            e.colour = nullptr;
            D3D11_TEXTURE2D_DESC d{};
            a_colour->GetDesc(&d);
            D3D11_RENDER_TARGET_VIEW_DESC rd{};
            rd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
            rd.Format = d.Format == DXGI_FORMAT_R16G16B16A16_TYPELESS ? DXGI_FORMAT_R16G16B16A16_FLOAT
                      : d.Format == DXGI_FORMAT_R8G8B8A8_TYPELESS     ? DXGI_FORMAT_R8G8B8A8_UNORM
                      : d.Format == DXGI_FORMAT_R10G10B10A2_TYPELESS  ? DXGI_FORMAT_R10G10B10A2_UNORM
                                                                      : d.Format;
            if (!(d.BindFlags & D3D11_BIND_RENDER_TARGET) || FAILED(g_dev11->CreateRenderTargetView(a_colour, &rd, &e.colourRtv))) {
                static bool s_warned = false;
                if (!s_warned) { s_warned = true; REX::WARN("ray probe: the eye's picture (format {}) takes no drawing, so level 5 shows nothing", static_cast<int>(d.Format)); }
                return;
            }
            e.colour = a_colour;
        }
        d3d::SavedDraw saved(a_ctx);
        D3D11_VIEWPORT vp{};
        vp.Width = static_cast<float>(std::min(a_drawnW ? a_drawnW : e.w, e.w));
        vp.Height = static_cast<float>(std::min(a_drawnH ? a_drawnH : e.h, e.h));
        vp.MaxDepth = 1.0f;
        a_ctx->OMSetRenderTargets(1, &e.colourRtv, nullptr);
        a_ctx->RSSetViewports(1, &vp);
        a_ctx->IASetInputLayout(nullptr);
        a_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        a_ctx->VSSetShader(g_showVs, nullptr, 0);
        a_ctx->GSSetShader(nullptr, nullptr, 0);
        a_ctx->HSSetShader(nullptr, nullptr, 0);
        a_ctx->DSSetShader(nullptr, nullptr, 0);
        a_ctx->PSSetShader(g_showPs, nullptr, 0);
        a_ctx->PSSetShaderResources(0, 1, &e.resultSrv);
        a_ctx->RSSetState(g_raster);
        a_ctx->OMSetDepthStencilState(g_depthOff, 0);
        const float factor[4]{};
        a_ctx->OMSetBlendState(g_multiply, factor, 0xffffffff);
        a_ctx->Draw(3, 0);
    }

    ID3D11Texture2D* Result(int a_eye)
    {
        if (a_eye < 0 || a_eye > 1 || !g_eyes[a_eye].traced || g_eyes[a_eye].waitFor) return nullptr;
        return g_frameLevel >= kAo ? g_eyes[a_eye].aoRaw11[g_eyes[a_eye].rawRead] : g_eyes[a_eye].result11;
    }

    void OnPresent(std::uint64_t a_worldFrames)
    {
        const int level = FrameLevel(GetSettings().rtProbe, AoOn());
        g_lateHave0 = g_leftRan = false;   // a left pass whose right one never came holds nothing for the next frame
        if (level == kOff || g_failed) return;
        ++g_presents;
        // counted in world renders, so loading screens and menus never read as the AO being off
        static std::uint64_t s_windowStart = a_worldFrames;
        if (a_worldFrames - s_windowStart < kWindow) return;
        s_windowStart = a_worldFrames;
        if (g_calls == 0) {
            if (!g_saidNoAo) REX::WARN("ray probe: the game's AO hasn't run in {} world renders, so nothing was traced ([Stereo] bAmbientOcclusion, the game's own AO setting)", kWindow);
            g_saidNoAo = true;
            return;
        }
        std::string line = std::format("ray probe: level {}, {} AO calls", level, g_calls);
        if (level >= kDepthCopy)
            line += std::format("; CPU {:.3f} and {:.3f} ms an eye; D3D11 from the copy to after its wait ({}) {} and {}", Median(g_cpu[0]), Median(g_cpu[1]),
                level >= kAo ? (Late() ? "bAoLate: the left eye's from its wait for last frame's rays, the right's to its hand-over" : "before the composite")
                             : std::format("[RayTracing] iProbeWait {}", GetSettings().rtProbeWait),
                Spread(g_span11[0]), Spread(g_span11[1]));
        if (level >= kAo && g_root) {
            const double hit = g_counts3[0][2] ? 100.0 * g_counts3[0][1] / g_counts3[0][2] : 0.0;
            line += std::format("; D3D12 the scene's builds {}, AO rays {} and {}; left eye, last counted frame: {} surface pixels at half size, {} rays, {:.1f}% of them met something "
                                "within {:.0f} units",
                Spread(g_tlasMs), Spread(g_rayMs[0]), Spread(g_rayMs[1]), g_counts3[0][0], g_counts3[0][2], hit, GetSettings().rtAoRadius);
            line += rayscene::Window();
            line += std::format("; the screen's middle carried to last frame, in pixels across and down, left eye {} and {}, right {} and {}; the eye's move {} and {} units",
                Spread(g_reprojX[0]), Spread(g_reprojY[0]), Spread(g_reprojX[1]), Spread(g_reprojY[1]), Spread(g_moved[0]), Spread(g_moved[1]));
        } else if (level >= kScene && g_root) {
            const double t = g_counts3[0][0] ? 100.0 / g_counts3[0][0] : 0.0;
            const UINT missed = g_counts3[0][0] - std::min(g_counts3[0][0], g_counts3[0][1] + g_counts3[0][2]);
            line += std::format("; D3D12 the scene's builds {}, rays {} and {}; left eye, last counted frame: the eye's ray met the game's surface in {:.1f}%, something nearer in {:.1f}%, "
                                "nothing there in {:.1f}%, of {} surface pixels",
                Spread(g_tlasMs), Spread(g_rayMs[0]), Spread(g_rayMs[1]), g_counts3[0][1] * t, g_counts3[0][2] * t, missed * t, g_counts3[0][0]);
            line += rayscene::Window();
        } else if (level >= kRays && g_root) {
            const double t = g_counts3[0][0] ? 100.0 / g_counts3[0][0] : 0.0;
            line += std::format("; D3D12 top level {:.3f}, rays {:.3f} and {:.3f}; {} waits for an allocator; left eye, last counted frame: {:.1f}% shaded, {:.1f}% box, of {} surface pixels",
                Median(g_tlasMs), Median(g_rayMs[0]), Median(g_rayMs[1]), g_slotWaits, g_counts3[0][1] * t, g_counts3[0][2] * t, g_counts3[0][0]);
        }
        REX::INFO("{}", line);
        for (auto* v : { &g_cpu[0], &g_cpu[1], &g_span11[0], &g_span11[1], &g_rayMs[0], &g_rayMs[1], &g_tlasMs, &g_reprojX[0], &g_reprojX[1], &g_reprojY[0], &g_reprojY[1], &g_moved[0],
                 &g_moved[1] })
            v->clear();
        g_calls = 0;
        g_slotWaits = 0;
    }
}
