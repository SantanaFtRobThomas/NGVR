#pragma once
// GameSpeed.h - the game's speed against the headset's frame rate. The engine's frame timer clamps each frame's delta
// to at least 8 ms, so above 125 fps the game runs fast; [Game] bUntieSpeedFromFPS removes the clamp (the one-byte
// patch High FPS Physics Fix, MIT, calls "untie game speed"). Also a game-clock rate for the timing log.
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
