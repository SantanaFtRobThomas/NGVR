# Comments from src/OffPrompt.h

Every comment taken out of `src/OffPrompt.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "GlyphLogic.h"`:

OffPrompt.h - [Activate] bBothPrompts: a prompt on each hand, as FO4VR has (its WSInteractRolloverPrimary and Secondary). The game's
pick, its prompt and its Activate stay sHand's hand's; what the other hand's line meets gets a prompt of NGVR's on that hand (its
name over the other hand's lower button and the game's verb for it), and that button activates it.

**Line 16**, before `enum class Which { Other, Game };`:

Which card: the other hand's ([Activate] bBothPrompts), or the game's own prompt as a card of the same kind ([Activate]
bCardPrompt), on the hand that has the game's pick in place of the HUD's rollover.

**Line 22**, after `std::string   name;`: what it is ("Desk")

**Line 23**, after `std::string   verb;`: what the button does to it, the game's ("Search")

**Line 33**, before `bool Shows(Which a_which = Which::Other);`:

Any thread: a card to draw, Up's or, the other hand's, the game's card again ([Activate] bBothPromptsSameCard), whose lower
button is the game's.

**Line 37**, before `void Activate();`:

The press of the other hand's lower button: what its prompt names activated by the player, on the game's thread.

**Line 40**, before `bool Pose(const Frame& a_frame, float a_width, float a_height, ui::PanelPose& a_out, Which a_which = Which::Other);`:

The prompt's place this frame: sBothMount on the other hand (mirrored on the left). The game's: on the hand with the pick, at the
sMount of the [HandHud] piece that shows the HUD's rollover when that's the gun hand, else at sBothMount. a_width and a_height
in metres.
