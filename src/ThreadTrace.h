// bTraceWaits, bTraceD3dCalls and bTraceDepth are slow enough to skew timing, so off to play and to measure
#pragma once

struct ID3D11DeviceContext;

namespace ngvr::threadtrace
{
    void Install(ID3D11DeviceContext* a_context);
    void FrameDone();                               // on the render thread, once a stereo frame
    const char* EnterStage(const char* a_name);
    const char* CurrentStage();
    void SetEye(int a_eye);                         // the eye being drawn (0, 1; 2 the scope's picture), for sFindConstantFloats
    void SetPath(bool a_on);   // render thread; the path runs from the pose wait's end to the right eye's last copy
}
