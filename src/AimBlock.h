#pragma once
// AimBlock.h - [Input] bBlockAim: the game's aim (SecondaryAttack with a gun) is kept from it, so a gun is never raised to its sights.

namespace ngvr::aimblock
{
    // Hooks AttackBlockHandler's button events. At plugin load; the setting is read at each press.
    void Install();
    // The player's animation graph events hooked, once the player exists: for [Melee] bLogBlock and [Debug] bLogGraphEvents.
    void HookGraphEvents();
    // Inside a draw: the player's graph sent BeginWeaponDraw and not yet initiateStart (nor BeginWeaponSheathe), for 2 s at most. Known only
    // once the graph's events are hooked (HookGraphEvents); false before.
    bool Drawing();
}
