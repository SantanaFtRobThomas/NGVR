#pragma once
// Block.h - [Melee] bRaiseToBlock: a melee weapon held across in front of the face is a block, as FO4VR's is (BlockLogic.h).

namespace ngvr::block
{
    // Once a frame, after the camera's update: the blade's pose against the head, the hold, a hit breaking the guard.
    void Update();

    // A hit the game made a blocked one (HitData flag 1) landed on the player: the pulse in the weapon's hand. Any thread.
    void OnBlockedHit();

    // A melee hit on the player that wasn't blocked and does damage: it breaks the guard, at the next update. Any thread.
    void OnUnblockedHit(float a_damage);

    // The player is blocking, as far as anything asks, for a_seconds (0 ends it): the console's ngvr.blockfor. Any thread, in play.
    void ForceFor(float a_seconds);

    // The player's blocking as NGVR answers it now: raised or forced. Any thread.
    bool Raised();
}
