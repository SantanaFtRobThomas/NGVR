# Comments from src/Block.h

Every comment taken out of `src/Block.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr::block`:

Block.h - [Melee] bRaiseToBlock: a melee weapon held across in front of the face is a block, as FO4VR's is (BlockLogic.h).

**Line 6**, before `void Update();`:

Once a frame, after the camera's update: the blade's pose against the head, the hold, a hit breaking the guard.

**Line 9**, before `void OnBlockedHit();`:

A hit the game made a blocked one (HitData flag 1) landed on the player: the pulse in the weapon's hand. Any thread.

**Line 12**, before `void OnUnblockedHit(float a_damage);`:

A melee hit on the player that wasn't blocked and does damage: it breaks the guard, at the next update. Any thread.

**Line 15**, before `void ForceFor(float a_seconds);`:

The player is blocking, as far as anything asks, for a_seconds (0 ends it): the console's ngvr.blockfor. Any thread, in play.

**Line 18**, before `bool Raised();`:

The player's blocking as NGVR answers it now: raised or forced. Any thread.
