# Comments from src/AimLog.cpp

Every comment taken out of `src/AimLog.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "AimLog.h"`:

AimLog.cpp - [Debug] bLogAim: each shot the player fires, where it was aimed, and where it landed against that.

A shot is logged as it leaves (hands' launch hook: NGVR's muzzle and barrel, or the game's own origin and angles when NGVR doesn't aim
it), with the scope's line when the drawn gun has an eyepiece: the eyepiece's middle, along the gun's own forward, which is what
[Scope] bRender's picture looks down. Where it lands comes from the projectile's impacts, as the game adds each one: the contact
point, on anything, floors and walls included, measured against the latest shot of the player's in the last 3 s (aim::Measure): how
far along each line, and how far right and up of it, in units, centimetres and degrees. A shotgun's pellets are each an impact
against the one shot.

Projectile::AddImpact, slot 0xE4 of CommonLibF4's Projectile, (this, const ImpactCreation&), returning the new impact's index or
0xFFFFFFFF. Hooked on the two kinds a gun fires: BeamProjectile (the game's bullets, the 10mm's Projectile10mm among them, PROJ type
4) and MissileProjectile. Their vtables by CommonLibF4's ids, 700255 at 0x14257b2f0 and 1432029 at 0x14257efe8 in 1.11.240's
database, are the ones whose RTTI is .?AVBeamProjectile@@ and .?AVMissileProjectile@@ in the exe. Their slot 0xE4s, 0x140e1fb50 and
0x140e3cbb0, each call 0x140e4e110, Projectile's own (its slot 0xE4), which appends a 0x60-byte ImpactData to the array at +0x110
and copies the creation's +0x00 into its location and +0x10 into its normal, as CommonLibF4 has them (re/text.asm). Only known for
1.11.240, so put in as the game starts, there only.

The game's hit event (TESHitEvent) was the first try: it comes for the floor too, but with no hit data, its location (0, 0, 0)
(alog1).

**Line 51**, after `std::deque<Shot> g_shots;`: the last few, the newest last

**Line 68**, before `std::atomic<int> g_critHits{ 0 };`:

[VATS] bFireFillsCrit: the game's critical charge for one VATS hit, with the player's gun, Luck and perks (0x140e62650 in
1.11.240, no arguments: VATS's hit handling calls it for a player's hit that isn't blocked, 0x140e5d548 and two more). bFire's
shots aren't VATS's attacks, so nothing else fills the meter (the user, 2026-11-17, item 5: "it's not filling").

**Line 91**, before `void Landed(RE::Projectile* a_projectile, const RE::Projectile::ImpactCreation& a_impact)`:

Where one of the player's projectiles struck, measured against the latest shot.

**Line 104**, before `if (!what && a_impact.collisionBodyId.m_value < 0x7FFFFFFF) {`:

A landing on no reference: the body it struck, its filter, and the scene object its user data names (+0x10, as the game's trigger
code reads it; Physics.cpp). Half the shots of the 8 December weapon test landed on "(no name) (00000000) ... layer 6" at the
player's own eyes, 0.4 to 0.76 m behind the muzzle.

**Line 133**, before `struct HitLog final : RE::BSTEventSink<RE::TESHitEvent>`:

The game's hit, after its hit data is made: whether it was critical, and what it did. Its event carries the data for a hit on
an actor (for the floor it has none: alog1).

**Line 189**, before `if (a_cone) {`:

The game spreads a shot within its gun's cone, which grows with each shot and narrows at the sights; [Input] bBlockAim keeps the
game from its sights, and [Hands] fSpreadScale scales it. The player's copy of the aim model, as the game has it for this shot.

**Line 198**, before `const auto off = aim::Measure(shot.from, shot.way, shot.eye);`:

The eyepiece against the barrel's line: how far off it, right and up, and the angle between the two lines.

**Line 210**, before `static HitLog hits;`:

[VATS] bLog: the game's hits of the player's on someone while VATS is up, as the hit's data has them (bFireCrit's proof).
