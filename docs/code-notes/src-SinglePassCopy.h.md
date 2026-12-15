# Comments from src/SinglePassCopy.h

Every comment taken out of `src/SinglePassCopy.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

SinglePassCopy.h - single-pass stereo's copies between the game's G-buffer and NGVR's targets twice an eye's width. Colour targets
copy by region; a depth target can only be copied whole, so depth and stencil go by full-screen draws: the depth written from the
source's depth (SV_Depth) with the stencil replaced by 0, then each stencil bit in a_bits by a draw that keeps only the pixels where
the source has it, replacing under that bit's write mask.

**Line 23**, before `bool CopyDepth(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_from, ID3D11DepthStencilView* a_to, int a_fromX, int a_toX, int a_width, int a_height,`:

a_from's depth and stencil (an R24G8_TYPELESS texture bound as a shader resource) into a_to, a region a_width x a_height: the
destination's pixel a_toX + i, y reads the source's a_fromX + i, y. The context's state is put back after. False if it can't.

**Line 28**, before `bool CanCopyFrom(ID3D11Device* a_device, ID3D11Texture2D* a_from);`:

Whether CopyDepth can copy from a_from: its shaders made, and the texture readable as depth and stencil.

**Line 31**, before `int FormatBytes(DXGI_FORMAT a_format);`:

Shared with ShaderSwap.cpp's tests. Bytes a pixel of the formats a G-buffer and its depth use (0 for others); how
SinglePassLogic.h's CompareTarget reads a format; a 24-bit depth; a view's texture (owned: release it); a texture's pixels, row
after row with no padding, through a staging copy (slow: for tests).
