// knocked-down NPCs sink under the ground getting up, the game's own with no plugin ticked; the root is held instead
#pragma once

namespace ngvr::getup
{
    // each frame, on the game's update thread
    void Update();

    void OnLoadStarting();
}
