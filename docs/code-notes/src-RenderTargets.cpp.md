# Comments from src/RenderTargets.cpp

Every comment taken out of `src/RenderTargets.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 22**, before `void EyeSize(std::uint32_t& a_w, std::uint32_t& a_h)`:

The size a window-sized target becomes. 0 = leave the engine alone.

**Line 35**, before `void RenderSize(std::uint32_t& a_w, std::uint32_t& a_h)`:

What the game renders: the eye's size, less whatever DLSS will add back. [DLSS] fRenderFractionMax's size, for the session: a
smaller share asked live is a corner of these.

**Line 47**, before `bool Scaled(std::uint32_t& a_w, std::uint32_t& a_h, const char* a_what, int a_id, bool a_uiUses = false)`:

Window-sized targets, and their 1/2, 1/4 and 1/8 versions, follow the eye size; anything else is left alone.

**Line 53**, before `auto* rd = RE::BSGraphics::GetRendererData();`:

The window fields hold the outer window (1286x752 for a 1280x720 game); the targets use the client size,
which the swap chain knows.

**Line 75**, before `RE::BSGraphics::DepthStencilTarget g_otherDepth{};   // whichever of the two isn't in the slot`:

The UI binds the world's main depth target. A UI wider than its depth target gets black boxes over its widgets (see "The limit"
in HANDOFF.md), so with DLSS rendering the world below the eye's size the UI gets a depth target of its own, at the eye's size.
It sits in the main depth target's slot, as the engine has no way to name another, except while the world is rendering.

**Line 138**, before `void DropUiDepth()`:

The main depth target's about to be made again: the world's put back in its slot for the game to replace, and the UI's own,
NGVR's to free, released (its texture and every view made of it), on either path, so neither it nor the old world's is kept.

**Line 189**, before `template <class Fn>`:

Every `call rel32` in .text whose target is a_function gets redirected to a_thunk.
