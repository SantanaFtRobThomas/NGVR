#pragma once
// Actions.h - the game's own actions (its user events: Jump, Sneak, Activate...) sent to it as input events, the way its devices'
// events reach it, instead of as presses of a pretend Xbox pad. See Actions.cpp.
#include <cstdint>

namespace ngvr::actions
{
    // What can be held: the twelve controls in the order of Settings::map, then the turning stick's flick up and flick down. Each is
    // read from its own setting, a pad button's name or an action's.
    inline constexpr int kFlickUp = 12, kFlickDown = 13, kSlots = 14;

    // From the pad's side: the slot is held or not.
    void Hold(int a_slot, bool a_down);

    // From the pad's side: the control itself is held, whether it goes as an action or not (Hold's is only while it does).
    void Pressed(int a_slot, bool a_down);

    // The slot goes to the game as an action now: [Input] bSendActions, plain play, and its setting is a pad button the game's gameplay
    // map has an action on, or the name of an action the game has.
    bool Takes(int a_slot);

    // The game's gameplay input context is on top (plain play: no menu, no workshop mode), as of this frame's events; false until
    // the first, and always with [Input] bEnabled and [Debug] bLogInputEvents both off.
    bool InPlay();

    // The game's input context on top (UserEvents::INPUT_CONTEXT_ID: 0 play, 3 the Pip-Boy, 13 VATS...), as of this frame's events; -1
    // until the first, and always with [Input] bEnabled and [Debug] bLogInputEvents both off.
    int TopContext();
    // A vertibird is flying you: its own context on top, whose buttons are A (Land) and Y.
    bool Flying();
    // The contexts on the game's stack, the bottom first (the top last), at most kStackKept of them; returns how many.
    inline constexpr int kStackKept = 8;
    int ContextStack(int (&a_out)[kStackKept]);
    // [Input] bMenuLayout: the pad buttons a menu's context on the game's stack has (RouteLogic.h MenuButtons); 0 before the maps load.
    std::uint32_t MenuButtons();
    // [Input] bMenuLayout in the mouse mode: the key (a virtual key) the game's keyboard map puts on the same event as the pad button
    // a_pad, in the topmost menu context on the game's stack that has the button and a key for its event; 0 none.
    int MenuKey(std::uint32_t a_pad);

    // For a setting that names an action, the pad button the game's gameplay map puts it on (an XInput bit, or 0x10000 and 0x20000 for
    // LT and RT), pressed when the action isn't sent; 0 if it has none, or the map isn't read yet.
    std::uint32_t PadFallback(int a_slot);
    // [Input] sPromptControl: the pad button this control presses for the game's prompt while it waits; 0 when it doesn't.
    std::uint32_t PromptPad(int a_slot);

    // The slot's setting is the game's bash, its Melee action, named so or as the pad button the gameplay map puts it on (RB); false
    // until the map is read.
    bool IsMelee(int a_slot);

    // [Input] bJetpackOnHold: the pad button the game's gameplay map puts Jump on (an XInput bit; 0 if none, or the map isn't read yet),
    // and whether the player was jumping or in the air as of PlayerControls' last turn (false with the setting off).
    std::uint32_t JumpPadBit();
    bool          Airborne();

    // [Workshop] bOffTriggerWires: while a_down, PlayerControls alone gets Jump, events of NGVR's own, not the pad's Y (which the workshop
    // takes as Attach Wire on a thing that takes a wire, and doesn't jump). Called each poll from Input.cpp.
    void JumpToPlayer(bool a_down);

    // [VATS] bWalk: while a_on, PlayerControls gets a left-stick event of NGVR's own each frame, the gameplay map's 'Move' at a_x, a_y
    // (the stick's -1 to 1), before the game's events; one more at rest after a_on goes false. In VATS the pad's own stick events
    // aren't 'Move'. Called each frame from the main thread.
    void Move(bool a_on, float a_x, float a_y);

    // Hooks the two receivers of the game's input events, PlayerControls and MenuControls, when [Input] bEnabled or [Debug]
    // bLogInputEvents is on: each frame there, every control's setting is read against the game's gameplay map, and with [Input]
    // bSendActions the actions are sent. Called once at plugin load.
    void Install();
}
