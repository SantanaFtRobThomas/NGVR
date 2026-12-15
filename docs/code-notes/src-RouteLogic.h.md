# Comments from src/RouteLogic.h

The comments taken out of `src/RouteLogic.h` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <array>`:

RouteLogic.h - what a press of each VR control does now, in one place: how it reaches the game (the pad, an action, a key, the
laser's click, NGVR's own, or not at all) and with what. Input.cpp presses the pad by it; the button hints are to be drawn from the
same route, so a hint names the control that does its job. No game types; tested in tests/RouteTests.cpp.

The decisions here hold for a context: the workshop's two modes, the Pip-Boy, power armor, the mouse mode, the quick menu's click.
What takes a control for a moment (a grab, a holster's press, the reload's hand) stays in Input.cpp: the hints don't change with it.

**Line 14**, before `inline constexpr std::uint32_t kA = 0x1000, kB = 0x2000, kX = 0x4000, kY = 0x8000, kLB = 0x0100, kRB = 0x0200, kLT = 0x10000, kRT = 0x20000;`:

The pad's buttons as Input.cpp presses them: XInput's bits, and NGVR's own tags for the triggers (InputLogic.h PadBitOf).

**Line 17**, after `inline constexpr int           kEnterKey = 0x0D;`: VK_RETURN: the keyboard's Done in the looks menu (its hint's PC key, "Enter")

**Line 20**, before `enum class Kind : std::uint8_t { Trigger, Grip, A, B, StickClick, Menu };`:

The twelve controls in Settings::map's order, by what they are.

**Line 26**, before `inline constexpr int kHome[12]{ 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 1, 0 };`:

Each control's place, by Settings::map's order: the hand it's on with no switch (SideLogic.h kControlHand), and the control in the
same place on the other hand. A control moved to the other hand (left-handed) is in its twin's place there.

**Line 32**, before `inline constexpr int kContexts = 33;`:

The game's input contexts (UserEvents::INPUT_CONTEXT_ID) in which a menu has the controls: BasicMenuNav, the VirtualController
(the Pip-Boy, containers, terminals, the pause menu), the two cursors, the console, books, lockpicking, conversations, the looks
menu, the pause menu, the perk chart's two, the main menu, Bink's, the robot workbench's, Creation Club's. Not play's own: play,
ThumbNav (the sticks), VATS and its playback, the workshop, scopes, sitting, the loot list and the rollovers, the vertibird. Each
as measured on the game's stack (ctk1 to ctk16).

**Line 45**, before `using ContextPads = std::array<std::uint32_t, kContexts>;`:

The pad buttons each context's map has (an XInput bit each, the triggers by NGVR's tags), by context.

**Line 47**, before `inline std::uint32_t MenuButtons(const ContextPads& a_pads, const int* a_stack, int a_n)`:

The pad buttons a menu's context on the game's stack (a_stack, a_n of them) has: the menu layout's buttons that go to it.

**Line 56**, before `inline std::uint32_t MenuTakes(const std::array<std::uint32_t, 12>& a_layout, std::uint32_t a_menuButtons, int a_hand)`:

[Input] bMenuLayout: the VR buttons of a_hand (Headset.h's bits: A 1, B 2, grip 4, trigger 8, stick click 16, menu 32) whose place
has a menu button (a_layout, by place) that a menu's context on the stack has (a_menuButtons): a press of one begun now is the
menu's, and NGVR's own uses of it (the grab, throwing, the holsters, the reload, the barrel's hold) stand aside till it's let go.

**Line 69**, before `inline constexpr int kKeySlots[6]{ 4, 5, 6, 7, 10, 11 };`:

[Laser]'s mouse-mode keys (sRightA, sRightB, sLeftA, sLeftB, sRightMenu, sLeftMenu) by the control each is for (Panel.cpp kKeyControl).

**Line 72**, before `enum class Via : std::uint8_t`:

How a press reaches the game.

**Line 80**, after `Ngvr,`: NGVR's own: the quick menu, the workshop's modes, the sticks given back

**Line 84**, before `enum class Why : std::uint8_t`:

Why a control isn't its setting's.

**Line 114**, before `struct Use`:

What a press does. pad: the pad button a press sets (Input.cpp's bit): for an action, the pad button the game shows for it; for
the laser's click, the trigger whose byte Input.cpp then clears. nominal: the one its setting names. nearHead: [Input] fVatsNearHeadMetres, only for a press begun
by the head.

**Line 130**, before `struct Now`:

What the route is decided by. A hand of -1: none.

**Line 187**, before `for (int j = 0; j < 6; ++j)`:

Input.cpp's pad isn't connected: the face and menu buttons send their keys, the laser's trigger clicks (Panel.cpp).

**Line 190**, before `if (const int key = a_n.menuKeys[PlaceOf(i, h)]; key != 0 && k != Kind::StickClick) { x.via = Via::Key; x.key = key; x.why = Why::MenuLayout; }`:

[Input] bMenuLayout: the key the game puts on the same job as the control's menu button: the perk chart's ranks on Ctrl
and Alt for the grips, its Accept on Enter for the right A. Not the stick clicks: both at once are NGVR's hold.

**Line 202**, before `if (k == Kind::Trigger && a_n.triggerPad != 0) { x.pad = a_n.triggerPad; x.why = Why::TriggerPad; x.nearHead = false; }`:

[Input] sTriggerPadMenus: a video's skip (PlayBinkMenu, the pad's Y) or the credits' back (CreditsMenu, B), by either
trigger; the panel has no laser there, so neither is a click (the user, 26 November: "trigger squeeze to skip").

**Line 206**, before `else if (i == a_n.padYSlot && a_n.pipboyY) { x.pad = kY; x.why = Why::PipboyY; }`:

[Input] sPadYControl: a control, not a place, so it's on whichever hand its own left-handed switch puts it, and any
controller's: a Vive wand has no upper button, an Index's left one is B.

**Line 211**, before `else if (k == Kind::Grip && a_n.gripTriggers) { x.pad = h == 0 ? kLT : kRT; x.why = Why::GripTriggers; }`:

[Input] sGripTriggerMenus: the left grip the pad's LT, the right its RT; the trigger that isn't the laser's presses nothing,
so the hints show the grips (the robot workbench's Rotate, the user's play test of 2026-11-22).

**Line 215**, before `if (const std::uint32_t menu = a_n.layout[PlaceOf(i, h)]; x.why == Why::Setting && menu != 0 && (a_n.menuButtons & menu) != 0) {`:

[Input] bMenuLayout: the control's own button, where a menu's context on the stack has it; elsewhere, as play has it (a
conversation has A, B, X and Y only, so the grips stay play's there).

**Line 220**, after `x.nearHead = false;`: VATS's gate is play's

**Line 233**, before `if (k == Kind::Trigger && h == a_n.wireHand) { x.pad = kY; x.via = Via::Pad; x.why = Why::WorkshopWire; x.nearHead = false; }`:

[Workshop] bOffTriggerWires: the pad's Y, which the game's workshop bar shows as ATTACH WIRE, where bTwoModes leaves that
trigger nothing and has the button play gives Y. Not the VATS gate's: workshop mode has no VATS.

**Line 236**, before `if (i == a_n.rbSlot) { x.pad = kRB; x.via = Via::Pad; x.why = Why::WorkshopSupply; x.nearHead = false; }`:

[Workshop] sSupplyLineControl: the pad's RB, the workshop's SUPPLY LINE and TAG FOR SEARCH, which bTwoModes left on nothing.

**Line 238**, before `if (crit) { x.pad = 0; x.via = Via::Ngvr; x.why = Why::VatsCrit; }`:

[VATS] bFireCrit: the lower button of the hand sCritHand names (the off hand's, X for the right-handed) arms the critical
(Input.cpp, vats::CritPress); the other's press is its own, as with the meter not full.

**Line 241**, before `if (((i == 0 && x.nominal == kRT) || (i == 1 && x.nominal == kLT)) && h == a_n.laserHand && x.pad == x.nominal && x.why != Why::MenuLayout) {`:

Input.cpp's post-pass: the trigger's byte is cleared when control 0 is the pad's RT, or control 1 its LT, on the laser's hand.
pad stays: the press sets the byte, and the post-pass clears it.

**Line 246**, before `if (k == Kind::Trigger && h == a_n.laserHand && x.why == Why::MenuLayout && (x.pad == kRT || x.pad == kLT)) x.via = Via::Click;`:

The menu layout's trigger on the laser's hand clicks too, and presses nothing (Input.cpp keeps it from the pad).

**Line 248**, before `if (k == Kind::Trigger && h == a_n.lockTurnHand) { x.pad = 0; x.via = Via::Ngvr; x.why = Why::LockTurn; }`:

[Lockpick] bVR: the lock's hand's trigger turns the lock, read from the hand by Lockpick.cpp; nothing on the pad.

**Line 250**, before `if (a_n.looksNoFace && x.pad == kA) { x.pad = 0; x.via = Via::None; x.why = Why::LooksNoFace; }`:

[Looks] bNoFaceScreen: the first screen's A is its FACE only.

**Line 252**, before `if (a_n.conversationNoA && (x.pad == kA || (x.via == Via::Action && x.nominal == kA))) { x.pad = 0; x.via = Via::None; x.why = Why::ConversationA; x.n`:

[Input] bFlickSkipsLine: the game's skip is the pad's A, and so is its Activate once the conversation ends: a skip pressed
as the last line ended activated the speaker again (the user, 1 December: "A also activates things which made the
conversation restart at V118"). The flick down skips (Input.cpp); the replies are the laser's.

**Line 257**, before `if ((a_n.armorExit || a_n.offPicks) && !a_n.mouse)`:

bPowerArmorExitOffHand: the off hand's lower button presses what the control set to Activate does (Input.cpp activateSlot), or
the pad's A with none.
[Activate] bEitherHand: the same while the off hand's line has the pick.

**Line 271**, before `if (a_n.onActivateIdle && !a_n.mouse && a_n.activateSlot >= 0 && a_n.activateSlot < 12 && a_n.hand[a_n.activateSlot] != off) {`:

[Activate] bEitherHand: the gun hand's control set to Activate activates only what its own line meets, and while the off
hand has the pick its line meets nothing, so it presses nothing (Reload.cpp's eject takes it as nothing to activate).

**Line 282**, before `inline int SlotOfPad(const Uses& a_u, std::uint32_t a_pad)`:

The control whose press reaches the game as this pad button now, in play's order of preference: through the pad or as an action,
not one held back by the head (fVatsNearHeadMetres) if another does it. -1 for none. The off hand's lower button while its line
has the pick ([Activate] bEitherHand) comes first, so the prompt on that hand shows its own button.

**Line 299**, before `inline int SlotOfKey(const Uses& a_u, int a_vk)`:

The control that sends this key in the mouse mode. -1 for none.
