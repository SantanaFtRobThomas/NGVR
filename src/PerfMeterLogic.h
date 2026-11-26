#pragma once
// PerfMeterLogic.h - [PerfMeter] bEnabled: the figures the meter on the off hand shows. No game or graphics types.
//
// CPU: the render thread's time a frame less its waits for the headset (the pose wait, wherever it's made), so what it spent on the
// frame. GPU: the GPU's span over the stereo frame, from D3D timestamps (GpuTimer.h): its work and any gaps where it waited on the CPU
// inside the frame. Each as milliseconds and as a share of the headset's period, the time a frame has. Reprojected: the headset's
// refreshes over the last 30 s that had no new frame, from the presents' times (refreshes in the span less frames): a runtime that
// shows each late frame later rather than at a missed vsync (ALVR) has no count of its own. [PerfMeter] bMenusApart: those at a menu's
// opening or closing, or at a loading screen, are counted apart, so a menu's stall doesn't read as the play's (the user's play test of
// 26 November: the line went amber after menus).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>

namespace ngvr::perfmeter
{
    // The presents' times, in seconds, over the last a_keep seconds, each with the menus' state as it ended (any number that changes as a
    // menu opens or closes) and whether it drew the world.
    class Presents
    {
    public:
        void Add(double a_seconds, double a_keep, std::uint32_t a_menus = 0, bool a_world = true)
        {
            if (!m_p.empty() && a_menus != m_p.back().menus) m_changes.push_back(a_seconds);
            m_p.push_back({ a_seconds, a_menus, a_world });
            while (!m_p.empty() && m_p.front().t < a_seconds - a_keep) m_p.pop_front();
            while (!m_changes.empty() && m_changes.front() < a_seconds - a_keep - 60.0) m_changes.pop_front();
        }
        void Clear() { m_p.clear(); m_changes.clear(); }
        double Span() const { return m_p.size() < 2 ? 0.0 : m_p.back().t - m_p.front().t; }
        // Refreshes in the span with no new frame: the span over the period, less the frames that ended in it.
        int Reprojected(double a_periodMs) const
        {
            if (m_p.size() < 2 || !(a_periodMs > 0)) return 0;
            const double refreshes = Span() * 1000.0 / a_periodMs;
            const double frames = static_cast<double>(m_p.size() - 1);
            return std::max(0, static_cast<int>(std::lround(refreshes - frames)));
        }
        // Of those, the ones at menus: in a frame that ended on a loading screen (no world drawn), or that ran within a_seconds of a
        // menu opening or closing. Each frame's share is its time over the period, less the one refresh it had.
        int AtMenus(double a_periodMs, double a_seconds) const
        {
            if (m_p.size() < 2 || !(a_periodMs > 0)) return 0;
            double missed = 0;
            std::size_t c = 0;
            for (std::size_t i = 1; i < m_p.size(); ++i) {
                const double from = m_p[i - 1].t, to = m_p[i].t;
                while (c < m_changes.size() && m_changes[c] < from - a_seconds) ++c;
                const bool atMenu = !m_p[i].world || (c < m_changes.size() && m_changes[c] <= to + a_seconds);
                if (atMenu) missed += std::max(0.0, (to - from) * 1000.0 / a_periodMs - 1.0);
            }
            return static_cast<int>(std::lround(missed));
        }

    private:
        struct Present { double t; std::uint32_t menus; bool world; };
        std::deque<Present> m_p;
        std::deque<double>  m_changes;   // when the menus' state changed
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
