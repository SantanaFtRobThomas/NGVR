#pragma once

#include "ShaderSwap.h"

struct ID3D11DeviceContext;
struct ID3D11RenderTargetView;
struct ID3D11DepthStencilView;

namespace ngvr::onepass
{
    void Hooked();
    void LeftBegin(ID3D11DeviceContext* a_ctx);   // the left eye's G-buffer stage starts (ShaderSwap's GBufferStage, after the block's)
    void LeftEnd(ID3D11DeviceContext* a_ctx);
    // room for 8 views in a_outRtvs
    bool Substitute(ID3D11DeviceContext* a_ctx, unsigned a_count, ID3D11RenderTargetView* const* a_rtvs, ID3D11DepthStencilView* a_dsv,
        ID3D11RenderTargetView** a_outRtvs, ID3D11DepthStencilView** a_outDsv);
    bool Drawing();
    void AfterDraw(ID3D11DeviceContext* a_ctx, const shaderswap::DrawArgs& a_args, const shaderswap::Originals& a_originals);
    bool SkipRight(ID3D11DeviceContext* a_ctx);
    void RightEnd(ID3D11DeviceContext* a_ctx);
}
