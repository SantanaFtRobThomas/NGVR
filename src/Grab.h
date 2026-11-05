// Grab.h - grip picks up a loose thing near the hand, and letting go throws it. See HANDOFF, "Grabbing".
#pragma once
#include "MathLogic.h"

namespace ngvr::grab
{
    // Each frame, on the game's update thread, after the hands' bodies have moved.
    void Update();

    // This hand's grip is taken: it holds something, or would pick it up. Any thread. The game doesn't get the press then.
    bool OwnsGrip(int a_side);

    // Where the thing a press of this hand's grip would take is, in the game's world, in units: its centre of mass. Any thread. False for nothing, or with [Grab] bMarker off.
    bool Marked(int a_side, math::Vec3& a_world);

    // This hand holds something now. On the game's update thread.
    bool Holding(int a_side);

    // A load empties the worlds behind our back, so nothing is held across one.
    void OnLoadStarting();
    void OnLoadDone();
}
