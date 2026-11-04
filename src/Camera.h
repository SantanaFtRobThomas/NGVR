#pragma once
// Camera.h - the headset drives the game's camera: PlayerCamera::Update is hooked and, after the game has placed the
// camera for the frame, the node is turned to where the headset looks. Phase 1: rotation only.
#include "Headset.h"

namespace ngvr
{
    bool InstallCameraHook();
    // The pose the render thread last got from the runtime, for the game thread.
    void SetLatestPose(const Pose& a_pose);
    Pose GetLatestPose();
}
