# Comments from src/Actions.h

Every comment taken out of `src/Actions.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <cstdint>`:

Actions.h - the game's own actions (its user events: Jump, Sneak, Activate...) sent to it as input events, the way its devices'
events reach it, instead of as presses of a pretend Xbox pad. See Actions.cpp.

**Line 8**, before `inline constexpr int kFlickUp = 12, kFlickDown = 13, kSlots = 14;`:

What can be held: the twelve controls in the order of Settings::map, then the turning stick's flick up and flick down. Each is
read from its own setting, a pad button's name or an action's.

**Line 12**, before `void Hold(int a_slot, bool a_down);`:

From the pad's side: the slot is held or not.

**Line 15**, before `void Pressed(int a_slot, bool a_down);`:

From the pad's side: the control itself is held, whether it goes as an action or not (Hold's is only while it does).

**Line 18**, before `bool Takes(int a_slot);`:

The slot goes to the game as an action now: [Input] bSendActions, plain play, and its setting is a pad button the game's gameplay
map has an action on, or the name of an action the game has.

**Line 22**, before `bool InPlay();`:

The game's gameplay input context is on top (plain play: no menu, no workshop mode), as of this frame's events; false until
the first, and always with [Input] bEnabled and [Debug] bLogInputEvents both off.

**Line 26**, before `int TopContext();`:

The game's input context on top (UserEvents::INPUT_CONTEXT_ID: 0 play, 3 the Pip-Boy, 13 VATS...), as of this frame's events; -1
until the first, and always with [Input] bEnabled and [Debug] bLogInputEvents both off.

**Line 29**, before `bool Flying();`:

A vertibird is flying you: its own context on top, whose buttons are A (Land) and Y.

**Line 31**, before `inline constexpr int kStackKept = 8;`:

The contexts on the game's stack, the bottom first (the top last), at most kStackKept of them; returns how many.

**Line 34**, before `std::uint32_t MenuButtons();`:

[Input] bMenuLayout: the pad buttons a menu's context on the game's stack has (RouteLogic.h MenuButtons); 0 before the maps load.

**Line 36**, before `int MenuKey(std::uint32_t a_pad);`:

[Input] bMenuLayout in the mouse mode: the key (a virtual key) the game's keyboard map puts on the same event as the pad button
a_pad, in the topmost menu context on the game's stack that has the button and a key for its event; 0 none.

**Line 40**, before `std::uint32_t PadFallback(int a_slot);`:

For a setting that names an action, the pad button the game's gameplay map puts it on (an XInput bit, or 0x10000 and 0x20000 for
LT and RT), pressed when the action isn't sent; 0 if it has none, or the map isn't read yet.

**Line 43**, before `std::uint32_t PromptPad(int a_slot);`:

[Input] sPromptControl: the pad button this control presses for the game's prompt while it waits; 0 when it doesn't.

**Line 46**, before `bool IsMelee(int a_slot);`:

The slot's setting is the game's bash, its Melee action, named so or as the pad button the gameplay map puts it on (RB); false
until the map is read.

**Line 50**, before `std::uint32_t JumpPadBit();`:

[Input] bJetpackOnHold: the pad button the game's gameplay map puts Jump on (an XInput bit; 0 if none, or the map isn't read yet),
and whether the player was jumping or in the air as of PlayerControls' last turn (false with the setting off).

**Line 55**, before `void JumpToPlayer(bool a_down);`:

[Workshop] bOffTriggerWires: while a_down, PlayerControls alone gets Jump, events of NGVR's own, not the pad's Y (which the workshop
takes as Attach Wire on a thing that takes a wire, and doesn't jump). Called each poll from Input.cpp.

**Line 59**, before `void Move(bool a_on, float a_x, float a_y);`:

[VATS] bWalk: while a_on, PlayerControls gets a left-stick event of NGVR's own each frame, the gameplay map's 'Move' at a_x, a_y
(the stick's -1 to 1), before the game's events; one more at rest after a_on goes false. In VATS the pad's own stick events
aren't 'Move'. Called each frame from the main thread.

**Line 64**, before `void Install();`:

Hooks the two receivers of the game's input events, PlayerControls and MenuControls, when [Input] bEnabled or [Debug]
bLogInputEvents is on: each frame there, every control's setting is read against the game's gameplay map, and with [Input]
bSendActions the actions are sent. Called once at plugin load.
