#pragma once
// the G-buffer draws first person (accumulator 0x143e62330) before the world (0x143e62328) in FUN_1421f38b0
struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;
struct ID3D11ShaderResourceView;

namespace ngvr::aohands
{
    bool Init(ID3D11Device* a_device);
    // call right after the first person's group in the G-buffer, with no z-prepass: the depth holds it alone
    void KeepFirstPerson(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth);
    // call just before the AO's Render; false with nothing kept for this eye
    bool Hide(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth);
    // call just after the AO's Render, only if Hide returned true
    void Restore(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth);
    // replaces Hide, Restore and borrow::AoDepth; call just before the AO's Render; the game's depth is only read
    ID3D11ShaderResourceView* AoDepth(ID3D11DeviceContext* a_ctx, ID3D11Texture2D* a_depth, bool a_hideFirst, ID3D11ShaderResourceView* a_borrowed,
                                      bool& a_hidFirst);
    ID3D11Texture2D* AoDepthTexture();
    // this eye's depth right after the first person's group, kept and not yet used by Hide or AoDepth
    ID3D11ShaderResourceView* FirstPersonView(ID3D11Texture2D* a_depth);
    // the traced AO used it: nothing later this eye may
    void FirstPersonUsed();
}
