// GameState.h - what the whole plugin needs to know about the game's own comings and goings.
#pragma once

namespace ngvr
{
    // From F4SE's PreLoadGame until PostLoadGame. The load thread frees the player's 3D and rebuilds the cells meanwhile, while the render thread
    // carries on presenting a loading screen, so nothing that touches the scene may run. It crashed when the body code did.
    inline std::atomic<bool> g_gameLoading{ false };
}
