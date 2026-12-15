#pragma once

namespace ngvr::block
{
    // once a frame, after the camera's update
    void Update();

    // any thread; a blocked hit is the game's HitData flag 1
    void OnBlockedHit();

    // any thread; the guard breaks at the next update
    void OnUnblockedHit(float a_damage);

    // any thread, in play; 0 ends it (the console's ngvr.blockfor)
    void ForceFor(float a_seconds);

    // any thread
    bool Raised();
}
