// Melee.h - a swing that lands where it touches, not where the game's animation says.
#pragma once

namespace ngvr::melee
{
    // Each frame, on the game's update thread.
    void Update();

    // Stops the game's own melee hit, whose reach and cone have nothing to do with where your hand went. Call when the game's data is ready.
    void InstallHooks();

    // What's the swing's speed made of the damage, for the hit being made. Scaled while Update is landing one.
    float DamageScaleNow();

    // [Melee] sTriggerWeapons: the drawn melee weapon's trigger still goes to the game (the Ripper's rev). Any thread.
    bool TriggerWeaponOut();
}
