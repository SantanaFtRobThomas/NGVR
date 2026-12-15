// PixelTrace.cpp - see PixelTrace.h.
//
// After each draw of the chosen eye and frame, the pixel of the first render target and of the depth buffer are copied out and compared with
// what they held before. A change is logged with the draw's stage, size, shader and blending. A draw that moves depth and not colour shows up.
// After each compute dispatch, the same pixel of each eye-sized texture bound as an unordered access view. Only targets of the eye's size,
// the main depth's, are watched: shadow maps and the image-space's smaller targets aren't.
#include "PixelTrace.h"

#include "Config.h"
#include "SinglePassCopy.h"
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
#include <string_view>
#include <vector>

namespace ngvr::pixeltrace
{
    namespace
    {
        using DrawIndexedFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, INT);
        using DrawFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT);
        using DrawIndexedInstancedFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, INT, UINT);
        using DrawInstancedFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT, UINT);
        using DispatchFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, UINT, UINT, UINT);
        DrawIndexedFn g_drawIndexed = nullptr;
        DrawFn g_draw = nullptr;
        DrawIndexedInstancedFn g_drawIndexedInstanced = nullptr;
        DrawInstancedFn g_drawInstanced = nullptr;
        DispatchFn g_dispatch = nullptr;

        ID3D11Device* g_device = nullptr;
        bool          g_ratioFloats = false;   // a sixth part of sPixelTrace, 1: each logged draw's constant buffers' ratio-like floats
        INT           g_drawBase = 0;          // the draw's base vertex (indexed) or start vertex, for reading its vertices
        UINT          g_drawFirstIndex = 0;    // an indexed draw's start index, -1 for none
        bool          g_drawIndexedNow = false;
        int  g_eye = 0;              // 0 left, 1 right, 2 both in the same frame
        UINT g_x = 0, g_y = 0;
        int  g_framesLeft = 0;
        bool g_atDump = false;       // start at the first dump frame instead of after g_framesLeft
        bool g_through = false;      // on through the eye's image-space pass
        bool g_everySize = false;    // through = 2: targets of every size watched in the world too, not only the eye's
        bool g_done[2]{};
        int  g_tracingEye = -1;
        UINT g_w = 0, g_h = 0;       // the eye's size: only targets this size are watched
        bool g_on = false;
        bool g_tracing = false;
        std::uint32_t g_drawIndex = 0;

        struct Watched
        {
            ID3D11Resource*  source;
            ID3D11Texture2D* staging;
            std::array<std::uint8_t, 16> last;
            UINT bytes;
            UINT x, y;   // the traced pixel, scaled to this texture's size
        };
        std::vector<Watched> g_colours, g_depths, g_reads;
        bool g_inImagespace = false;   // through image-space, the eye's world done: targets of every size are watched, at the pixel scaled

        UINT BytesPerPixel(DXGI_FORMAT a_format)
        {
            switch (a_format) {
            case DXGI_FORMAT_R32G32B32A32_TYPELESS: case DXGI_FORMAT_R32G32B32A32_FLOAT: case DXGI_FORMAT_R32G32B32A32_UINT: case DXGI_FORMAT_R32G32B32A32_SINT: return 16;
            case DXGI_FORMAT_R32G32B32_TYPELESS: case DXGI_FORMAT_R32G32B32_FLOAT: case DXGI_FORMAT_R32G32B32_UINT: case DXGI_FORMAT_R32G32B32_SINT: return 12;
            default: { const int bytes = spcopy::FormatBytes(a_format); return bytes > 0 ? static_cast<UINT>(bytes) : 4; }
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
            const UINT x = g_w ? std::min(a_desc.Width - 1, static_cast<UINT>(static_cast<std::uint64_t>(g_x) * a_desc.Width / g_w)) : g_x;
            const UINT y = g_h ? std::min(a_desc.Height - 1, static_cast<UINT>(static_cast<std::uint64_t>(g_y) * a_desc.Height / g_h)) : g_y;
            if (&a_list != &g_reads)
                REX::INFO("pixeltrace: {} target {:x}: {}x{}, format {}, at {},{}", a_wholeCopy ? "depth" : "colour", reinterpret_cast<std::uintptr_t>(a_source), a_desc.Width, a_desc.Height, static_cast<int>(a_desc.Format), x, y);
            a_list.push_back({ a_source, staging, {}, BytesPerPixel(a_desc.Format), x, y });
            return &a_list.back();
        }
        bool Sample(ID3D11DeviceContext* a_ctx, Watched& a_watched, bool a_wholeCopy, bool& a_changed)
        {
            if (a_wholeCopy) {
                a_ctx->CopyResource(a_watched.staging, a_watched.source);
            } else {
                const D3D11_BOX box{ a_watched.x, a_watched.y, 0, a_watched.x + 1, a_watched.y + 1, 1 };
                a_ctx->CopySubresourceRegion(a_watched.staging, 0, 0, 0, 0, a_watched.source, 0, &box);
            }
            D3D11_MAPPED_SUBRESOURCE map{};
            if (FAILED(a_ctx->Map(a_watched.staging, 0, D3D11_MAP_READ, 0, &map))) return false;
            const auto* bytes = static_cast<const std::uint8_t*>(map.pData);
            if (a_wholeCopy) bytes += a_watched.y * map.RowPitch + a_watched.x * a_watched.bytes;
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
        bool EyeSized(const D3D11_TEXTURE2D_DESC& a_desc)
        {
            if (a_desc.SampleDesc.Count != 1 || a_desc.ArraySize != 1) return false;
            if ((g_inImagespace || g_everySize) && g_w) return true;
            if (a_desc.Width <= g_x || a_desc.Height <= g_y) return false;
            return g_w ? a_desc.Width == g_w && a_desc.Height == g_h : a_desc.Width != a_desc.Height;
        }
        void AfterDispatch(ID3D11DeviceContext* a_ctx, UINT a_x, UINT a_y, UINT a_z)
        {
            if (!g_tracing) return;
            ++g_drawIndex;
            ID3D11UnorderedAccessView* views[8]{};
            a_ctx->CSGetUnorderedAccessViews(0, 8, views);
            std::string changed;
            for (int i = 0; i < 8; ++i) {
                if (!views[i]) continue;
                ID3D11Resource* resource = nullptr;
                views[i]->GetResource(&resource);
                ID3D11Texture2D* texture = nullptr;
                D3D11_TEXTURE2D_DESC desc{};
                if (resource && SUCCEEDED(resource->QueryInterface(IID_PPV_ARGS(&texture)))) {
                    texture->GetDesc(&desc);
                    texture->Release();
                    if (EyeSized(desc))
                        if (auto* watched = Find(g_colours, resource, desc, false)) {
                            bool moved = false;
                            if (Sample(a_ctx, *watched, false, moved) && moved) changed += std::format(" u{} {:x}={}", i, reinterpret_cast<std::uintptr_t>(resource) & 0xffff, Hex(*watched));
                        }
                }
                if (resource) resource->Release();
                views[i]->Release();
            }
            if (changed.empty()) return;
            ID3D11ComputeShader* shader = nullptr;
            a_ctx->CSGetShader(&shader, nullptr, nullptr);
            REX::INFO("pixeltrace: dispatch {} in {}: {} x {} x {} groups, cs {:x}:{}", g_drawIndex, threadtrace::CurrentStage(), a_x, a_y, a_z, reinterpret_cast<std::uintptr_t>(shader) & 0xffffff, changed);
            if (shader) shader->Release();
        }
        // The pixel shader's bound textures: slot, the resource's low bits, size and format, to tell one pass's inputs from another's.
        // The floats a dynamic-resolution ratio or its inverse could be (0.25 to 0.75, 1.3 to 4) in each constant buffer the draw's vertex
        // and pixel stages have bound, read back through a staging copy: "vs b2 384: +64 0.537 ...". To find a stale ratio (the scope's zoom).
        std::string RatioFloats(ID3D11DeviceContext* a_ctx)
        {
            std::string text;
            for (int stage = 0; stage < 2; ++stage) {
                ID3D11Buffer* buffers[14]{};
                if (stage == 0) a_ctx->VSGetConstantBuffers(0, 14, buffers); else a_ctx->PSGetConstantBuffers(0, 14, buffers);
                for (int slot = 0; slot < 14; ++slot) {
                    ID3D11Buffer* const b = buffers[slot];
                    if (!b) continue;
                    D3D11_BUFFER_DESC d{};
                    b->GetDesc(&d);
                    text += std::format(" {} b{} {}:", stage == 0 ? "vs" : "ps", slot, d.ByteWidth);
                    D3D11_BUFFER_DESC sd{};
                    sd.ByteWidth = d.ByteWidth;
                    sd.Usage = D3D11_USAGE_STAGING;
                    sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                    ID3D11Buffer* staging = nullptr;
                    D3D11_MAPPED_SUBRESOURCE m{};
                    if (d.ByteWidth <= 65536 && SUCCEEDED(g_device->CreateBuffer(&sd, nullptr, &staging))) {
                        a_ctx->CopyResource(staging, b);
                        if (SUCCEEDED(a_ctx->Map(staging, 0, D3D11_MAP_READ, 0, &m))) {
                            int shown = 0;
                            for (UINT at = 0; at + 4 <= d.ByteWidth && shown < 256; at += 4) {
                                float v;
                                std::memcpy(&v, static_cast<const char*>(m.pData) + at, 4);
                                const bool whole = d.ByteWidth <= 96 || (g_inImagespace && d.ByteWidth <= 1024);
                                if (whole || (v >= 0.25f && v <= 0.75f) || (v >= 1.3f && v <= 4.0f)) { text += std::format(" +{} {:.4f}", at, v); ++shown; }
                            }
                            a_ctx->Unmap(staging, 0);
                        }
                        staging->Release();
                    }
                    b->Release();
                }
            }
            // Every bound vertex stream's first three vertices of the draw, as 16-bit words (the screen shapes are packed halves), through a
            // boxed copy: the game's vertex buffers can be 128 MB. An indexed draw's indices are read first, then the vertices they name.
            UINT indices[3]{ 0, 1, 2 };
            if (g_drawIndexedNow) {
                ID3D11Buffer* ib = nullptr;
                DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
                UINT ibOffset = 0;
                a_ctx->IAGetIndexBuffer(&ib, &format, &ibOffset);
                if (ib) {
                    const UINT size = format == DXGI_FORMAT_R32_UINT ? 4 : 2;
                    D3D11_BUFFER_DESC d{};
                    ib->GetDesc(&d);
                    D3D11_BUFFER_DESC sd{};
                    sd.ByteWidth = 16;
                    sd.Usage = D3D11_USAGE_STAGING;
                    sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                    ID3D11Buffer* staging = nullptr;
                    const UINT from = ibOffset + g_drawFirstIndex * size;
                    if (from + 3 * size <= d.ByteWidth && SUCCEEDED(g_device->CreateBuffer(&sd, nullptr, &staging))) {
                        const D3D11_BOX box{ from, 0, 0, from + 3 * size, 1, 1 };
                        a_ctx->CopySubresourceRegion(staging, 0, 0, 0, 0, ib, 0, &box);
                        D3D11_MAPPED_SUBRESOURCE m{};
                        if (SUCCEEDED(a_ctx->Map(staging, 0, D3D11_MAP_READ, 0, &m))) {
                            for (int i = 0; i < 3; ++i) {
                                if (size == 4) std::memcpy(&indices[i], static_cast<const char*>(m.pData) + 4 * i, 4);
                                else { std::uint16_t w; std::memcpy(&w, static_cast<const char*>(m.pData) + 2 * i, 2); indices[i] = w; }
                            }
                            a_ctx->Unmap(staging, 0);
                        }
                        staging->Release();
                    }
                    ib->Release();
                }
                text += std::format(" | indexed from {} base {}: indices {} {} {}", g_drawFirstIndex, g_drawBase, indices[0], indices[1], indices[2]);
            } else {
                text += std::format(" | from vertex {}", g_drawBase);
            }
            ID3D11Buffer* vbs[4]{};
            UINT strides[4]{}, offsets[4]{};
            a_ctx->IAGetVertexBuffers(0, 4, vbs, strides, offsets);
            for (int slot = 0; slot < 4; ++slot) {
                ID3D11Buffer* const vb = vbs[slot];
                if (!vb) continue;
                D3D11_BUFFER_DESC d{};
                vb->GetDesc(&d);
                const UINT stride = std::max(strides[slot], 2u);
                text += std::format(" | vb{} {} stride {} offset {}:", slot, d.ByteWidth, strides[slot], offsets[slot]);
                for (int i = 0; i < 3; ++i) {
                    const INT64 vertex = static_cast<INT64>(g_drawBase) + indices[i];
                    const INT64 from = static_cast<INT64>(offsets[slot]) + vertex * stride;
                    const UINT bytes = std::min(stride, 32u);
                    if (vertex < 0 || from + bytes > d.ByteWidth) { text += " ?"; continue; }
                    D3D11_BUFFER_DESC sd{};
                    sd.ByteWidth = 32;
                    sd.Usage = D3D11_USAGE_STAGING;
                    sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                    ID3D11Buffer* staging = nullptr;
                    if (FAILED(g_device->CreateBuffer(&sd, nullptr, &staging))) continue;
                    const D3D11_BOX box{ static_cast<UINT>(from), 0, 0, static_cast<UINT>(from) + bytes, 1, 1 };
                    a_ctx->CopySubresourceRegion(staging, 0, 0, 0, 0, vb, 0, &box);
                    D3D11_MAPPED_SUBRESOURCE m{};
                    if (SUCCEEDED(a_ctx->Map(staging, 0, D3D11_MAP_READ, 0, &m))) {
                        text += " [";
                        for (UINT at = 0; at + 2 <= bytes; at += 2) {
                            std::uint16_t w;
                            std::memcpy(&w, static_cast<const char*>(m.pData) + at, 2);
                            text += std::format("{}{:04x}", at ? " " : "", w);
                        }
                        text += "]";
                        a_ctx->Unmap(staging, 0);
                    }
                    staging->Release();
                }
                vb->Release();
            }
            return text;
        }

        std::string Reads(ID3D11DeviceContext* a_ctx)
        {
            ID3D11ShaderResourceView* views[16]{};
            a_ctx->PSGetShaderResources(0, 16, views);
            std::string text;
            for (int i = 0; i < 16; ++i) {
                if (!views[i]) continue;
                ID3D11Resource* resource = nullptr;
                views[i]->GetResource(&resource);
                ID3D11Texture2D* texture = nullptr;
                D3D11_TEXTURE2D_DESC desc{};
                if (resource && SUCCEEDED(resource->QueryInterface(IID_PPV_ARGS(&texture)))) {
                    texture->GetDesc(&desc);
                    texture->Release();
                    text += std::format(" t{} {:x} {}x{} f{}", i, reinterpret_cast<std::uintptr_t>(resource) & 0xffff, desc.Width, desc.Height, static_cast<int>(desc.Format));
                    // Its value at the traced pixel, scaled to its size: only a texture of one array slice and sample, not depth.
                    const bool depthFormat = desc.Format == DXGI_FORMAT_R24G8_TYPELESS || desc.Format == DXGI_FORMAT_R32G8X24_TYPELESS || desc.Format == DXGI_FORMAT_R32_TYPELESS || desc.Format == DXGI_FORMAT_R16_TYPELESS;
                    // Block-compressed formats (BC1 to BC5, BC6H, BC7) can't be copied a texel at a time.
                    const bool blocks = (desc.Format >= DXGI_FORMAT_BC1_TYPELESS && desc.Format <= DXGI_FORMAT_BC5_SNORM) || (desc.Format >= DXGI_FORMAT_BC6H_TYPELESS && desc.Format <= DXGI_FORMAT_BC7_UNORM_SRGB);
                    if (g_w && desc.SampleDesc.Count == 1 && desc.ArraySize == 1 && !depthFormat && !blocks)
                        if (auto* watched = Find(g_reads, resource, desc, false)) {
                            bool moved = false;
                            if (Sample(a_ctx, *watched, false, moved)) text += "=" + Hex(*watched);
                        }
                } else {
                    text += std::format(" t{} buffer", i);
                }
                if (resource) resource->Release();
                views[i]->Release();
            }
            return text.empty() ? std::string{ " nothing" } : text;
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
                    if (EyeSized(desc)) {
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
                    if (EyeSized(desc)) {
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
                REX::INFO("pixeltrace: draw {} in {}: colour {} depth {}; {} indices x{}, ps {:x} targets bound {:x} write masks {:x} {:x} {:x} {:x} blend {}; reads{}", g_drawIndex, threadtrace::CurrentStage(), colourText, depthText, a_count, a_instances,
                    reinterpret_cast<std::uintptr_t>(pixelShader) & 0xffffff, bound, blend.RenderTarget[0].RenderTargetWriteMask, blend.RenderTarget[1].RenderTargetWriteMask, blend.RenderTarget[2].RenderTargetWriteMask, blend.RenderTarget[3].RenderTargetWriteMask, blend.RenderTarget[0].BlendEnable ? 1 : 0,
                    Reads(a_ctx));
                if (g_ratioFloats) REX::INFO("pixeltrace: draw {}'s constants:{}", g_drawIndex, RatioFloats(a_ctx));
                if (pixelShader) pixelShader->Release();
            }
            for (auto* target : targets) { if (target) target->Release(); }
            if (depth) depth->Release();
        }
        void STDMETHODCALLTYPE HookedDrawIndexed(ID3D11DeviceContext* a_ctx, UINT a_count, UINT a_start, INT a_base)
        {
            g_drawIndexed(a_ctx, a_count, a_start, a_base);
            g_drawIndexedNow = true; g_drawFirstIndex = a_start; g_drawBase = a_base;
            AfterDraw(a_ctx, a_count, 1);
        }
        void STDMETHODCALLTYPE HookedDraw(ID3D11DeviceContext* a_ctx, UINT a_count, UINT a_start)
        {
            g_draw(a_ctx, a_count, a_start);
            g_drawIndexedNow = false; g_drawBase = static_cast<INT>(a_start);
            AfterDraw(a_ctx, a_count, 1);
        }
        void STDMETHODCALLTYPE HookedDrawIndexedInstanced(ID3D11DeviceContext* a_ctx, UINT a_count, UINT a_instances, UINT a_start, INT a_base, UINT a_first)
        {
            g_drawIndexedInstanced(a_ctx, a_count, a_instances, a_start, a_base, a_first);
            g_drawIndexedNow = true; g_drawFirstIndex = a_start; g_drawBase = a_base;
            AfterDraw(a_ctx, a_count, a_instances);
        }
        void STDMETHODCALLTYPE HookedDrawInstanced(ID3D11DeviceContext* a_ctx, UINT a_count, UINT a_instances, UINT a_start, UINT a_first)
        {
            g_drawInstanced(a_ctx, a_count, a_instances, a_start, a_first);
            g_drawIndexedNow = false; g_drawBase = static_cast<INT>(a_start);
            AfterDraw(a_ctx, a_count, a_instances);
        }
        void STDMETHODCALLTYPE HookedDispatch(ID3D11DeviceContext* a_ctx, UINT a_x, UINT a_y, UINT a_z)
        {
            g_dispatch(a_ctx, a_x, a_y, a_z);
            AfterDispatch(a_ctx, a_x, a_y, a_z);
        }
        void Finish()
        {
            g_tracing = false;
            g_inImagespace = false;
            g_done[g_tracingEye] = true;
            REX::INFO("pixeltrace: eye {} ends after {} draws and dispatches", g_tracingEye, g_drawIndex);
            g_tracingEye = -1;
        }
    }

    void Install(ID3D11Device* a_device, ID3D11DeviceContext* a_context)
    {
        std::string spec = GetSettings().pixelTrace;
        std::replace(spec.begin(), spec.end(), ';', ',');
        if (spec.empty() || !a_device || !a_context) return;
        int eye = 0, x = 0, y = 0, through = 0, ratios = 0;
        char wait[16]{};
        const int got = std::sscanf(spec.c_str(), "%d,%d,%d,%15[^,],%d,%d", &eye, &x, &y, wait, &through, &ratios);
        if (got < 4 || eye < 0 || eye > 2 || x < 0 || y < 0) { REX::ERROR("pixeltrace: sPixelTrace wants eye,x,y,wait[,through]: {}", spec); return; }
        g_device = a_device;
        g_eye = eye;
        g_x = static_cast<UINT>(x);
        g_y = static_cast<UINT>(y);
        g_atDump = std::string_view{ wait } == "dump";
        if (!g_atDump && std::sscanf(wait, "%d", &g_framesLeft) != 1) { REX::ERROR("pixeltrace: the wait is a frame count or 'dump': {}", spec); return; }
        g_through = got >= 5 && through != 0;
        g_everySize = got >= 5 && through == 2;
        g_ratioFloats = got == 6 && ratios != 0;
        // ID3D11DeviceContext's vtable (d3d11.h's C interface order): DrawIndexed 12, Draw 13, DrawIndexedInstanced 20, DrawInstanced 21,
        // Dispatch 41.
        auto** table = *reinterpret_cast<void***>(a_context);
        DWORD protect = 0;
        if (!VirtualProtect(table + 12, 30 * sizeof(void*), PAGE_READWRITE, &protect)) { REX::ERROR("pixeltrace: the vtable can't be written"); return; }
        g_drawIndexed = reinterpret_cast<DrawIndexedFn>(table[12]);
        table[12] = reinterpret_cast<void*>(&HookedDrawIndexed);
        g_draw = reinterpret_cast<DrawFn>(table[13]);
        table[13] = reinterpret_cast<void*>(&HookedDraw);
        g_drawIndexedInstanced = reinterpret_cast<DrawIndexedInstancedFn>(table[20]);
        table[20] = reinterpret_cast<void*>(&HookedDrawIndexedInstanced);
        g_drawInstanced = reinterpret_cast<DrawInstancedFn>(table[21]);
        table[21] = reinterpret_cast<void*>(&HookedDrawInstanced);
        g_dispatch = reinterpret_cast<DispatchFn>(table[41]);
        table[41] = reinterpret_cast<void*>(&HookedDispatch);
        VirtualProtect(table + 12, 30 * sizeof(void*), protect, &protect);
        g_on = true;
        REX::INFO("pixeltrace: eye {} pixel {},{} {}, {}", eye, x, y, g_atDump ? std::string{ "at the first dump frame" } : std::format("after {} frames", g_framesLeft),
            g_everySize ? "through image-space, every size watched in the world too" : g_through ? "through image-space" : "the world only");
    }

    void EyeBegin(int a_eye, bool a_dumpFrame, unsigned a_width, unsigned a_height)
    {
        if (!g_on || a_eye < 0 || a_eye > 1 || (g_eye != 2 && g_eye != a_eye) || g_done[a_eye] || g_tracing) return;
        if (g_atDump) {
            if (!a_dumpFrame) return;
        } else {
            const int counted = g_eye == 2 ? 0 : g_eye;   // both eyes: the left's frames are counted, the right follows it in the same frame
            if (a_eye == counted) {
                if (g_framesLeft > 0) { --g_framesLeft; return; }
            } else if (!g_done[counted]) return;
        }
        g_tracing = true;
        g_tracingEye = a_eye;
        g_drawIndex = 0;
        g_w = a_width;
        g_h = a_height;
        REX::INFO("pixeltrace: eye {} starts; {}x{} targets watched", a_eye, a_width, a_height);
    }

    void EyeEnd(int a_eye)
    {
        if (!g_tracing || a_eye != g_tracingEye) return;
        if (g_through) {
            g_inImagespace = true;
            REX::INFO("pixeltrace: eye {}'s world done after {} draws and dispatches; its image-space next, every target watched at the pixel scaled to its size", a_eye, g_drawIndex);
            return;
        }
        Finish();
    }

    void ImagespaceEnd(int a_eye)
    {
        if (!g_tracing || a_eye != g_tracingEye || !g_through) return;
        Finish();
    }
}
