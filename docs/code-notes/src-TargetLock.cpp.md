# Comments from src/TargetLock.cpp

Every comment taken out of `src/TargetLock.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "TargetLock.h"`:

TargetLock.cpp - [Scope] bTargetingLock. The game locks a targeting computer on only while the player's gun state is kSighted or
kFireSighted (flat 0x140da2b80, ID 2233941; the weapon's own flag at its form +0xC0 bit 13 too). It stores the target's handle at
player +0xC68 and plays UIVATSTargetLock. NGVR keeps the game's aim from it ([Input] bBlockAim), so the state never comes and it never
locked (the user's weapon test of 27 November). Fallout 4 VR enters the state as the headset looks down the gun: its update
(0x140ef7fbf on, 1.2.72) takes the angle from the view's middle to the weapon and from the weapon's line back to the eye, against
fHmdToWeaponAngleEnterIronSightsConeDegrees 30 (35 to leave) and fWeaponAngleEnterIronSightsConeDegrees 80 (85), and sets iron
sights through the actor state. Flat, setting iron sights would also turn the camera and the animations to the sights, so here the
state is shown to the lock-on alone: for its call only, the player's gun state reads as sighted while the eye is down the gun.
The user's answer, 27c question 7: "Whilst looking down the launcher". Fallout 4 VR's idea and its numbers, none of its code.

**Line 32**, before `bool Looking()`:

Whether the eye looks down the drawn gun now: the muzzle within the view's cone, and the barrel pointing away from the eye.

**Line 60**, before `const auto lockOf = [a_player] { return *reinterpret_cast<const std::uint32_t*>(reinterpret_cast<std::uintptr_t>(a_player) + 0xC68); };`:

The lock's handle (+0xC68, homingTarget), logged as it changes with bTargetingLog whether bTargetingLock is on or not.

**Line 64**, before `auto& autoAim = *reinterpret_cast<std::uint32_t*>(reinterpret_cast<std::uintptr_t>(a_player) + 0xC58);`:

[Scope] fTargetingSwitchSeconds: the lock-on takes the player's auto-aim actor (the handle at +0xC58, autoAimActor's value)
whenever it differs from the lock, and plays UIVATSTargetLock each time (decompiled). With two raiders ahead the auto-aim
actor changed every frame, and so did the lock (tlq1: 4,795 changes in 21 s). So while the lock's actor is still about, a new
auto-aim actor is shown to the lock-on as the lock's own until it has been the auto-aim's for this long.

**Line 110**, before `static REL::THook<Update_t> hook{ "the player's lock-on update", REL::ID{ 2227564 }, 0x51, &Hooked };`:

The player's update (ID 2227564) calls the lock-on (ID 2233941) at +0x51.
