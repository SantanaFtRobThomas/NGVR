#pragma once

namespace ngvr
{
    // set from F4SE's PreLoadGame to PostLoadGame: the load thread frees the player's 3D, so nothing may touch the scene
    inline std::atomic<bool> g_gameLoading{ false };
}
