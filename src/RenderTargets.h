#pragma once
// RenderTargets.h - the engine's screen-sized render targets created at the headset's eye size instead of the
// window's, so the eyes get full resolution while the window stays small. Hooks every call of
// BSGraphics::RenderTargetManager::CreateRenderTarget / CreateDepthStencilTarget found in the executable.
namespace ngvr
{
    bool InstallRenderTargetHooks();   // before the renderer initialises (plugin load)
}
