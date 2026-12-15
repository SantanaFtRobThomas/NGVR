#pragma once
#include <cstdint>

namespace ngvr::uisize
{
    // marks a WM_MOUSEMOVE wParam whose position is already in the game's pixels; a real mouse's is in the window's
    inline constexpr std::uintptr_t kCursorInUiPixels = 0x4E470000;

    bool Install();   // before the renderer initialises (plugin load)
    float PixelsPerWindowPixel();
}
