#pragma once
// SlowWork.h - [Debug] fLogSlowWorkMs: each call of NGVR's per-frame work wrapped here that takes longer than this is logged with
// its name and time, and the game's step (GameSpeed.cpp) when it's longer than three times this. To find whose work a hitch is
// (play-test item 6 of 2026-11-20, "the camera move when unholstering a weapon"): in run drw3 physics::Update took 11.8 ms on the
// frame the 10mm was drawn, building its parts' hulls. The harness's own stills make long steps of their own, once a second.
// 0, the default: nothing's timed.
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
