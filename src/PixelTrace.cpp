// PixelTrace.cpp - see PixelTrace.h.
//
// After each draw of the chosen eye and frame, the pixel of the first render target and of the depth buffer are copied out and compared with
// what they held before. A change is logged with the draw's stage, size, shader and blending. A draw that moves depth and not colour shows up.
#include "PixelTrace.h"

#include "Config.h"
#include "ThreadTrace.h"

#include <windows.h>
#include <d3d11.h>
#undef ERROR

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <format>
#include <string>
#include <vector>

namespace ngvr::pixeltrace
{
    namespace
    {
        using DrawIndexedFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, INT);
        using DrawFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT);
        using DrawIndexedInstancedFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, INT, UINT);
        using DrawInstancedFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, UINT);
        DrawIndexedFn g_drawIndexed = nullptr;
        DrawFn g_draw = nullptr;
        DrawIndexedInstancedFn g_drawIndexedInstanced = nullptr;
        DrawInstancedFn g_drawInstanced = nullptr;

        ID3D11Device* g_device = nullptr;
        int  g_eye = 0;
        UINT g_x = 0, g_y = 0;
        int  g_framesLeft = 0;
        bool g_on = false;
        bool g_tracing = false;
        std::uint32_t g_drawIndex = 0;

        struct Watched
        {
            ID3D11Resource*  source;
            ID3D11Texture2D* staging;
            std::array<std::uint8_t, 16> last;
            UINT bytes;
        };
        std::vector<Watched> g_colours, g_depths;

        UINT BytesPerPixel(DXGI_FORMAT a_format)
        {
            switch (a_format) {
            case DXGI_FORMAT_R16G16B16A16_FLOAT:
            case DXGI_FORMAT_R16G16B16A16_UNORM:
            case DXGI_FORMAT_R16G16B16A16_TYPELESS: return 8;
            case DXGI_FORMAT_R32G32B32A32_FLOAT:
            case DXGI_FORMAT_R32G32B32A32_TYPELESS: return 16;
            default: return 4;
            }
        }
        Watched* Find(std::vector<Watched>& a_list, ID3D11Resource* a_source, const D3D11_TEXTURE2D_DESC& a_desc, bool a_wholeCopy)
        {
            for (auto& watched : a_list) { if (watched.source == a_source) return &watched; }
            D3D11_TEXTURE2D_DESC desc = a_desc;
            desc.Usage = D3D11_USAGE_STAGING;
            desc.BindFlags = 0;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            desc.MiscFlags = 0;
            desc.MipLevels = 1;
            desc.ArraySize = 1;
            if (!a_wholeCopy) { desc.Width = 1; desc.Height = 1; }
            ID3D11Texture2D* staging = nullptr;
            if (FAILED(g_device->CreateTexture2D(&desc, nullptr, &staging))) { REX::ERROR("pixeltrace: no staging texture for format {}", static_cast<int>(desc.Format)); return nullptr; }
            REX::INFO("pixeltrace: {} target {:x}: {}x{}, format {}", a_wholeCopy ? "depth" : "colour", reinterpret_cast<std::uintptr_t>(a_source), a_desc.Width, a_desc.Height, static_cast<int>(a_desc.Format));
            a_list.push_back({ a_source, staging, {}, BytesPerPixel(a_desc.Format) });
            return &a_list.back();
        }
        bool Sample(ID3D11DeviceContext* a_ctx, Watched& a_watched, bool a_wholeCopy, bool& a_changed)
        {
            if (a_wholeCopy) {
                a_ctx->CopyResource(a_watched.staging, a_watched.source);
            } else {
                const D3D11_BOX box{ g_x, g_y, 0, g_x + 1, g_y + 1, 1 };
                a_ctx->CopySubresourceRegion(a_watched.staging, 0, 0, 0, 0, a_watched.source, 0, &box);
            }
            D3D11_MAPPED_SUBRESOURCE map{};
            if (FAILED(a_ctx->Map(a_watched.staging, 0, D3D11_MAP_READ, 0, &map))) return false;
            const auto* bytes = static_cast<const std::uint8_t*>(map.pData);
            if (a_wholeCopy) bytes += g_y * map.RowPitch + g_x * a_watched.bytes;
            std::array<std::uint8_t, 16> now{};
            std::memcpy(now.data(), bytes, a_watched.bytes);
            a_ctx->Unmap(a_watched.staging, 0);
            a_changed = now != a_watched.last;
            a_watched.last = now;
            return true;
        }
        std::string Hex(const Watched& a_watched)
        {
            std::string text;
            for (UINT i = 0; i < a_watched.bytes; ++i) text += std::format("{:02x}", a_watched.last[i]);
            return text;
        }
        void AfterDraw(ID3D11DeviceContext* a_ctx, UINT a_count, UINT a_instances)
        {
            if (!g_tracing) return;
            ++g_drawIndex;
            ID3D11RenderTargetView* targets[8]{};
            ID3D11DepthStencilView* depth = nullptr;
            a_ctx->OMGetRenderTargets(8, targets, &depth);
            bool changed = false;
            std::string colourText = "-", depthText = "-";
            if (targets[0]) {
                ID3D11Resource* resource = nullptr;
                targets[0]->GetResource(&resource);
                ID3D11Texture2D* texture = nullptr;
                D3D11_TEXTURE2D_DESC desc{};
                if (resource && SUCCEEDED(resource->QueryInterface(IID_PPV_ARGS(&texture)))) {
                    texture->GetDesc(&desc);
                    texture->Release();
                    if (desc.SampleDesc.Count == 1 && desc.Width > g_x && desc.Height > g_y && desc.Width != desc.Height) {
                        if (auto* watched = Find(g_colours, resource, desc, false)) {
                            bool moved = false;
                            if (Sample(a_ctx, *watched, false, moved)) { changed |= moved; colourText = std::format("{:x}={}", reinterpret_cast<std::uintptr_t>(resource) & 0xffff, Hex(*watched)); }
                        }
                    }
                }
                if (resource) resource->Release();
            }
            if (depth) {
                ID3D11Resource* resource = nullptr;
                depth->GetResource(&resource);
                ID3D11Texture2D* texture = nullptr;
                D3D11_TEXTURE2D_DESC desc{};
                if (resource && SUCCEEDED(resource->QueryInterface(IID_PPV_ARGS(&texture)))) {
                    texture->GetDesc(&desc);
                    texture->Release();
                    if (desc.SampleDesc.Count == 1 && desc.ArraySize == 1 && desc.Width > g_x && desc.Height > g_y && desc.Width != desc.Height) {
                        if (auto* watched = Find(g_depths, resource, desc, true)) {
                            bool moved = false;
                            if (Sample(a_ctx, *watched, true, moved)) { changed |= moved; depthText = Hex(*watched); }
                        }
                    }
                }
                if (resource) resource->Release();
            }
            if (changed) {
                ID3D11PixelShader* pixelShader = nullptr;
                a_ctx->PSGetShader(&pixelShader, nullptr, nullptr);
                int bound = 0;
                for (int i = 0; i < 8; ++i) { if (targets[i]) bound |= 1 << i; }
                ID3D11BlendState* blendState = nullptr;
                FLOAT factor[4]{};
                UINT sampleMask = 0;
                a_ctx->OMGetBlendState(&blendState, factor, &sampleMask);
                D3D11_BLEND_DESC blend{};
                if (blendState) { blendState->GetDesc(&blend); blendState->Release(); }
                REX::INFO("pixeltrace: draw {} in {}: colour {} depth {}; {} indices x{}, ps {:x} targets bound {:x} write masks {:x} {:x} {:x} {:x} blend {}", g_drawIndex, threadtrace::CurrentStage(), colourText, depthText, a_count, a_instances,
                    reinterpret_cast<std::uintptr_t>(pixelShader) & 0xffffff, bound, blend.RenderTarget[0].RenderTargetWriteMask, blend.RenderTarget[1].RenderTargetWriteMask, blend.RenderTarget[2].RenderTargetWriteMask, blend.RenderTarget[3].RenderTargetWriteMask, blend.RenderTarget[0].BlendEnable ? 1 : 0);
                if (pixelShader) pixelShader->Release();
            }
            for (auto* target : targets) { if (target) target->Release(); }
            if (depth) depth->Release();
        }
        void STDMETHODCALLTYPE HookedDrawIndexed(ID3D11DeviceContext* a_ctx, UINT a_count, UINT a_start, INT a_base)
        {
            g_drawIndexed(a_ctx, a_count, a_start, a_base);
            AfterDraw(a_ctx, a_count, 1);
        }
        void STDMETHODCALLTYPE HookedDraw(ID3D11DeviceContext* a_ctx, UINT a_count, UINT a_start)
        {
            g_draw(a_ctx, a_count, a_start);
            AfterDraw(a_ctx, a_count, 1);
        }
        void STDMETHODCALLTYPE HookedDrawIndexedInstanced(ID3D11DeviceContext* a_ctx, UINT a_count, UINT a_instances, UINT a_start, INT a_base, UINT a_first)
        {
            g_drawIndexedInstanced(a_ctx, a_count, a_instances, a_start, a_base, a_first);
            AfterDraw(a_ctx, a_count, a_instances);
        }
        void STDMETHODCALLTYPE HookedDrawInstanced(ID3D11DeviceContext* a_ctx, UINT a_count, UINT a_instances, UINT a_start, UINT a_first)
        {
            g_drawInstanced(a_ctx, a_count, a_instances, a_start, a_first);
            AfterDraw(a_ctx, a_count, a_instances);
        }
    }

    void Install(ID3D11Device* a_device, ID3D11DeviceContext* a_context)
    {
        std::string spec = GetSettings().pixelTrace;
        std::replace(spec.begin(), spec.end(), ';', ',');
        if (spec.empty() || !a_device || !a_context) return;
        int eye = 0, x = 0, y = 0, frames = 0;
        if (std::sscanf(spec.c_str(), "%d,%d,%d,%d", &eye, &x, &y, &frames) != 4) { REX::ERROR("pixeltrace: sPixelTrace wants eye,x,y,frames: {}", spec); return; }
        g_device = a_device;
        g_eye = eye;
        g_x = static_cast<UINT>(x);
        g_y = static_cast<UINT>(y);
        g_framesLeft = frames;
        auto** table = *reinterpret_cast<void***>(a_context);
        DWORD protect = 0;
        if (!VirtualProtect(table + 12, 10 * sizeof(void*), PAGE_READWRITE, &protect)) { REX::ERROR("pixeltrace: the vtable can't be written"); return; }
        g_drawIndexed = reinterpret_cast<DrawIndexedFn>(table[12]);
        table[12] = reinterpret_cast<void*>(&HookedDrawIndexed);
        g_draw = reinterpret_cast<DrawFn>(table[13]);
        table[13] = reinterpret_cast<void*>(&HookedDraw);
        g_drawIndexedInstanced = reinterpret_cast<DrawIndexedInstancedFn>(table[20]);
        table[20] = reinterpret_cast<void*>(&HookedDrawIndexedInstanced);
        g_drawInstanced = reinterpret_cast<DrawInstancedFn>(table[21]);
        table[21] = reinterpret_cast<void*>(&HookedDrawInstanced);
        VirtualProtect(table + 12, 10 * sizeof(void*), protect, &protect);
        g_on = true;
        REX::INFO("pixeltrace: eye {} pixel {},{} after {} frames", eye, x, y, frames);
    }

    void EyeBegin(int a_eye)
    {
        if (!g_on || a_eye != g_eye) return;
        if (g_framesLeft > 0) { --g_framesLeft; return; }
        if (g_framesLeft < 0) return;
        g_tracing = true;
        g_drawIndex = 0;
        REX::INFO("pixeltrace: start");
    }

    void EyeEnd(int a_eye)
    {
        if (!g_tracing || a_eye != g_eye) return;
        g_tracing = false;
        g_framesLeft = -1;
        REX::INFO("pixeltrace: end after {} draws", g_drawIndex);
    }
}
