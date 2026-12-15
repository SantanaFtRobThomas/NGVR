# Comments from src/UiSize.h

Every comment taken out of `src/UiSize.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <cstdint>`:

UiSize.h - the game works at a bigger size than its desktop window, so the menus and HUD it draws have more pixels for the
headset than the window has. [UI] iUiWidth.

**Line 8**, before `inline constexpr std::uintptr_t kCursorInUiPixels = 0x4E470000;`:

WM_MOUSEMOVE's wParam on a position that's in the game's pixels already. A real mouse's is in the window's.

**Line 12**, after `float PixelsPerWindowPixel();`: how many of the game's pixels one of the window's makes; 1 at the window's own size
