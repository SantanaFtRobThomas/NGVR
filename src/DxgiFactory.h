// steamvr on Windows refuses a device whose dxgi 1.0 factory the game made: its shared sync texture fails (Submit 106)
#pragma once

struct ID3D11Device;

namespace ngvr::dxgifactory
{
    void Install();                          // at plugin load, before the game makes its factory
    void LogDevice(ID3D11Device* a_device);  // the d3d11 in use, its card, and whether its factory is dxgi 1.1
}
