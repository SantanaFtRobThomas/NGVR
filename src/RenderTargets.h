#pragma once
// RenderTargets.h - the engine's screen-sized render targets created at the headset's eye size instead of the
// window's, so the eyes get full resolution while the window stays small. Hooks every call of
// BSGraphics::RenderTargetManager::CreateRenderTarget / CreateDepthStencilTarget found in the executable.
namespace ngvr
{
    bool InstallRenderTargetHooks();   // before the renderer initialises (plugin load)
    // The size the eye-sized targets are made at; both 0 if they keep the engine's sizes.
    void EyeTargetSize(std::uint32_t& a_w, std::uint32_t& a_h);   // the size the game renders at
    void EyeOutputSize(std::uint32_t& a_w, std::uint32_t& a_h);   // the size that reaches the eye, after DLSS
    // The main depth target is the world's from the start of its render to the end of its last image-space pass, and otherwise the UI's own
    // when DLSS renders the world below the eye's size. Does nothing when the world is at the eye's size.
    void UseWorldDepth(bool a_world);
    bool HaveUiDepth();
}
