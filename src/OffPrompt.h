#pragma once
// mirrors FO4VR's WSInteractRolloverPrimary and Secondary; the game's pick, prompt and Activate stay sHand's
#include "GlyphLogic.h"
#include "Headset.h"
#include "UiLogic.h"

#include <cstdint>
#include <string>

namespace ngvr::offprompt
{
    void Update();   // once a frame, on the render thread: what the other hand's line meets, read on the game's thread

    enum class Which { Other, Game };

    struct Line
    {
        std::string   name;
        std::string   verb;
        glyphs::Glyph glyph = glyphs::Glyph::None;   // the other hand's lower button; for the game's, the control that presses Activate
        std::string   verb2;   // the game's: a second button's word (a holotape's Play), or empty
        glyphs::Glyph glyph2 = glyphs::Glyph::None;
        bool          warned = false;          // the game's: [Activate] bCardWarnColour, the HUD shows it in tint, not its own colour
        float         tint[3]{ 1, 1, 1 };
        std::uint64_t serial = 0;   // changes as any of the above does
    };
    bool Current(Line& a_out, Which a_which = Which::Other);   // any thread: false while there's no prompt
    bool Up(Which a_which = Which::Other);                     // any thread: a prompt shows (the other's: its lower button is its)
    // any thread: also true for the game's card shown again on the other hand ([Activate] bBothPromptsSameCard)
    bool Shows(Which a_which = Which::Other);

    // game's thread: the other hand's lower button activates what its prompt names
    void Activate();

    bool Pose(const Frame& a_frame, float a_width, float a_height, ui::PanelPose& a_out, Which a_which = Which::Other);
}
