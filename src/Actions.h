#pragma once
// Actions.h - the game's own actions (its user events: Jump, Sneak, Activate...) sent to it as input events, the way its devices'
// events reach it, instead of as presses of a pretend Xbox pad. See Actions.cpp.
#include <cstdint>

namespace ngvr::actions
{
    // The things that can be held: the turning stick's flick up and flick down.
    inline constexpr int kFlickUp = 0, kFlickDown = 1, kSlots = 2;

    // From the pad's side: slot is held or not, as the gameplay action the game puts on this pad button (an XInput bit).
    void Hold(int a_slot, std::uint32_t a_padBit, bool a_down);

    // [Input] bSendActions is on and the game is in plain play, so a held slot goes as the game's action, not the pad button.
    bool Sending();

    // Hooks the two receivers of the game's input events, PlayerControls and MenuControls, when [Debug] bLogInputEvents or
    // [Input] bSendActions is on. Called once at plugin load.
    void Install();
}
