#pragma once
// Camera.h - the headset drives the game's camera: PlayerCamera::Update is hooked and, after the game has placed the
// camera for the frame, the node is turned to where the headset looks. Phase 1: rotation only.
#include "Headset.h"

namespace ngvr
{
    bool InstallCameraHook();
    // The frame (head and controllers) the render thread last got from the runtime, for the game thread.
    void  SetLatestFrame(const Frame& a_frame);
    Frame GetLatestFrame();
    inline void SetLatestPose(const Pose& a_pose) { Frame f; f.head = a_pose; SetLatestFrame(f); }
    inline Pose GetLatestPose() { return GetLatestFrame().head; }
}
