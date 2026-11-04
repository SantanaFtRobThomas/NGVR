#include "Stereo.h"
#include "Camera.h"
#include "Config.h"
#include "Debug.h"
#include "Headset.h"

#include <d3d11.h>
#include <dxgi.h>
#undef ERROR  // wingdi.h defines ERROR, which REX::ERROR is not

namespace ngvr
{
    namespace
    {
        using PresentFn = HRESULT(__stdcall*)(IDXGISwapChain*, UINT, UINT);
        PresentFn        g_presentOld = nullptr;
        ID3D11Device*    g_device = nullptr;
        ID3D11DeviceContext* g_context = nullptr;
        ID3D11Texture2D* g_eye = nullptr;        // a copy of the back buffer, shown to both eyes for now
        UINT             g_eyeW = 0, g_eyeH = 0;
        DXGI_FORMAT      g_eyeFormat = DXGI_FORMAT_UNKNOWN;
        std::uint64_t    g_frames = 0, g_copyFails = 0, g_submitFails = 0;

        bool EnsureEyeTexture(ID3D11Texture2D* a_backBuffer)
        {
            D3D11_TEXTURE2D_DESC bb{};
            a_backBuffer->GetDesc(&bb);
            if (g_eye && g_eyeW == bb.Width && g_eyeH == bb.Height && g_eyeFormat == bb.Format) return true;
            if (g_eye) { g_eye->Release(); g_eye = nullptr; }
            D3D11_TEXTURE2D_DESC d = bb;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            d.MiscFlags = 0;
            d.CPUAccessFlags = 0;
            d.Usage = D3D11_USAGE_DEFAULT;
            d.SampleDesc = { 1, 0 };
            d.MipLevels = 1;
            d.ArraySize = 1;
            const auto hr = g_device->CreateTexture2D(&d, nullptr, &g_eye);
            if (FAILED(hr)) { REX::ERROR("stereo: CreateTexture2D {}x{} format {} failed {:#x}", d.Width, d.Height, static_cast<int>(d.Format), static_cast<unsigned>(hr)); return false; }
            g_eyeW = d.Width; g_eyeH = d.Height; g_eyeFormat = d.Format;
            REX::INFO("stereo: eye texture {}x{} format {} (back buffer samples {}, bind {:#x})", d.Width, d.Height, static_cast<int>(d.Format), bb.SampleDesc.Count, bb.BindFlags);
            return true;
        }

        HRESULT __stdcall HookedPresent(IDXGISwapChain* a_sc, UINT a_sync, UINT a_flags)
        {
            ++g_frames;
            DebugFrame();
            auto* hs = GetHeadset();
            if (hs) {
                ID3D11Texture2D* bb = nullptr;
                if (SUCCEEDED(a_sc->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&bb))) && bb) {
                    if (EnsureEyeTexture(bb)) {
                        g_context->CopyResource(g_eye, bb);
                        if (!hs->Submit(g_eye, g_eye)) ++g_submitFails;
                    } else ++g_copyFails;
                    bb->Release();
                } else ++g_copyFails;
            }
            const HRESULT hr = g_presentOld(a_sc, a_sync, a_flags);
            if (hs) {
                // Blocks until the runtime is ready for the next frame; that pose is what the next camera update uses.
                SetLatestPose(hs->WaitPose());
            }
            if (g_frames == 1 || g_frames % 600 == 0) {
                const auto p = GetLatestPose();
                REX::INFO("stereo: frame {} present {:#x}; copy fails {} submit fails {}; pose {} ({:.2f} {:.2f} {:.2f})", g_frames, static_cast<unsigned>(hr), g_copyFails, g_submitFails,
                    p.valid ? "valid" : "invalid", p.pos[0], p.pos[1], p.pos[2]);
            }
            return hr;
        }
    }

    bool InstallPresentHook()
    {
        auto* rd = RE::BSGraphics::GetRendererData();
        if (!rd || !rd->device || !rd->context || !rd->renderWindow[0].swapChain) {
            REX::ERROR("stereo: renderer data not ready ({:p})", static_cast<void*>(rd));
            return false;
        }
        g_device = reinterpret_cast<ID3D11Device*>(rd->device);
        g_context = reinterpret_cast<ID3D11DeviceContext*>(rd->context);
        auto* sc = reinterpret_cast<IDXGISwapChain*>(rd->renderWindow[0].swapChain);
        // IDXGISwapChain's virtual table: IUnknown 0-2, IDXGIObject 3-6, IDXGIDeviceSubObject 7, Present 8.
        auto** vtable = *reinterpret_cast<void***>(sc);
        std::uint32_t oldProtect = 0;
        if (!REX::W32::VirtualProtect(&vtable[8], sizeof(void*), 0x04 /*PAGE_READWRITE*/, &oldProtect)) {
            REX::ERROR("stereo: VirtualProtect on the swap chain's vtable failed");
            return false;
        }
        g_presentOld = reinterpret_cast<PresentFn>(vtable[8]);
        vtable[8] = reinterpret_cast<void*>(&HookedPresent);
        REX::W32::VirtualProtect(&vtable[8], sizeof(void*), oldProtect, &oldProtect);
        DXGI_SWAP_CHAIN_DESC desc{};
        sc->GetDesc(&desc);
        REX::INFO("stereo: Present hooked on swap chain {:p} ({}x{} format {} buffers {} windowed {}); device {:p}", static_cast<void*>(sc),
            desc.BufferDesc.Width, desc.BufferDesc.Height, static_cast<int>(desc.BufferDesc.Format), desc.BufferCount, desc.Windowed, static_cast<void*>(g_device));
        return true;
    }
}
