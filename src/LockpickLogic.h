#pragma once
// mirrors FO4VR's LockpickingMenu thumbstick and trigger handlers
#include <algorithm>
#include <cmath>

namespace ngvr::lockpick
{
    inline bool PickAngle(float a_x, float a_y, float& a_out)
    {
        if (std::hypot(a_x, a_y) < 0.25f) return false;
        a_out = std::atan2(std::max(a_y, 0.0f), a_x) * 57.29578f - 90.0f;
        return true;
    }

    // inputs' columns are the controller's axes in the room; forward is OpenVR's -z, up +y
    inline float TwistDegrees(const float a_ref[3][3], const float a_now[3][3], float a_axisPitch)
    {
        float r[3][3];
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) r[i][j] = a_ref[0][i] * a_now[0][j] + a_ref[1][i] * a_now[1][j] + a_ref[2][i] * a_now[2][j];
        // the turn's quaternion, unscaled: w from the trace, the vector from the skew part
        const float w = 1 + r[0][0] + r[1][1] + r[2][2];
        const float v[3]{ r[2][1] - r[1][2], r[0][2] - r[2][0], r[1][0] - r[0][1] };
        const float p = a_axisPitch * 0.017453293f;
        const float u[3]{ 0, std::sin(p), -std::cos(p) };
        return 2 * std::atan2(v[0] * u[0] + v[1] * u[1] + v[2] * u[2], w) * 57.29578f;
    }
    inline float Ease(float a_now, float a_target, float a_dt, float a_seconds)
    {
        if (a_seconds <= 0) return a_target;
        return a_now + (a_target - a_now) * (1 - std::exp(-std::max(a_dt, 0.0f) / a_seconds));
    }
    // negated because a clockwise roll points the pick right, the menu's negative
    inline float PickFromRoll(float a_twist, float a_gain) { return std::clamp(-a_twist * a_gain, -90.0f, 90.0f); }
    inline float TurnFromRoll(float a_twist, float a_full)
    {
        if (a_full == 0) return 0;
        return std::clamp(a_twist / a_full, 0.0f, 1.0f);
    }

    inline float LockTurn(float a_stickX, float a_trigger, float a_deadzone)
    {
        const float t = std::clamp(std::max(std::abs(a_stickX), a_trigger), 0.0f, 1.0f);
        return t < a_deadzone ? 0.0f : t;
    }
}
