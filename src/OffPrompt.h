#pragma once
// OffPrompt.h - [Activate] bBothPrompts: a prompt on each hand, as FO4VR has (its WSInteractRolloverPrimary and Secondary). The game's
// pick, its prompt and its Activate stay sHand's hand's; what the other hand's line meets gets a prompt of NGVR's on that hand (its
// name over the other hand's lower button and the game's verb for it), and that button activates it.
#include "GlyphLogic.h"
#include "Headset.h"
#include "UiLogic.h"

#include <cstdint>
#include <string>

namespace ngvr::offprompt
{
    void Update();   // once a frame, on the render thread: what the other hand's line meets, read on the game's thread

    struct Line
    {
        std::string   name;    // what it is ("Desk")
        std::string   verb;    // what the button does to it, the game's ("Search")
        glyphs::Glyph glyph = glyphs::Glyph::None;   // the other hand's lower button
        std::uint64_t serial = 0;   // changes as any of the above does
    };
    bool Current(Line& a_out);   // any thread: false while there's no prompt
    bool Up();                   // any thread: a prompt shows, so the other hand's lower button is its

    // The press of the other hand's lower button: what its prompt names activated by the player, on the game's thread.
    void Activate();

    // The prompt's place this frame: sBothMount on the other hand (mirrored on the left). a_width and a_height in metres.
    bool Pose(const Frame& a_frame, float a_width, float a_height, ui::PanelPose& a_out);
}
