#pragma once
#include <algorithm>
#include <cmath>

namespace ngvr::predict
{
    // kept through stillness so the first turn after a still spell doesn't start on the fallback and step part way
    struct Horizon
    {
        double num = 0, den = 0;
        double kept = -1;
        // once a frame, before that frame's devices are added
        void Decay(double a_keep) { num *= a_keep; den *= a_keep; }
        void Add(const float a_offset[3], const float a_velocity[3])
        {
            for (int i = 0; i < 3; ++i) {
                num += static_cast<double>(a_offset[i]) * a_velocity[i];
                den += static_cast<double>(a_velocity[i]) * a_velocity[i];
            }
        }
        bool   Known(double a_minDen) const { return den >= a_minDen; }
        bool   Learned() const { return kept >= 0; }
        double Seconds(double a_fallback, double a_minDen)
        {
            if (Known(a_minDen)) kept = std::clamp(num / den, 0.0, 0.1);
            return Learned() ? kept : a_fallback;
        }
    };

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

    inline float DistanceMm(const float a_a[3], const float a_b[3])
    {
        const float x = a_a[0] - a_b[0], y = a_a[1] - a_b[1], z = a_a[2] - a_b[2];
        return std::sqrt(x * x + y * y + z * z) * 1000.0f;
    }
    inline float AngleDeg(const float a_a[3][3], const float a_b[3][3])
    {
        float trace = 0;
        for (int i = 0; i < 3; ++i)
            for (int k = 0; k < 3; ++k) trace += a_a[i][k] * a_b[i][k];
        return std::acos(std::clamp((trace - 1.0f) * 0.5f, -1.0f, 1.0f)) * 57.29578f;
    }

    // rotations as 3x3 rows as in OpenVR's matrices, columns the device's axes in tracking space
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

    // for runtimes that give the headset no velocity (ALVR), where their own prediction does nothing
    struct OwnHead
    {
        static constexpr int kKeep = 16;
        double t[kKeep]{};
        float  r[kKeep][3][3]{};
        int    count = 0, newest = -1;
        double period = 0;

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
        bool Rate(double a_window, float a_out[3]) const
        {
            a_out[0] = a_out[1] = a_out[2] = 0;
            if (count < 2 || period <= 0) return false;
            double num[3]{}, den = 0;
            int used = 0;
            float back[3][3];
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
