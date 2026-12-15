# Comments from src/SkyMotion.cpp

Every comment taken out of `src/SkyMotion.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "SkyMotion.h"`:

SkyMotion.cpp - see SkyMotion.h.

**Line 20**, after `float4 info;`: x, y: the drawn corner's size in pixels; z: the far plane's depth; w: 1 if depth runs from 1 near to 0 far

**Line 30**, before `float2 PSSky(float4 pos : SV_Position) : SV_Target`:

The sky is cleared to the far plane's depth exactly (1.0 in ngD1's dump; the farthest ground 0.99993), so only it passes. Its motion:
where a point at infinity seen there now was a frame ago, less where it is, in fractions of the drawn picture, as the game's are.

**Line 60**, before `ID3D11Texture2D*          g_motionTex = nullptr;`:

Views of the game's targets, made once for each texture they're of.

**Line 65**, after `ID3D11Texture2D*          g_depthCopy = nullptr;`: when the depth itself can't be read: a copy of it that can

**Line 99**, before `DXGI_FORMAT ReadFormat(DXGI_FORMAT a_f)`:

The format a shader reads a depth texture's depth through.

**Line 114**, before `DXGI_FORMAT Typeless(DXGI_FORMAT a_f)`:

A typeless format of the same layout, for a copy that's read: a typed depth format takes no shader view.

**Line 212**, before `constexpr UINT kSlots = D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT;`:

Binding the motion vectors to draw nulls every view of them the game has bound to read (the ambient occlusion reads them in a
compute shader), and the game caches its binds: every pixel and compute shader view goes back after, past the eight SavedDraw keeps.
