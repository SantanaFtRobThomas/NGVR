#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>

namespace ngvr::perfmeter
{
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
        double Span() const { return m_p.size() < 2 ? 0.0 : m_p.back().t - m_p.front().t; }
        // reprojections counted from present times: ALVR shows a late frame later, not at a missed vsync, so keeps no count
        int Reprojected(double a_periodMs) const
        {
            if (m_p.size() < 2 || !(a_periodMs > 0)) return 0;
            const double refreshes = Span() * 1000.0 / a_periodMs;
            const double frames = static_cast<double>(m_p.size() - 1);
            return std::max(0, static_cast<int>(std::lround(refreshes - frames)));
        }
        // counted apart so a menu's stall doesn't read as the play's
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
        std::deque<double>  m_changes;
    };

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

    private:
        std::array<float, kCount> m_v{};
        int m_n = 0, m_next = 0;
    };

    inline float Fill(float a_ms, float a_periodMs, float a_most = 1.25f)
    {
        return a_periodMs > 0 ? std::clamp(a_ms / a_periodMs, 0.0f, a_most) : 0.0f;
    }

    enum class Band { kGood, kTight, kOver };
    inline Band BandOf(float a_fill) { return a_fill > 1.0f ? Band::kOver : a_fill > 0.85f ? Band::kTight : Band::kGood; }
}
