# Comments from src/SinglePassCopy.cpp

The comments taken out of `src/SinglePassCopy.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "SinglePassCopy.h"`:

SinglePassCopy.cpp - see SinglePassCopy.h.

**Line 131**, before `int FormatBytes(DXGI_FORMAT a_format)`:

Bytes a pixel for the formats a G-buffer and its depth use; 0 for others.

**Line 158**, before `singlepass::Kind KindOf(DXGI_FORMAT a_format)`:

How CompareTarget reads a format's components.

**Line 184**, before `bool ReadBack(ID3D11DeviceContext* a_ctx, ID3D11Device* a_device, ID3D11Texture2D* a_tex, int a_bytes, std::vector<std::uint8_t>& a_out, std::size_t& `:

A texture's pixels, row after row with no padding.
