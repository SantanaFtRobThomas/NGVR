#pragma once
// without an AO picture the wet composite turns every wet surface white, flat too, so a cleared picture stands in
struct ID3D11DeviceContext;

namespace ngvr::wetao
{
    // from game data on, when [Stereo] bAmbientOcclusion is off; 1.11.240 only
    void Watch();
    // before each eye's world is drawn, and before the scope's
    void BeforeWorld(bool a_rightEye);
    // called in place of the AO effect's render; true when its picture was cleared and nothing's left to do
    bool DrawBlank(ID3D11DeviceContext* a_ctx);
}
