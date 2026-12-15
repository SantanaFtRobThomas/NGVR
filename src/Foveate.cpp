#include "Foveate.h"
#include "FoveateLogic.h"
#include "Config.h"
#include "Headset.h"
#include "MathLogic.h"
#include "NvapiVrs.h"
#include "SubmitQueue.h"

#include <d3d11.h>
#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace ngvr::foveate
{
    namespace
    {
        // layout must match DXVK's d3d11_interfaces.h (zlib licence) and NGVR's own DXVK build in tools/dxvk
        struct IDxvkExtContextNgvr : public IUnknown
        {
            virtual void STDMETHODCALLTYPE MultiDrawIndirect(UINT, ID3D11Buffer*, UINT, UINT) = 0;
            virtual void STDMETHODCALLTYPE MultiDrawIndexedIndirect(UINT, ID3D11Buffer*, UINT, UINT) = 0;
            virtual void STDMETHODCALLTYPE MultiDrawIndirectCount(UINT, ID3D11Buffer*, UINT, ID3D11Buffer*, UINT, UINT) = 0;
            virtual void STDMETHODCALLTYPE MultiDrawIndexedIndirectCount(UINT, ID3D11Buffer*, UINT, ID3D11Buffer*, UINT, UINT) = 0;
            virtual void STDMETHODCALLTYPE SetDepthBoundsTest(BOOL, FLOAT, FLOAT) = 0;
            virtual void STDMETHODCALLTYPE SetBarrierControl(UINT) = 0;
            virtual bool STDMETHODCALLTYPE LaunchCubinShaderNVX(IUnknown*, std::uint32_t, std::uint32_t, std::uint32_t, const void*, std::uint32_t,
                void* const*, std::uint32_t, void* const*, std::uint32_t) = 0;
            // takes an R8_UINT RESOURCE_CLAMP texture, a texel per 16x16 tile; only passes exactly w by h use it; null stops
            virtual void STDMETHODCALLTYPE SetShadingRateImage(ID3D11Resource*, UINT, UINT) = 0;
        };
        constexpr GUID kIIDNgvr{ 0x5b3ab8b1, 0xdf8e, 0x4fbe, { 0xbd, 0x16, 0x1d, 0x56, 0xb7, 0x33, 0xa9, 0x2c } };

        enum class Backend { kNone, kDxvk, kNvapi };
        Backend g_backend = Backend::kNone;
        ID3D11Device* g_device = nullptr;
        ID3D11DeviceContext* g_ctx = nullptr;
        IDxvkExtContextNgvr* g_ext = nullptr;
        constexpr int kBoth = 2;
        constexpr int kSteps = 64;   // 64ths of a side put the axis within 8 pixels of its place at an eye 2100 wide
        struct EyeImage { ID3D11Texture2D* tex = nullptr; IUnknown* view = nullptr; int kind = 0; UINT w = 0, h = 0; int drawnX = kSteps, drawnY = kSteps; };
        // one image per kind, size and drawn part: dynamic resolution draws only the target's top left, moving the axis
        std::vector<EyeImage> g_images;
        constexpr std::size_t kMaxImages = 96;
        bool g_readBack[3]{};
        int g_logged = 0;
        int g_drawnX = kSteps, g_drawnY = kSteps;
        bool g_on = false;
        bool g_paused = false;
        int g_set = -1;

        math::ImagePoint Axis(int a_eye)
        {
            if (auto* hs = GetHeadset()) {
                const auto& e = hs->Eye(a_eye);
                return math::PointAheadInEye(math::EyeTangentsFromRaw(e.left, e.right, e.top, e.bottom), 0.0f, 0.0f);
            }
            return { 0.5f, 0.5f };
        }

        namespace nv
        {
            using QueryFn = void*(__cdecl*)(std::uint32_t);
            using InitializeFn = nvapi::Status(__cdecl*)();
            using CapsFn = nvapi::Status(__cdecl*)(IUnknown*, std::uint32_t, nvapi::GraphicsCaps*);
            using CreateViewFn = nvapi::Status(__cdecl*)(ID3D11Device*, ID3D11Resource*, nvapi::RateViewDesc*, IUnknown**);
            using SetViewFn = nvapi::Status(__cdecl*)(IUnknown*, IUnknown*);
            using SetRatesFn = nvapi::Status(__cdecl*)(IUnknown*, nvapi::ViewportsRates*);
            using OmFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, ID3D11RenderTargetView* const*, ID3D11DepthStencilView*);
            using OmUavFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, ID3D11RenderTargetView* const*, ID3D11DepthStencilView*, UINT, UINT,
                ID3D11UnorderedAccessView* const*, const UINT*);

            CreateViewFn g_createView = nullptr;
            SetViewFn g_setView = nullptr;
            SetRatesFn g_setRates = nullptr;
            OmFn g_omOld = nullptr;
            OmUavFn g_omUavOld = nullptr;

            // the render thread's side: the image NGVR wants, and the pass the bound targets make
            IUnknown* g_wantView = nullptr;
            UINT g_wantW = 0, g_wantH = 0;
            PassSize g_pass;
            IUnknown* g_queuedView = nullptr;
            bool g_queuedOn = false;
            int g_logged = 0;

            // the side that runs the context's calls, which differs from the render thread under [Game] iSubmitThread
            IUnknown* g_boundView = nullptr;
            bool g_ratesOn = false;
            int g_failures = 0;

            const char* Load(ID3D11Device* a_device)
            {
                HMODULE dll = LoadLibraryW(L"nvapi64.dll");
                if (!dll) return "no nvapi64.dll";
                const auto query = reinterpret_cast<QueryFn>(GetProcAddress(dll, "nvapi_QueryInterface"));
                if (!query) return "nvapi64.dll has no nvapi_QueryInterface";
                const auto init = reinterpret_cast<InitializeFn>(query(nvapi::kInitialize));
                const auto caps = reinterpret_cast<CapsFn>(query(nvapi::kGetGraphicsCapabilities));
                g_createView = reinterpret_cast<CreateViewFn>(query(nvapi::kCreateShadingRateResourceView));
                g_setView = reinterpret_cast<SetViewFn>(query(nvapi::kSetShadingRateResourceView));
                g_setRates = reinterpret_cast<SetRatesFn>(query(nvapi::kSetViewportsPixelShadingRates));
                if (!init || !caps || !g_createView || !g_setView || !g_setRates) return "this NVAPI has no D3D11 shading-rate calls";
                if (init() != nvapi::kOk) return "NvAPI_Initialize failed";
                nvapi::GraphicsCaps c{};
                if (caps(a_device, nvapi::Version<nvapi::GraphicsCaps>(2), &c) != nvapi::kOk) return "NvAPI_D3D1x_GetGraphicsCapabilities failed";
                if (!c.variablePixelRateShading) return "the card or driver has no D3D11 variable-rate shading";
                return nullptr;
            }

            void AddView(PassSize& a_pass, ID3D11View* a_view, UINT a_mip, UINT a_layers)
            {
                ID3D11Resource* res = nullptr;
                a_view->GetResource(&res);
                ID3D11Texture2D* tex = nullptr;
                if (res && SUCCEEDED(res->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&tex))) && tex) {
                    D3D11_TEXTURE2D_DESC d{};
                    tex->GetDesc(&d);
                    AddTarget(a_pass, std::max(1u, d.Width >> a_mip), std::max(1u, d.Height >> a_mip), a_layers);
                    tex->Release();
                } else {
                    AddTarget(a_pass, 0, 0, 0);
                }
                if (res) res->Release();
            }

            PassSize Measure(UINT a_n, ID3D11RenderTargetView* const* a_rtv, ID3D11DepthStencilView* a_dsv)
            {
                PassSize pass;
                for (UINT i = 0; a_rtv && i < a_n && i < D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i) {
                    if (!a_rtv[i]) continue;
                    D3D11_RENDER_TARGET_VIEW_DESC d{};
                    a_rtv[i]->GetDesc(&d);
                    const UINT mip = d.ViewDimension == D3D11_RTV_DIMENSION_TEXTURE2D ? d.Texture2D.MipSlice
                        : d.ViewDimension == D3D11_RTV_DIMENSION_TEXTURE2DARRAY ? d.Texture2DArray.MipSlice : 0;
                    const UINT layers = d.ViewDimension == D3D11_RTV_DIMENSION_TEXTURE2DARRAY ? d.Texture2DArray.ArraySize
                        : d.ViewDimension == D3D11_RTV_DIMENSION_TEXTURE2DMSARRAY ? d.Texture2DMSArray.ArraySize : 1;
                    AddView(pass, a_rtv[i], mip, layers);
                }
                if (a_dsv) {
                    D3D11_DEPTH_STENCIL_VIEW_DESC d{};
                    a_dsv->GetDesc(&d);
                    const UINT mip = d.ViewDimension == D3D11_DSV_DIMENSION_TEXTURE2D ? d.Texture2D.MipSlice
                        : d.ViewDimension == D3D11_DSV_DIMENSION_TEXTURE2DARRAY ? d.Texture2DArray.MipSlice : 0;
                    const UINT layers = d.ViewDimension == D3D11_DSV_DIMENSION_TEXTURE2DARRAY ? d.Texture2DArray.ArraySize
                        : d.ViewDimension == D3D11_DSV_DIMENSION_TEXTURE2DMSARRAY ? d.Texture2DMSArray.ArraySize : 1;
                    AddView(pass, a_dsv, mip, layers);
                }
                return pass;
            }

            PassSize MeasureBound()
            {
                ID3D11RenderTargetView* rtv[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
                ID3D11DepthStencilView* dsv = nullptr;
                g_ctx->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, rtv, &dsv);
                const PassSize pass = Measure(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, rtv, dsv);
                for (auto* v : rtv) if (v) v->Release();
                if (dsv) dsv->Release();
                return pass;
            }

            void Report(const char* a_call, nvapi::Status a_status)
            {
                if (a_status != nvapi::kOk && g_failures++ < 8) REX::WARN("foveate: NVAPI's {} returned {}", a_call, a_status);
            }

            void Apply(IUnknown* a_view, bool a_on)
            {
                if (a_view != g_boundView) {
                    Report("RSSetShadingRateResourceView", g_setView(g_ctx, a_view));
                    if (a_view) a_view->AddRef();
                    if (g_boundView) g_boundView->Release();
                    g_boundView = a_view;
                }
                if (a_on == g_ratesOn) return;
                static const auto kTable = [] {
                    nvapi::ViewportRates vp{};
                    vp.enable = true;
                    for (std::uint32_t i = 0; i < 16; ++i) vp.table[i] = NvRateAt(i);
                    return vp;
                }();
                nvapi::ViewportRates vps[nvapi::kMaxViewports];
                for (auto& vp : vps) vp = kTable;
                nvapi::ViewportsRates desc{ nvapi::Version<nvapi::ViewportsRates>(1), a_on ? nvapi::kMaxViewports : 0u, vps };
                Report("RSSetViewportsPixelShadingRates", g_setRates(g_ctx, &desc));
                g_ratesOn = a_on;
            }

            void Queue()
            {
                const bool on = g_wantView && PassTakesImage(g_pass, g_wantW, g_wantH);
                if (g_wantView == g_queuedView && on == g_queuedOn) return;
                g_queuedView = g_wantView;
                g_queuedOn = on;
                if (g_wantView && g_logged++ < 24)
                    REX::INFO("foveate: NVAPI rates {} for a {}x{} pass ({} layers), the image's {}x{}", on ? "on" : "off", g_pass.w, g_pass.h, g_pass.layers, g_wantW, g_wantH);
                if (g_wantView) g_wantView->AddRef();   // held till the queued call runs: the image cache may let the view go first
                submitq::Run([view = g_wantView, on] {
                    Apply(view, on);
                    if (view) view->Release();
                });
            }

            void Want(const EyeImage* a_im)
            {
                g_wantView = a_im ? a_im->view : nullptr;
                g_wantW = a_im ? a_im->w : 0;
                g_wantH = a_im ? a_im->h : 0;
                if (g_wantView) g_pass = MeasureBound();
                Queue();
            }

            void STDMETHODCALLTYPE HookedOm(ID3D11DeviceContext* a_ctx, UINT a_n, ID3D11RenderTargetView* const* a_rtv, ID3D11DepthStencilView* a_dsv)
            {
                g_omOld(a_ctx, a_n, a_rtv, a_dsv);
                if (a_ctx != g_ctx || !g_wantView) return;
                g_pass = Measure(a_n, a_rtv, a_dsv);
                Queue();
            }

            void STDMETHODCALLTYPE HookedOmUav(ID3D11DeviceContext* a_ctx, UINT a_n, ID3D11RenderTargetView* const* a_rtv, ID3D11DepthStencilView* a_dsv,
                UINT a_slot, UINT a_uavs, ID3D11UnorderedAccessView* const* a_uav, const UINT* a_counts)
            {
                g_omUavOld(a_ctx, a_n, a_rtv, a_dsv, a_slot, a_uavs, a_uav, a_counts);
                if (a_ctx != g_ctx || !g_wantView || a_n == D3D11_KEEP_RENDER_TARGETS_AND_DEPTH_STENCIL) return;
                g_pass = Measure(a_n, a_rtv, a_dsv);
                Queue();
            }

            // slots 33 and 34 in d3d11.h's ID3D11DeviceContextVtbl and SubmitQueue.cpp's table
            bool HookTargets()
            {
                auto** vtable = *reinterpret_cast<void***>(g_ctx);
                DWORD protect = 0;
                if (!VirtualProtect(&vtable[33], 2 * sizeof(void*), PAGE_READWRITE, &protect)) return false;
                g_omOld = reinterpret_cast<OmFn>(vtable[33]);
                g_omUavOld = reinterpret_cast<OmUavFn>(vtable[34]);
                vtable[33] = reinterpret_cast<void*>(&HookedOm);
                vtable[34] = reinterpret_cast<void*>(&HookedOmUav);
                VirtualProtect(&vtable[33], 2 * sizeof(void*), protect, &protect);
                return true;
            }
        }

        bool NvView(EyeImage& a_im)
        {
            nvapi::RateViewDesc desc{ nvapi::Version<nvapi::RateViewDesc>(1), DXGI_FORMAT_R8_UINT, nvapi::kTexture2D, 0, 0, 0 };
            return nv::g_createView(g_device, a_im.tex, &desc, &a_im.view) == nvapi::kOk && a_im.view;
        }

        // in kBoth the right eye's rates start half way, as single pass moves its viewport by an eye's width
        bool Make(EyeImage& im, int a_eye, UINT a_w, UINT a_h, int a_drawnX, int a_drawnY)
        {
            im.kind = a_eye;
            im.w = a_w;
            im.h = a_h;
            im.drawnX = a_drawnX;
            im.drawnY = a_drawnY;
            const auto& s = GetSettings();
            const math::ImagePoint axes[2]{ Axis(a_eye == kBoth ? 0 : a_eye), Axis(a_eye == kBoth ? 1 : a_eye) };
            const UINT eyeW = a_eye == kBoth ? a_w / 2 : a_w;
            const float drawnW = static_cast<float>(eyeW) * static_cast<float>(a_drawnX) / kSteps;
            const float drawnH = static_cast<float>(a_h) * static_cast<float>(a_drawnY) / kSteps;
            const UINT tw = Tiles(a_w), th = Tiles(a_h);
            std::vector<std::uint8_t> rates(static_cast<std::size_t>(tw) * th);
            double count[3]{};
            for (UINT y = 0; y < th; ++y)
                for (UINT x = 0; x < tw; ++x) {
                    const float px = static_cast<float>(x * kTexel) + kTexel * 0.5f;
                    const int half = a_eye == kBoth && px >= static_cast<float>(eyeW) ? 1 : 0;
                    const float u = (px - static_cast<float>(half * eyeW)) / drawnW;
                    const float v = (static_cast<float>(y * kTexel) + kTexel * 0.5f) / drawnH;
                    const auto r = RateAt(u, v, axes[half].u, axes[half].v, s.foveatedInner, s.foveatedOuter);
                    rates[static_cast<std::size_t>(y) * tw + x] = r;
                    count[r == kRate1x1 ? 0 : r == kRate2x2 ? 1 : 2] += 1;
                }
            D3D11_TEXTURE2D_DESC d{};
            d.Width = tw;
            d.Height = th;
            d.MipLevels = 1;
            d.ArraySize = 1;
            d.Format = DXGI_FORMAT_R8_UINT;
            d.SampleDesc.Count = 1;
            d.Usage = D3D11_USAGE_DEFAULT;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            // the flag marks an R8_UINT texture as a shading-rate image to NGVR's DXVK
            d.MiscFlags = g_backend == Backend::kDxvk ? D3D11_RESOURCE_MISC_RESOURCE_CLAMP : 0;
            D3D11_SUBRESOURCE_DATA init{ rates.data(), tw, 0 };
            constexpr const char* kNames[3]{ "the left eye", "the right eye", "both eyes side by side" };
            if (FAILED(g_device->CreateTexture2D(&d, &init, &im.tex))) { REX::WARN("foveate: {}'s {}x{} rate image FAILED", kNames[a_eye], tw, th); return false; }
            if (g_backend == Backend::kNvapi && !NvView(im)) {
                REX::WARN("foveate: NVAPI made no shading-rate view of {}'s {}x{} rate image", kNames[a_eye], tw, th);
                im.tex->Release();
                im.tex = nullptr;
                return false;
            }
            // only the first of each kind is read back, as proof: a read back waits for the GPU
            if (!std::exchange(g_readBack[a_eye], true)) {
                D3D11_TEXTURE2D_DESC sd = d;
                sd.Usage = D3D11_USAGE_STAGING;
                sd.BindFlags = 0;
                sd.MiscFlags = 0;
                sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                ID3D11Texture2D* staging = nullptr;
                ID3D11DeviceContext* ctx = nullptr;
                g_device->GetImmediateContext(&ctx);
                if (ctx && SUCCEEDED(g_device->CreateTexture2D(&sd, nullptr, &staging))) {
                    ctx->CopyResource(staging, im.tex);
                    D3D11_MAPPED_SUBRESOURCE m{};
                    if (SUCCEEDED(ctx->Map(staging, 0, D3D11_MAP_READ, 0, &m))) {
                        int read[3]{}, other = 0;
                        for (UINT y = 0; y < th; ++y)
                            for (UINT x = 0; x < tw; ++x) {
                                const auto r = static_cast<const std::uint8_t*>(m.pData)[static_cast<std::size_t>(y) * m.RowPitch + x];
                                if (r == kRate1x1) ++read[0]; else if (r == kRate2x2) ++read[1]; else if (r == kRate4x4) ++read[2]; else ++other;
                            }
                        ctx->Unmap(staging, 0);
                        REX::INFO("foveate: read back {} full, {} 2x2, {} 4x4, {} other", read[0], read[1], read[2], other);
                    }
                }
                if (staging) staging->Release();
                if (ctx) ctx->Release();
            }
            const double all = static_cast<double>(tw) * th;
            if (g_logged++ < 12)
                REX::INFO("foveate: {} at {}x{}, {}x{} of each eye's {}x{} drawn, the axis at {:.3f}, {:.3f} of the drawn part: {:.0f}% full rate, {:.0f}% 2x2, {:.0f}% 4x4 (image {})",
                    kNames[a_eye], a_w, a_h, static_cast<int>(drawnW + 0.5f), static_cast<int>(drawnH + 0.5f), eyeW, a_h, axes[0].u, axes[0].v,
                    100 * count[0] / all, 100 * count[1] / all, 100 * count[2] / all, g_images.size());
            return true;
        }

        // queued so it keeps the context's order under [Game] iSubmitThread: the extension call bypasses the context's calls
        void Set(const EyeImage* a_im)
        {
            if (g_backend == Backend::kNvapi) return nv::Want(a_im);
            auto* tex = a_im ? a_im->tex : nullptr;
            if (tex) tex->AddRef();   // held till the queued call runs: the image cache may let the texture go first
            submitq::Run([ext = g_ext, tex, w = a_im ? a_im->w : 0, h = a_im ? a_im->h : 0] {
                ext->SetShadingRateImage(tex, w, h);
                if (tex) tex->Release();
            });
        }
    }

    bool Init(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx)
    {
        if (g_backend != Backend::kNone) return true;
        if (!a_device || !a_ctx) return false;
        g_device = a_device;
        g_ctx = a_ctx;
        const char* name = "NGVR's DXVK";
        if (SUCCEEDED(a_ctx->QueryInterface(kIIDNgvr, reinterpret_cast<void**>(&g_ext))) && g_ext) {
            g_backend = Backend::kDxvk;
        } else {
            g_ext = nullptr;
            if (const char* why = nv::Load(a_device)) {
                REX::WARN("foveate: off: no shading-rate image here, from NGVR's DXVK (tools/dxvk) or NVIDIA's NVAPI ({})", why);
                return false;
            }
            if (!nv::HookTargets()) {
                REX::WARN("foveate: off: the context's OMSetRenderTargets can't be hooked for NVAPI");
                return false;
            }
            g_backend = Backend::kNvapi;
            name = "NVIDIA's NVAPI";
        }
        REX::INFO("foveate: {} found; full rate within {:.2f} of each eye's axis, 2x2 to {:.2f}, 4x4 beyond; stages {}, forward {}", name,
            GetSettings().foveatedInner, GetSettings().foveatedOuter, GetSettings().foveatedStages, GetSettings().foveatedForward ? "foveated" : "full rate (bFoveatedForward=0)");
        return true;
    }

    namespace
    {
        void EnterImage(int a_image, Stage a_stage, ID3D11Texture2D* a_mainDepth)
        {
            // forward-stage effects showed their meshes' lines when foveated, so bFoveatedForward=0 keeps full rate
            const int stages = GetSettings().foveatedStages & (GetSettings().foveatedForward ? ~0 : ~static_cast<int>(kForward));
            if (g_backend == Backend::kNone || !a_mainDepth || !(stages & a_stage)) return;
            D3D11_TEXTURE2D_DESC d{};
            a_mainDepth->GetDesc(&d);
            const UINT w = a_image == kBoth ? d.Width * 2 : d.Width;
            int at = -1;
            for (std::size_t i = 0; i < g_images.size() && at < 0; ++i) {
                const auto& im = g_images[i];
                if (im.kind == a_image && im.w == w && im.h == d.Height && im.drawnX == g_drawnX && im.drawnY == g_drawnY) at = static_cast<int>(i);
            }
            if (at < 0) {
                if (g_images.size() >= kMaxImages) {
                    REX::INFO("foveate: {} images made; all let go", g_images.size());
                    if (g_on) Set(nullptr);
                    g_on = false;
                    g_set = -1;
                    for (auto& im : g_images) {
                        if (im.view) im.view->Release();
                        if (im.tex) im.tex->Release();
                    }
                    g_images.clear();
                }
                EyeImage im;
                Make(im, a_image, w, d.Height, g_drawnX, g_drawnY);   // kept when it fails too (no texture), so it isn't tried again
                g_images.push_back(im);
                at = static_cast<int>(g_images.size()) - 1;
            }
            if (!g_images[at].tex) return;
            Set(&g_images[at]);
            g_on = true;
            g_paused = false;
            g_set = at;
        }
    }

    void Enter(int a_eye, Stage a_stage, ID3D11Texture2D* a_mainDepth)
    {
        if (a_eye != 0 && a_eye != 1) return;
        EnterImage(a_eye, a_stage, a_mainDepth);
    }

    void EnterSideBySide(Stage a_stage, ID3D11Texture2D* a_mainDepth) { EnterImage(kBoth, a_stage, a_mainDepth); }

    void SetDrawn(float a_x, float a_y)
    {
        auto steps = [](float a) { return a > 0 ? std::clamp(static_cast<int>(std::lround(a * kSteps)), 1, kSteps) : kSteps; };
        g_drawnX = steps(a_x);
        g_drawnY = steps(a_y);
    }

    void Leave()
    {
        if (g_backend == Backend::kNone) return;
        if (g_on) Set(nullptr);
        g_on = false;
        g_paused = false;
    }

    void Pause()
    {
        if (g_backend == Backend::kNone || !g_on) return;
        Set(nullptr);
        g_on = false;
        g_paused = true;
    }

    void Resume()
    {
        if (g_backend == Backend::kNone || !g_paused) return;
        g_paused = false;
        if (g_set < 0 || g_set >= static_cast<int>(g_images.size())) return;
        if (const auto& im = g_images[g_set]; im.tex) {
            Set(&im);
            g_on = true;
        }
    }
}
