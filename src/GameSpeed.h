#pragma once
// deltas clamp to 8 ms so the game runs fast above 125 fps; High FPS Physics Fix's patch (MIT)
namespace ngvr
{
    bool  InstallGameSpeedPatches();
    bool  InstallPhysicsStepPatches();
    bool  InstallFractionalStep();
    // each frame, on the present hook's thread
    void SampleHavokStep();
    std::string HavokStepInfo();
    // since the last call; expect the timescale, 20 by default; -1 when unknown
    float GameClockRate();
}
