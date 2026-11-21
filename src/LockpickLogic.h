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

    // [Lockpick] bWrists: how far a controller has rolled since a_ref, in degrees, clockwise as you look along it: the twist of the turn
    // from a_ref to a_now about the controller's own axis a_axisPitch degrees up from its forward (OpenVR's -z, up +y), so a hand that
    // also points elsewhere keeps its roll. Each a rotation whose columns are the controller's axes in the room's (Headset.h's Pose).
    inline float TwistDegrees(const float a_ref[3][3], const float a_now[3][3], float a_axisPitch)
    {
        float r[3][3];   // a_ref's transpose times a_now: the turn in the controller's own axes as it was
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) r[i][j] = a_ref[0][i] * a_now[0][j] + a_ref[1][i] * a_now[1][j] + a_ref[2][i] * a_now[2][j];
        // its quaternion, unscaled: w from the trace, the vector from the skew part
        const float w = 1 + r[0][0] + r[1][1] + r[2][2];
        const float v[3]{ r[2][1] - r[1][2], r[0][2] - r[2][0], r[1][0] - r[0][1] };
        const float p = a_axisPitch * 0.017453293f;
        const float u[3]{ 0, std::sin(p), -std::cos(p) };
        return 2 * std::atan2(v[0] * u[0] + v[1] * u[1] + v[2] * u[2], w) * 57.29578f;
    }
    // a_now eased toward a_target over a_dt seconds, a_seconds the time it takes to get most (63%) of the way. 0 = at once.
    inline float Ease(float a_now, float a_target, float a_dt, float a_seconds)
    {
        if (a_seconds <= 0) return a_target;
        return a_now + (a_target - a_now) * (1 - std::exp(-std::max(a_dt, 0.0f) / a_seconds));
    }
    // The pick's angle from its hand's roll: clockwise (the hand's top to the right) points it right, the menu's negative; a_gain degrees
    // of pick for each degree of roll, within 90 either way.
    inline float PickFromRoll(float a_twist, float a_gain) { return std::clamp(-a_twist * a_gain, -90.0f, 90.0f); }
    // How hard the lock's hand turns the lock, 0 to 1, from its roll: a_full degrees of it clockwise turns it fully (negative: anticlockwise).
    inline float TurnFromRoll(float a_twist, float a_full)
    {
        if (a_full == 0) return 0;
        return std::clamp(a_twist / a_full, 0.0f, 1.0f);
    }

    // How hard the lock's hand turns the lock, 0 to 1: its stick either way or its trigger, whichever is further; 0 under the deadzone.
    inline float LockTurn(float a_stickX, float a_trigger, float a_deadzone)
    {
        const float t = std::clamp(std::max(std::abs(a_stickX), a_trigger), 0.0f, 1.0f);
        return t < a_deadzone ? 0.0f : t;
    }
}
