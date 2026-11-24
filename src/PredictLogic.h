// PredictLogic.h - [VR] bWaitAtGBuffer: how far ahead to ask the runtime for the poses a frame will be shown at, when they're
// taken before the frame's wait, and how far they turned out from the wait's. Pure logic, unit tested (tests/PredictTests.cpp).
#pragma once
#include <algorithm>
#include <cmath>

namespace ngvr::predict
{
    // The runtime's own horizon at its wait's return: how far ahead the wait's poses are predicted. Learned from the waits, each
    // device's waited place against its place now (no horizon) along its velocity: a least-squares fit of the offset onto the
    // velocity over recent frames, so frames held still add nothing. Once learned it's kept through stillness, so the first turn
    // after a still spell doesn't start on the fallback and step to the learned value part way.
    struct Horizon
    {
        double num = 0, den = 0;
        double kept = -1;   // the last trusted fit; below 0 until there's been one
        // Once a frame, before its devices are added: older frames count for less.
        void Decay(double a_keep) { num *= a_keep; den *= a_keep; }
        // a_offset: the waited place less the place now (metres); a_velocity: the device's velocity now (metres a second).
        void Add(const float a_offset[3], const float a_velocity[3])
        {
            for (int i = 0; i < 3; ++i) {
                num += static_cast<double>(a_offset[i]) * a_velocity[i];
                den += static_cast<double>(a_velocity[i]) * a_velocity[i];
            }
        }
        // a_minDen: how much movement (squared speed summed over the kept frames) before the fit is trusted.
        bool   Known(double a_minDen) const { return den >= a_minDen; }
        bool   Learned() const { return kept >= 0; }
        double Seconds(double a_fallback, double a_minDen)
        {
            if (Known(a_minDen)) kept = std::clamp(num / den, 0.0, 0.1);
            return Learned() ? kept : a_fallback;
        }
    };

    // The gap from the prediction to its wait's return, steadied over frames.
    struct Lead
    {
        double seconds = 0;
        bool   started = false;
        void Add(double a_seconds, double a_weight)
        {
            if (!started) { seconds = a_seconds; started = true; }
            else seconds += (a_seconds - seconds) * a_weight;
        }
    };

    // How far apart two poses are: the places in millimetres, the rotations (3x3, either order) in degrees.
    inline float DistanceMm(const float a_a[3], const float a_b[3])
    {
        const float x = a_a[0] - a_b[0], y = a_a[1] - a_b[1], z = a_a[2] - a_b[2];
        return std::sqrt(x * x + y * y + z * z) * 1000.0f;
    }
    inline float AngleDeg(const float a_a[3][3], const float a_b[3][3])
    {
        float trace = 0;   // of a * b's transpose
        for (int i = 0; i < 3; ++i)
            for (int k = 0; k < 3; ++k) trace += a_a[i][k] * a_b[i][k];
        return std::acos(std::clamp((trace - 1.0f) * 0.5f, -1.0f, 1.0f)) * 57.29578f;
    }

    // A mean and a most, over a log's frames.
    struct Spread
    {
        double sum = 0;
        float  most = 0;
        int    n = 0;
        void   Add(float a_v) { sum += a_v; most = std::max(most, a_v); ++n; }
        double Mean() const { return n ? sum / n : 0.0; }
        void   Reset() { *this = {}; }
    };
}
