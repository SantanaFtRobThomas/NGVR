# Comments from src/InputLogic.h

Every comment taken out of `src/InputLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <algorithm>`:

InputLogic.h - the two stick clicks. Alone, each is the game's (sprint and sneak on the pad); both together are NGVR's hold (recentre,
the menu, grip adjust mode). Hands can't press both on the same frame, so the first one down waits a moment before the game sees it.
And what each stick is for ([Input] sLeftStick, sRightStick): one moves; the other turns, and a flick of it up or down presses a button.

**Line 15**, before `enum class StickRole { None, Move, Turn };`:

What a stick does. Move: the player walks and strafes by it. Turn: its x turns the player, snapping or smooth, and in play a flick
up or down presses [Input] sTurnStickUp or sTurnStickDown; in a menu that pauses the game its y goes to the pad, to scroll.

**Line 34**, before `struct Flick`:

A flick up or down, held: on once the stick's y is past a_threshold and more than its x, so a turn pushed a little up isn't one;
off again once it's back under half that.

**Line 48**, before `struct ThumbStick`:

[Reload] bHammerFlickMoveStick: the gun hand's stick as the hammer's thumb when it's the moving stick, as left-handed. a_grip: the gun
hand's grip is the hammer's. The stick's the thumb's, and walks nowhere (ours), from when it's near the middle with the grip held,
so a walk already going goes on, till it's back there with the grip let go. True on the poll a flick back begins.

**Line 66**, before `inline int StepSnap(bool& a_armed, float a_x, float a_y, float a_threshold)`:

A snap turn: +1 right or -1 left once the stick's x is past a_threshold and more than its y, so a flick up doesn't turn; then
nothing until it's back under the threshold.

**Line 78**, after `float down[2]{};`: seconds each has been down, while the other hasn't joined

**Line 79**, after `float pulse[2]{};`: seconds left of a tap that ended before the wait, still being shown to the game

**Line 80**, after `bool  passing[2]{};`: reached the game this press

**Line 81**, after `bool  together = false;`: both went down: neither reaches the game until both are up

**Line 89**, before `inline SticksOut StepSticks(Sticks& a_s, bool a_left, bool a_right, float a_dt, float a_wait)`:

One poll. a_wait: how long a click alone waits before the game sees it; 0 = at once. A click let go before the wait is shown to the
game for a_wait after, so a quick tap still sprints or sneaks. The other click joining within the wait makes them the hold, and
nothing of either reaches the game until both are up.

**Line 109**, after `if (a_s.down[h] > 0 && !a_s.passing[h] && !a_s.together && a_wait > 0) a_s.pulse[h] = a_wait;`: a tap: show it now

**Line 121**, before `inline bool HeldFor(float& a_held, bool a_down, float a_dt, float a_hold)`:

A press that counts once it's been held a_hold seconds; a_held carries how long so far. 0 counts it at once.

**Line 128**, before `inline int QuickClickHand(bool a_quickEnabled, int a_openHand) { return a_quickEnabled ? a_openHand : -1; }`:

[Quick] sOpen: the hand whose stick click opens the quick menu (0 left, 1 right); -1 with [Quick] bEnabled off.

**Line 131**, before `inline bool ReachesGame(int a_control, int a_hand, int a_quickHand) { return !((a_control == 8 || a_control == 9) && a_hand == a_quickHand); }`:

Whether control a_control (Settings::map's order: 8 and 9 the stick clicks), on hand a_hand now, can reach the game at all: the
quick menu's stick click never does. Input.cpp decides the press by this, and [Prompts] bTrueHints puts no hint on a control
that can't (PromptsLogic.h WantedMark's a_taken), so the two can't disagree.

**Line 136**, before `inline int MenuStickHand(StickRole a_role, int a_laserHand)`:

[Laser] bHandStickSteps: the hand whose stick does a_role while the laser on a_laserHand works a menu: the laser's moves (it steps
the menu, as the pad's left stick), the other turns (the pad's right stick). -1 when there's no such hand (a_laserHand -1, or None).

**Line 144**, before `inline std::uint32_t PadBitOf(std::string_view a_name)`:

A pad button by its name in the INI (lower case): its XInput bit, or for the triggers NGVR's own tags 0x10000 (LT) and 0x20000 (RT),
which aren't XInput bits; 0 for anything else, None included.

**Line 157**, before `struct TriggerPadEntry`:

[Input] sTriggerPadMenus: "Menu:Button" entries, comma separated ("PlayBinkMenu:Y,CreditsMenu:B"): a menu by the game's name and
the pad button both triggers press while it's up, by PadBitOf's names in any case. An entry without a known button is left out.

**Line 187**, before `inline std::string_view PadNameOf(std::uint32_t a_bit)`:

And back: a pad button's name in the INI (lower case) by its bit, the triggers by NGVR's tags; "" for anything else.

**Line 196**, before `struct NearGate { bool down = false, passes = false; };`:

[Input] fVatsNearHeadMetres: a control mapped to VATS reaches the game only for a press that began with its hand within a_near of
the head (between the eyes); a press begun further off reaches nothing until it's let go, so the trigger can work a bolt or hang
free the rest of the time. The decision is made as the press goes down and kept until it's let go, so moving the hand while it's
held changes nothing. a_near 0: every press, wherever the hand is. An unknown distance (no pose) is far.

**Line 209**, before `struct TapCap { bool down = false, capped = false; float held = 0; };`:

[Input] fPowerArmorOnHandTapSeconds: in power armor the on hand's Activate reaches the game for at most a_cap seconds of each press,
so a tap still activates what you look at but a hold can't reach the game's hold to leave the armor; that's the off hand's
([Input] bPowerArmorExitOffHand). Whether a press is capped is decided as it goes down (a_applies then) and kept until it's let go.
a_cap 0: never capped.

**Line 224**, before `struct HoldOrTap { bool down = false, gated = false, fired = false; float held = 0, tapLeft = 0; };`:

[Workshop] bHoldToEnter: a press of the off hand's upper button begun in play with a workshop near is held back from the game. Let go
before a_hold seconds, it reaches the game then, as a press of a_tap seconds (the button's own control: Pause); held that long, it
fires once (workshop mode starts) and never reaches the game. A press begun with a_applies false reaches the game as it is.

**Line 246**, before `inline std::uint32_t GameCodeOf(std::uint32_t a_bit) { return a_bit == 0x10000 ? 0x9 : a_bit == 0x20000 ? 0xa : a_bit; }`:

The code the game's control map has for a pad button: the XInput bit, but 0x9 and 0xa for the triggers (measured, its gameplay
map: SecondaryAttack 0x9, PrimaryAttack 0xa). And back.
