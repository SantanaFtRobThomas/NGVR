#pragma once

#include <cstdint>

namespace ngvr::shaderpatch
{
    void Install();   // at plugin load, before the game makes its D3D device
    void LogCounts();
    // the light shaders made so far that pick the sun's cascade by distance, and those left picking by depth
    std::uint32_t CascadePicksByDistance();
    std::uint32_t CascadePicksByDepth();
}
