#pragma once
// SubtitlesLogic.h - [Subtitles] bOwn's pure parts: the panel's turn, following the head with a lag as FO4VR's info panel does, and when
// a line can be skipped. No game or D3D: tests/SubtitlesTests.cpp.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ngvr::subtitles
{
    // FO4VR hangs its subtitles on UprightHmdLagNode: level, turned as the head turns but behind it. Its VRUI settings name the lag:
    // fHmdRotationLagMinDistance 2.5, fHmdRotationLagMaxDistance 45, fHmdRotationLagRecoveryAcceleration 20, RecoveryMaxSpeed 45 (their
    // values read from Fallout4VR.exe; their meaning, degrees and seconds, inferred). Here: the panel's yaw stays put while the head is
    // within a_min of it; past that it sets off towards the head, speeding up by a_accel a second up to a_maxSpeed, till it's there; it's
    // never more than a_max behind. Radians and seconds.
    struct Lag
    {
        float yaw = 0;      // the panel's turn, radians: forward is (sin yaw, 0, -cos yaw)
        float speed = 0;    // radians a second, while catching up
        bool  moving = false;
        bool  set = false;
    };

    inline float WrapPi(float a_angle)
    {
        constexpr float kPi = 3.14159265358979f;
        while (a_angle > kPi) a_angle -= 2 * kPi;
        while (a_angle < -kPi) a_angle += 2 * kPi;
        return a_angle;
    }

    inline void StepLag(Lag& a_lag, float a_headYaw, float a_min, float a_max, float a_accel, float a_maxSpeed, float a_dt)
    {
        if (!a_lag.set) {
            a_lag = Lag{ a_headYaw, 0, false, true };
            return;
        }
        float d = WrapPi(a_headYaw - a_lag.yaw);
        if (a_max > 0 && std::abs(d) > a_max) {
            a_lag.yaw = WrapPi(a_headYaw - std::copysign(a_max, d));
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
        a_lag.yaw = WrapPi(a_lag.yaw + std::copysign(step, d));
    }

    // A line can be skipped while a conversation is open and its line is showing, but not once the choices are up: the right A then
    // picks the bottom choice. MenuTopicManager's +0x4E (CommonLibF4's canSkip) was 0 through each line, the player's and the speaker's,
    // and 1 with the choices up (skp1, skp2); the press skipped each line, even the greeting, where the flag stayed 0 (skp2).
    inline bool Skippable(bool a_conversation, bool a_lineShown, std::uint8_t a_choicesFlag)
    {
        return a_conversation && a_lineShown && a_choicesFlag == 0;
    }
}
