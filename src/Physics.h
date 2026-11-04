// Physics.h - bodies in the game's physics world that follow your hands.
#pragma once

namespace ngvr::physics
{
    // Each frame, on the game's update thread.
    void Update();

    // A load empties the worlds behind our back, so the bodies go first and none come back until it's over.
    void OnLoadStarting();
    void OnLoadDone();
}
