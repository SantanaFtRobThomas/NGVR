#pragma once
// AimBlock.h - [Input] bBlockAim: the game's aim (SecondaryAttack with a gun) is kept from it, so a gun is never raised to its sights.

namespace ngvr::aimblock
{
    // Hooks AttackBlockHandler's button events. At plugin load; the setting is read at each press.
    void Install();
    // The player's animation graph events hooked, once the player exists: for [Melee] bLogBlock and [Debug] bLogGraphEvents.
    void HookGraphEvents();
}
