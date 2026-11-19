// SinglePassCopy.h - single-pass stereo's copies between the game's G-buffer and NGVR's targets twice an eye's width. Colour targets
// copy by region; a depth target can only be copied whole, so depth and stencil go by full-screen draws: the depth written from the
// source's depth (SV_Depth) with the stencil replaced by 0, then each stencil bit in a_bits by a draw that keeps only the pixels where
// the source has it, replacing under that bit's write mask.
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
    // a_from's depth and stencil (an R24G8_TYPELESS texture bound as a shader resource) into a_to, a region a_width x a_height: the
    // destination's pixel a_toX + i, y reads the source's a_fromX + i, y. The context's state is put back after. False if it can't.
    bool CopyDepth(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_from, ID3D11DepthStencilView* a_to, int a_fromX, int a_toX, int a_width, int a_height,
        unsigned a_bits);

    // Whether CopyDepth can copy from a_from: its shaders made, and the texture readable as depth and stencil.
    bool CanCopyFrom(ID3D11Device* a_device, ID3D11Texture2D* a_from);

    // Shared with ShaderSwap.cpp's tests. Bytes a pixel of the formats a G-buffer and its depth use (0 for others); how
    // SinglePassLogic.h's CompareTarget reads a format; a 24-bit depth; a view's texture (owned: release it); a texture's pixels, row
    // after row with no padding, through a staging copy (slow: for tests).
    int FormatBytes(DXGI_FORMAT a_format);
    singlepass::Kind KindOf(DXGI_FORMAT a_format);
    bool Depth24(DXGI_FORMAT a_format);
    ID3D11Texture2D* TextureOf(ID3D11View* a_view);
    bool ReadBack(ID3D11DeviceContext* a_ctx, ID3D11Device* a_device, ID3D11Texture2D* a_tex, int a_bytes, std::vector<std::uint8_t>& a_out, std::size_t& a_pitch);
}
