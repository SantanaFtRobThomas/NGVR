#pragma once
// WetAo.h - [Stereo] bAoForRain: with the game's ambient occlusion and its screen-space reflections both off, rain draws right.
//
// While surfaces are wet (the renderer's wetness is above 0) the game's composite picks a wet shader, with or without a picture of the
// ambient occlusion; without one it turns every wet surface white, the flat game too. So in the wet the AO effect is switched on, and
// where it would draw, its picture is only cleared to nothing occluded: no AO is seen or paid for. The picture is the half-size target; with
// the full-size one the effect is called with cleared instead, every wet surface came out black (batches 2300 to 2302). [Stereo]
// bAoRunsInWet lets the effect draw in the wet instead.
struct ID3D11DeviceContext;

namespace ngvr::wetao
{
    // From the game data on: AO is off by [Stereo] bAmbientOcclusion and the wet needs watching. Only for 1.11.240.
    void Watch();
    // Before each eye's world is drawn, and before the scope's: the effect on while it's wet, off while it's dry.
    void BeforeWorld(bool a_rightEye);
    // In place of the AO effect's render: true if its picture was cleared and there's nothing more to do. Without this hook, or if it
    // can't, the effect draws.
    bool DrawBlank(ID3D11DeviceContext* a_ctx);
}
