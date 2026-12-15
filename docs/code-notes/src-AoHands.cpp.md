# Comments from src/AoHands.cpp

Every comment taken out of `src/AoHands.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 16**, after `Texture2D<float> shown       : register(t1);`: PSMark's mask: 1 where the first person is what's seen

**Line 24**, before `struct MarkOut { float mask : SV_Target0; float depth : SV_Depth; };`:

Where the first person drew, its depth tested against the depth now (less or equal, not written): it passes where the first person
is still what's seen, and fails where the world was drawn nearer since ([Stereo] bFirstPersonInWorld). The mask is 1 where it passes.
0 is left alone: with [Stereo] bBorrowRightEye the right eye's borrowed pixels are already at the near plane when the first person draws.

**Line 37**, before `float PSHide(float4 pos : SV_Position) : SV_Depth`:

The far plane in the mask, for the AO.

**Line 43**, before `Texture2D<float> gameDepth : register(t2);`:

[Stereo] bAoDepthView: the depth the AO is to see, into a texture of NGVR's own, the game's depth (t2) only read. The first person is
what's seen where its kept depth is less than or equal to the depth now, as PSMark's test; there the far plane. PSAoDepthBorrowed also
takes the right eye's borrowed depth (t3) where it has one, rounded to 24 bits as writing it into the game's depth did.

**Line 65**, before `float PSRestore(float4 pos : SV_Position) : SV_Depth`:

And the first person's depth back after it.

**Line 81**, before `struct DepthCopy`:

A copy of the main depth, made like it, readable as its depth.

**Line 94**, after `ID3D11DepthStencilState* g_depthWrite = nullptr;`: always, written

**Line 95**, after `ID3D11DepthStencilState* g_depthTest = nullptr;`: less or equal, not written

**Line 98**, after `ID3D11Texture2D*         g_mask = nullptr;`: R8, the depth's size: 1 where the first person is what's seen

**Line 101**, after `ID3D11Texture2D*         g_dsvTex = nullptr;`: what the depth views view

**Line 103**, after `ID3D11DepthStencilView*  g_dsvRead = nullptr;`: read-only depth and stencil

**Line 106**, after `ID3D11Texture2D*         g_aoDepth = nullptr;`: [Stereo] bAoDepthView: R32 float, the depth the AO reads

**Line 109**, after `ID3D11Texture2D*         g_gameDepthTex = nullptr;`: what g_gameDepthSrv views

**Line 110**, after `ID3D11ShaderResourceView* g_gameDepthSrv = nullptr;`: the game's depth, R24_UNORM_X8

**Line 111**, after `bool                     g_hidden = false;`: Hide drew, so Restore will

**Line 112**, after `bool                     g_kept = false;`: g_firstPerson holds this eye's first person

**Line 146**, before `void Prepare(ID3D11DeviceContext* a_ctx, const D3D11_TEXTURE2D_DESC& a_d)`:

The full-screen triangle's state, the depth's size.

**Line 162**, before `void DrawDepth(ID3D11DeviceContext* a_ctx, ID3D11PixelShader* a_ps)`:

a_ps's depth written at the mask's pixels, no colour.

**Line 254**, before `ID3D11ShaderResourceView* csViews[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT]{};`:

Binding the depth to draw nulls any compute view of it the game has bound, and the game caches its binds: they go back after.

**Line 333**, before `ID3D11ShaderResourceView* csViews[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT]{};`:

Restoring the draw state rebinds the game's depth-stencil view if it had one, which nulls any compute view of the depth the game
has bound and caches: those go back after, as in Hide.
