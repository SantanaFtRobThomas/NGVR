// SinglePassCopy.cpp - see SinglePassCopy.h.
#include "SinglePassCopy.h"
#include "SavedDraw.h"
#include "ShaderCompile.h"

#include <windows.h>
#include <d3d11.h>

#include <cstring>
#include <vector>
#include <format>
#include <unordered_map>

namespace ngvr::spcopy
{
    namespace
    {
        constexpr const char* kHlsl = R"(
Texture2D<float> depthIn : register(t0);
Texture2D<uint2> stencilIn : register(t1);
cbuffer Copy : register(b0) { int2 g_from; uint g_bit; uint g_pad; };
float4 VSMain(uint id : SV_VertexID) : SV_Position
{
    float2 uv = float2((id << 1) & 2, id & 2);
    return float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
}
// the source's depth at this pixel moved by g_from
float PSDepth(float4 pos : SV_Position) : SV_Depth
{
    return depthIn.Load(int3(int2(pos.xy) + g_from, 0));
}
// kept only where the source's stencil has g_bit
void PSStencil(float4 pos : SV_Position)
{
    if ((stencilIn.Load(int3(int2(pos.xy) + g_from, 0)).y & g_bit) == 0) discard;
}
)";

        struct Kit
        {
            bool ready = false, failed = false;
            ID3D11VertexShader* vs = nullptr;
            ID3D11PixelShader* psDepth = nullptr;
            ID3D11PixelShader* psStencil = nullptr;
            ID3D11DepthStencilState* depthAll = nullptr;       // depth always written; the stencil replaced by the reference (0)
            ID3D11DepthStencilState* stencilBit[8]{};          // no depth; the stencil replaced by the reference (ff) under one bit's mask
            ID3D11RasterizerState* raster = nullptr;
            ID3D11BlendState* blend = nullptr;
            ID3D11Buffer* cb = nullptr;
        };
        Kit g_kit;
        struct Views { ID3D11ShaderResourceView* depth = nullptr; ID3D11ShaderResourceView* stencil = nullptr; };
        std::unordered_map<ID3D11Texture2D*, Views> g_views;   // a source's two views; textures NGVR or the game keeps for their life

        bool Make(ID3D11Device* a_device)
        {
            if (g_kit.ready) return true;
            if (g_kit.failed) return false;
            g_kit.failed = true;
            auto* lib = LoadLibraryW(L"d3dcompiler_47.dll");
            auto compile = lib ? reinterpret_cast<shader::D3DCompileFn>(GetProcAddress(lib, "D3DCompile")) : nullptr;
            if (!compile) { REX::ERROR("single pass: d3dcompiler_47.dll / D3DCompile not found: no copies"); return false; }
            auto* vs = shader::Compile(compile, kHlsl, "ngvr_spcopy", "VSMain", "vs_5_0", "single pass");
            auto* ps = shader::Compile(compile, kHlsl, "ngvr_spcopy", "PSDepth", "ps_5_0", "single pass");
            auto* pst = shader::Compile(compile, kHlsl, "ngvr_spcopy", "PSStencil", "ps_5_0", "single pass");
            bool ok = vs && ps && pst &&
                      SUCCEEDED(a_device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &g_kit.vs)) &&
                      SUCCEEDED(a_device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &g_kit.psDepth)) &&
                      SUCCEEDED(a_device->CreatePixelShader(pst->GetBufferPointer(), pst->GetBufferSize(), nullptr, &g_kit.psStencil));
            for (auto* b : { vs, ps, pst }) if (b) b->Release();
            D3D11_DEPTH_STENCIL_DESC d{};
            d.DepthEnable = TRUE;
            d.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
            d.DepthFunc = D3D11_COMPARISON_ALWAYS;
            d.StencilEnable = TRUE;
            d.StencilReadMask = 0xFF;
            d.StencilWriteMask = 0xFF;
            d.FrontFace = { D3D11_STENCIL_OP_REPLACE, D3D11_STENCIL_OP_REPLACE, D3D11_STENCIL_OP_REPLACE, D3D11_COMPARISON_ALWAYS };
            d.BackFace = d.FrontFace;
            ok = ok && SUCCEEDED(a_device->CreateDepthStencilState(&d, &g_kit.depthAll));
            for (int b = 0; b < 8 && ok; ++b) {
                D3D11_DEPTH_STENCIL_DESC s = d;
                s.DepthEnable = FALSE;
                s.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
                s.StencilWriteMask = static_cast<UINT8>(1u << b);
                ok = SUCCEEDED(a_device->CreateDepthStencilState(&s, &g_kit.stencilBit[b]));
            }
            D3D11_RASTERIZER_DESC r{};
            r.FillMode = D3D11_FILL_SOLID;
            r.CullMode = D3D11_CULL_NONE;
            r.DepthClipEnable = TRUE;
            ok = ok && SUCCEEDED(a_device->CreateRasterizerState(&r, &g_kit.raster));
            D3D11_BLEND_DESC bd{};
            bd.RenderTarget[0].RenderTargetWriteMask = 0;
            ok = ok && SUCCEEDED(a_device->CreateBlendState(&bd, &g_kit.blend));
            D3D11_BUFFER_DESC cd{};
            cd.ByteWidth = 16;
            cd.Usage = D3D11_USAGE_DYNAMIC;
            cd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            cd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            ok = ok && SUCCEEDED(a_device->CreateBuffer(&cd, nullptr, &g_kit.cb));
            g_kit.ready = ok;
            g_kit.failed = !ok;
            REX::INFO("single pass: the depth and stencil copy {}", ok ? "made" : "FAILED");
            return ok;
        }

        Views* ViewsOf(ID3D11Device* a_device, ID3D11Texture2D* a_tex)
        {
            if (const auto it = g_views.find(a_tex); it != g_views.end()) return it->second.depth ? &it->second : nullptr;
            Views v;
            D3D11_TEXTURE2D_DESC t{};
            a_tex->GetDesc(&t);
            if (t.Format == DXGI_FORMAT_R24G8_TYPELESS && (t.BindFlags & D3D11_BIND_SHADER_RESOURCE) && t.SampleDesc.Count == 1) {
                D3D11_SHADER_RESOURCE_VIEW_DESC s{};
                s.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
                s.Texture2D.MipLevels = 1;
                s.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
                const bool depth = SUCCEEDED(a_device->CreateShaderResourceView(a_tex, &s, &v.depth));
                s.Format = DXGI_FORMAT_X24_TYPELESS_G8_UINT;
                const bool stencil = SUCCEEDED(a_device->CreateShaderResourceView(a_tex, &s, &v.stencil));
                if (!depth || !stencil) { d3d::Drop(v.depth); d3d::Drop(v.stencil); }
            }
            REX::INFO("single pass: depth {:p} ({}x{}, format {}, bind {:#x}) {} as a copy's source", static_cast<void*>(a_tex), t.Width, t.Height, static_cast<int>(t.Format),
                t.BindFlags, v.depth ? "read" : "can't be read");
            g_views[a_tex] = v;
            return v.depth ? &g_views[a_tex] : nullptr;
        }
    }

    // Bytes a pixel for the formats a G-buffer and its depth use; 0 for others.
    int FormatBytes(DXGI_FORMAT a_format)
    {
        switch (a_format) {
        case DXGI_FORMAT_R8G8B8A8_TYPELESS: case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: case DXGI_FORMAT_R8G8B8A8_UINT:
        case DXGI_FORMAT_R8G8B8A8_SNORM: case DXGI_FORMAT_R8G8B8A8_SINT: case DXGI_FORMAT_B8G8R8A8_TYPELESS: case DXGI_FORMAT_B8G8R8A8_UNORM:
        case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: case DXGI_FORMAT_B8G8R8X8_UNORM: case DXGI_FORMAT_R10G10B10A2_TYPELESS: case DXGI_FORMAT_R10G10B10A2_UNORM:
        case DXGI_FORMAT_R10G10B10A2_UINT: case DXGI_FORMAT_R11G11B10_FLOAT: case DXGI_FORMAT_R16G16_TYPELESS: case DXGI_FORMAT_R16G16_FLOAT:
        case DXGI_FORMAT_R16G16_UNORM: case DXGI_FORMAT_R16G16_UINT: case DXGI_FORMAT_R16G16_SNORM: case DXGI_FORMAT_R16G16_SINT:
        case DXGI_FORMAT_R32_TYPELESS: case DXGI_FORMAT_R32_FLOAT: case DXGI_FORMAT_R32_UINT: case DXGI_FORMAT_R32_SINT: case DXGI_FORMAT_R24G8_TYPELESS:
        case DXGI_FORMAT_D24_UNORM_S8_UINT: case DXGI_FORMAT_R24_UNORM_X8_TYPELESS: case DXGI_FORMAT_D32_FLOAT:
            return 4;
        case DXGI_FORMAT_R16G16B16A16_TYPELESS: case DXGI_FORMAT_R16G16B16A16_FLOAT: case DXGI_FORMAT_R16G16B16A16_UNORM: case DXGI_FORMAT_R16G16B16A16_UINT:
        case DXGI_FORMAT_R16G16B16A16_SNORM: case DXGI_FORMAT_R16G16B16A16_SINT: case DXGI_FORMAT_R32G32_TYPELESS: case DXGI_FORMAT_R32G32_FLOAT:
        case DXGI_FORMAT_R32G32_UINT: case DXGI_FORMAT_R32G32_SINT: case DXGI_FORMAT_R32G8X24_TYPELESS: case DXGI_FORMAT_D32_FLOAT_S8X24_UINT:
        case DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS:
            return 8;
        case DXGI_FORMAT_R8G8_TYPELESS: case DXGI_FORMAT_R8G8_UNORM: case DXGI_FORMAT_R8G8_UINT: case DXGI_FORMAT_R8G8_SNORM: case DXGI_FORMAT_R8G8_SINT:
        case DXGI_FORMAT_R16_TYPELESS: case DXGI_FORMAT_R16_FLOAT: case DXGI_FORMAT_R16_UNORM: case DXGI_FORMAT_R16_UINT: case DXGI_FORMAT_R16_SNORM:
        case DXGI_FORMAT_R16_SINT: case DXGI_FORMAT_D16_UNORM:
            return 2;
        case DXGI_FORMAT_R8_TYPELESS: case DXGI_FORMAT_R8_UNORM: case DXGI_FORMAT_R8_UINT: case DXGI_FORMAT_R8_SNORM: case DXGI_FORMAT_R8_SINT:
            return 1;
        default:
            return 0;
        }
    }
    // How CompareTarget reads a format's components.
    singlepass::Kind KindOf(DXGI_FORMAT a_format)
    {
        switch (a_format) {
        case DXGI_FORMAT_R16G16_FLOAT: case DXGI_FORMAT_R16G16B16A16_FLOAT: case DXGI_FORMAT_R16_FLOAT:
            return singlepass::Kind::Half;
        case DXGI_FORMAT_R16G16_UNORM: case DXGI_FORMAT_R16G16_UINT: case DXGI_FORMAT_R16G16_TYPELESS: case DXGI_FORMAT_R16G16B16A16_UNORM:
        case DXGI_FORMAT_R16G16B16A16_UINT: case DXGI_FORMAT_R16G16B16A16_TYPELESS: case DXGI_FORMAT_R16_UNORM: case DXGI_FORMAT_R16_UINT: case DXGI_FORMAT_R16_TYPELESS:
            return singlepass::Kind::Unorm16;
        case DXGI_FORMAT_R32_FLOAT: case DXGI_FORMAT_R32G32_FLOAT:
            return singlepass::Kind::Float32;
        default:
            return singlepass::Kind::Bytes;
        }
    }
    bool Depth24(DXGI_FORMAT a_format) { return a_format == DXGI_FORMAT_R24G8_TYPELESS || a_format == DXGI_FORMAT_D24_UNORM_S8_UINT || a_format == DXGI_FORMAT_R24_UNORM_X8_TYPELESS; }

    ID3D11Texture2D* TextureOf(ID3D11View* a_view)
    {
        ID3D11Resource* res = nullptr;
        a_view->GetResource(&res);
        ID3D11Texture2D* tex = nullptr;
        if (res) { res->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&tex)); res->Release(); }
        return tex;
    }

    // A texture's pixels, row after row with no padding.
    bool ReadBack(ID3D11DeviceContext* a_ctx, ID3D11Device* a_device, ID3D11Texture2D* a_tex, int a_bytes, std::vector<std::uint8_t>& a_out, std::size_t& a_pitch)
    {
        D3D11_TEXTURE2D_DESC d{};
        a_tex->GetDesc(&d);
        d.Usage = D3D11_USAGE_STAGING; d.BindFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; d.MiscFlags = 0;
        ID3D11Texture2D* staging = nullptr;
        if (FAILED(a_device->CreateTexture2D(&d, nullptr, &staging)) || !staging) return false;
        a_ctx->CopyResource(staging, a_tex);
        D3D11_MAPPED_SUBRESOURCE m{};
        const bool ok = SUCCEEDED(a_ctx->Map(staging, 0, D3D11_MAP_READ, 0, &m));
        if (ok) {
            a_pitch = static_cast<std::size_t>(d.Width) * a_bytes;
            a_out.resize(a_pitch * d.Height);
            for (UINT y = 0; y < d.Height; ++y) std::memcpy(a_out.data() + y * a_pitch, static_cast<const std::uint8_t*>(m.pData) + static_cast<std::size_t>(y) * m.RowPitch, a_pitch);
            a_ctx->Unmap(staging, 0);
        }
        staging->Release();
        return ok;
    }

    bool CanCopyFrom(ID3D11Device* a_device, ID3D11Texture2D* a_from) { return a_device && a_from && Make(a_device) && ViewsOf(a_device, a_from); }

    bool CopyDepth(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_from, ID3D11DepthStencilView* a_to, int a_fromX, int a_toX, int a_width, int a_height, unsigned a_bits)
    {
        if (!a_ctx || !a_from || !a_to) return false;
        ID3D11Device* device = nullptr;
        a_ctx->GetDevice(&device);
        if (!device) return false;
        const bool made = Make(device);
        Views* views = made ? ViewsOf(device, a_from) : nullptr;
        device->Release();
        if (!views) return false;
        d3d::SavedDraw saved(a_ctx);
        auto put = [&](unsigned a_bit) {
            D3D11_MAPPED_SUBRESOURCE m{};
            if (FAILED(a_ctx->Map(g_kit.cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return false;
            const int data[4]{ a_fromX - a_toX, 0, static_cast<int>(a_bit), 0 };
            std::memcpy(m.pData, data, sizeof data);
            a_ctx->Unmap(g_kit.cb, 0);
            return true;
        };
        a_ctx->OMSetRenderTargets(0, nullptr, a_to);
        D3D11_VIEWPORT vp{ static_cast<float>(a_toX), 0, static_cast<float>(a_width), static_cast<float>(a_height), 0, 1 };
        a_ctx->RSSetViewports(1, &vp);
        a_ctx->IASetInputLayout(nullptr);
        a_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        a_ctx->VSSetShader(g_kit.vs, nullptr, 0);
        a_ctx->GSSetShader(nullptr, nullptr, 0);
        a_ctx->HSSetShader(nullptr, nullptr, 0);
        a_ctx->DSSetShader(nullptr, nullptr, 0);
        a_ctx->RSSetState(g_kit.raster);
        const float factor[4]{};
        a_ctx->OMSetBlendState(g_kit.blend, factor, 0xffffffff);
        ID3D11ShaderResourceView* srv[2]{ views->depth, views->stencil };
        a_ctx->PSSetShaderResources(0, 2, srv);
        a_ctx->PSSetConstantBuffers(0, 1, &g_kit.cb);
        if (!put(0)) return false;
        a_ctx->PSSetShader(g_kit.psDepth, nullptr, 0);
        a_ctx->OMSetDepthStencilState(g_kit.depthAll, 0);
        a_ctx->Draw(3, 0);
        a_ctx->PSSetShader(g_kit.psStencil, nullptr, 0);
        for (int b = 0; b < 8; ++b) {
            if (!(a_bits >> b & 1)) continue;
            if (!put(1u << b)) return false;
            a_ctx->OMSetDepthStencilState(g_kit.stencilBit[b], 0xFF);
            a_ctx->Draw(3, 0);
        }
        return true;
    }
}
