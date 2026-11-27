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

    // Which card: the other hand's ([Activate] bBothPrompts), or the game's own prompt as a card of the same kind ([Activate]
    // bCardPrompt), on the hand that has the game's pick in place of the HUD's rollover.
    enum class Which { Other, Game };

    struct Line
    {
        std::string   name;    // what it is ("Desk")
        std::string   verb;    // what the button does to it, the game's ("Search")
        glyphs::Glyph glyph = glyphs::Glyph::None;   // the other hand's lower button; for the game's, the control that presses Activate
        std::string   verb2;   // the game's: a second button's word (a holotape's Play), or empty
        glyphs::Glyph glyph2 = glyphs::Glyph::None;
        bool          warned = false;          // the game's: [Activate] bCardWarnColour, the HUD shows it in tint, not its own colour
        float         tint[3]{ 1, 1, 1 };
        std::uint64_t serial = 0;   // changes as any of the above does
    };
    bool Current(Line& a_out, Which a_which = Which::Other);   // any thread: false while there's no prompt
    bool Up(Which a_which = Which::Other);                     // any thread: a prompt shows (the other's: its lower button is its)
    // Any thread: a card to draw, Up's or, the other hand's, the game's card again ([Activate] bBothPromptsSameCard), whose lower
    // button is the game's.
    bool Shows(Which a_which = Which::Other);

    // The press of the other hand's lower button: what its prompt names activated by the player, on the game's thread.
    void Activate();

    // The prompt's place this frame: sBothMount on the other hand (mirrored on the left). The game's: on the hand with the pick, at the
    // sMount of the [HandHud] piece that shows the HUD's rollover when that's the gun hand, else at sBothMount. a_width and a_height
    // in metres.
    bool Pose(const Frame& a_frame, float a_width, float a_height, ui::PanelPose& a_out, Which a_which = Which::Other);
}
