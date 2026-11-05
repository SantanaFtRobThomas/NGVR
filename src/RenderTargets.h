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
}
