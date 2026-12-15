// ThreadTrace.h - [Debug] bTraceWaits, bTraceD3dCalls and bTraceDepth: what the render thread blocks on, how many D3D calls it makes a frame, and each stage's depth states.
// They answer whether the render thread's work could move to other cores. Slow enough to skew timing, so off to play and to measure.
#pragma once

struct ID3D11DeviceContext;

namespace ngvr::threadtrace
{
    void Install(ID3D11DeviceContext* a_context);   // reads the settings; nothing happens unless one is on
    void FrameDone();                               // on the render thread, once a stereo frame; logs every 600 frames
    const char* EnterStage(const char* a_name);     // names the stage for bTraceDepth's counts; returns the one it replaces
    const char* CurrentStage();
    void SetEye(int a_eye);                         // the eye being drawn (0, 1; 2 the scope's picture), for sFindConstantFloats
    void SetPath(bool a_on);   // the render thread: the frame's path, the pose wait's end to the right eye's last copy, begins (true) or ends
}
