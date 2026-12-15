# Comments from src/ActionsLogic.h

Every comment taken out of `src/ActionsLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <cstdint>`:

ActionsLogic.h - [Input] bSendActions: a control held, as the game's own devices report a button (measured with [Debug]
bLogInputEvents, HANDOFF "Actions"). No game types; tested in tests/ActionsTests.cpp.

**Line 9**, before `inline constexpr std::string_view kGameplayActions[]{`:

The game's actions in play that a VR control can be, as its gameplay map names them (measured, [Debug] bLogInputEvents, evl2): those
on the pad, then those only on the keyboard. Left out: Move and Look (sticks), Forward, Back, StrafeLeft and StrafeRight (the moving
stick does them), ZoomIn and ZoomOut (the mouse wheel), and Screenshot, Console, ConsoleToggles and CameraPath. Their order is the
Controls page's.

**Line 21**, before `struct Step`:

What one frame sends for a button: nothing, or one event with its value and the seconds it's been held.

**Line 35**, before `inline Step StepTrack(Track& a_t, bool a_down, double a_now)`:

The pad's own events: one each frame the button is down, the first with 0 held and each after with the time since it went down;
as it's let go, one with value 0 and the whole time held; nothing while it stays up.

**Line 50**, before `inline constexpr bool FlightSends(std::uint32_t a_pad, std::uint32_t a_flight) { return (a_pad & a_flight) == 0; }`:

[Input] bFlightActions: whether a control goes as its action while a vertibird flies you, as it does in play. The flight's context
sits on play's and takes two buttons of the pad (a_flight: A, its Land, and Y, its BailOut); a control whose action is on one of
those (a_pad, the gameplay map's pad button for it, 0 for none) goes on the pad, so the flight's menu hears it.

**Line 55**, before `struct Repress`:

[Input] bJetpackOnHold: the game's jetpack starts only on a fresh press of Jump, 0 held, while the player is already jumping or in
the air (JetpackEffect's handler 0x140b80500, ID 2226248, decompiled); a press held from the ground only jumps. So a held Jump
shows let go for one frame once the player is off the ground, then down again, a fresh press; once a hold. Its real let-go still
reaches the game, which is what stops the thrust. Whether Jump shows down this frame:

**Line 61**, after `bool done = false;`: this hold has had its fresh press

**Line 76**, before `struct Seen`:

[Input] bStepEachReceiver: one receiver's own view of a control (PlayerControls, MenuControls, the jetpack's), stepped when that
receiver takes its turn, not once a headset frame for all. A frame stepped once and shared reaches only the receivers that run before
the next headset frame begins; across a hitch the headset's frame can turn over between PlayerControls and MenuControls, and the one
left out then first sees a press already held (jp20: MenuControls 0 held, PlayerControls 0.006, and the game didn't jump), or never
sees a let-go. Stepped at each receiver's own turn, each gets every press first at 0 held and every let-go, and its own frame up
for bJetpackOnHold (a_jetpack: this control is Jump with it on). a_upForJet: set when this step is that frame up. A tap begun and
ended between two of a receiver's turns is still not seen by it.
