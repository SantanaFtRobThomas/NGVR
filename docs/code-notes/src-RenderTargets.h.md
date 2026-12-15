# Comments from src/RenderTargets.h

Every comment taken out of `src/RenderTargets.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `struct ID3D11DepthStencilView;`:

RenderTargets.h - the engine's screen-sized render targets created at the headset's eye size instead of the
window's, so the eyes get full resolution while the window stays small. Hooks every call of
BSGraphics::RenderTargetManager::CreateRenderTarget / CreateDepthStencilTarget found in the executable.

**Line 10**, before `void EyeTargetSize(std::uint32_t& a_w, std::uint32_t& a_h);   // the size the game renders at`:

The size the eye-sized targets are made at; both 0 if they keep the engine's sizes.

**Line 11**, after `void EyeTargetSize(std::uint32_t& a_w, std::uint32_t& a_h);`: the size the game renders at

**Line 12**, after `void EyeOutputSize(std::uint32_t& a_w, std::uint32_t& a_h);`: the size that reaches the eye, after DLSS

**Line 13**, before `void UseWorldDepth(bool a_world);`:

The main depth target is the world's from the start of its render to the end of its last image-space pass, and otherwise the UI's own
when DLSS renders the world below the eye's size. Does nothing when the world is at the eye's size.

**Line 17**, before `ID3D11DepthStencilView* UiDepthViewFor(ID3D11DepthStencilView* a_world);`:

While the world's depth target is in the main slot: the UI's own view matching a_world, one of the world's views; else null.
