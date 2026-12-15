#include "PerfMeter.h"
#include "Config.h"
#include "HandHudLogic.h"
#include "PerfMeterLogic.h"
#include "PoseMath.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <mutex>

namespace ngvr::perfmeter
{
    namespace
    {
        constexpr double kReprojectSeconds = 30.0;

        std::mutex    g_mutex;
        Presents      g_presents;
        Recent        g_cpu, g_gpu, g_frame;
        FrameFacts    g_last;
        Shown         g_shown;
        std::uint64_t g_serial = 0;
        std::chrono::steady_clock::time_point g_takenAt{};
        const auto    g_start = std::chrono::steady_clock::now();

        std::string DlssText(const FrameFacts& a_f)
        {
            if (!a_f.dlss) return "DLSS off";
            if (!a_f.dynamic) return std::format("DLSS {} {}, {:.2f} a side", a_f.mode, a_f.model, a_f.share);
            return std::format("DLSS {:.2f} a side, {} {}", a_f.share, a_f.mode, a_f.model);
        }
        std::string WaitText(int a_wait)
        {
            return a_wait == 2 ? "wait at the G-buffer" : a_wait == 1 ? "wait at the world's render" : "";
        }
    }

    void AddFrame(const FrameFacts& a_facts)
    {
        if (!GetSettings().perfMeter) return;
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_start).count();
        std::scoped_lock l(g_mutex);
        g_presents.Add(now, kReprojectSeconds, a_facts.menus, a_facts.world);
        if (!a_facts.world) return;   // a loading screen's frames count as presents only
        g_frame.Add(static_cast<float>(a_facts.frameMs));
        g_cpu.Add(static_cast<float>(std::max(0.0, a_facts.frameMs - a_facts.waitMs)));
        if (a_facts.gpuMs >= 0) g_gpu.Add(a_facts.gpuMs);
        g_last = a_facts;
    }

    bool Current(Shown& a_out, bool a_hidden)
    {
        const auto& s = GetSettings();
        if (!s.perfMeter || a_hidden) return false;
        std::scoped_lock l(g_mutex);
        if (!g_frame.Any()) return false;
        const auto now = std::chrono::steady_clock::now();
        if (g_serial == 0 || now - g_takenAt >= std::chrono::duration<float>(std::max(0.05f, s.perfMeterUpdateSeconds))) {
            g_takenAt = now;
            g_shown.cpuMs = g_cpu.Mean();
            g_shown.gpuMs = g_gpu.Any() ? g_gpu.Mean() : -1.0f;
            g_shown.frameMs = g_frame.Mean();
            g_shown.periodMs = g_last.periodMs;
            g_shown.reprojected = g_presents.Reprojected(g_last.periodMs);
            g_shown.atMenus = 0;
            if (s.perfMeterMenusApart) {
                g_shown.atMenus = std::min(g_shown.reprojected, g_presents.AtMenus(g_last.periodMs, s.perfMeterMenuSeconds));
                g_shown.reprojected -= g_shown.atMenus;
            }
            g_shown.seconds = static_cast<float>(g_presents.Span());
            static int s_loggedReprojected = -1, s_loggedAtMenus = -1;
            if (s.perfMeterLog && (g_shown.reprojected != s_loggedReprojected || g_shown.atMenus != s_loggedAtMenus)) {
                s_loggedReprojected = g_shown.reprojected;
                s_loggedAtMenus = g_shown.atMenus;
                REX::INFO("perfmeter: {} reprojected in {:.0f} s, {} more at menus and loads", g_shown.reprojected, g_shown.seconds, g_shown.atMenus);
            }
            g_shown.dlss = DlssText(g_last);
            g_shown.wait = WaitText(g_last.wait);
            g_shown.serial = ++g_serial;
        }
        a_out = g_shown;
        return true;
    }

    bool PoseOf(const Frame& a_frame, float a_width, float a_height, ui::PanelPose& a_pose)
    {
        const auto& s = GetSettings();
        const int off = 1 - std::clamp(s.laserHandAt, 0, 1);   // the laser's hand points; the meter's on the other, as the palette is
        const auto& hand = a_frame.hand[off];
        if (!hand.tracked || !hand.pose.valid) return false;
        const auto* m = s.perfMeterMount;
        handhud::Mount mount{ m[0], m[1], m[2], m[3], m[4], m[5] };
        if (off == 1) { mount.x = -mount.x; mount.yaw = -mount.yaw; mount.roll = -mount.roll; }
        a_pose = handhud::PieceOn(PosOf(hand.pose), MatOf(hand.pose), mount, a_width, a_height);
        return true;
    }
}
