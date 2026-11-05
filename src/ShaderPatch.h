// ShaderPatch.h - [Stereo] bZPrePass=0: takes the forced early depth test off the pixel shaders that also discard, as the game creates them.
// See ShaderPatchLogic.h for why.
#pragma once

namespace ngvr::shaderpatch
{
    void Install();   // at plugin load, before the game makes its D3D device
    void LogCounts();
}
