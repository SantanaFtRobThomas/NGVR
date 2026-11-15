#pragma once
// SavedDraw.h - the graphics pipeline state a full-screen draw of NGVR's touches, saved and put back: the game caches its own state and
// never expects anyone else to draw. Header-only; needs <d3d11.h> before it.
#include <d3d11.h>

namespace ngvr::d3d
{
    template <class T> void Drop(T*& a_p) { if (a_p) { a_p->Release(); a_p = nullptr; } }

    // The graphics pipeline state a full-screen draw touches, saved and put back. Output merger first on the way back, so a
    // shader resource the game had bound isn't refused for being our output still.
    struct SavedDraw
    {
        ID3D11DeviceContext*      ctx;
        ID3D11RenderTargetView*   rtv[8]{};
        ID3D11DepthStencilView*   dsv = nullptr;
        UINT                      viewports = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
        D3D11_VIEWPORT            vp[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
        ID3D11VertexShader*       vs = nullptr;
        ID3D11PixelShader*        ps = nullptr;
        ID3D11GeometryShader*     gs = nullptr;
        ID3D11HullShader*         hs = nullptr;
        ID3D11DomainShader*       ds = nullptr;
        ID3D11InputLayout*        layout = nullptr;
        D3D11_PRIMITIVE_TOPOLOGY  topology{};
        ID3D11ShaderResourceView* srv[8]{};
        ID3D11SamplerState*       samplers[2]{};
        ID3D11Buffer*             cb = nullptr;
        ID3D11RasterizerState*    raster = nullptr;
        ID3D11DepthStencilState*  depth = nullptr;
        UINT                      stencilRef = 0;
        ID3D11BlendState*         blend = nullptr;
        float                     blendFactor[4]{};
        UINT                      sampleMask = 0;

        explicit SavedDraw(ID3D11DeviceContext* a_ctx) : ctx(a_ctx)
        {
            ctx->OMGetRenderTargets(8, rtv, &dsv);
            ctx->RSGetViewports(&viewports, vp);
            ctx->VSGetShader(&vs, nullptr, nullptr); ctx->PSGetShader(&ps, nullptr, nullptr); ctx->GSGetShader(&gs, nullptr, nullptr);
            ctx->HSGetShader(&hs, nullptr, nullptr); ctx->DSGetShader(&ds, nullptr, nullptr);
            ctx->IAGetInputLayout(&layout); ctx->IAGetPrimitiveTopology(&topology);
            ctx->PSGetShaderResources(0, 8, srv);
            ctx->PSGetSamplers(0, 2, samplers);
            ctx->PSGetConstantBuffers(0, 1, &cb);
            ctx->RSGetState(&raster);
            ctx->OMGetDepthStencilState(&depth, &stencilRef);
            ctx->OMGetBlendState(&blend, blendFactor, &sampleMask);
        }
        ~SavedDraw()
        {
            ID3D11ShaderResourceView* none[8]{};
            ctx->PSSetShaderResources(0, 8, none);
            ctx->OMSetRenderTargets(8, rtv, dsv);
            for (auto*& v : rtv) Drop(v);
            Drop(dsv);
            if (viewports) ctx->RSSetViewports(viewports, vp);
            ctx->VSSetShader(vs, nullptr, 0); Drop(vs);
            ctx->PSSetShader(ps, nullptr, 0); Drop(ps);
            ctx->GSSetShader(gs, nullptr, 0); Drop(gs);
            ctx->HSSetShader(hs, nullptr, 0); Drop(hs);
            ctx->DSSetShader(ds, nullptr, 0); Drop(ds);
            ctx->IASetInputLayout(layout); Drop(layout);
            ctx->IASetPrimitiveTopology(topology);
            ctx->PSSetShaderResources(0, 8, srv);
            for (auto*& v : srv) Drop(v);
            ctx->PSSetSamplers(0, 2, samplers);
            for (auto*& v : samplers) Drop(v);
            ctx->PSSetConstantBuffers(0, 1, &cb); Drop(cb);
            ctx->RSSetState(raster); Drop(raster);
            ctx->OMSetDepthStencilState(depth, stencilRef); Drop(depth);
            ctx->OMSetBlendState(blend, blendFactor, sampleMask); Drop(blend);
        }
    };
}
