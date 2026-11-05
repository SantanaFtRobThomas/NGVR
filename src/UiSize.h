#pragma once
// UiSize.h - the game works at a bigger size than its desktop window, so the menus and HUD it draws have more pixels for the
// headset than the window has. [UI] iUiWidth.
#include <cstdint>

namespace ngvr::uisize
{
    // WM_MOUSEMOVE's wParam on a position that's in the game's pixels already. A real mouse's is in the window's.
    inline constexpr std::uintptr_t kCursorInUiPixels = 0x4E470000;

    bool Install();   // before the renderer initialises (plugin load)
    float PixelsPerWindowPixel();   // how many of the game's pixels one of the window's makes; 1 at the window's own size
}
