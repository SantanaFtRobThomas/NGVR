#pragma once
struct ID3D11DepthStencilView;

namespace ngvr
{
    bool InstallRenderTargetHooks();   // before the renderer initialises (plugin load)
    // both 0 when the eye targets keep the engine's sizes
    void EyeTargetSize(std::uint32_t& a_w, std::uint32_t& a_h);
    void EyeOutputSize(std::uint32_t& a_w, std::uint32_t& a_h);
    // world depth from its render to its last image-space pass, else the UI's; only when DLSS renders below eye size
    void UseWorldDepth(bool a_world);
    bool HaveUiDepth();
    // null unless the world's depth target is in the main slot
    ID3D11DepthStencilView* UiDepthViewFor(ID3D11DepthStencilView* a_world);
}
