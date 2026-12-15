# Comments from src/PixelTrace.cpp

The comments taken out of `src/PixelTrace.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "PixelTrace.h"`:

PixelTrace.cpp - see PixelTrace.h.

After each draw of the chosen eye and frame, the pixel of the first render target and of the depth buffer are copied out and compared with
what they held before. A change is logged with the draw's stage, size, shader and blending. A draw that moves depth and not colour shows up.
After each compute dispatch, the same pixel of each eye-sized texture bound as an unordered access view. Only targets of the eye's size,
the main depth's, are watched: shadow maps and the image-space's smaller targets aren't.

**Line 164**, before `std::string RatioFloats(ID3D11DeviceContext* a_ctx)`:

The pixel shader's bound textures: slot, the resource's low bits, size and format, to tell one pass's inputs from another's.
The floats a dynamic-resolution ratio or its inverse could be (0.25 to 0.75, 1.3 to 4) in each constant buffer the draw's vertex
and pixel stages have bound, read back through a staging copy: "vs b2 384: +64 0.537 ...". To find a stale ratio (the scope's zoom).

**Line 202**, before `UINT indices[3]{ 0, 1, 2 };`:

Every bound vertex stream's first three vertices of the draw, as 16-bit words (the screen shapes are packed halves), through a
boxed copy: the game's vertex buffers can be 128 MB. An indexed draw's indices are read first, then the vertices they name.

**Line 295**, before `const bool depthFormat = desc.Format == DXGI_FORMAT_R24G8_TYPELESS || desc.Format == DXGI_FORMAT_R32G8X24_TYPELESS || desc.Format == DXGI_FORMAT_R32_T`:

Its value at the traced pixel, scaled to its size: only a texture of one array slice and sample, not depth.

**Line 297**, before `const bool blocks = (desc.Format >= DXGI_FORMAT_BC1_TYPELESS && desc.Format <= DXGI_FORMAT_BC5_SNORM) || (desc.Format >= DXGI_FORMAT_BC6H_TYPELESS && `:

Block-compressed formats (BC1 to BC5, BC6H, BC7) can't be copied a texel at a time.

**Line 432**, before `auto** table = *reinterpret_cast<void***>(a_context);`:

ID3D11DeviceContext's vtable (d3d11.h's C interface order): DrawIndexed 12, Draw 13, DrawIndexedInstanced 20, DrawInstanced 21,
Dispatch 41.
