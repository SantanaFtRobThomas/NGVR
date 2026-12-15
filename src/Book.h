#pragma once
// menu model made at 0x141034b50, kept at +0x118, animated over fBookOpenTime (0x1410331e0)

#include "MathLogic.h"

struct ID3D11Texture2D;

namespace ngvr::book
{
    void Install();      // hooks BookMenu's AdvanceMovie, with [Book] bWorld
    void WorldTick();    // each present: the copy out of the world once the menu's gone
    bool WorldShown();

    // the game draws the note's movie into render target 19; NoteQuad corners: top left, top right, bottom left, bottom right
    bool NoteTextWanted();
    bool NoteQuad(math::Vec3 (&a_corners)[4], float (&a_uv)[4]);

    // present thread; a_paper may be null (its texture not found), then the text alone; NoteOnUiShown is any thread
    bool NoteOnUi(ID3D11Texture2D*& a_paper, float (&a_uv)[4], float& a_aspect);
    bool NoteOnUiShown();
}
