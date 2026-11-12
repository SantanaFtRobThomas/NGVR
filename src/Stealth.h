#pragma once

// [Stealth]: the held weapon drawn solid while the game's stealth refraction is on you (a Stealth Boy, the power armor's stealth field,
// a chameleon effect from any mod). NGVR has no crosshair, so a weapon the refraction hides can't be aimed. bSolidArms does the same
// for everything in first person.
namespace ngvr::stealth
{
    // At load: the hook on PlayerCharacter's SetRefraction, when [Stealth] bSolidWeapon or bSolidArms is on.
    void Install();

    // Main thread, each frame after the camera's update: while the refraction is on, takes it off a weapon drawn or swapped since.
    void Update();
}
