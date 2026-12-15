# Comments from src/GunLaser.h

Every comment taken out of `src/GunLaser.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <cstdint>`:

GunLaser.h - [GunPalette] bLaserSwitch: the gun stick menu's laser sight on and off. A laser sight that has an off mod beside its on
ones on one attach point (Weaponsmith Extended 2's Elysium, MK18's rail lasers, Wana's SA58: GunPaletteLogic.h) is switched by
attaching the other, on the equipped copy of the gun in hand (GunMods.h). With bLaserSwitchSight, NGVR's own laser sight ([Sight])
goes off and on for that kind of gun too, remembered in NGVR-LaserOff.txt beside the DLL. The user asked for "a laser" option beside
the zoom (their play test of 29 November, the palette, and Q1 of the 29b list: "Laser sight on the gun").

**Line 14**, before `void Install();`:

Gives the gun stick menu its laser and torch action (gunpalette::AddActionSource, "Laser", up). At the plugin's load.

**Line 17**, before `bool OwnSightOn(RE::PlayerCharacter* a_player);`:

NGVR's own laser sight ([Sight]) for the gun a_player has drawn: false where the stick menu turned it off for that kind of gun,
or where the gun has a laser of its own the menu switches ([GunPalette] bModLaserHidesOwn). Hands' thread, each frame; it looks
the gun up only while some gun has it off or has its own laser.

**Line 22**, before `void Beams(RE::NiAVObject* a_weapon, std::uint32_t a_gun);`:

[GunPalette] sLaserBeamNodes: a laser attachment with no off mod (Combined Arms NV's "1mW Laser Sight", the RPK's: its beam and dot
are meshes, LaserSightBeam:0 and LaserSightDot:0, always drawn) is switched by leaving those nodes under the weapon undrawn while
that kind of gun's laser is off (NGVR-LaserOff.txt). Each frame from hands::Update with the drawn gun's weapon node and form, or
nulls with none.
