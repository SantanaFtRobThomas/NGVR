# Comments from src/UiSize.cpp

Every comment taken out of `src/UiSize.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "UiSize.h"`:

UiSize.cpp - the size the game works at, apart from the size of its window.

The swap chain, every window-sized render target and each Scaleform movie's viewport all take their size from the numbers
handed to the renderer's start (re/text.asm 0x140c30c5d -> 0x141816080, read from iSize W and iSize H:Display), so handing it
bigger numbers gives a bigger UI with no change to how the game draws one. That's the size flat players pick every day. The window
is a separate matter, and three things tie them together, each handled here:
  - CreateWindowExA makes a window that size. Here it makes one the size the prefs asked for.
  - Every frame the game takes its screen size from GetClientRect (0x1418184ba -> 0x142f4d750, which its projection and targets read).
    For the game's window that now answers with the game's size.
  - WM_WINDOWPOSCHANGED with a new size makes the game resize the swap chain to the window (0x1418174f0, then 0x1418179c0). Here the game
    isn't told. A resized window just shows the same picture stretched.
The UI can't be wider or taller than the eye's targets. Its layers use the world's main depth target, which has to stay at the eye's
size. On a 1600-wide eye a 1600x900 UI is clean, and a 2560x1440 UI puts black rectangles over the main menu's widgets. Keeping depth
target 1 at 2560x1440 takes them away, and none of the other depth or colour targets does, nor all the colour targets at once.
Going past the eye's size would take a depth target for the UI alone.
The mouse crosses the same gap, so a real mouse's position is scaled up on its way in and the game's cursor placement scaled down
on its way out. NGVR's laser posts positions in the game's pixels, marked so they aren't scaled.

**Line 34**, after `int  g_gameW = 0, g_gameH = 0;`: what the game works at

**Line 35**, after `int  g_winW = 0, g_winH = 0;`: the client area the prefs asked for

**Line 53**, before `RECT big{ 0, 0, g_gameW, g_gameH };`:

The game's own sum for its main window. With bMaximizeWindow it asks for the desktop instead, and gets it.

**Line 88**, before `BOOL WINAPI HookedClientToScreen(HWND a_window, LPPOINT a_point)`:

Where the game puts the cursor back, in its own pixels (the message pump, 0x140c33781).

**Line 99**, before `BOOL WINAPI HookedClipCursor(const RECT* a_rect)`:

The message pump holds the cursor to the middle of what GetWindowRect told it, while it pumps. Only that call is scaled: its second
puts back whatever GetClipCursor gave it, which is the desktop's, and has to stay that.

**Line 134**, before `using RendererStartFn = void(void*, std::uintptr_t*, int*, void*);`:

0x141816080(renderer, window setup, screen setup, out). The window setup's +0x10 is the window procedure; the screen setup's +0 and
+4 are the size, +0x14 bFull Screen.

**Line 139**, before `void ScalePipboyScreen()`:

[Pipboy] fScreenScale. The game sizes the Pip-Boy's screen targets from uPipboyTargetWidth and uPipboyTargetHeight:Display
(BSShaderRenderTargets::Create, Address Library 2318909 and CommonLibF4, reads them at 0x142234998), and the renderer's start
runs that through the pointer stored at 0x140c30b9b. So here, after the prefs are read and before any target exists, is the
last moment to change them. The movie's viewport follows the target, and the laser reads the viewport.

**Line 151**, before `if (w0 != 876 || h0 != 700) REX::WARN("pipboy: the prefs give its screen as {}x{}, not the game's 876x700, and fScreenScale multiplies that", w0, h0);`:

The compiled-in defaults (read from the exe's settings). Anything else is a size someone chose, or one NGVR leaked into the prefs.

**Line 203**, before `const bool uiSize = GetSettings().uiWidth > 0;`:

The renderer's start also carries [Pipboy] fScreenScale, so it's hooked if either needs it.

**Line 207**, before `const auto site = REL::ID{ 2228907 }.address() + 0xC6D;`:

The only call of the renderer's start. A byte's worth of proof that it still is, before anything's changed.
