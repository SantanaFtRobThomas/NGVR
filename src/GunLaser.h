#pragma once
// GunLaser.h - [GunPalette] bLaserSwitch: the gun stick menu's laser sight on and off. A laser sight that has an off mod beside its on
// ones on one attach point (Weaponsmith Extended 2's Elysium, MK18's rail lasers, Wana's SA58: GunPaletteLogic.h) is switched by
// attaching the other, on the equipped copy of the gun in hand (GunMods.h). With bLaserSwitchSight, NGVR's own laser sight ([Sight])
// goes off and on for that kind of gun too, remembered in NGVR-LaserOff.txt beside the DLL. The user asked for "a laser" option beside
// the zoom (their play test of 29 November, the palette, and Q1 of the 29b list: "Laser sight on the gun").

namespace RE { class PlayerCharacter; }

namespace ngvr::laser
{
    // Gives the gun stick menu its laser and torch action (gunpalette::AddActionSource, "Laser", up). At the plugin's load.
    void Install();

    // NGVR's own laser sight ([Sight]) for the gun a_player has drawn: false where the stick menu turned it off for that kind of gun,
    // or where the gun has a laser of its own the menu switches ([GunPalette] bModLaserHidesOwn). Hands' thread, each frame; it looks
    // the gun up only while some gun has it off or has its own laser.
    bool OwnSightOn(RE::PlayerCharacter* a_player);
}
