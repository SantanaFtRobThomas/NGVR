#pragma once

namespace ngvr::aimblock
{
    // at plugin load; the setting is read at each press
    void Install();
    // only once the player exists
    void HookGraphEvents();
    // false until HookGraphEvents has hooked the player's graph; a draw counts for 2 s at most
    bool Drawing();
}
