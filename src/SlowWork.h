#pragma once
#include "Config.h"

#include <chrono>

namespace ngvr::slowwork
{
    class Timed
    {
    public:
        explicit Timed(const char* a_name) : m_name(a_name), m_limit(GetSettings().logSlowWorkMs)
        {
            if (m_limit > 0) m_start = std::chrono::steady_clock::now();
        }
        ~Timed()
        {
            if (!(m_limit > 0)) return;
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - m_start).count();
            if (ms > m_limit) REX::INFO("slow work: {} took {:.2f} ms ([Debug] fLogSlowWorkMs)", m_name, ms);
        }
        Timed(const Timed&) = delete;
        Timed& operator=(const Timed&) = delete;

    private:
        const char*                           m_name;
        float                                 m_limit;
        std::chrono::steady_clock::time_point m_start{};
    };

    template <class F>
    void Run(const char* a_name, F&& a_work)
    {
        Timed t(a_name);
        a_work();
    }
}
