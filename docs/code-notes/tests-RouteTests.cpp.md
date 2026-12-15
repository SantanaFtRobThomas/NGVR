# Comments from tests/RouteTests.cpp

The comments taken out of `tests/RouteTests.cpp` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "RouteLogic.h"`:

RouteTests.cpp - RouteLogic.h: what each VR control does in each context. The expected values are the hint audit's measured dry
presses of 19 November (runs aud1 to aud19, the user's INI): HANDOFF "The hint audit".

**Line 14**, before `Now User()`:

The user's [Input] map: PrimaryAttack, VATS, Melee, None, Activate, Pipboy, ReadyWeapon, Pause, Sneak, Sprint, None, Pause, as the
gameplay map's pad buttons; right-handed, bSendActions, the quick menu on the right stick's click, VATS by the head.

**Line 38**, before `{`:

Play: every control as its action, the quick menu's click NGVR's, VATS held back by the head.

**Line 49**, before `{`:

A pad menu (aud2, aud4, aud6): the pad's buttons, the laser's trigger a click.

**Line 62**, before `{`:

The Pip-Boy (aud2): the left B is the pad's Y.

**Line 70**, before `Now l = n;`:

[Input] sPadYControl: a control, so left-handed it goes where its own switch puts it, the right hand here; the B now on the
left stays as play maps it.

**Line 77**, before `l = n;`:

Another control (a Vive wand's left menu button), or none.

**Line 84**, before `{`:

The mouse mode (aud3, aud16): keys and the click; nothing through the pad.

**Line 98**, before `{`:

Workshop mode, bTriggerAccepts: the pointing hand's trigger is the pad's A; the off hand's upper button the workshop's.

**Line 109**, before `n.acceptHand = -1;`:

The laser on a menu over it: not the accept (Input.cpp's laserClicks keeps acceptHand -1), the click.

**Line 114**, before `{`:

bTwoModes: General with something pointed at, then Spawn.

**Line 128**, after `n.twoTrigger = 0;`: Spawn: the off hand's trigger places

**Line 133**, before `{`:

[Workshop] bOffTriggerWires: in General the off hand's trigger is the pad's Y, the game's Attach Wire, not the VATS gate's.

**Line 151**, before `{`:

[Workshop] sSupplyLineControl: an off hand's control is the pad's RB, the workshop's Supply Line and Tag for Search.

**Line 163**, after `CHECK(SlotOfPad(u, kX) == RA);`: SCRAP stays the pointing hand's A

**Line 173**, before `{`:

Power armor, in play: the off hand's lower button is Activate's, as an action.

**Line 187**, before `{`:

[Activate] bEitherHand: the off hand's line has the pick, so its lower button is Activate's, as in power armor.

**Line 208**, before `{`:

Left-handed: the laser's click follows the hand the trigger is on, not the slot.

**Line 219**, before `{`:

[Input] bMenuLayout, with the contexts' pad buttons as the game's maps have them (aud1's log): 1 BasicMenuNav the d-pad, A and
B; 2 ThumbNav the sticks only; 3 the VirtualController LT, RT, Back, the stick clicks, LB, RB, X and Y; 15 a conversation A, B,
X and Y; 0 play everything (not a menu's).

**Line 234**, before `n.menuButtons = MenuButtons(pads, pipboy, 4);`:

The Pip-Boy: every control its own button; the left trigger LT, not VATS's gated LB; the laser's trigger clicks.

**Line 244**, before `n.menuButtons = MenuButtons(pads, talk, 2);`:

A conversation: A, B, X and Y the layout's; the grips and the left trigger as play has them.

**Line 249**, before `n.menuButtons = 0;`:

Play: none of it.

**Line 252**, before `n.menuButtons = MenuButtons(pads, pipboy, 4);`:

Left-handed, the A buttons switched: control 4 on the left hand is in the left A's place, so X.

**Line 259**, before `CHECK(MenuTakes(n.layout, MenuButtons(pads, pipboy, 4), 1) == (8u | 4u | 1u | 2u | 16u | 32u));`:

What the menu takes from NGVR's own uses: in the Pip-Boy every right button (its Back too), the left menu button not (Start
isn't its); in a conversation the A and B buttons only; in play nothing.

**Line 266**, before `{`:

bMenuLayout in the mouse mode: the perk chart's keys (lse3on, the game's maps): the grips its ranks' Ctrl and Alt, the right A
Accept's Enter, the right menu button Select's V; a place with no key keeps [Laser]'s; the laser's trigger clicks; the stick
clicks send none, the quick menu's is NGVR's.

**Line 282**, before `{`:

[Workshop] bNudgeBLeaves: in nudge mode the on hand's B is NGVR's (nudge mode off), the off hand's as before.

**Line 290**, before `{`:

[VATS] bFireCrit: with the meter full in VATS both lower buttons are NGVR's, the critical; the upper ones as before.

**Line 302**, before `{`:

[VATS] sCritHand=off (the default): only the off hand's X arms it; the gun hand's A is its own, as with the meter not full.

**Line 319**, before `{`:

[Lockpick] bVR: the lock's hand's trigger turns the lock, nothing on the pad; the other trigger as before.

**Line 330**, before `{`:

[Looks] bDoneOnRightGrip: the right grip is the pad's Start, Done; the left grip as before. In the mouse mode, Enter.

**Line 344**, before `{`:

[Looks] bNoFaceScreen: on the looks menu's first screen nothing presses the pad's A; the rest as before.

**Line 353**, before `{`:

[Looks] bNextOnLeftGrip: the left grip is the pad's RT, the right grip still Done; not in the mouse mode.

**Line 370**, before `{`:

[Input] sGripTriggerMenus: the grips are LT and RT, the laser's trigger still clicks, the other trigger presses nothing, and the
hints' LT and RT show the grips; on either hand alike, and not over the menu layout's LB and RB.

**Line 390**, before `{`:

[Input] sTriggerPadMenus: a video (PlayBinkMenu, its context's map has Start alone) takes the pad's Y from either trigger, and the
hint's Y shows the right trigger; the credits take B. The rest are as the menu has them. A laser hand doesn't make it a click.
