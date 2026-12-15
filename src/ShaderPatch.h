#pragma once

namespace ngvr::shaderpatch
{
    void Install();   // at plugin load, before the game makes its D3D device
    void LogCounts();
}
