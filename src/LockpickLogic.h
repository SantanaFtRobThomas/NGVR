#pragma once
// LockpickLogic.h - [Lockpick] bVR's pure parts, as FO4VR's LockpickingMenu thumbstick and trigger handlers have them. Lockpick.cpp
// has the hooks; tests/LockpickTests.cpp these.
#include <algorithm>
#include <cmath>

namespace ngvr::lockpick
{
    // The pick's angle from its hand's stick, in the menu's degrees: the stick's direction on its upper half, -90 at the right, 0 up,
    // 90 at the left (pushed below the middle, the nearer side). False with the stick under a quarter of the way out: the pick stays.
    inline bool PickAngle(float a_x, float a_y, float& a_out)
    {
        if (std::hypot(a_x, a_y) < 0.25f) return false;
        a_out = std::atan2(std::max(a_y, 0.0f), a_x) * 57.29578f - 90.0f;
        return true;
    }

    // How hard the lock's hand turns the lock, 0 to 1: its stick either way or its trigger, whichever is further; 0 under the deadzone.
    inline float LockTurn(float a_stickX, float a_trigger, float a_deadzone)
    {
        const float t = std::clamp(std::max(std::abs(a_stickX), a_trigger), 0.0f, 1.0f);
        return t < a_deadzone ? 0.0f : t;
    }
}
