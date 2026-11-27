#pragma once
// TargetLock.h - [Scope] bTargetingLock: a weapon with a targeting computer (the Missile Launcher's) locks on while your eye looks down
// it, as Fallout 4 VR's look down the gun does.

namespace ngvr::targetlock
{
    // Hooks the player's lock-on update where the player's update calls it. At plugin load; the setting is read each frame.
    void Install();
}
