#pragma once
// PerfMeterLogic.h - [PerfMeter] bEnabled: the figures the meter on the off hand shows. No game or graphics types.
//
// CPU: the render thread's time a frame less its waits for the headset (the pose wait, wherever it's made), so what it spent on the
// frame. GPU: the GPU's span over the stereo frame, from D3D timestamps (GpuTimer.h): its work and any gaps where it waited on the CPU
// inside the frame. Each as milliseconds and as a share of the headset's period, the time a frame has. Reprojected: the headset's
// refreshes over the last 30 s that had no new frame, from the presents' times (refreshes in the span less frames): a runtime that
// shows each late frame later rather than at a missed vsync (ALVR) has no count of its own.
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <string>
#include <string_view>

namespace ngvr::perfmeter
{
    // The presents' times, in seconds, over the last a_keep seconds.
    class Presents
    {
    public:
        void Add(double a_seconds, double a_keep)
        {
            m_t.push_back(a_seconds);
            while (!m_t.empty() && m_t.front() < a_seconds - a_keep) m_t.pop_front();
        }
        void Clear() { m_t.clear(); }
        double Span() const { return m_t.size() < 2 ? 0.0 : m_t.back() - m_t.front(); }
        // Refreshes in the span with no new frame: the span over the period, less the frames that ended in it.
        int Reprojected(double a_periodMs) const
        {
            if (m_t.size() < 2 || !(a_periodMs > 0)) return 0;
            const double refreshes = Span() * 1000.0 / a_periodMs;
            const double frames = static_cast<double>(m_t.size() - 1);
            return std::max(0, static_cast<int>(std::lround(refreshes - frames)));
        }

    private:
        std::deque<double> m_t;
    };

    // A mean over the last kCount values given.
    class Recent
    {
    public:
        static constexpr int kCount = 36;
        void Add(float a_v)
        {
            m_v[static_cast<std::size_t>(m_next)] = a_v;
            m_next = (m_next + 1) % kCount;
            m_n = std::min(m_n + 1, kCount);
        }
        bool Any() const { return m_n > 0; }
        float Mean() const
        {
            if (m_n == 0) return 0;
            float sum = 0;
            for (int i = 0; i < m_n; ++i) sum += m_v[static_cast<std::size_t>(i)];
            return sum / static_cast<float>(m_n);
        }
        void Clear() { m_n = m_next = 0; }

    private:
        std::array<float, kCount> m_v{};
        int m_n = 0, m_next = 0;
    };

    // The DLSS mode whose input share of each side is nearest a_share (the drawn share times the targets' fraction): DLAA 1, Quality
    // 0.667, Balanced 0.58, Performance 0.5, UltraPerformance 0.333.
    inline std::string_view ModeNear(float a_share)
    {
        struct M { std::string_view name; float share; };
        static constexpr M kModes[]{ { "DLAA", 1.0f }, { "Quality", 0.667f }, { "Balanced", 0.58f }, { "Performance", 0.5f }, { "Ultra Performance", 0.333f } };
        std::string_view best = kModes[0].name;
        float gap = 2.0f;
        for (const auto& m : kModes)
            if (const float g = std::fabs(m.share - a_share); g < gap) { gap = g; best = m.name; }
        return best;
    }

    // A meter's fill, the time over the period, 0 to a_most.
    inline float Fill(float a_ms, float a_periodMs, float a_most = 1.25f)
    {
        return a_periodMs > 0 ? std::clamp(a_ms / a_periodMs, 0.0f, a_most) : 0.0f;
    }

    // What the meter shows: under 85% of the period green, to 100% amber, over it red.
    enum class Band { kGood, kTight, kOver };
    inline Band BandOf(float a_fill) { return a_fill > 1.0f ? Band::kOver : a_fill > 0.85f ? Band::kTight : Band::kGood; }
}
