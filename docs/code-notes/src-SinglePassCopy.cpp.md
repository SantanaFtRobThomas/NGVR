# Comments from src/SinglePassCopy.cpp

Every comment taken out of `src/SinglePassCopy.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "SinglePassCopy.h"`:

SinglePassCopy.cpp - see SinglePassCopy.h.

**Line 27**, before `float PSDepth(float4 pos : SV_Position) : SV_Depth`:

the source's depth at this pixel moved by g_from

**Line 32**, before `void PSStencil(float4 pos : SV_Position)`:

kept only where the source's stencil has g_bit

**Line 45**, after `ID3D11DepthStencilState* depthAll = nullptr;`: depth always written; the stencil replaced by the reference (0)

**Line 46**, after `ID3D11DepthStencilState* stencilBit[8]{};`: no depth; the stencil replaced by the reference (ff) under one bit's mask

**Line 53**, after `std::unordered_map<ID3D11Texture2D*, Views> g_views;`: a source's two views; textures NGVR or the game keeps for their life

**Line 131**, before `int FormatBytes(DXGI_FORMAT a_format)`:

Bytes a pixel for the formats a G-buffer and its depth use; 0 for others.

**Line 158**, before `singlepass::Kind KindOf(DXGI_FORMAT a_format)`:

How CompareTarget reads a format's components.

**Line 184**, before `bool ReadBack(ID3D11DeviceContext* a_ctx, ID3D11Device* a_device, ID3D11Texture2D* a_tex, int a_bytes, std::vector<std::uint8_t>& a_out, std::size_t& `:

A texture's pixels, row after row with no padding.
