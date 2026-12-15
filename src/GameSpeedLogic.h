#pragma once

#include <cmath>

namespace ngvr::gamespeed
{
    // the game's BSTimer counts whole ms, so 90 Hz steps go 11, 11, 12; scaled delta +0x10, real +0x14
    inline bool ClocksAgree(float a_measured, float a_gameReal, float a_within)
    {
        return a_gameReal > 0 && a_measured > 0 && std::fabs(a_measured - a_gameReal) <= a_within;
    }
    inline float FractionalStep(float a_measured, float a_gameScaled, float a_gameReal, float a_within)
    {
        return ClocksAgree(a_measured, a_gameReal, a_within) ? a_measured * (a_gameScaled / a_gameReal) : a_gameScaled;
    }
}
