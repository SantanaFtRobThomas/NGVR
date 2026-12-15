# Comments from src/Input.cpp

Every comment taken out of `src/Input.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 39**, before `struct XINPUT_GAMEPAD { std::uint16_t wButtons; std::uint8_t bLeftTrigger, bRightTrigger; std::int16_t sThumbLX, sThumbLY, sThumbRX, sThumbRY; };`:

XInput's structures, so <xinput.h> and its import library aren't needed.

**Line 57**, after `std::atomic<float> g_lastMoveX{ 0 }, g_lastMoveY{ 0 };`: input::LastMove

**Line 58**, after `std::atomic<bool> g_stickTaken[2]{};`: [Workshop] bTwoModes: the workshop has this hand's stick, so StickWith leaves it out

**Line 60**, after `std::atomic<bool> g_hammerGunGrip{ false };`: input::HammerHasGunGrip

**Line 62**, before `struct Control { int hand; std::uint32_t bit; };`:

The twelve VR controls, in the order of Settings::map, as (hand, button bit) pairs.

**Line 69**, before `std::uint32_t PadFor(const std::string& a_name, int a_slot)`:

What a control or flick presses on the pad when it isn't sent as an action: its pad button, or for the name of one of the game's
actions, the pad button the game's gameplay map puts that on (Actions.cpp).

**Line 73**, after `if (const auto prompt = actions::PromptPad(a_slot)) return prompt;`: [Input] sPromptControl

**Line 78**, before `bool GripTriggerMenuUp()`:

[Input] sGripTriggerMenus: one of those menus is open (the robot workbench's RobotModMenu by default). The names are made
into the game's strings once per list.

**Line 102**, before `std::atomic<bool> g_padSqueeze[2]{};`:

[Input] sTriggerPadMenus: each hand's trigger press that went down as such a menu's, till it's let go (input::TriggerPadSqueeze).

**Line 105**, before `std::uint32_t TriggerPadNow()`:

[Input] sTriggerPadMenus: the pad button both triggers press now, by the first entry whose menu is open; 0 for none. The entries
are made into the game's strings once per list. Any thread.

**Line 116**, after `if (!s_entries) s_entries = new std::vector<std::pair<RE::BSFixedString, std::uint32_t>>();`: never freed, as GripTriggerMenuUp's

**Line 129**, before `bool ConversationHeld(const Settings& s, bool* a_linePlays = nullptr)`:

[Input] bFlickSkipsLine: a conversation open now, or ended under fConversationGraceSeconds ago; a_linePlays, a line being spoken
(the game's skip skips it) rather than the choices up. Any thread: RouteNow runs on the UI thread for the hints too.

**Line 145**, before `route::Now RouteNow(const Settings& s, bool a_underBox = false)`:

What each control's route is decided by now (RouteLogic.h), from the settings and the game's state. A press keeping the part it
went down with (bPowerArmorExitOffHand, bLeaveHoldKeepsButton) is PadFromFrame's, put on after.
a_underBox: as the workshop's own controls are under a game box over it (its first-time tutorial), for that box's glyphs
(Prompts.cpp, FixWorkshopBox): the workshop's context, bTwoModes as in workshop mode, and no menu's buttons on the stack.

**Line 164**, before `const bool two = workshop::TwoModes() && (a_underBox || !panel::Up());`:

[Workshop] bTwoModes (WorkshopLogic.h): not with a game menu over the workshop (its first message box, Store's question):
every control is as [Input] maps it there.

**Line 169**, before `const bool laserClicks = !a_underBox && s.workshopLaserTriggerClicks && panel::ClickHand() == n.pointing;`:

[Workshop] bTriggerAccepts: in workshop mode the pointing hand's trigger is the pad's A, the workshop's Accept. Not with
bTwoModes, whose triggers tap it.
[Workshop] bLaserTriggerClicks: not while that hand's laser is on a menu's panel, where its trigger clicks what it points at. The
scrap and store question (ExamineConfirmMenu) took the pull as A, its Yes, as well as the click on its Cancel (the user, 2026-11-17,
item 34: "whether I press cancel or scrap... it scraps it either way").

**Line 176**, before `static const RE::BSFixedString& s_pipboyName = Forever<RE::BSFixedString>("PipboyMenu");`:

[Input] bPipboyYIsPadY: in the Pip-Boy the Quest's Y is the pad's Y, as its hints draw it (the perk chart on STAT), not
sLeftB's Pause, which shut the Pip-Boy for the pause menu (the user, 2026-11-17).
[Input] bSitYIsPadY: so too while you sit, where the pad's Y is the game's Wait (the user's play test of 4 December: "Y opens up
pause menu so suppress that whilst sitting").

**Line 183**, after `n.padYSlot = s.padYSlot;`: [Input] sPadYControl

**Line 184**, before `static const RE::BSFixedString& s_looksName = Forever<RE::BSFixedString>("LooksMenu");`:

[Looks] bDoneOnRightGrip: in the looks menu (the mirror, the barber, the surgeon) the right grip is its Done, the pad's Start
(the user's play test of 2026-11-21: "it shows the menu button for 'done'. Make it rgrab").

**Line 189**, before `n.looksNext = s.looksNextOnLeftGrip && looksUp;`:

[Looks] bNextOnLeftGrip: the left grip is the pad's RT there, the preset's next; the right trigger is the laser's click, so
nothing pressed RT and its hint kept the game's own glyph (the user's play test of 2026-11-21, item 11: "the RT glyph?").

**Line 192**, after `n.looksNoFace = prompts::LooksFaceUp();`: [Looks] bNoFaceScreen

**Line 193**, after `n.gripTriggers = GripTriggerMenuUp();`: [Input] sGripTriggerMenus

**Line 194**, after `n.triggerPad = TriggerPadNow();`: [Input] sTriggerPadMenus

**Line 204**, before `n.offBack = (s.workshopOffHandBack || two) && workshop::InMode();`:

[Workshop] bOffHandBack: in workshop mode the off hand's upper face button is the workshop's, not its control's.

**Line 207**, before `if (s.workshopNudgeBLeaves && workshop::Nudging() && workshop::InMode() && !panel::Up() && !menu::QuickOpen()) n.nudgeLeaveHand = s.gunHand;`:

[Workshop] bNudgeBLeaves: with something held to nudge, the on hand's B switches nudge mode off (with the quick menu open,
Menu.cpp does). Not with nothing held: B backs out of the build menu's rows then, as the game has it (nbl1).

**Line 212**, after `n.lockTurnHand = lockpick::Active() ? lockpick::LockHand() : -1;`: [Lockpick] bVR

**Line 213**, after `n.conversationNoA = ConversationHeld(s);`: [Input] bFlickSkipsLine

**Line 214**, before `n.armorExit = s.powerArmorExitOffHand && actions::InPlay() && RE::PowerArmor::PlayerInPowerArmor();`:

[Input] bPowerArmorExitOffHand: in power armor, in play, the off hand's lower face button is Activate, whose hold gets you out.

**Line 216**, before `n.offPicks = actions::InPlay() && hands::PickFound() && hands::PickHand() == 1 - s.gunHand;`:

[Activate] bEitherHand: in play, the off hand's line has the pick and meets something: its lower button is Activate.

**Line 219**, before `n.laserHand = a_underBox ? -1 : n.mouse ? s.laserHandAt : panel::ClickHand() >= 0 ? panel::ClickHand() : terminal::ClickHand();`:

On the panel, or on a terminal's monitor ([Terminal] bLaserOnMonitor), the laser's trigger is a click, not the pad's.

**Line 221**, before `if (s.workshopOffTriggerWires && two && !n.mouse) {`:

[Workshop] bOffTriggerWires: in bTwoModes' General the off hand's trigger is nothing's, and the off hand's upper button, the
one play gives the pad's Y, is the modes' tap: the trigger is the pad's Y, the game's Attach Wire (ATTACH WIRE on its bar),
pointed at something a wire goes to (the game's own test, Workshop.cpp). Elsewhere the workshop gives the pad's Y to the
player's Jump: 83 units with nothing pointed at (wir1), 79 at a wooden floor (wir6). With a wire held, Carry, the game's
Attach Wire again ends it on what's pointed at; the game's A does nothing to a wire (wir2), so the wire's trigger is the
pad's Y even where bPlaceOnPointingTrigger=0 has the off trigger place.

**Line 234**, before `if (const auto rb = static_cast<workshop::SupplyControl>(s.workshopSupplyLineControl);`:

[Workshop] sSupplyLineControl: in bTwoModes the pad's RB, the workshop's RShoulder (SUPPLY LINE on a settler, TAG FOR SEARCH
on a piece), is on no control: the grip play gives it is the modes'. The off hand's lower button gave the pad's X there, the
game's SCRAP, as General's tap of the pointing hand's A does; its stick click is play's Sprint, which the workshop keeps
(wss3: 1385 units in 3 s against 1070 walking). The user, 29 November: "pick an unbound button". Not in Carry: the bar offers
SCRAP for what's taken up, which no other control sends there (the pointing hand's A is General's), and neither Supply Line
nor Tag for Search has a use (wtg1).

**Line 250**, before `if (s.menuLayout) {`:

[Input] bMenuLayout: each control's own button in a menu, by its place, where a menu's context on the stack has it.

**Line 258**, before `void LogRoute(const route::Uses& a_u, int a_context)`:

[Debug] bLogInputEvents: the route as it changes.

**Line 288**, before `void TurnMoveStick(const Frame& a_f, float& a_x, float& a_y)`:

The left stick pushes relative to the head or a controller; the game takes it relative to the player.

**Line 299**, before `std::atomic<std::uint32_t> g_buttonsSeen[2]{}, g_menuHeld[2]{};`:

[Input] bMenuLayout's presses held for a menu, each hand's (input::PlayButtons): the buttons down at the last poll, and those of
them whose press went down where a menu has it.

**Line 302**, before `std::uint32_t LooksTakes(int a_hand)`:

[Looks] bGripsAreTheMenus: the grips bDoneOnRightGrip and bNextOnLeftGrip give the Looks menu, while it's up: kGrip on the
hand that has each (controls 2 and 3, the right and left grips' places, as [Input] maps them).

**Line 317**, after `const std::uint32_t grips = GripTriggerMenuUp() ? kGrip : 0;`: [Input] sGripTriggerMenus: both grips the menu's

**Line 318**, after `const std::uint32_t triggers = TriggerPadNow() != 0 ? kTrigger : 0;`: [Input] sTriggerPadMenus: both triggers the menu's

**Line 325**, before `std::mutex g_latchMutex;   // the game's poll and, in the mouse mode, the render thread both latch`:

Each poll, on the controllers as they are (before the mouse mode's or the two modes' held-back buttons), and each frame of the mouse
mode, where the game doesn't poll the pad (Panel.cpp, input::NoteMenuPresses): which presses are a menu's (input::PlayButtons).

**Line 345**, before `std::atomic<bool> g_workshopNear{ false };`:

[Workshop] bHoldToEnter: whether the game's own search finds a workshop to enter (Address Library 2194970, as the quick menu's
Enter workshop uses it), asked on the game's task queue twice a second.

**Line 348**, after `constexpr int     kLootContext = 25;`: QuickContainerMenu's input context: the loot list, up over play

**Line 377**, after `RE::Workshop::StartWorkshop(near);`: Address Library 2195134, as the quick menu's Enter workshop

**Line 385**, before `static input::Sticks s_sticks;`:

Both stick clicks are NGVR's hold (recentre, the menu, adjust mode): neither presses what it's mapped to, and one alone waits
fStickClickWaitSeconds for the other (InputLogic.h).

**Line 393**, before `for (int h = 0; h < 2; ++h)`:

[Input] sPadRegions: a pad's click whose region is another control is no stick click (no quick menu, no bipod, no LS or RS);
Pad.cpp put that control's bit in the frame's buttons, after the same wait for the other pad.

**Line 398**, before `static bool s_bipodPassWas = false, s_bipodPress = false;`:

[Physics] bBipod: with the barrel resting on something, or latched there, the gun hand's lone click is the bipod's, from
when it starts to when it's let go: it doesn't open the quick menu or reach the game.

**Line 410**, before `const int quickHand = input::QuickClickHand(s.quickEnabled, s.quickOpenHand);`:

[Quick] sOpen: that stick's lone click opens and closes the quick menu, and doesn't reach the game. fOpenHoldSeconds: once
held that long, so the turning stick pushed hard enough to click doesn't open it (the user's play test, 2026-11-11).

**Line 421**, before `static bool s_thumbGrip = false;`:

[Reload] bHammerFlick: with a down hammer to thumb, the gun hand's grip is the hammer's (sRightGrip mustn't bash), and stays so
till it's let go, cocked or not, so the held grip doesn't reach the game as a fresh press the frame it cocks. With the turning
stick on the gun hand its flick back is the thumb; with the moving stick there, as left-handed, bHammerFlickMoveStick's (below).

**Line 434**, before `const bool meleeOut = s.meleeEnabled && (hands::SwungOut() || (s.meleeFists && hands::FistsOut()));`:

Your arm swings a melee weapon, so the attack button mustn't start the game's swing as well; nor a punch with bare fists out
while they strike by themselves ([Melee] bFists). A lever gun's lever still to be worked after a shot ([Reload] bWorkLever)
keeps the trigger from the game too. The gun hand off a gun the other hand carries ([Hands] bOffHandCarries) doesn't fire it either.

**Line 438**, before `static bool s_trigWas = false, s_trigRevs = false;`:

[Melee] sTriggerWeapons: a weapon on it (the Ripper) keeps its trigger, which revs it as the flat game's does: a press begun with
it drawn, so the press that drew it doesn't go on as a rev.

**Line 448**, before `const bool gunNoBash = !s.meleeGunGripBash && hands::GunOut() && !hands::SwungOut();`:

[Melee] bBashSwings=0: nor the game's bash (its Melee action, the grip by default), which with bare fists out is its punch (run
fist4) and with a melee weapon its shove. Under bNoNativeHit either lands nothing, and still uses action points.
[Melee] bGunGripBash=0: with a gun out its bash is the swing's alone ([Melee] bGunBash), not the grip's (the play test, 2026-11-14).

**Line 452**, before `const bool awayNoBash = !s.meleeAwayGripBash && !hands::GunOut() && !hands::SwungOut() && !hands::FistsOut();`:

[Melee] bAwayGripBash=0: nor with nothing out, where the game's bash draws the weapon: a grip the grab has nothing for did that
(the user's play test of 27 November).

**Line 461**, after `const auto press = [&](std::uint32_t a_bit, bool a_menu = false) {`: a_menu: a menu's press ([Input] bMenuLayout), no swing's to cut

**Line 467**, before `const bool blocked = hands::Adjusting();`:

Adjusting a hold, or with NGVR's menu open, the game gets nothing: no pad, and no action either (a B press in the magazine's
learn mode is the gun's switch, and mustn't open the Pip-Boy).

**Line 470**, before `route::Now routeNow = RouteNow(s);`:

Each control's route (RouteLogic.h): this poll is the pad's, never the mouse mode's.

**Line 474**, before `const bool two = routeNow.twoModes;`:

[Workshop] bTwoModes (WorkshopLogic.h): General and Spawn, and what each control does in the one it's in.

**Line 488**, before `const int acceptHand = routeNow.acceptHand;`:

[Workshop] bTriggerAccepts and bLaserTriggerClicks: RouteNow.

**Line 490**, before `const bool gripWorks = workshop::GripMoveStick() && (a_f.hand[pointing].buttons & kGrip) != 0;`:

[Workshop] bGripMoveStick: with something held to place, the pointing hand's grip held gives the moving stick to what's held, as
FO4VR's grip and stick do (below), and the grip isn't the pad's then. A trigger pull begun while it does is a tap of A, so it
places at once and never starts the game's move mode.

**Line 499**, before `const bool offBack = routeNow.offBack;`:

[Workshop] bOffHandBack: in workshop mode the off hand's upper face button is the workshop's (below), not its control's.

**Line 501**, before `static bool s_offBDown = false, s_offBOurs = false;`:

[Workshop] bLeaveHoldKeepsButton: a press begun as the workshop's stays the workshop's till it's let go. Held to leave, it
went on to the game as its own control the moment workshop mode ended: sLeftB's Pause, opening and closing the pause menu
over and over while held (the user, 2026-11-17, item 34).

**Line 510**, before `const bool armorExit = routeNow.armorExit;`:

[Input] bPowerArmorExitOffHand: in power armor, in play, the off hand's lower face button is Activate, whose hold gets you out,
held through the control mapped to Activate (or the pad's A, if none is), and not its own control. In a menu it stays its own:
in the armor's Pip-Boy it's the map's world/local switch.
A press keeps the part it went down with until it's let go: the armor's flag clears as the way out begins, with the hold
still on, and letting go of Activate there and pressing the button's own control instead got the player back in (pex1).

**Line 516**, before `const bool offPicks = routeNow.offPicks;`:

[Activate] bEitherHand: the same, decided as it goes down, while the off hand's line has the pick.

**Line 522**, before `s_offOwnPrompt = !s_offAsActivate && actions::InPlay() && offprompt::Up();`:

[Activate] bBothPrompts: the other hand's own prompt shows: the press activates what it names, and goes no further.

**Line 531**, before `static bool s_onDown = false, s_onIdle = false;`:

And the gun hand's Activate, which then meets nothing of its own, presses nothing; decided as it goes down too.

**Line 556**, before `bool activateToGame = offActivates;`:

Each control from the hand it's on now ([Hands] bLeftHanded and its own switch, Config.cpp's Placed). With [Input]
bSendActions, in play it goes to the game as its action (Actions.cpp), and the pad doesn't press it.
[Camera] fPowerArmorFadeHoldSeconds: the press that can get you out held this poll: the off hand's with bPowerArmorExitOffHand
(the on hand's Activate is then a tap that doesn't), else any Activate.

**Line 561**, before `const bool pipY = routeNow.pipboyY;`:

[Input] bPipboyYIsPadY: in the Pip-Boy the Quest's Y is the pad's Y, as its hints draw it (the perk chart on STAT), not
sLeftB's Pause, which shut the Pip-Boy for the pause menu (the user, 2026-11-17).

**Line 570**, before `routeNow.armorExit = offActivates;`:

The route the presses go by: as RouteNow has it, with a press kept to the part it went down with.

**Line 577**, before `route::Uses played = routed;`:

[Input] bMenuLayout: a press begun in a menu is the layout's till it's let go, one begun outside it play's (played: the
route without the layout), so a press held as a menu opens or closes never changes its button: Pause held into the pause
menu must not become its Y (ResetToDefault).

**Line 587**, after `static int  s_beganIn[12]{};`: [Input] bHeldIntoMenuLetGo: the menu's context on the game's stack as each press began, -1 none

**Line 588**, before `const int menuContextUp = [] {`:

The topmost menu's context on the game's stack (RouteLogic.h IsMenuContext), -1 with none.

**Line 599**, after `static input::HoldOrTap s_gunMenu;`: [GunPalette] bStickMenu's grip

**Line 608**, before `s_nudgePress[i] = routed[i].why == route::Why::NudgeLeave;`:

[Workshop] bNudgeBLeaves: nudge mode off as it goes down, the press NGVR's till it's let go.

**Line 614**, before `s_menuPress[i] = routed[i].why == route::Why::MenuLayout || routed[i].why == route::Why::TriggerPad || routed[i].why == route::Why::ConversationA;`:

[Input] sTriggerPadMenus' trigger is a menu's press too: the trigger's own pull stays off the pad, and the
press keeps its button till it's let go.
[Input] bFlickSkipsLine's A is too: nothing till it's let go, so a press held as the conversation ends never
becomes play's Activate (which goes as an action with bSendActions, past the route).

**Line 635**, before `const bool menuGrip = use.why == route::Why::LooksNext || use.why == route::Why::GripTriggers || use.why == route::Why::LooksDone;`:

NGVR's own uses of the press. Not a menu's press ([Input] bMenuLayout): they stand aside for it (input::PlayButtons), and a
claim made ahead of a press (the grab's, with something in reach) isn't theirs to keep from the menu.
A menu's own use of a grip, [Looks] bNextOnLeftGrip's or [Input] sGripTriggerMenus', isn't play's to take either: with the
Ripper drawn as the looks menu came up, the off hand by its blade held the left grip as the barrel's, and the swung weapon's
rule then cut its RT (the user's play test of 2026-11-22, item 5: "Left grab no longer works", the Ripper out at 17:19;
the harness's taps had no weapon out).
[Looks] bDoneOnRightGrip's too: with the 10mm drawn the grip's Melee was kept from the game as a bash (gunNoBash, below), so
DONE never came (the user's play test of 2026-11-22c, item 2: "pressing rgrip does nothing").

**Line 651**, after `bool thumbClaim = false;`: the gun hand's grip held, the hammer's ([Reload] bHammerFlick) and no other claim's

**Line 653**, after `if (hand == off && c.bit == kGrip && hands::LeftGripOnGun()) held = false;`: holding the gun's barrel

**Line 655**, after `if (c.bit == kTrigger && grab::OwnsTrigger(hand)) held = false;`: [Grab] bTriggerEquips

**Line 656**, after `if (c.bit == kGrip && throwing::OwnsGrip(hand)) held = false;`: [Throw]: behind the back, a throwable or its pin

**Line 657**, after `if (c.bit == kGrip && holotape::OwnsGrip(hand)) held = false;`: [Pipboy] bTapeInHand: a holotape in reach, or held

**Line 658**, after `if (holsters::OwnsButton(hand, c.bit)) held = false;`: [Holsters]: a press in a slot that holsters or draws

**Line 659**, after `if (c.bit == kTrigger && throwing::OwnsTrigger(hand)) held = false;`: [Throw]: the gun's out of sight

**Line 662**, after `if (reload::OwnsEjectPress(hand, c.bit, held)) held = false;`: [Reload] bEjectKeepsPress: its eject's

**Line 663**, after `if (hand == s.gunHand && c.bit == kGrip && hands::GunGripTaken()) held = false;`: [Hands] bOffHandCarries: the carry's

**Line 664**, after `if (hand == s.gunHand && c.bit == kGrip && s_thumbGrip) { thumbClaim = held; held = false; }`: [Reload] bHammerFlick: the hammer's

**Line 666**, before `if (!menu && !menuGrip && c.bit == kGrip && hand == gunpalette::StickMenuHand()) {`:

[GunPalette] bStickMenu: on a gun with actions, sStickMenuHand's grip held fStickMenuHoldSeconds opens the gun stick menu,
and a shorter press reaches the game as a tap as it's let go (StepHoldOrTap, as bHoldToEnter's). Only a press play has: one
claimed above (the hammer's, a grab's, a holster's, the carry's) isn't held here. On any other gun the grip is as ever.

**Line 670**, before `bool leftToThrow = false;`:

[GunPalette] bStickMenuLeavesThrow: a grip that's the game's Melee while its hold throws the equipped grenade (the
game's fThrowDelay:Controls under 10 s) stays the game's: on the repo's INI the menu took the hold on every gun and
the grenade never left (grt5: 5 frags carried after a 2.5 s hold; grt4, the menu off: 4).
Only while the Melee reaches the game: [Melee] bGunGripBash=0 (noBash) keeps it, and the throw with it, from the game.

**Line 689**, before `static bool s_pressThumbs = false;`:

The hammer's grip opens the menu too (its down then thumbs the hammer, below), but never reaches the game, not even as
the tap a short press gives as it's let go: the hammer's claim drops with the grip, so it's kept for the whole press.

**Line 703**, after `if (gripWorks && c.bit == kGrip && hand == pointing) held = false;`: [Workshop] bGripMoveStick's

**Line 704**, after `if (offBKept && c.bit == kB && hand == off) held = false;`: [Workshop] bOffHandBack's, and bLeaveHoldKeepsButton's

**Line 706**, before `static input::HoldOrTap s_enter;`:

[Workshop] bHoldToEnter: in play with a workshop near, the press is held back: a tap reaches the game as it's let go
(Pause), a hold enters workshop mode, as the flat game's hold of View does (its tutorial, "Hold (View) to open the
Workshop menu", now names this button). A press begun anywhere else reaches the game as it is.

**Line 710**, before `const bool play = actions::InPlay() || (s.workshopHoldToEnterOverLoot && actions::TopContext() == kLootContext);`:

[Workshop] bHoldToEnterOverLoot: the loot list's context (25, QuickContainerMenu's) is play's too.

**Line 720**, after `if (two && (c.bit == kGrip || c.bit == kTrigger)) held = false;`: [Workshop] bTwoModes': the grips give the sticks back, the triggers tap A

**Line 721**, after `if (two && c.bit == kA && hand == pointing) held = false;`: bTwoModes': General's scrap and store, below

**Line 722**, after `if (offActivates && c.bit == kA && hand == off) held = false;`: [Input] bPowerArmorExitOffHand's: Activate's, below

**Line 723**, after `if (s_offOwnPrompt && c.bit == kA && hand == off) held = false;`: [Activate] bBothPrompts: its prompt's, above

**Line 724**, after `if (!menu && s_onIdle && i == routeNow.activateSlot) held = false;`: [Activate] bEitherHand: the off hand has the pick

**Line 726**, before `static input::NearGate s_near[12];`:

[Input] fVatsNearHeadMetres: VATS only for a press begun with the hand by the head (InputLogic.h StepNearGate). Not
while the control answers the game's prompt ([Input] sPromptControl): it's the prompt's then, wherever the hand is.

**Line 739**, before `static input::TapCap s_tap[12];`:

[Input] fPowerArmorOnHandTapSeconds: in the armor the on hand's Activate, or the pad's A that is the game's Activate,
is a tap only (InputLogic.h StepTapCap); the off hand's own press, below, still holds it (bPowerArmorExitOffHand).

**Line 757**, before `if (c.bit == kA && vats::CritPress(hand, held)) held = false;`:

[VATS] bFireCrit: in VATS with bFire and the meter full, either hand's lower button (the on hand's A, the off hand's X) arms
the critical for the next shot, and the game doesn't get the press. With bFire the off hand's X went to the game as
its Reload there, so the game's own critical button (the pad's X in VATS) never came (vcr1, 2026-11-19).

**Line 761**, before `if (static bool s_heldBackSaid[12]{}; menu && s.logInputEvents) {`:

[Debug] bLogInputEvents: a menu's press held back here, once a press, and by what.

**Line 789**, after `if (s_nudgePress[i]) held = false;`: [Workshop] bNudgeBLeaves's

**Line 790**, before `if (!menu && !menuGrip && bit == 0x20000 && swungNoTrigger) held = false;`:

A menu's own grip (menuGrip) isn't the swing's trigger: with the Ripper drawn the left grip's RT in the looks menu was cut
here as a swung weapon's trigger (lkr0, lkq1: "the barrel true" and still no RT).

**Line 795**, before `if (held && !s_triggerWas) {`:

bGripMoveStick: a pull that began with the grip working the stick taps A as it starts, and holds nothing.

**Line 808**, before `{`:

[Input] bHeldIntoMenuLetGo: a press begun in play (no menu's context on the game's stack: play's own, the loot list's,
a scope's, sitting's and VATS's aren't, RouteLogic.h IsMenuContext) that's still held when a menu's context is on it is
let go there till it's released: neither the action nor the pad's button. Not a menu's own press (bMenuLayout). Play's
overlays coming and going (the aim's scope) let nothing go. The whole stack: the pause menu's is 0 3 21 1 2, its top
ThumbNav's (2), which isn't a menu's context of its own.

**Line 827**, before `actions::Pressed(i, s_wasDown[i] && !blocked);`:

The button itself, before any gate on its job (fVatsNearHeadMetres's "too far" is no press there, lpe5). After Hold:
a press Hold has is one Pressed has.

**Line 835**, before `static bool s_wasHeld = false, s_inArmor = false;`:

Decided as it goes down, as offActivates is: the armor's flag clears as the way out begins, with the press still held.

**Line 841**, after `if (offActivates && activateSlot < 0) press(kBtnA);`: bPowerArmorExitOffHand with nothing mapped to Activate: the pad's

**Line 842**, before `bool raising = false;`:

[Workshop] bOffGripRaises: in the game's move mode the other hand's grip is the pad's LB, which makes the left stick raise and
lower what's held (WorkshopMenu's stick handler, re/text.asm 0x140b2deee: +0x41B, set while LShoulder is held).

**Line 852**, before `if (!s_menuPress[0] && PadFor(s.map[0], 0) == 0x20000 && !(s.sendActions && actions::Takes(0)) && s.controlHand[0] != acceptHand && !two)`:

analogue triggers, if the mapping says trigger -> trigger and it isn't sent as an action; the off hand's not while the reload has it, as above
Not for a menu's press of the trigger ([Input] bMenuLayout): it's the button the layout gives it, all the way.

**Line 858**, before `if (const int laser = panel::ClickHand() >= 0 ? panel::ClickHand() : terminal::ClickHand(); laser >= 0) {`:

On the panel, or on a terminal's monitor ([Terminal] bLaserOnMonitor), the laser's trigger is a click, not the pad's.

**Line 863**, before `if (lockpick::Active() && !lockpick::BoxUp()) {`:

[Lockpick] bVR: the lock's hand's trigger turns the lock (Lockpick.cpp reads it from the hand), not the pad's (lvr4: PrimaryAttack).

**Line 871**, before `static bool s_looksWas = false;`:

Said always, a press: the user's play test of 2026-11-22 (item 5, "Left grab no longer works") had no input lines in its
log, while every harness tap stepped the preset as it was let go (lkg2, lkg3, lkg4).

**Line 879**, before `if (s_letGo[0] && PadFor(s.map[0], 0) == 0x20000) pad.bRightTrigger = 0;`:

[Input] bHeldIntoMenuLetGo: a trigger let go is let go for the pass above too.

**Line 882**, before `if (routeNow.gripTriggers) {`:

[Input] sGripTriggerMenus: in those menus the triggers' bytes are the grips' alone. The passes above wrote the right trigger's own
pull over the right grip's RT (sRightTrigger is the pad's RT), then the laser's click cleared it, so the robot workbench's right
grip did nothing while the left's LT, with sLeftTrigger on VATS, got through (the user's play test of 2026-11-22c, item 4). The
trigger that isn't the laser's presses nothing there (RouteLogic.h), and the laser's clicks.

**Line 896**, before `if (routeNow.triggerPad != 0) pad.bLeftTrigger = pad.bRightTrigger = 0;`:

[Input] sTriggerPadMenus: there the triggers' pulls are nothing of the pad's: a press is the menu's button, above.

**Line 898**, before `if (const std::uint32_t hint = panel::HintTap(); hint && !blocked) press(hint, true);`:

[Laser] sHintClickMenus: a hint the laser clicked holds its own button a moment (panel::HintTap): the book menu's TAKE is the
pad's A, which its click alone never pressed (the user's play test of 2026-11-22c, 2101).

**Line 901**, before `{`:

[Workshop] bNudgeWheel's Place: A for 0.12 s once the pad's free after the wheel (all buttons let go), so the game puts what's
held down on its own Accept. Shorter than the 0.25 s that would start its move mode.

**Line 907**, after `if (!blocked && (now < s_placeUntil || now < s_tapUntil)) press(kBtnA);`: and bGripMoveStick's trigger

**Line 909**, before `{`:

[Workshop] bTwoModes: the trigger the mode gives the pad's A taps it for 0.12 s as it's pulled (Spawn's place, the off hand's;
General's take up, the pointing hand's, only with something pointed at), so a slow pull never starts the game's move mode. In
General the pointing hand's A is a tap or a hold, each as sGeneralTapA and sGeneralHoldA have it, only with something pointed
at: scrap is the pad's X, store its B (the game asks before it stores, a box of its own: run wtr2).

**Line 945**, before `if (!blocked && routeNow.wireHand >= 0 && (a_f.hand[routeNow.wireHand].buttons & kTrigger) != 0) press(kBtnY);`:

[Workshop] bOffTriggerWires: the pad's Y held while that trigger is (RouteLogic.h).

**Line 948**, before `{`:

[Workshop] bOffHandBack: a tap of the off hand's upper button, let go before fLeaveHoldSeconds, is a tap of the pad's B while
something's held to place, the game's own way to put it back; nothing with nothing held. Held that long, it leaves workshop
mode as the quick menu's Leave workshop does (Quick.cpp), once a press.

**Line 955**, before `static bool s_rawWas = false, s_fromOutside = false;`:

[Workshop] bHoldToEnter: a press begun outside workshop mode (the hold that entered it) counts for nothing here till it's let go.

**Line 969**, before `const auto was = workshop::CurrentTwoMode();`:

[Workshop] bTwoModes: the tap goes between General and Spawn (WorkshopLogic.h TapTwoModes).

**Line 991**, before `static bool s_alone[2]{};`:

A stick click reaching the game, logged as each starts: the two-stick hold mustn't let one through.

**Line 1000**, before `const bool laserSticks = panel::StickHand() >= 0;`:

The sticks by what each is for ([Input] sLeftStick, sRightStick).
[Laser] bHandStickSteps: in a menu the laser works, the laser hand's stick is the pad's left stick, which steps the menu.

**Line 1008**, before `static bool s_twoOurs[2]{};`:

[Workshop] bTwoModes: a hand's stick the mode gives the workshop (Spawn's browse, the off hand's; the turn and push of what's
taken, the pointing hand's) isn't the game's: StickWith leaves it out, so it neither walks nor turns, Camera.cpp's turns
included. It goes over only once it's back near the middle (WorkshopLogic.h StickHandOver).

**Line 1013**, before `static bool s_gunMenuStick = false;`:

[GunPalette] bStickMenu: its hand's stick is the menu's while it's open, and stays out of play till it's back near the
middle, so a push held as the grip's let go neither turns nor flicks.

**Line 1020**, before `const bool downThumbs = s_thumbGrip && gunMenuHand == s.gunHand && y < 0 && std::fabs(y) >= std::fabs(x);`:

With the hammer to thumb, down is the hammer's (below): the menu never sees a push that way.

**Line 1024**, before `static input::ThumbStick s_thumbStick;`:

[Reload] bHammerFlickMoveStick: the gun hand's moving stick thumbs the hammer while its grip is the hammer's, and walks nowhere
till it's back in the middle. With the stick menu open the push down is thumbed below, as with the turning stick.

**Line 1042**, before `float gripTurn = 0, gripPush = 0;`:

[Workshop] bGripMoveStick: while the grip gives it what's held, the moving stick turns it across and pushes it off or brings it
near up and down, the longer axis winning, as the turning stick does with bStickRotates; you don't walk then, nor till the
stick's back near the middle (a grip let go with the stick still over mustn't walk you off).

**Line 1054**, before `if ((moveX != 0 || moveY != 0) && !workshop::Adjusting() && !laserSticks) TurnMoveStick(a_f, moveX, moveY);`:

The game's move mode takes it as it is, and a menu's step isn't a way through the world.

**Line 1059**, before `if (s.workshopMoveSpeed > 0 && workshop::Adjusting()) {`:

[Workshop] fMoveSpeed: in the game's move mode the left stick goes to Workshop.cpp, which moves what's held at that speed, and
not to the game, whose own step is 10 units a frame.

**Line 1068**, before `auto* const ui = RE::UI::GetSingleton();`:

In play a flick of the turning stick up or down is a button, held while it is; in a menu that pauses the game its y is the
pad's, to scroll.

**Line 1075**, before `static bool s_downWas = false, s_flickThumbs = false;`:

[Reload] bHammerFlick: a flick back begun with the gun hand's grip the hammer's thumbs the hammer, and is never the game's
button, not even once it's cocked, till the stick comes back.

**Line 1084**, before `{`:

[GunPalette] bStickMenu: the menu has nothing down (up is the laser and torch, left and right the zoom), so with its stick
taken a push down while it's open is the hammer's thumb, as the flick is with it shut.

**Line 1098**, before `static bool s_workKept = false;`:

[Workshop] bStickRotates with bStickBrowses' grip, or with bStickPushPull: while the stick works what's held it presses no
d-pad or flick, nor till it's back in the middle (WorkshopLogic.h).

**Line 1104**, before `if (workshop::StickBrowses() && !paused) {`:

[Workshop] bStickBrowses: in workshop mode the turning stick is the pad's d-pad, which is how the game's workshop menu is worked
on a pad: left and right along the row, up into what's picked and down back out (its help box). Held while the stick is, so
the game's own repeat steps a long row. Holding the grip of the stick's hand gives its x back to bStickRotates.

**Line 1130**, before `{`:

bTwoModes' Spawn: the off hand's stick is the menu's d-pad, as bStickBrowses has the turning stick: up into what's picked,
down back out, across along the row; held while it is, so the game's repeat steps a long row.

**Line 1152**, before `{`:

[Input] bFlickSkipsLine: in a conversation a flick down is the game's skip, the pad's A, while a line is spoken (with the choices
up it would pick the bottom one: nothing then), and never sTurnStickDown's sneak (the user, 1 December: "make it stick flick
down (suppress crouch enter/leave when in conversation)"). Decided as it goes down; a flick begun in the conversation, or in
fConversationGraceSeconds after it, stays nothing till the stick comes back, and its A stops as the conversation ends.

**Line 1174**, before `static std::atomic<bool> s_loot{ false }, s_lootAsked{ false };`:

[Input] bFlickScrollsLoot: while the HUD's quick container (the loot list of what's looked at) shows, a flick up or down is the
pad's d-pad up or down, which steps its list, instead of sTurnStickUp or sTurnStickDown. The UI thread looks, once a frame.

**Line 1202**, before `const bool sendUp = s.sendActions && actions::Takes(actions::kFlickUp), sendDown = s.sendActions && actions::Takes(actions::kFlickDown);`:

[Input] bSendActions: in plain play the flick goes to the game as its action (Actions.cpp).

**Line 1206**, before `const bool flickJumpsOnly = s.workshopOffTriggerWires && two && !sendUp && PadFor(s.turnStickUp, actions::kFlickUp) == kBtnY;`:

[Workshop] bOffTriggerWires: in bTwoModes only that trigger wires, so a flick that is the pad's Y (play's Jump) jumps and is
never the workshop's Attach Wire: its Jump goes to PlayerControls alone (Actions.cpp), not by the pad, whose Y the workshop
takes as Attach Wire on a thing that takes a wire (the user, 29 November: "keep the jump and only Offhand trigger starts a
wire"). wfj0: pointed at a generator, a jump of 85 units and no wire.

**Line 1219**, before `pad.sThumbRX = s.smoothTurn || s.snapTurnDegrees > 0 ? 0 : Axis(turn.x);`:

With snap or smooth turning the stick's x is the plugin's (Camera.cpp turns the player), not the pad's.

**Line 1221**, before `float workTurn = 0, workPush = 0;`:

[Workshop] bStickRotates: with something held to place, the stick's x is the game's rotate, which in workshop mode is on its
triggers (WorkshopMenu's handler, re/text.asm 0x140b2c267 to 0x140b2c320, turns the item by the event's value, each frame
it's held: the right trigger anticlockwise seen from above, the left clockwise; run wq18), so as far as it's pushed: stick
right is the right trigger, or the left with bStickRotatesReversed. It doesn't turn the player (Camera.cpp).
With fRotateSpeed (or bRotateFine's speed) the stick's x goes to Workshop.cpp, which calls the game's rotate itself at that many
degrees a second, and the triggers are left alone. With bStickPushPull its y goes there too, to the game's push and pull, and
the longer axis wins.

**Line 1229**, before `const bool twoWorks = twoHas[pointing] && route.work;`:

bTwoModes: the pointing hand's stick works what's taken as bStickRotates with bStickPushPull has the turning stick do.

**Line 1245**, before `if (gripTurn != 0 || gripPush != 0) {`:

bGripMoveStick's moving stick, over the turning stick's while it's off the middle.

**Line 1268**, before `static bool s_wasMouse = false;`:

A button still held as the mouse mode ends stays up until it's let go: the press that closed a menu mustn't reopen it.

**Line 1279**, before `{`:

[Workshop] bTwoModes: the buttons whose part it changes (the grips, the triggers, the pointing hand's A) held as it starts or
stops (a game menu over the workshop, Store's question) stay up until they're let go: the A held to store mustn't answer Yes
to the question it opens, nor the A that answers it scrap as the question goes.

**Line 1302**, before `if (DryPresses()) {`:

[Debug] fDryPressesAfterSeconds: what NGVR would press is logged as it changes, and the game gets an idle pad, still connected.

**Line 1310**, before `XINPUT_STATE real{};`:

A real pad on port 0 still works: its buttons and axes are merged in.

**Line 1319**, before `if (GetSettings().jetpackOnHold) {`:

[Input] bJetpackOnHold, the pad's way (bSendActions off, or a control left the pad's): the button the game puts Jump on,
held into the air, let go for one frame and pressed again (ActionsLogic.h StepRepress). Once a headset frame, in plain play.

**Line 1346**, before `return g_setStateOld ? g_setStateOld(a_user, a_vib) : ERROR_SUCCESS_;`:

Rumble: nothing yet (haptics come with the hands). A real pad still gets it.

**Line 1355**, after `a_caps->Type = 1;`: XINPUT_DEVTYPE_GAMEPAD

**Line 1356**, after `a_caps->SubType = 1;`: XINPUT_DEVSUBTYPE_GAMEPAD

**Line 1365**, before `struct ImportDescriptor { std::uint32_t originalFirstThunk, timeDateStamp, forwarderChain, name, firstThunk; };`:

The game imports XINPUT1_3.dll by ordinal (2 GetState, 3 SetState, 4 GetCapabilities), which CommonLib's
name-based import helper can't see, so the import table is walked here. Minimal PE structures.

**Line 1374**, after `const auto importRva = *reinterpret_cast<const std::uint32_t*>(opt + 120);`: DataDirectory[1].VirtualAddress

**Line 1402**, before `if (const std::uint32_t fresh = a_buttons & ~g_buttonsSeen[a_hand].load()) menu |= fresh & MenuTakesNow(a_hand);`:

Down here before the poll has seen it: by the same rule now.

**Line 1409**, before `const auto& s = GetSettings();`:

Only what the mouse mode's route goes by (RouteLogic.h): the hands, [Laser]'s keys and hand, the quick menu's click, the layout's
keys. Settings and atomics only, so the render thread's Panel.cpp can post by it.

**Line 1449**, after `if (s.stickRoleAt[h] != static_cast<int>(a_role) || g_stickTaken[h]) continue;`: [Workshop] bTwoModes' (the pad builder)
