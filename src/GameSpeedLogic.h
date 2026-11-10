#pragma once
// GameSpeedLogic.h - the plain arithmetic of GameSpeed.cpp, so it's tested.

#include <cmath>

namespace ngvr::gamespeed
{
    // [Game] bPhysicsStepFractional: Havok's step from a precise clock, not the game's whole milliseconds. The game's timer (BSTimer) takes
    // each frame's length in whole ms, so at 90 Hz its steps go 11, 11, 12 ms, adding up to the right time but each up to 9 % off.
    // a_measured is the real time since the last step, in seconds, from the steady clock (QueryPerformanceCounter); a_gameScaled what the game hands the step
    // (its delta times the time multiplier, BSTimer +0x10); a_gameReal its delta before the multiplier (+0x14). The step is a_measured times
    // the same multiplier, while the two clocks agree within a_within seconds. Otherwise, as after a load, a pause or on the first frame,
    // it's the game's own. Both clocks follow real time, so over many frames the steps add up to what the game's would.
    inline bool ClocksAgree(float a_measured, float a_gameReal, float a_within)
    {
        return a_gameReal > 0 && a_measured > 0 && std::fabs(a_measured - a_gameReal) <= a_within;
    }
    inline float FractionalStep(float a_measured, float a_gameScaled, float a_gameReal, float a_within)
    {
        return ClocksAgree(a_measured, a_gameReal, a_within) ? a_measured * (a_gameScaled / a_gameReal) : a_gameScaled;
    }
}
