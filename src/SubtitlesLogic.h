#pragma once
#include "MathLogic.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ngvr::subtitles
{
    // as FO4VR's UprightHmdLagNode: Fallout4VR.exe VRUI fHmdRotationLagMinDistance 2.5, MaxDistance 45, RecoveryAcceleration 20, RecoveryMaxSpeed 45 (degrees, seconds, inferred)
    struct Lag
    {
        float yaw = 0;      // the panel's turn, radians: forward is (sin yaw, 0, -cos yaw)
        float speed = 0;
        bool  moving = false;
        bool  set = false;
    };

    inline void StepLag(Lag& a_lag, float a_headYaw, float a_min, float a_max, float a_accel, float a_maxSpeed, float a_dt)
    {
        if (!a_lag.set) {
            a_lag = Lag{ a_headYaw, 0, false, true };
            return;
        }
        float d = math::WrapPi(a_headYaw - a_lag.yaw);
        if (a_max > 0 && std::abs(d) > a_max) {
            a_lag.yaw = math::WrapPi(a_headYaw - std::copysign(a_max, d));
            d = std::copysign(a_max, d);
        }
        if (!a_lag.moving && std::abs(d) > a_min) a_lag.moving = true;
        if (!a_lag.moving) { a_lag.speed = 0; return; }
        a_lag.speed = std::min(a_lag.speed + a_accel * std::max(a_dt, 0.0f), a_maxSpeed > 0 ? a_maxSpeed : a_lag.speed + a_accel * a_dt);
        const float step = a_lag.speed * std::max(a_dt, 0.0f);
        if (step >= std::abs(d)) {
            a_lag.yaw = a_headYaw;
            a_lag.speed = 0;
            a_lag.moving = false;
            return;
        }
        a_lag.yaw = math::WrapPi(a_lag.yaw + std::copysign(step, d));
    }

    // skip only while MenuTopicManager +0x4E (CommonLibF4's canSkip) is 0; it's 1 with choices up, where A picks the bottom one
    inline bool Skippable(bool a_conversation, bool a_lineShown, std::uint8_t a_choicesFlag)
    {
        return a_conversation && a_lineShown && a_choicesFlag == 0;
    }
}
