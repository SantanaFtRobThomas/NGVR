#pragma once
// GameSpeed.h - the game's speed against the headset's frame rate. The engine's frame timer clamps each frame's delta
// to at least 8 ms, so above 125 fps the game runs fast; [Game] bUntieSpeedFromFPS removes the clamp (the one-byte
// patch High FPS Physics Fix, MIT, calls "untie game speed"). Also a game-clock rate for the timing log.
namespace ngvr
{
    bool  InstallGameSpeedPatches();
    bool  InstallPhysicsStepPatches();
    // [Game] bPhysicsStepFractional: Havok's step from the frame's real length, not the game's whole milliseconds.
    bool  InstallFractionalStep();
    // Each frame, on the present hook's thread: what Havok did that frame, for HavokStepInfo.
    void SampleHavokStep();
    // The last frame's substeps and step, and since the last call how many substeps each frame took and how long they were.
    std::string HavokStepInfo();
    // Game seconds per real second since the last call (expect the timescale, 20 by default); -1 when unknown.
    float GameClockRate();
}
