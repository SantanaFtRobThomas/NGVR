// a depth target can only be copied whole, so depth and stencil go by full-screen draws
#pragma once

#include "SinglePassLogic.h"

#include <dxgiformat.h>

#include <cstddef>
#include <cstdint>
#include <vector>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;
struct ID3D11DepthStencilView;
struct ID3D11View;

namespace ngvr::spcopy
{
    // the source is an R24G8_TYPELESS texture bound as a shader resource; the context's state is restored after
    bool CopyDepth(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_from, ID3D11DepthStencilView* a_to, int a_fromX, int a_toX, int a_width, int a_height,
        unsigned a_bits);

    bool CanCopyFrom(ID3D11Device* a_device, ID3D11Texture2D* a_from);

    // shared with ShaderSwap.cpp's tests; a view's texture comes back owned, so release it; pixel reads are slow
    int FormatBytes(DXGI_FORMAT a_format);
    singlepass::Kind KindOf(DXGI_FORMAT a_format);
    bool Depth24(DXGI_FORMAT a_format);
    ID3D11Texture2D* TextureOf(ID3D11View* a_view);
    bool ReadBack(ID3D11DeviceContext* a_ctx, ID3D11Device* a_device, ID3D11Texture2D* a_tex, int a_bytes, std::vector<std::uint8_t>& a_out, std::size_t& a_pitch);
}
