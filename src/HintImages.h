#pragma once
// glyphs handed to the game's image loader as the menus' own pictures are (the perk chart's GridTop, 0x140a77f84); 1.11.240 only
#include "GlyphLogic.h"

#include <string>

namespace ngvr::hintimages
{
    // on the UI thread; retried while the loader or renderer isn't up, not after a failure; textures live all session
    bool Ready();

    std::string Url(glyphs::Glyph a_g);
}
