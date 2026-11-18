// SinglePassCopy.h - single-pass stereo's copies between the game's G-buffer and NGVR's targets twice an eye's width. Colour targets
// copy by region; a depth target can only be copied whole, so depth and stencil go by full-screen draws: the depth written from the
// source's depth (SV_Depth) with the stencil replaced by 0, then each stencil bit in a_bits by a draw that keeps only the pixels where
// the source has it, replacing under that bit's write mask.
#pragma once

struct ID3D11DeviceContext;
struct ID3D11Texture2D;
struct ID3D11DepthStencilView;

namespace ngvr::spcopy
{
    // a_from's depth and stencil (an R24G8_TYPELESS texture bound as a shader resource) into a_to, a region a_width x a_height: the
    // destination's pixel a_toX + i, y reads the source's a_fromX + i, y. The context's state is put back after. False if it can't.
    bool CopyDepth(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_from, ID3D11DepthStencilView* a_to, int a_fromX, int a_toX, int a_width, int a_height,
        unsigned a_bits);
}
