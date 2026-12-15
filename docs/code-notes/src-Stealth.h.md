# Comments from src/Stealth.h

Every comment taken out of `src/Stealth.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 3**, before `namespace ngvr::stealth`:

[Stealth]: the held weapon drawn solid while the game's stealth refraction is on you (a Stealth Boy, the power armor's stealth field,
a chameleon effect from any mod). NGVR has no crosshair, so a weapon the refraction hides can't be aimed. bSolidArms does the same
for everything in first person.

**Line 8**, before `void Install();`:

At load: the hook on PlayerCharacter's SetRefraction, when [Stealth] bSolidWeapon or bSolidArms is on.

**Line 11**, before `void Update();`:

Main thread, each frame after the camera's update: while the refraction is on, takes it off a weapon drawn or swapped since.
