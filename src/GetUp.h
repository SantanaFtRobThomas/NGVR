// GetUp.h - [Melee] bGetUpOnGround: an NPC knocked down sinks under the ground as it starts to get up, and climbs back out of it (the
// game's own, with no plugin ticked: kgs5, batch-1890). Its root is held on the ground under it instead.
#pragma once

namespace ngvr::getup
{
    // Each frame, on the game's update thread.
    void Update();

    // A load starting: everything watched is forgotten.
    void OnLoadStarting();
}
