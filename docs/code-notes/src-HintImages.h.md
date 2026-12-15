# Comments from src/HintImages.h

Every comment taken out of `src/HintImages.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "GlyphLogic.h"`:

HintImages.h - [Prompts] bNvvrGlyphs: the controllers' glyphs (GlyphLogic.h, the user's NVVR design) as images the game's menus can
draw, by the name an img:// address gives. Each glyph is its own texture, handed to the game's Scaleform image loader as the menus'
own pictures are (the perk chart's "GridTop", 0x140a77f84): BSScaleformImageLoader's add (0x141c9b9c0) takes a
BSScaleformExternalTexture whose NiTexture names the image and whose renderer texture's view is drawn. Only for 1.11.240.

**Line 12**, before `bool Ready();`:

On the UI thread: the images handed to the game, once; true when they're there. Asked again while the game's image loader or
renderer isn't up yet; not again after a failure. Each texture lives for the whole session (the loader keeps them, and nothing
gives them back).

**Line 17**, before `std::string Url(glyphs::Glyph a_g);`:

The address a menu's html names a glyph's image by: img://NGVR_Glyph_A.
