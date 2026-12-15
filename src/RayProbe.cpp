#include "RayProbe.h"
#include "RayProbeLogic.h"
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
cbuffer Size : register(b0) { uint4 size; };
Texture2D<float> src : register(t0);
RWTexture2D<float> dst : register(u0);
[numthreads(8, 8, 1)]
void CSCopy(uint3 id : SV_DispatchThreadID) { if (all(id.xy < size.xy)) dst[id.xy] = src.Load(int3(id.xy, 0)); }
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

        constexpr int  kRing = 8;     // submissions in flight before the oldest's allocator is waited for
        constexpr UINT kStamps = 3;   // a list's start, after its top-level build, after its rays
        constexpr int  kWindow = 600;
        constexpr int  kCountEvery = 60;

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
            UINT64                     waitFor = 0;   // the D3D12 signal D3D11 still has to wait for
            Span*                      span = nullptr;
        };

        struct Slot
        {
            ID3D12CommandAllocator* alloc = nullptr;
            UINT64                  done = 0;   // g_cpuFence's value once its work is through
            int                     eye = -1;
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
        bool                     g_shaders11 = false;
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

        // the window's samples, in ms
        std::vector<double> g_cpu[2], g_span11[2], g_rayMs[2], g_tlasMs;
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
            D3D11_BUFFER_DESC bd{};
            bd.ByteWidth = 16; bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            ok = ok && SUCCEEDED(a_dev->CreateBuffer(&bd, nullptr, &g_copyCb));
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
            D3D12_DESCRIPTOR_HEAP_DESC hd{ D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 4, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0 };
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
            g_counts = Buffer(32, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, "the counts");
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

        void DropEye(EyeRes& a_e)
        {
            Drop(a_e.depthUav); Drop(a_e.depth11); Drop(a_e.resultSrv); Drop(a_e.result11);
            Drop(a_e.depth12); Drop(a_e.result12);
            a_e.w = a_e.h = 0;
            a_e.described = a_e.traced = false;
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
        void CopyDepth(ID3D11DeviceContext* a_ctx, EyeRes& a_e, UINT a_w, UINT a_h)
        {
            ID3D11ComputeShader* cs = nullptr;
            ID3D11Buffer* cb = nullptr;
            ID3D11ShaderResourceView* srv = nullptr;
            ID3D11UnorderedAccessView* uav = nullptr;
            a_ctx->CSGetShader(&cs, nullptr, nullptr);
            a_ctx->CSGetConstantBuffers(0, 1, &cb);
            a_ctx->CSGetShaderResources(0, 1, &srv);
            a_ctx->CSGetUnorderedAccessViews(0, 1, &uav);
            // a depth still bound for drawing would void the read
            ID3D11RenderTargetView* rtv[8]{};
            ID3D11DepthStencilView* dsv = nullptr;
            a_ctx->OMGetRenderTargets(8, rtv, &dsv);
            if (dsv) a_ctx->OMSetRenderTargets(8, rtv, nullptr);
            D3D11_MAPPED_SUBRESOURCE m{};
            if (SUCCEEDED(a_ctx->Map(g_copyCb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
                const UINT size[4]{ a_w, a_h, 0, 0 };
                std::memcpy(m.pData, size, sizeof size);
                a_ctx->Unmap(g_copyCb, 0);
            }
            a_ctx->CSSetShader(g_copyCs, nullptr, 0);
            a_ctx->CSSetConstantBuffers(0, 1, &g_copyCb);
            a_ctx->CSSetShaderResources(0, 1, &a_e.gameSrv);
            a_ctx->CSSetUnorderedAccessViews(0, 1, &a_e.depthUav, nullptr);
            a_ctx->Dispatch((a_w + 7) / 8, (a_h + 7) / 8, 1);
            ID3D11UnorderedAccessView* noUav = nullptr;
            ID3D11ShaderResourceView* noSrv = nullptr;
            a_ctx->CSSetUnorderedAccessViews(0, 1, &noUav, nullptr);
            a_ctx->CSSetShaderResources(0, 1, &noSrv);
            if (dsv) a_ctx->OMSetRenderTargets(8, rtv, dsv);
            a_ctx->CSSetShader(cs, nullptr, 0);
            a_ctx->CSSetConstantBuffers(0, 1, &cb);
            a_ctx->CSSetShaderResources(0, 1, &srv);
            a_ctx->CSSetUnorderedAccessViews(0, 1, &uav, nullptr);
            Drop(cs); Drop(cb); Drop(srv); Drop(uav); Drop(dsv);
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
                    if (a_s.eye == 0) g_tlasMs.push_back(ms(t[0], t[1]));
                    g_rayMs[a_s.eye].push_back(ms(t[1], t[2]));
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

        void Describe(int a_eye)
        {
            auto& e = g_eyes[a_eye];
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

        // one eye's rays, with the top level rebuilt on the left eye's list; false leaves the list unsubmitted
        bool RecordRays(Slot& a_s, int a_eye, const Constants& a_c, UINT a_w, UINT a_h, bool a_count)
        {
            auto& e = g_eyes[a_eye];
            Describe(a_eye);
            const UINT q = static_cast<UINT>(&a_s - g_slots) * kStamps;
            g_list->EndQuery(g_stampHeap, D3D12_QUERY_TYPE_TIMESTAMP, q);
            if (!g_blasBuilt) {
                D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC b{};
                b.Inputs = g_blasIn;
                b.DestAccelerationStructureData = g_blas->GetGPUVirtualAddress();
                b.ScratchAccelerationStructureData = g_scratch->GetGPUVirtualAddress();
                g_list->BuildRaytracingAccelerationStructure(&b, 0, nullptr);
                UavBarrier();
                g_blasBuilt = true;
            }
            if (a_eye == 0 || !g_tlasBuilt) {
                D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC b{};
                b.Inputs = g_tlasIn;
                b.DestAccelerationStructureData = g_tlas->GetGPUVirtualAddress();
                b.ScratchAccelerationStructureData = g_scratch->GetGPUVirtualAddress();
                g_list->BuildRaytracingAccelerationStructure(&b, 0, nullptr);
                UavBarrier();
                g_tlasBuilt = true;
            }
            g_list->EndQuery(g_stampHeap, D3D12_QUERY_TYPE_TIMESTAMP, q + 1);
            if (a_count && a_eye == 0) {
                Barrier(g_counts, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_DEST);
                g_list->CopyBufferRegion(g_counts, 0, g_zero, 0, 32);
                Barrier(g_counts, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            }
            Barrier(e.depth12, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            Barrier(e.result12, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            g_list->SetComputeRootSignature(g_root);
            g_list->SetDescriptorHeaps(1, &g_heap);
            g_list->SetComputeRoot32BitConstants(0, static_cast<UINT>(sizeof(Constants) / 4), &a_c, 0);
            g_list->SetComputeRootShaderResourceView(1, g_tlas->GetGPUVirtualAddress());
            g_list->SetComputeRootUnorderedAccessView(2, g_counts->GetGPUVirtualAddress() + static_cast<UINT64>(a_eye) * 16);
            const auto gpu = g_heap->GetGPUDescriptorHandleForHeapStart();
            g_list->SetComputeRootDescriptorTable(3, { gpu.ptr + static_cast<UINT64>(a_eye * 2) * g_heapStep });
            g_list->Dispatch((a_w + 7) / 8, (a_h + 7) / 8, 1);
            Barrier(e.depth12, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COMMON);
            Barrier(e.result12, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
            g_list->EndQuery(g_stampHeap, D3D12_QUERY_TYPE_TIMESTAMP, q + 2);
            g_list->ResolveQueryData(g_stampHeap, D3D12_QUERY_TYPE_TIMESTAMP, q, kStamps, g_stampsBack, q * 8ull);
            a_s.stamped = true;
            if (a_count && a_eye == 1) {
                Barrier(g_counts, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
                g_list->CopyBufferRegion(g_countsBack, static_cast<UINT64>(&a_s - g_slots) * 32, g_counts, 0, 32);
                Barrier(g_counts, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                a_s.counted = true;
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
    }

    void AtAo(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx, int a_eye, const EyeInput& a_in)
    {
        const int level = ClampLevel(GetSettings().rtProbe);
        g_frameLevel = level;
        if (level == kOff || g_failed || a_eye < 0 || a_eye > 1 || !a_device || !a_ctx) return;
        const auto t0 = std::chrono::steady_clock::now();
        ++g_calls;
        if (!Init12(a_device) || level < kDepthCopy || !a_in.depth || !a_in.viewProj || !a_in.eyePos) return;
        if (!Shaders11(a_device)) return;
        if (g_rays && !g_root && !g_failed && level >= kRays && !Rays()) return;

        WaitForRays(a_ctx, a_eye);   // [RayTracing] iProbeWait 2, or 1 when the eye's end never came
        D3D11_TEXTURE2D_DESC dd{};
        a_in.depth->GetDesc(&dd);
        auto& e = g_eyes[a_eye];
        if (!EnsureEye(a_eye, dd.Width, dd.Height) || !GameView(e, a_ctx, a_in.depth)) return;
        const UINT w = a_in.drawnW && a_in.drawnW <= dd.Width ? a_in.drawnW : dd.Width;
        const UINT h = a_in.drawnH && a_in.drawnH <= dd.Height ? a_in.drawnH : dd.Height;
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
        CopyDepth(a_ctx, e, w, h);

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
                rays = Fill(c, a_in.viewProj, a_in.eyePos, g_anchor, w, h, a_in.depthInverted, (g_presents % kCountEvery) == 0);
            }
            Slot* slot = rays ? Acquire() : nullptr;
            if (rays && (!slot || !RecordRays(*slot, a_eye, c, w, h, c.info[3] > 0))) return;
            const UINT64 fromD3d11 = ++g_shared;
            if (!Ok(g_ctx11b->Signal(g_fence11, fromD3d11), "D3D11's signal")) return;
            if (!Ok(g_queue->Wait(g_fence12, fromD3d11), "D3D12's wait")) return;
            if (slot) {
                ID3D12CommandList* lists[]{ g_list };
                g_queue->ExecuteCommandLists(1, lists);
                slot->eye = a_eye;
            }
            const UINT64 fromD3d12 = ++g_shared;
            if (!Ok(g_queue->Signal(g_fence12, fromD3d12), "D3D12's signal")) return;
            if (slot) {
                g_queue->Signal(g_cpuFence, ++g_cpuValue);
                slot->done = g_cpuValue;
            }
            e.waitFor = fromD3d12;
            e.traced = e.traced || slot != nullptr;
        }
        if (GetSettings().rtProbeWait == 0) WaitForRays(a_ctx, a_eye);
        if (!e.waitFor) EndSpan(a_ctx, a_eye);
        g_cpu[a_eye].push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }

    void EyeDone(ID3D11DeviceContext* a_ctx, int a_eye, ID3D11Texture2D* a_colour, std::uint32_t a_drawnW, std::uint32_t a_drawnH)
    {
        if (g_frameLevel == kOff || g_failed || a_eye < 0 || a_eye > 1 || !a_ctx) return;
        if (GetSettings().rtProbeWait == 1) WaitForRays(a_ctx, a_eye);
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
        return a_eye >= 0 && a_eye <= 1 && g_eyes[a_eye].traced && !g_eyes[a_eye].waitFor ? g_eyes[a_eye].result11 : nullptr;
    }

    void OnPresent(std::uint64_t a_worldFrames)
    {
        const int level = ClampLevel(GetSettings().rtProbe);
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
            line += std::format("; CPU {:.3f} and {:.3f} ms an eye; D3D11 from the copy to after its wait ([RayTracing] iProbeWait {}) {} and {}", Median(g_cpu[0]), Median(g_cpu[1]),
                GetSettings().rtProbeWait,
                Spread(g_span11[0]), Spread(g_span11[1]));
        if (level >= kRays && g_root) {
            const double t = g_counts3[0][0] ? 100.0 / g_counts3[0][0] : 0.0;
            line += std::format("; D3D12 top level {:.3f}, rays {:.3f} and {:.3f}; {} waits for an allocator; left eye, last counted frame: {:.1f}% shaded, {:.1f}% box, of {} surface pixels",
                Median(g_tlasMs), Median(g_rayMs[0]), Median(g_rayMs[1]), g_slotWaits, g_counts3[0][1] * t, g_counts3[0][2] * t, g_counts3[0][0]);
        }
        REX::INFO("{}", line);
        for (auto* v : { &g_cpu[0], &g_cpu[1], &g_span11[0], &g_span11[1], &g_rayMs[0], &g_rayMs[1], &g_tlasMs }) v->clear();
        g_calls = 0;
        g_slotWaits = 0;
    }
}
