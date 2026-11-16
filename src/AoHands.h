#pragma once
// AoHands.h - [Stereo] iAoFirstPerson 1: the arms and the weapon left out of the game's ambient occlusion.
//
// The game's AO (ImageSpaceEffectScalableAmbientObscuranceCS) works from the main depth, where the first person is drawn like
// anything else, so a hand held near a wall darkens the wall round it and the hand takes the wall's shade. The G-buffer draws the
// first person's group before the world's (FUN_1421f38b0: accumulator 0x143e62330, then 0x143e62328), so with no z-prepass the depth
// right after that group holds the first person alone. It's kept then, and while the AO runs every pixel where the first person is
// what's seen reads as the far plane, as the sky does; its depth goes back after. Which pixels those are is marked once, in an R8 mask,
// by testing the kept depth against the depth then, so only those pixels are written. Plain D3D11; it saves and restores the
// context state it touches.
struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;
struct ID3D11ShaderResourceView;

namespace ngvr::aohands
{
    bool Init(ID3D11Device* a_device);   // compiles the shaders; false (and logs) if it can't
    // Right after the first person's group in the G-buffer, no z-prepass: the depth then, the first person's alone.
    void KeepFirstPerson(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth);
    // Just before the AO's Render: the far plane at every pixel where the first person kept for this eye is still what's seen.
    // False if nothing was kept for this eye, or the depth isn't what was kept from.
    bool Hide(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth);
    // Just after it, if Hide was true: the first person's depth back at the pixels Hide changed.
    void Restore(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth);
    // [Stereo] bAoDepthView, in place of Hide and Restore and borrow::AoDepth: just before the AO's Render, the depth the AO should see,
    // made in one pass into a texture of NGVR's own (R32 float, the depth's size), the game's depth only read. Where the first person kept for
    // this eye is still what's seen, the far plane (if a_hideFirst and it was kept); where a_borrowed (the right eye's borrowed depth, 2 where
    // it drew for itself; null for none) has a depth, that, rounded as the 24-bit depth would round it; the game's depth elsewhere. Null if
    // there's nothing to change or it can't be made. a_hidFirst says whether the first person was hidden.
    ID3D11ShaderResourceView* AoDepth(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth, bool a_hideFirst, ID3D11ShaderResourceView* a_borrowed,
                                      bool& a_hidFirst);
    // The texture AoDepth last made, for [Debug] bDumpDepth.
    ID3D11Texture2D* AoDepthTexture();
}
