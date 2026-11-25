// FirstPersonCull.h - the first person's root (the hands and the held gun) kept culled or shown as the game last set it ([Game]
// bGuardFirstPersonCull), and who hides it and shows it again, logged ([Debug] bLogFirstPersonCull).
#pragma once

namespace ngvr::fpcull
{
    void Install();   // at load (1.11.240 only): the frame's start, and the game's queued hides and shows of the player's roots
    void Update();    // the game's thread, once a frame: the root's own SetAppCulled hooked once it's there, a new root taken up
}
