#pragma once

namespace ngvr::workshop
{
    // Applies [Workshop]'s load-time patches. Call once, at plugin load.
    void InstallPatches();
    // Once the game's data is loaded: the log's event sinks, with [Workshop] bLog=1.
    void OnGameData();
    // Each frame on the game's update thread: the log's look at the budget meter.
    void Update();
}
