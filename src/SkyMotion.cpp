// SkyMotion.cpp - see SkyMotion.h.
#include "SkyMotion.h"
#include "SavedDraw.h"

#include <cstring>
#include <d3d11.h>
#include "ShaderCompile.h"
#include <d3dcompiler.h>
#undef ERROR

namespace ngvr::skymotion
{
    namespace
    {
        using d3d::Drop;
        const char* kHlsl = R"(
cbuffer Sky : register(b0)
{
    float4 r0, r1, r2, r3;   // this eye's clip space to a frame ago's, row major for row vectors
    float4 info;             // x, y: the drawn corner's size in pixels; z: the far plane's depth; w: 1 if depth runs from 1 near to 0 far
};
Texture2D<float> depth : register(t0);

float4 VSMain(uint id : SV_VertexID) : SV_Position
{
    float2 uv = float2((id << 1) & 2, id & 2);
    return float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
}

// The sky is cleared to the far plane's depth exactly (1.0 in ngD1's dump; the farthest ground 0.99993), so only it passes. Its motion:
// where a point at infinity seen there now was a frame ago, less where it is, in fractions of the drawn picture, as the game's are.
float2 PSSky(float4 pos : SV_Position) : SV_Target
{
    float d = depth.Load(int3(pos.xy, 0));
    if (info.w > 0 ? d > info.z : d < info.z) discard;
    float2 uv = pos.xy / info.xy;
    float4 c = float4(uv.x * 2 - 1, 1 - uv.y * 2, info.z, 1);
    float4 p = c.x * r0 + c.y * r1 + c.z * r2 + c.w * r3;
    float2 prev = float2((p.x / p.w + 1) * 0.5, (1 - p.y / p.w) * 0.5);
    return prev - uv;
}
)";

        using shader::D3DCompileFn;

        struct Constants
        {
            float rows[16];
            float info[4];
        };

        ID3D11VertexShader*       g_vs = nullptr;
        ID3D11PixelShader*        g_ps = nullptr;
        ID3D11Buffer*             g_cb = nullptr;
        ID3D11RasterizerState*    g_raster = nullptr;
        ID3D11DepthStencilState*  g_depthOff = nullptr;
        ID3D11BlendState*         g_blendOff = nullptr;
        bool                      g_ready = false;
        bool                      g_failed = false;
        // Views of the game's targets, made once for each texture they're of.
        ID3D11Texture2D*          g_motionTex = nullptr;
        ID3D11RenderTargetView*   g_motionRtv = nullptr;
        ID3D11Texture2D*          g_depthTex = nullptr;
        ID3D11ShaderResourceView* g_depthSrv = nullptr;
        ID3D11Texture2D*          g_depthCopy = nullptr;   // when the depth itself can't be read: a copy of it that can

        bool Init(ID3D11Device* a_device)
        {
            if (g_ready) return true;
            if (g_failed) return false;
            g_failed = true;   // until it's done
            auto* lib = REX::W32::LoadLibraryW(L"d3dcompiler_47.dll");
            auto compile = lib ? reinterpret_cast<D3DCompileFn>(REX::W32::GetProcAddress(lib, "D3DCompile")) : nullptr;
            if (!compile) { REX::ERROR("sky motion: d3dcompiler_47.dll / D3DCompile not found; off ([DLSS] bSkyCameraMotion)"); return false; }
            auto* vs = shader::Compile(compile, kHlsl, "ngvr_skymotion", "VSMain", "vs_5_0", "sky motion");
            auto* ps = shader::Compile(compile, kHlsl, "ngvr_skymotion", "PSSky", "ps_5_0", "sky motion");
            bool ok = vs && ps &&
                      SUCCEEDED(a_device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &g_vs)) &&
                      SUCCEEDED(a_device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &g_ps));
            for (auto* b : { vs, ps }) if (b) b->Release();
            D3D11_BUFFER_DESC bd{};
            bd.ByteWidth = sizeof(Constants); bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            ok = ok && SUCCEEDED(a_device->CreateBuffer(&bd, nullptr, &g_cb));
            D3D11_RASTERIZER_DESC rd{};
            rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
            ok = ok && SUCCEEDED(a_device->CreateRasterizerState(&rd, &g_raster));
            D3D11_DEPTH_STENCIL_DESC dd{};
            dd.DepthEnable = FALSE; dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO; dd.DepthFunc = D3D11_COMPARISON_ALWAYS;
            ok = ok && SUCCEEDED(a_device->CreateDepthStencilState(&dd, &g_depthOff));
            D3D11_BLEND_DESC bld{};
            bld.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
            ok = ok && SUCCEEDED(a_device->CreateBlendState(&bld, &g_blendOff));
            REX::INFO("sky motion: {} ([DLSS] bSkyCameraMotion)", ok ? "shaders ready" : "creating its shaders or states FAILED; off");
            g_ready = ok;
            g_failed = !ok;
            return ok;
        }

        // The format a shader reads a depth texture's depth through.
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

        // A typeless format of the same layout, for a copy that's read: a typed depth format takes no shader view.
        DXGI_FORMAT Typeless(DXGI_FORMAT a_f)
        {
            switch (a_f) {
            case DXGI_FORMAT_D24_UNORM_S8_UINT: return DXGI_FORMAT_R24G8_TYPELESS;
            case DXGI_FORMAT_D32_FLOAT: return DXGI_FORMAT_R32_TYPELESS;
            case DXGI_FORMAT_D32_FLOAT_S8X24_UINT: return DXGI_FORMAT_R32G8X24_TYPELESS;
            default: return a_f;
            }
        }

        bool Views(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_motion, ID3D11Texture2D* a_depth, bool& a_copyDepth)
        {
            if (g_motionTex != a_motion || !g_motionRtv) {
                Drop(g_motionRtv);
                g_motionTex = nullptr;
                if (FAILED(a_device->CreateRenderTargetView(a_motion, nullptr, &g_motionRtv))) return false;
                g_motionTex = a_motion;
            }
            D3D11_TEXTURE2D_DESC d{};
            a_depth->GetDesc(&d);
            a_copyDepth = !(d.BindFlags & D3D11_BIND_SHADER_RESOURCE);
            if (g_depthTex != a_depth || !g_depthSrv) {
                Drop(g_depthSrv); Drop(g_depthCopy);
                g_depthTex = nullptr;
                const DXGI_FORMAT read = ReadFormat(d.Format);
                if (read == DXGI_FORMAT_UNKNOWN || d.SampleDesc.Count != 1) return false;
                ID3D11Texture2D* source = a_depth;
                if (a_copyDepth) {
                    D3D11_TEXTURE2D_DESC c = d;
                    c.Format = Typeless(d.Format); c.BindFlags = D3D11_BIND_SHADER_RESOURCE; c.MiscFlags = 0; c.CPUAccessFlags = 0; c.Usage = D3D11_USAGE_DEFAULT;
                    if (FAILED(a_device->CreateTexture2D(&c, nullptr, &g_depthCopy))) return false;
                    source = g_depthCopy;
                }
                D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
                sd.Format = read; sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sd.Texture2D.MipLevels = 1;
                if (FAILED(a_device->CreateShaderResourceView(source, &sd, &g_depthSrv))) { Drop(g_depthCopy); return false; }
                g_depthTex = a_depth;
            }
            if (a_copyDepth) a_ctx->CopyResource(g_depthCopy, a_depth);
            return true;
        }

        void Draw(ID3D11DeviceContext* a_ctx, UINT a_w, UINT a_h)
        {
            d3d::SavedDraw saved(a_ctx);
            D3D11_VIEWPORT vp{};
            vp.Width = static_cast<float>(a_w); vp.Height = static_cast<float>(a_h); vp.MaxDepth = 1.0f;
            a_ctx->OMSetRenderTargets(1, &g_motionRtv, nullptr);
            a_ctx->RSSetViewports(1, &vp);
            a_ctx->IASetInputLayout(nullptr);
            a_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            a_ctx->VSSetShader(g_vs, nullptr, 0);
            a_ctx->GSSetShader(nullptr, nullptr, 0);
            a_ctx->HSSetShader(nullptr, nullptr, 0);
            a_ctx->DSSetShader(nullptr, nullptr, 0);
            a_ctx->PSSetShader(g_ps, nullptr, 0);
            a_ctx->PSSetConstantBuffers(0, 1, &g_cb);
            a_ctx->PSSetShaderResources(0, 1, &g_depthSrv);
            a_ctx->RSSetState(g_raster);
            a_ctx->OMSetDepthStencilState(g_depthOff, 0);
            const float factor[4]{};
            a_ctx->OMSetBlendState(g_blendOff, factor, 0xffffffff);
            a_ctx->Draw(3, 0);
        }
    }

    bool Apply(ID3D11Device* a_device, ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_motion, ID3D11Texture2D* a_depth, const float* a_clipToPrev,
        unsigned a_drawnW, unsigned a_drawnH, bool a_depthInverted)
    {
        if (!a_device || !a_ctx || !a_motion || !a_depth || !a_clipToPrev || !Init(a_device)) return false;
        D3D11_TEXTURE2D_DESC m{}, d{};
        a_motion->GetDesc(&m);
        a_depth->GetDesc(&d);
        static bool s_warned = false;
        if (m.Width != d.Width || m.Height != d.Height) {
            if (!s_warned) { s_warned = true; REX::WARN("sky motion: the motion vectors ({}x{}) and the depth ({}x{}) differ in size; off ([DLSS] bSkyCameraMotion)", m.Width, m.Height, d.Width, d.Height); }
            return false;
        }
        bool copied = false;
        if (!Views(a_device, a_ctx, a_motion, a_depth, copied)) {
            if (!s_warned) { s_warned = true; REX::WARN("sky motion: no view of the motion vectors (format {}) or the depth (format {}); off ([DLSS] bSkyCameraMotion)", static_cast<int>(m.Format), static_cast<int>(d.Format)); }
            return false;
        }
        static bool s_said = false;
        if (!s_said) {
            s_said = true;
            REX::INFO("sky motion: the sky's motion vectors made the camera's before DLSS, {}x{}, the depth (format {}) read {} ([DLSS] bSkyCameraMotion)", m.Width, m.Height,
                static_cast<int>(d.Format), copied ? "from a copy" : "as it is");
        }
        const UINT w = a_drawnW && a_drawnW <= m.Width ? a_drawnW : m.Width, h = a_drawnH && a_drawnH <= m.Height ? a_drawnH : m.Height;
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(a_ctx->Map(g_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return false;
        Constants c{};
        std::memcpy(c.rows, a_clipToPrev, sizeof c.rows);
        c.info[0] = static_cast<float>(w); c.info[1] = static_cast<float>(h); c.info[2] = a_depthInverted ? 0.0f : 1.0f; c.info[3] = a_depthInverted ? 1.0f : 0.0f;
        std::memcpy(mapped.pData, &c, sizeof c);
        a_ctx->Unmap(g_cb, 0);
        // Binding the motion vectors to draw nulls every view of them the game has bound to read (the ambient occlusion reads them in a
        // compute shader), and the game caches its binds: every pixel and compute shader view goes back after, past the eight SavedDraw keeps.
        constexpr UINT kSlots = D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT;
        ID3D11ShaderResourceView* psViews[kSlots]{};
        ID3D11ShaderResourceView* csViews[kSlots]{};
        a_ctx->PSGetShaderResources(0, kSlots, psViews);
        a_ctx->CSGetShaderResources(0, kSlots, csViews);
        Draw(a_ctx, w, h);
        a_ctx->PSSetShaderResources(0, kSlots, psViews);
        a_ctx->CSSetShaderResources(0, kSlots, csViews);
        for (auto* v : psViews) if (v) v->Release();
        for (auto* v : csViews) if (v) v->Release();
        return true;
    }
}
