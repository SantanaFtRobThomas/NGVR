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

    // Rotations as 3x3 (rows, as OpenVR's matrices: columns the device's axes in tracking space) and rotation vectors (axis times
    // angle, radians). Log and Exp are Rodrigues' both ways.
    inline void Log(const float a_r[3][3], float a_out[3])
    {
        const float c = std::clamp((a_r[0][0] + a_r[1][1] + a_r[2][2] - 1.0f) * 0.5f, -1.0f, 1.0f);
        const float angle = std::acos(c), s = std::sin(angle);
        const float k = angle < 1e-6f ? 0.5f : angle / (2.0f * s);
        a_out[0] = (a_r[2][1] - a_r[1][2]) * k;
        a_out[1] = (a_r[0][2] - a_r[2][0]) * k;
        a_out[2] = (a_r[1][0] - a_r[0][1]) * k;
    }
    inline void Exp(const float a_v[3], float a_out[3][3])
    {
        const float angle = std::sqrt(a_v[0] * a_v[0] + a_v[1] * a_v[1] + a_v[2] * a_v[2]);
        const float x = angle > 1e-9f ? a_v[0] / angle : 0, y = angle > 1e-9f ? a_v[1] / angle : 0, z = angle > 1e-9f ? a_v[2] / angle : 0;
        const float c = std::cos(angle), s = std::sin(angle), t = 1.0f - c;
        const float m[3][3]{ { t * x * x + c, t * x * y - s * z, t * x * z + s * y },
                             { t * x * y + s * z, t * y * y + c, t * y * z - s * x },
                             { t * x * z - s * y, t * y * z + s * x, t * z * z + c } };
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) a_out[i][j] = m[i][j];
    }
    inline void Mul(const float a_a[3][3], const float a_b[3][3], float a_out[3][3])
    {
        float m[3][3];
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) m[i][j] = a_a[i][0] * a_b[0][j] + a_a[i][1] * a_b[1][j] + a_a[i][2] * a_b[2][j];
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) a_out[i][j] = m[i][j];
    }

    // [VR] bOwnHeadPrediction: the head's rotation told ahead from its own past samples, for a runtime that gives the headset no
    // velocity (ALVR), so its prediction does nothing and a frame drawn from poses taken before its wait shows the head as it was.
    // The samples are the head's poses with no horizon, each kept the first time it's seen (the runtime's samples arrive every 7 ms
    // or so, and NGVR looks three times a frame, so a sample's time is only as fine as the looks: the gaps are snapped to whole
    // sample periods). The turn rate is a least-squares fit through the newest sample over the last a_window seconds; the newest is
    // turned on by that rate times a_gain over its age plus a_ahead. On the user's logged turns of 24 November (headposes.py): the
    // drawn head against the wait's 0.60 degrees on average to 0.27 (95%: 2.72 to 1.07).
    struct OwnHead
    {
        static constexpr int kKeep = 16;
        double t[kKeep]{};
        float  r[kKeep][3][3]{};
        int    count = 0, newest = -1;
        double period = 0;   // the gap between samples, steadied; 0 until two are seen

        // a_seconds: when it was looked at (a steady clock); a_r the head's rotation then. True when it's a new sample.
        bool Add(double a_seconds, const float a_r[3][3])
        {
            if (count) {
                float d = 0;
                for (int i = 0; i < 3; ++i)
                    for (int j = 0; j < 3; ++j) d = std::max(d, std::fabs(a_r[i][j] - r[newest][i][j]));
                if (d <= 1e-7f) return false;
                const double gap = std::clamp(a_seconds - t[newest], 0.002, 0.05);
                period = period > 0 ? period + (gap - period) * 0.05 : gap;
            }
            newest = (newest + 1) % kKeep;
            t[newest] = a_seconds;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) r[newest][i][j] = a_r[i][j];
            count = std::min(count + 1, kKeep);
            return true;
        }
        // The turn rate (tracking space, radians a second) over the last a_window seconds; false without two samples in it.
        bool Rate(double a_window, float a_out[3]) const
        {
            a_out[0] = a_out[1] = a_out[2] = 0;
            if (count < 2 || period <= 0) return false;
            double num[3]{}, den = 0;
            int used = 0;
            float back[3][3];   // the newest's transpose
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) back[i][j] = r[newest][j][i];
            for (int k = 1; k < count; ++k) {
                const int at = (newest - k + kKeep) % kKeep;
                const double age = t[newest] - t[at];
                if (age > a_window && used) break;
                const double dt = -std::round(age / period) * period;   // a sample seen within half a period of the newest tells nothing
                if (dt == 0) continue;
                float d[3][3], v[3];
                Mul(r[at], back, d);
                Log(d, v);
                for (int i = 0; i < 3; ++i) num[i] += dt * v[i];
                den += dt * dt;
                ++used;
            }
            if (!used || den <= 0) return false;
            for (int i = 0; i < 3; ++i) a_out[i] = static_cast<float>(num[i] / den);
            return true;
        }
        // The head at a_now + a_ahead: the newest sample turned on at the fitted rate times a_gain. False (a_out untouched) without a rate.
        bool Predict(double a_now, double a_ahead, float a_gain, double a_window, float a_out[3][3]) const
        {
            float w[3];
            if (!Rate(a_window, w)) return false;
            const double span = std::clamp(a_now - t[newest] + a_ahead, 0.0, 0.05) * a_gain;
            const float v[3]{ static_cast<float>(w[0] * span), static_cast<float>(w[1] * span), static_cast<float>(w[2] * span) };
            float turn[3][3];
            Exp(v, turn);
            Mul(turn, r[newest], a_out);
            return true;
        }
    };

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
