#include "Foveate.h"
#include "FoveateLogic.h"
#include "Config.h"
#include "Headset.h"
#include "MathLogic.h"

#include <d3d11.h>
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
        struct EyeImage { ID3D11Texture2D* tex = nullptr; UINT w = 0, h = 0; };
        EyeImage g_images[3];    // the left eye's, the right eye's, and both side by side ([Stereo] bSinglePass's G-buffer)
        constexpr int kBoth = 2;
        bool g_on = false;       // an image is set
        bool g_paused = false;   // one was, and Resume sets it again
        int g_eye = 0;           // which of g_images is set
        UINT g_w = 0, g_h = 0;

        math::ImagePoint Axis(int a_eye)
        {
            if (auto* hs = GetHeadset()) {
                const auto& e = hs->Eye(a_eye);
                return math::PointAheadInEye(math::EyeTangentsFromRaw(e.left, e.right, e.top, e.bottom), 0.0f, 0.0f);
            }
            return { 0.5f, 0.5f };
        }

        // a_eye 0 or 1: that eye's image, a_w by a_h. kBoth: a_w is two eyes wide, the left eye's rates in the left half and the
        // right eye's in the right, each tile taking the eye its centre is in.
        bool Make(int a_eye, UINT a_w, UINT a_h)
        {
            auto& im = g_images[a_eye];
            if (im.tex) { im.tex->Release(); im.tex = nullptr; }
            im.w = a_w;
            im.h = a_h;
            const auto& s = GetSettings();
            const math::ImagePoint axes[2]{ Axis(a_eye == kBoth ? 0 : a_eye), Axis(a_eye == kBoth ? 1 : a_eye) };
            const UINT eyeW = a_eye == kBoth ? a_w / 2 : a_w;
            const UINT tw = Tiles(a_w), th = Tiles(a_h);
            std::vector<std::uint8_t> rates(static_cast<std::size_t>(tw) * th);
            double count[3]{};
            for (UINT y = 0; y < th; ++y)
                for (UINT x = 0; x < tw; ++x) {
                    const float px = static_cast<float>(x * kTexel) + kTexel * 0.5f;
                    const int half = a_eye == kBoth && px >= static_cast<float>(eyeW) ? 1 : 0;
                    const float u = (px - static_cast<float>(half * eyeW)) / static_cast<float>(eyeW);
                    const float v = (static_cast<float>(y * kTexel) + kTexel * 0.5f) / static_cast<float>(a_h);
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
            // What the texture holds, read back: proof the rates reached it.
            {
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
            REX::INFO("foveate: {} at {}x{}, the axis at {:.3f}, {:.3f} of the eye's image: {:.0f}% full rate, {:.0f}% 2x2, {:.0f}% 4x4",
                kNames[a_eye], a_w, a_h, axes[0].u, axes[0].v, 100 * count[0] / all, 100 * count[1] / all, 100 * count[2] / all);
            return true;
        }

        void Set(ID3D11Texture2D* a_tex, UINT a_w, UINT a_h) { g_ext->SetShadingRateImage(a_tex, a_w, a_h); }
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
        REX::INFO("foveate: NGVR's DXVK found; full rate within {:.2f} of each eye's axis, 2x2 to {:.2f}, 4x4 beyond; stages {}",
            GetSettings().foveatedInner, GetSettings().foveatedOuter, GetSettings().foveatedStages);
        return true;
    }

    bool Ready() { return g_ext != nullptr; }

    namespace
    {
        void EnterImage(int a_image, Stage a_stage, ID3D11Texture2D* a_mainDepth)
        {
            if (!g_ext || !a_mainDepth || !(GetSettings().foveatedStages & a_stage)) return;
            D3D11_TEXTURE2D_DESC d{};
            a_mainDepth->GetDesc(&d);
            const UINT w = a_image == kBoth ? d.Width * 2 : d.Width;
            auto& im = g_images[a_image];
            if ((im.w != w || im.h != d.Height) && !Make(a_image, w, d.Height)) return;
            if (!im.tex) return;
            Set(im.tex, w, d.Height);
            g_on = true;
            g_paused = false;
            g_eye = a_image;
            g_w = w;
            g_h = d.Height;
        }
    }

    void Enter(int a_eye, Stage a_stage, ID3D11Texture2D* a_mainDepth)
    {
        if (a_eye != 0 && a_eye != 1) return;
        EnterImage(a_eye, a_stage, a_mainDepth);
    }

    void EnterSideBySide(Stage a_stage, ID3D11Texture2D* a_mainDepth) { EnterImage(kBoth, a_stage, a_mainDepth); }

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
        if (auto* tex = g_images[g_eye].tex) {
            Set(tex, g_w, g_h);
            g_on = true;
        }
    }
}
