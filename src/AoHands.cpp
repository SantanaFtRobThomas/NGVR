#include "AoHands.h"
#include "SavedDraw.h"

#include <d3d11.h>
#include "ShaderCompile.h"
#include <d3dcompiler.h>
#undef ERROR

namespace ngvr::aohands
{
    namespace
    {
        using d3d::Drop;
        const char* kHlsl = R"(
Texture2D<float> firstPerson : register(t0);   // the depth right after the first person's group: 1 where it didn't draw
Texture2D<float> shown       : register(t1);   // PSMark's mask: 1 where the first person is what's seen

float4 VSMain(uint id : SV_VertexID) : SV_Position
{
    float2 uv = float2((id << 1) & 2, id & 2);
    return float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
}

// Where the first person drew, its depth tested against the depth now (less or equal, not written): it passes where the first person
// is still what's seen, and fails where the world was drawn nearer since ([Stereo] bFirstPersonInWorld). The mask is 1 where it passes.
// 0 is left alone: with [Stereo] bBorrowRightEye the right eye's borrowed pixels are already at the near plane when the first person draws.
struct MarkOut { float mask : SV_Target0; float depth : SV_Depth; };
MarkOut PSMark(float4 pos : SV_Position)
{
    float f = firstPerson.Load(int3(pos.xy, 0));
    if (f <= 0 || f >= 1) discard;
    MarkOut o;
    o.mask = 1;
    o.depth = f;
    return o;
}
// The far plane in the mask, for the AO.
float PSHide(float4 pos : SV_Position) : SV_Depth
{
    if (shown.Load(int3(pos.xy, 0)) < 0.5) discard;
    return 1;
}
// [Stereo] bAoDepthView: the depth the AO is to see, into a texture of NGVR's own, the game's depth (t2) only read. The first person is
// what's seen where its kept depth is less than or equal to the depth now, as PSMark's test; there the far plane. PSAoDepthBorrowed also
// takes the right eye's borrowed depth (t3) where it has one, rounded to 24 bits as writing it into the game's depth did.
Texture2D<float> gameDepth : register(t2);
Texture2D<float> borrowed  : register(t3);
float FirstPersonHidden(int3 p, float d)
{
    float f = firstPerson.Load(p);
    return (f > 0 && f < 1 && f <= d) ? 1 : d;
}
float PSAoDepth(float4 pos : SV_Position) : SV_Target
{
    int3 p = int3(pos.xy, 0);
    return FirstPersonHidden(p, gameDepth.Load(p));
}
float PSAoDepthBorrowed(float4 pos : SV_Position) : SV_Target
{
    int3 p = int3(pos.xy, 0);
    float b = borrowed.Load(p);
    if (b <= 1.5) return round(saturate(b) * 16777215.0) / 16777215.0;
    return FirstPersonHidden(p, gameDepth.Load(p));
}
// And the first person's depth back after it.
float PSRestore(float4 pos : SV_Position) : SV_Depth
{
    int3 p = int3(pos.xy, 0);
    if (shown.Load(p) < 0.5) discard;
    return firstPerson.Load(p);
}
)";

        using shader::D3DCompileFn;

        ID3DBlob* Compile(D3DCompileFn a_compile, const char* a_entry, const char* a_target)
        {
            return shader::Compile(a_compile, kHlsl, "ngvr_aohands", a_entry, a_target, "ao hands");
        }

        // A copy of the main depth, made like it, readable as its depth.
        struct DepthCopy
        {
            ID3D11Texture2D*          tex = nullptr;
            ID3D11ShaderResourceView* srv = nullptr;
        };

        ID3D11Device*            g_device = nullptr;
        ID3D11VertexShader*      g_vs = nullptr;
        ID3D11PixelShader*       g_psMark = nullptr;
        ID3D11PixelShader*       g_psHide = nullptr;
        ID3D11PixelShader*       g_psRestore = nullptr;
        ID3D11RasterizerState*   g_raster = nullptr;
        ID3D11DepthStencilState* g_depthWrite = nullptr;    // always, written
        ID3D11DepthStencilState* g_depthTest = nullptr;     // less or equal, not written
        ID3D11BlendState*        g_blendOff = nullptr;
        DepthCopy                g_firstPerson;
        ID3D11Texture2D*         g_mask = nullptr;          // R8, the depth's size: 1 where the first person is what's seen
        ID3D11RenderTargetView*  g_maskRtv = nullptr;
        ID3D11ShaderResourceView* g_maskSrv = nullptr;
        ID3D11Texture2D*         g_dsvTex = nullptr;   // what the depth views view
        ID3D11DepthStencilView*  g_dsv = nullptr;
        ID3D11DepthStencilView*  g_dsvRead = nullptr;  // read-only depth and stencil
        ID3D11PixelShader*       g_psAoDepth = nullptr;
        ID3D11PixelShader*       g_psAoDepthBorrowed = nullptr;
        ID3D11Texture2D*         g_aoDepth = nullptr;  // [Stereo] bAoDepthView: R32 float, the depth the AO reads
        ID3D11RenderTargetView*  g_aoDepthRtv = nullptr;
        ID3D11ShaderResourceView* g_aoDepthSrv = nullptr;
        ID3D11Texture2D*         g_gameDepthTex = nullptr;   // what g_gameDepthSrv views
        ID3D11ShaderResourceView* g_gameDepthSrv = nullptr;  // the game's depth, R24_UNORM_X8
        bool                     g_hidden = false;     // Hide drew, so Restore will
        bool                     g_kept = false;       // g_firstPerson holds this eye's first person
        bool                     g_ready = false;
        bool                     g_failed = false;

        bool CopyOf(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth, DepthCopy& a_copy)
        {
            D3D11_TEXTURE2D_DESC d{};
            a_depth->GetDesc(&d);
            if (d.Format != DXGI_FORMAT_R24G8_TYPELESS || d.SampleDesc.Count != 1 || d.ArraySize != 1) {
                static bool s_warned = false;
                if (!s_warned) { s_warned = true; REX::WARN("ao hands: the main depth is format {} with {} samples; only single-sample R24G8 is handled", static_cast<int>(d.Format), d.SampleDesc.Count); }
                return false;
            }
            if (a_copy.tex) {
                D3D11_TEXTURE2D_DESC c{};
                a_copy.tex->GetDesc(&c);
                if (c.Width != d.Width || c.Height != d.Height) { Drop(a_copy.srv); Drop(a_copy.tex); }
            }
            if (!a_copy.tex) {
                D3D11_TEXTURE2D_DESC c{};
                c.Width = d.Width; c.Height = d.Height; c.MipLevels = 1; c.ArraySize = 1; c.Format = DXGI_FORMAT_R24G8_TYPELESS;
                c.SampleDesc.Count = 1; c.Usage = D3D11_USAGE_DEFAULT; c.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
                sd.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS; sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sd.Texture2D.MipLevels = 1;
                if (FAILED(g_device->CreateTexture2D(&c, nullptr, &a_copy.tex)) || FAILED(g_device->CreateShaderResourceView(a_copy.tex, &sd, &a_copy.srv))) {
                    Drop(a_copy.srv); Drop(a_copy.tex);
                    REX::ERROR("ao hands: a {}x{} depth copy can't be made", d.Width, d.Height);
                    return false;
                }
            }
            a_ctx->CopyResource(a_copy.tex, a_depth);
            return true;
        }

        // The full-screen triangle's state, the depth's size.
        void Prepare(ID3D11DeviceContext* a_ctx, const D3D11_TEXTURE2D_DESC& a_d)
        {
            D3D11_VIEWPORT vp{};
            vp.Width = static_cast<float>(a_d.Width); vp.Height = static_cast<float>(a_d.Height); vp.MaxDepth = 1.0f;
            a_ctx->RSSetViewports(1, &vp);
            a_ctx->IASetInputLayout(nullptr);
            a_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            a_ctx->VSSetShader(g_vs, nullptr, 0);
            a_ctx->GSSetShader(nullptr, nullptr, 0);
            a_ctx->HSSetShader(nullptr, nullptr, 0);
            a_ctx->DSSetShader(nullptr, nullptr, 0);
            a_ctx->RSSetState(g_raster);
            const float factor[4]{};
            a_ctx->OMSetBlendState(g_blendOff, factor, 0xffffffff);
        }
        // a_ps's depth written at the mask's pixels, no colour.
        void DrawDepth(ID3D11DeviceContext* a_ctx, ID3D11PixelShader* a_ps)
        {
            a_ctx->OMSetRenderTargets(0, nullptr, g_dsv);
            ID3D11ShaderResourceView* views[2]{ g_firstPerson.srv, g_maskSrv };
            a_ctx->PSSetShaderResources(0, 2, views);
            a_ctx->PSSetShader(a_ps, nullptr, 0);
            a_ctx->OMSetDepthStencilState(g_depthWrite, 0);
            a_ctx->Draw(3, 0);
        }
    }

    bool Init(ID3D11Device* a_device)
    {
        if (g_ready) return true;
        if (g_failed) return false;
        g_failed = true;   // until it's done
        g_device = a_device;
        auto* lib = REX::W32::LoadLibraryW(L"d3dcompiler_47.dll");
        auto compile = lib ? reinterpret_cast<D3DCompileFn>(REX::W32::GetProcAddress(lib, "D3DCompile")) : nullptr;
        if (!compile) { REX::ERROR("ao hands: d3dcompiler_47.dll / D3DCompile not found; off"); return false; }
        auto* vs = Compile(compile, "VSMain", "vs_5_0");
        auto* mark = Compile(compile, "PSMark", "ps_5_0");
        auto* hide = Compile(compile, "PSHide", "ps_5_0");
        auto* restore = Compile(compile, "PSRestore", "ps_5_0");
        auto* aoDepth = Compile(compile, "PSAoDepth", "ps_5_0");
        auto* aoDepthBorrowed = Compile(compile, "PSAoDepthBorrowed", "ps_5_0");
        bool ok = vs && mark && hide && restore && aoDepth && aoDepthBorrowed &&
                  SUCCEEDED(a_device->CreatePixelShader(aoDepth->GetBufferPointer(), aoDepth->GetBufferSize(), nullptr, &g_psAoDepth)) &&
                  SUCCEEDED(a_device->CreatePixelShader(aoDepthBorrowed->GetBufferPointer(), aoDepthBorrowed->GetBufferSize(), nullptr, &g_psAoDepthBorrowed)) &&
                  SUCCEEDED(a_device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &g_vs)) &&
                  SUCCEEDED(a_device->CreatePixelShader(mark->GetBufferPointer(), mark->GetBufferSize(), nullptr, &g_psMark)) &&
                  SUCCEEDED(a_device->CreatePixelShader(hide->GetBufferPointer(), hide->GetBufferSize(), nullptr, &g_psHide)) &&
                  SUCCEEDED(a_device->CreatePixelShader(restore->GetBufferPointer(), restore->GetBufferSize(), nullptr, &g_psRestore));
        for (auto* b : { vs, mark, hide, restore, aoDepth, aoDepthBorrowed }) if (b) b->Release();
        D3D11_RASTERIZER_DESC rd{};
        rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
        ok = ok && SUCCEEDED(a_device->CreateRasterizerState(&rd, &g_raster));
        D3D11_DEPTH_STENCIL_DESC dd{};
        dd.DepthEnable = TRUE; dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL; dd.DepthFunc = D3D11_COMPARISON_ALWAYS; dd.StencilEnable = FALSE;
        ok = ok && SUCCEEDED(a_device->CreateDepthStencilState(&dd, &g_depthWrite));
        dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO; dd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
        ok = ok && SUCCEEDED(a_device->CreateDepthStencilState(&dd, &g_depthTest));
        D3D11_BLEND_DESC bld{};
        bld.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        ok = ok && SUCCEEDED(a_device->CreateBlendState(&bld, &g_blendOff));
        REX::INFO("ao hands: {}", ok ? "shaders ready" : "creating its shaders or states FAILED; off");
        g_ready = ok;
        g_failed = !ok;
        return ok;
    }

    void KeepFirstPerson(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth)
    {
        g_kept = g_ready && a_ctx && a_depth && CopyOf(a_ctx, a_depth, g_firstPerson);
    }

    bool Hide(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth)
    {
        g_hidden = false;
        if (!g_kept || !a_ctx || !a_depth) return false;
        g_kept = false;   // once an eye
        D3D11_TEXTURE2D_DESC d{}, k{};
        a_depth->GetDesc(&d);
        g_firstPerson.tex->GetDesc(&k);
        if (d.Width != k.Width || d.Height != k.Height) return false;
        if (g_dsvTex != a_depth) {
            Drop(g_dsv); Drop(g_dsvRead);
            g_dsvTex = nullptr;
            D3D11_DEPTH_STENCIL_VIEW_DESC dd{};
            dd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT; dd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
            const bool made = SUCCEEDED(g_device->CreateDepthStencilView(a_depth, &dd, &g_dsv));
            dd.Flags = D3D11_DSV_READ_ONLY_DEPTH | D3D11_DSV_READ_ONLY_STENCIL;
            if (!made || FAILED(g_device->CreateDepthStencilView(a_depth, &dd, &g_dsvRead))) { Drop(g_dsv); Drop(g_dsvRead); REX::WARN("ao hands: no depth views of the main depth"); return false; }
            g_dsvTex = a_depth;
        }
        if (g_mask) {
            D3D11_TEXTURE2D_DESC m{};
            g_mask->GetDesc(&m);
            if (m.Width != d.Width || m.Height != d.Height) { Drop(g_maskSrv); Drop(g_maskRtv); Drop(g_mask); }
        }
        if (!g_mask) {
            D3D11_TEXTURE2D_DESC m{};
            m.Width = d.Width; m.Height = d.Height; m.MipLevels = 1; m.ArraySize = 1; m.Format = DXGI_FORMAT_R8_UNORM;
            m.SampleDesc.Count = 1; m.Usage = D3D11_USAGE_DEFAULT; m.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            if (FAILED(g_device->CreateTexture2D(&m, nullptr, &g_mask)) || FAILED(g_device->CreateRenderTargetView(g_mask, nullptr, &g_maskRtv)) ||
                FAILED(g_device->CreateShaderResourceView(g_mask, nullptr, &g_maskSrv))) {
                Drop(g_maskSrv); Drop(g_maskRtv); Drop(g_mask);
                REX::ERROR("ao hands: a {}x{} mask can't be made", d.Width, d.Height);
                return false;
            }
        }
        // Binding the depth to draw nulls any compute view of it the game has bound, and the game caches its binds: they go back after.
        ID3D11ShaderResourceView* csViews[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT]{};
        a_ctx->CSGetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, csViews);
        {
            d3d::SavedDraw saved(a_ctx);
            Prepare(a_ctx, d);
            const float clear[4]{};
            a_ctx->ClearRenderTargetView(g_maskRtv, clear);
            a_ctx->OMSetRenderTargets(1, &g_maskRtv, g_dsvRead);
            ID3D11ShaderResourceView* views[1]{ g_firstPerson.srv };
            a_ctx->PSSetShaderResources(0, 1, views);
            a_ctx->PSSetShader(g_psMark, nullptr, 0);
            a_ctx->OMSetDepthStencilState(g_depthTest, 0);
            a_ctx->Draw(3, 0);
            DrawDepth(a_ctx, g_psHide);
        }
        a_ctx->CSSetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, csViews);
        for (auto* v : csViews) if (v) v->Release();
        g_hidden = true;
        return true;
    }

    void Restore(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth)
    {
        if (!g_hidden || !a_ctx || a_depth != g_dsvTex) return;
        g_hidden = false;
        D3D11_TEXTURE2D_DESC d{};
        a_depth->GetDesc(&d);
        ID3D11ShaderResourceView* csViews[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT]{};
        a_ctx->CSGetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, csViews);
        {
            d3d::SavedDraw saved(a_ctx);
            Prepare(a_ctx, d);
            DrawDepth(a_ctx, g_psRestore);
        }
        a_ctx->CSSetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, csViews);
        for (auto* v : csViews) if (v) v->Release();
    }

    ID3D11ShaderResourceView* AoDepth(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth, bool a_hideFirst, ID3D11ShaderResourceView* a_borrowed,
                                      bool& a_hidFirst)
    {
        a_hidFirst = false;
        const bool first = a_hideFirst && g_kept;
        g_kept = false;   // once an eye, as Hide
        if (!g_ready || !a_ctx || !a_depth || (!first && !a_borrowed)) return nullptr;
        D3D11_TEXTURE2D_DESC d{};
        a_depth->GetDesc(&d);
        if (d.Format != DXGI_FORMAT_R24G8_TYPELESS || d.SampleDesc.Count != 1 || d.ArraySize != 1) return nullptr;
        if (first) {
            D3D11_TEXTURE2D_DESC k{};
            g_firstPerson.tex->GetDesc(&k);
            if (k.Width != d.Width || k.Height != d.Height) return nullptr;
        }
        if (g_gameDepthTex != a_depth) {
            Drop(g_gameDepthSrv);
            g_gameDepthTex = nullptr;
            D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
            sd.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS; sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sd.Texture2D.MipLevels = 1;
            if (FAILED(g_device->CreateShaderResourceView(a_depth, &sd, &g_gameDepthSrv))) { REX::WARN("ao depth: no view of the game's depth"); return nullptr; }
            g_gameDepthTex = a_depth;
        }
        if (g_aoDepth) {
            D3D11_TEXTURE2D_DESC m{};
            g_aoDepth->GetDesc(&m);
            if (m.Width != d.Width || m.Height != d.Height) { Drop(g_aoDepthSrv); Drop(g_aoDepthRtv); Drop(g_aoDepth); }
        }
        if (!g_aoDepth) {
            D3D11_TEXTURE2D_DESC m{};
            m.Width = d.Width; m.Height = d.Height; m.MipLevels = 1; m.ArraySize = 1; m.Format = DXGI_FORMAT_R32_FLOAT;
            m.SampleDesc.Count = 1; m.Usage = D3D11_USAGE_DEFAULT; m.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            if (FAILED(g_device->CreateTexture2D(&m, nullptr, &g_aoDepth)) || FAILED(g_device->CreateRenderTargetView(g_aoDepth, nullptr, &g_aoDepthRtv)) ||
                FAILED(g_device->CreateShaderResourceView(g_aoDepth, nullptr, &g_aoDepthSrv))) {
                Drop(g_aoDepthSrv); Drop(g_aoDepthRtv); Drop(g_aoDepth);
                REX::ERROR("ao depth: a {}x{} R32 target can't be made", d.Width, d.Height);
                return nullptr;
            }
            REX::INFO("ao depth: the AO's own depth made, {}x{} R32 float ([Stereo] bAoDepthView)", d.Width, d.Height);
        }
        // Restoring the draw state rebinds the game's depth-stencil view if it had one, which nulls any compute view of the depth the game
        // has bound and caches: those go back after, as in Hide.
        ID3D11ShaderResourceView* csViews[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT]{};
        a_ctx->CSGetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, csViews);
        {
            d3d::SavedDraw saved(a_ctx);
            Prepare(a_ctx, d);
            a_ctx->OMSetRenderTargets(1, &g_aoDepthRtv, nullptr);
            ID3D11ShaderResourceView* views[4]{ first ? g_firstPerson.srv : nullptr, nullptr, g_gameDepthSrv, a_borrowed };
            a_ctx->PSSetShaderResources(0, 4, views);
            a_ctx->PSSetShader(a_borrowed ? g_psAoDepthBorrowed : g_psAoDepth, nullptr, 0);
            a_ctx->OMSetDepthStencilState(g_depthWrite, 0);
            a_ctx->Draw(3, 0);
            ID3D11ShaderResourceView* none[4]{};
            a_ctx->PSSetShaderResources(0, 4, none);
        }
        a_ctx->CSSetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, csViews);
        for (auto* v : csViews) if (v) v->Release();
        a_hidFirst = first;
        return g_aoDepthSrv;
    }

    ID3D11Texture2D* AoDepthTexture() { return g_aoDepth; }
}
