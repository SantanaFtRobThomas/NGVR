# Comments from src/AimBlock.cpp

Every comment taken out of `src/AimBlock.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 14**, before `namespace ngvr::aimblock`:

The game's aim is its SecondaryAttack user event (ControlMap: right mouse button, the pad's left trigger), handled by
AttackBlockHandler: with a gun out it raises the gun to its sights and narrows the view, with fists or a melee weapon it blocks.
In VR the gun is where the controller is, so raising it is wrong, and the narrower view also narrows the cull for a moment.
FO4VR has no aim button: its sights come from looking down the gun (bDoVrIronSightsCheck:VRInput and the
fHmdToWeaponAngleEnter...ConeDegrees settings in Fallout4VR.exe). So the event is kept from the handler while a gun is drawn.
[Melee] bBlocks=0 keeps it with fists or a melee weapon out too: the block raises the weapon, plays a sound and moves the view
(the user's play test, 2026-11-12).

AttackBlockHandler's vtable in 1.11.240: 0x142571c50, from the address library (ID 1001789) and, independently, from its own RTTI
(the complete object locator before it names .?AUAttackBlockHandler@@, type descriptor 0x14300c640, RTTI ID 4849136). Its slots
follow BSInputEventUser (RE/B/BSInputEventUser.h): 8 is OnButtonEvent, 0x140ddf5a0.

**Line 30**, before `std::atomic<std::int64_t> g_drawSince{ 0 };`:

Drawing(): the steady clock's count at the player's last BeginWeaponDraw, 0 once its initiateStart (or a sheathe) comes.

**Line 33**, before `using PerformAction_t = bool(void*, std::uint32_t, std::uint32_t);`:

[Melee] bLogBlock: the action AttackBlockHandler's SecondaryAttack step (2234892) asks the player to perform as the button goes down
(its press step, 2234843, +0xAB: default object 0x21) and up (+0x208: 0x23), through the player's action call (2234796: the
singleton, a default object's index, 2), and the answer.
The index is into the game's default objects (4796209, a form each from +0x20), the action's form (re/text.asm 0x140308100).

**Line 54**, before `using GraphEvent_t = std::uint32_t(void*, const RE::BSAnimationGraphEvent&, void*);`:

[Melee] bLogBlock: the player's animation graph events (its BSTEventSink<BSAnimationGraphEvent> at +0x38, slot 1, ProcessEvent),
logged for 4 s from each SecondaryAttack press: which event the block's action brought, and which ended it. The game sets
wantBlocking only for ActionLeftAttack's "blockStart" and clears it for ActionLeftRelease's "blockStop" (re/text.asm 0x140cecc82 to
0x140cecd98, the strings at 0x14256a3b0 and 0x14256a3c0).

**Line 76**, before `const auto gun = reload::GunGraphState();`:

With the gun's own graph's state where it has one (the Laser Musket's charge, reload::GunGraphState).

**Line 80**, before `if (GetSettings().skipEquipAnimation && std::string_view(a_event.tag.c_str()) == "BeginWeaponDraw")`:

[Hands] bSkipEquipAnimation: as a draw begins, the game's own instant-equip event to the player's graph, on the main thread
after this event's handling (the console's "player.sae g_weapForceEquipInstant" 0.1 s into the draw: ready 6 ms after it, eqd1).

**Line 94**, before `{`:

[Hands] fEquipAnimationSpeed: the draw's animation faster from its start till the graph's 'initiateStart', which ends a draw
with or without the skip (the M249's 1.53 s after BeginWeaponDraw either way, eqm1 and eqm2; the SG550's 0.52 s, eqg1).

**Line 101**, before `if (tag == "BeginWeaponDraw") g_drawSince = std::chrono::steady_clock::now().time_since_epoch().count();`:

Drawing(): the same window, for [Reload] bMeasureAfterDraw.

**Line 105**, before `if (reload::HoldsGraphEvent(a_event.tag.c_str(), a_event.payload.c_str())) return 0;`:

[Reload] bBoltHoldsShot: the game's bolt cycle's sounds and casing after a shot wait for the hand. This sink is the game's
handling of the event for the player (0x140cab9a0: the reference's part first, 0x140528200, whose 0x140323090 plays a
SoundPlay; then the actor's own), so a held event goes no further. 0: kContinue.

**Line 112**, before `void HookGraphEventsOf(RE::PlayerCharacter* a_player)`:

Once, at the first press: the player exists by then. Its vtable for that base is read off the object.

**Line 129**, before `bool ActionHold(void* a_this, std::uint32_t a_index, std::uint32_t a_how) { return LoggedAction(2, a_this, a_index, a_how); }`:

And the hold's (2234895 +0x89): held past fInitialPowerAttackDelay:Controls (0.3 s) it asks for a power attack.

**Line 134**, before `bool GunDrawn(RE::PlayerCharacter* a_player)`:

A gun in the player's hands and out: not fists, a melee weapon or a grenade.

**Line 148**, before `const auto& set = GetSettings();`:

[Melee] bBlocks=0: with fists or a melee weapon out the event is the block, kept from the game as a gun's aim is.

**Line 158**, before `static bool s_loggedThisHold = false;`:

What the game makes of the hold half a second in: its gun state (6 sighted, 8 firing sighted) is the proof either way.

**Line 164**, before `REX::INFO("aim: SecondaryAttack held {:.2f} s, a gun {}, {}; the player's gun state {}, wants to block {}", a_event->heldDownSecs,`:

With fists or a melee weapon wantBlocking (ActorState 0C:04) is the console's "wants to block"; whether the player is
blocking is Actor::GetBlocking, the graph's IsBlocking, which [Melee] bLogBlock logs through the hold. The game's block
is a one-shot of about 0.72 s whatever is held (bks9 to bks12, and flat, bkf1): wantBlocking only follows a
"blockStart" event, which the player's graph never sends.

**Line 172**, before `static float s_blockSaidAt = -1;`:

[Melee] bLogBlock: the player's animation graph's blocking (Actor::GetBlocking, its graph variable) through the hold.

**Line 193**, before `const auto age = std::chrono::steady_clock::now().time_since_epoch() - std::chrono::steady_clock::duration(since);`:

At most 2 s: a draw whose graph never sends initiateStart isn't held to be one for ever.
