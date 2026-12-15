# Comments from src/AimBlock.h

Every comment taken out of `src/AimBlock.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr::aimblock`:

AimBlock.h - [Input] bBlockAim: the game's aim (SecondaryAttack with a gun) is kept from it, so a gun is never raised to its sights.

**Line 6**, before `void Install();`:

Hooks AttackBlockHandler's button events. At plugin load; the setting is read at each press.

**Line 8**, before `void HookGraphEvents();`:

The player's animation graph events hooked, once the player exists: for [Melee] bLogBlock and [Debug] bLogGraphEvents.

**Line 10**, before `bool Drawing();`:

Inside a draw: the player's graph sent BeginWeaponDraw and not yet initiateStart (nor BeginWeaponSheathe), for 2 s at most. Known only
once the graph's events are hooked (HookGraphEvents); false before.
