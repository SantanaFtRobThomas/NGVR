# Comments from src/Block.cpp

Every comment taken out of `src/Block.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 12**, before `namespace ngvr::block`:

The player's blocking is its animation graph's IsBlocking, which Actor::GetBlocking asks for through the player's
IAnimationGraphManagerHolder (its base at +0x48), vtable slot 0x11, GetGraphVariableImpl(id, bool&), cache id 0xC (re/text.asm
0x140ca6820, Address Library 2230405; 20 callers). FO4VR answers it from the controller's pose instead (its PlayerCharacter slot 291).
Here the slot of the player's own vtable for that base is replaced, read off the object, so other actors keep theirs, and the answer is
the graph's or NGVR's. Measured (bkr9 to bkr13, ngvr.blockfor): with the answer true, the game makes a raider's normal melee hits from
inside fCombatHitConeAngle (35 degrees) blocked ones (HitData flag 1) that do no damage; his power attacks (HitData +AC 3) still land.

**Line 27**, after `std::atomic<float>        g_hitDamage{ 0 };`: an unblocked melee hit's damage since the last update; 0 none

**Line 109**, before `hands::Xform frame;`:

A melee weapon out, not a gun, grenade or mine; bare fists have no blade to hold up.

**Line 114**, before `valid = static_cast<bool>(equipped::Find(me, [](const equipped::Weapon& a_w) {`:

Any equipped melee weapon: a grenade's equipped beside it, and may come first.

**Line 122**, before `head.t = m::Add(head.t, m::Add(hands::ViewShift(), hands::DrawnShift()));`:

WorldHead's place is the game's camera root as the camera's update has it, before the headset places it; the eyes are drawn
where the headset's root is, which ViewShift and DrawnShift between them add (one or the other has it, by [Physics] bHandsAtView).
Without it the blade measured 28 cm above the eyes while the still had it below them (bkg3, bkg6).

**Line 134**, before `const m::Vec3 shift = hands::DrawnShift();`:

Where the blade's drawn, as the head is: without [Physics] bHandsAtView WorldWeapon's frame has the game's camera root in it
(Melee.cpp's stab does the same).

**Line 157**, before `const Params k = ParamsOf(s);`:

A melee hit that does damage while raised breaks the guard, as FO4VR's does (its PlayerCharacter slot 271, 0x140ef8ec0, called
from the hit's damage). Only a melee hit: poison, fire and bleeding don't, and gunfire, which the guard doesn't stop, doesn't either.
