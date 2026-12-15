# Comments from src/TargetLock.h

Every comment taken out of `src/TargetLock.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr::targetlock`:

TargetLock.h - [Scope] bTargetingLock: a weapon with a targeting computer (the Missile Launcher's) locks on while your eye looks down
it, as Fallout 4 VR's look down the gun does.

**Line 7**, before `void Install();`:

Hooks the player's lock-on update where the player's update calls it. At plugin load; the setting is read each frame.
