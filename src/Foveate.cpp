#include "Foveate.h"
#include "FoveateLogic.h"
#include "Config.h"
#include "Headset.h"
#include "MathLogic.h"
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
        // NGVR's interface in its own DXVK build (tools/dxvk): DXVK's extension context as d3d11_interfaces.h in DXVK (zlib licence)
        // lays it out, its Cuda launch from ID3D11VkExtContext1, then NGVR's one call.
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
            // An R8_UINT texture made with D3D11_RESOURCE_MISC_RESOURCE_CLAMP, a texel a 16 by 16 tile; render passes exactly a_w by a_h
            // take it. Null stops it.
            virtual void STDMETHODCALLTYPE SetShadingRateImage(ID3D11Resource*, UINT, UINT) = 0;
        };
        constexpr GUID kIIDNgvr{ 0x5b3ab8b1, 0xdf8e, 0x4fbe, { 0xbd, 0x16, 0x1d, 0x56, 0xb7, 0x33, 0xa9, 0x2c } };

        ID3D11Device* g_device = nullptr;
        IDxvkExtContextNgvr* g_ext = nullptr;
        // An image is made for each kind (the left eye's, the right eye's, both side by side for [Stereo] bSinglePass's G-buffer), size,
        // and part of each eye's target drawn (the renderer's dynamic resolution, [Debug] iDynamicResTestMode 3: the eye draws only its
        // target's top left corner, so the rates follow the corner's own axis), and kept.
        constexpr int kBoth = 2;
        constexpr int kSteps = 64;   // the drawn part in 64ths of a side: the axis within 8 pixels of its place at an eye 2100 wide
        struct EyeImage { ID3D11Texture2D* tex = nullptr; int kind = 0; UINT w = 0, h = 0; int drawnX = kSteps, drawnY = kSteps; };
        std::vector<EyeImage> g_images;
        constexpr std::size_t kMaxImages = 96;   // past it all are let go and made again as met
        bool g_readBack[3]{};    // the first image of each kind was read back
        int g_logged = 0;
        int g_drawnX = kSteps, g_drawnY = kSteps;   // this frame's (SetDrawn)
        bool g_on = false;       // an image is set
        bool g_paused = false;   // one was, and Resume sets it again
        int g_set = -1;          // which of g_images is set

        math::ImagePoint Axis(int a_eye)
        {
            if (auto* hs = GetHeadset()) {
                const auto& e = hs->Eye(a_eye);
                return math::PointAheadInEye(math::EyeTangentsFromRaw(e.left, e.right, e.top, e.bottom), 0.0f, 0.0f);
            }
            return { 0.5f, 0.5f };
        }

        // a_eye 0 or 1: that eye's image, a_w by a_h. kBoth: a_w is two eyes wide, the left eye's rates in the left half and the
        // right eye's in the right, each tile taking the eye its centre is in. a_drawnX and a_drawnY: the part of each eye's side drawn,
        // in kSteps, from its top left (the right eye's at a_w / 2 in kBoth: single pass moves its viewport by an eye's width).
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
            d.MiscFlags = D3D11_RESOURCE_MISC_RESOURCE_CLAMP;   // NGVR's DXVK makes such an R8_UINT texture a shading-rate image
            D3D11_SUBRESOURCE_DATA init{ rates.data(), tw, 0 };
            constexpr const char* kNames[3]{ "the left eye", "the right eye", "both eyes side by side" };
            if (FAILED(g_device->CreateTexture2D(&d, &init, &im.tex))) { REX::WARN("foveate: {}'s {}x{} rate image FAILED", kNames[a_eye], tw, th); return false; }
            // What the texture holds, read back: proof the rates reached it. The first of each kind only: a read back waits for the GPU.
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

        // In the context's order with [Game] iSubmitThread: the call is DXVK's extension's, past the context's calls.
        void Set(ID3D11Texture2D* a_tex, UINT a_w, UINT a_h)
        {
            if (a_tex) a_tex->AddRef();   // held till the queued call runs: the image cache may let the texture go first
            submitq::Run([ext = g_ext, a_tex, a_w, a_h] {
                ext->SetShadingRateImage(a_tex, a_w, a_h);
                if (a_tex) a_tex->Release();
            });
        }
    }

    bool Init(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx)
    {
        if (g_ext) return true;
        if (!a_device || !a_ctx) return false;
        if (FAILED(a_ctx->QueryInterface(kIIDNgvr, reinterpret_cast<void**>(&g_ext))) || !g_ext) {
            g_ext = nullptr;
            REX::WARN("foveate: this DXVK has no shading-rate image (NGVR's own build of DXVK has it, tools/dxvk); off");
            return false;
        }
        g_device = a_device;
        REX::INFO("foveate: NGVR's DXVK found; full rate within {:.2f} of each eye's axis, 2x2 to {:.2f}, 4x4 beyond; stages {}, forward {}",
            GetSettings().foveatedInner, GetSettings().foveatedOuter, GetSettings().foveatedStages, GetSettings().foveatedForward ? "foveated" : "full rate (bFoveatedForward=0)");
        return true;
    }

    namespace
    {
        void EnterImage(int a_image, Stage a_stage, ID3D11Texture2D* a_mainDepth)
        {
            // [Stereo] bFoveatedForward=0 leaves the forward stage at full rate: its effects showed their meshes' lines (v18a, v18e).
            const int stages = GetSettings().foveatedStages & (GetSettings().foveatedForward ? ~0 : ~static_cast<int>(kForward));
            if (!g_ext || !a_mainDepth || !(stages & a_stage)) return;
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
                    for (auto& im : g_images) if (im.tex) im.tex->Release();
                    g_images.clear();
                }
                EyeImage im;
                Make(im, a_image, w, d.Height, g_drawnX, g_drawnY);   // kept when it fails too (no texture), so it isn't tried again
                g_images.push_back(im);
                at = static_cast<int>(g_images.size()) - 1;
            }
            if (!g_images[at].tex) return;
            Set(g_images[at].tex, w, d.Height);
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
        if (!g_ext) return;
        if (g_on) Set(nullptr, 0, 0);
        g_on = false;
        g_paused = false;
    }

    void Pause()
    {
        if (!g_ext || !g_on) return;
        Set(nullptr, 0, 0);
        g_on = false;
        g_paused = true;
    }

    void Resume()
    {
        if (!g_ext || !g_paused) return;
        g_paused = false;
        if (g_set < 0 || g_set >= static_cast<int>(g_images.size())) return;
        if (const auto& im = g_images[g_set]; im.tex) {
            Set(im.tex, im.w, im.h);
            g_on = true;
        }
    }
}
