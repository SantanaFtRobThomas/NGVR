#pragma once
// DLSS and DLAA through NVIDIA Streamline. Optional: with [DLSS] bEnable=0 or NVIDIA's DLLs not installed, nothing here runs.
struct ID3D11Device;

namespace ngvr::dlss
{
    void Init();                               // at plugin load, as early as Streamline asks
    void OnDevice(ID3D11Device* a_device);     // when the game has its device
}
