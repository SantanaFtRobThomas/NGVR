// GpuTimer.cpp - see GpuTimer.h. Results come back a few frames late, so there's a ring of frames and a frame still in flight
// when its turn comes is simply skipped. A stretch's time is when the GPU reached one mark after the last, so it includes
// any time the GPU spent idle waiting for work: compare the total with the frame time to see which side is the limit.
#include "GpuTimer.h"
#include "Config.h"

#include <d3d11.h>
#undef ERROR
#include <string>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include <utility>

namespace ngvr::gputimer
{
    namespace
    {
        constexpr int kRing = 8;
        int g_windows = 0;
        constexpr const char* kNames[kMarkCount]{ "start", "scope", "world L", "image L", "dlss L", "copy L", "world R", "image R", "dlss R", "copy R" };
        constexpr int kMaxStageMarks = 32;
        struct Frame
        {
            ID3D11Query* disjoint = nullptr;
            ID3D11Query* stamps[kMarkCount]{};
            ID3D11Query* stageStamps[2][kMaxStageMarks]{};
            const char*  stageNames[2][kMaxStageMarks]{};
            int          stageCount[2]{};
            bool         inFlight = false;
        };
        double g_stageSum[2][kMaxStageMarks]{};
        const char* g_stageNames[2][kMaxStageMarks]{};
        int g_stageMarks[2]{};
        Frame g_ring[kRing];
        ID3D11DeviceContext* g_context = nullptr;
        int g_write = 0, g_read = 0;
        bool g_open = false;
        double g_sum[kMarkCount]{};
        double g_total = 0;
        int g_count = 0;
        int g_disjoint = 0;
        float g_span = -1.0f;   // TakeSpanMs
        float g_lastSpan = -1.0f;   // LastSpanMs

        bool Collect()
        {
            auto& f = g_ring[g_read];
            if (!f.inFlight) return false;
            D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dis{};
            if (g_context->GetData(f.disjoint, &dis, sizeof dis, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return false;
            UINT64 t[kMarkCount]{};
            for (int i = 0; i < kMarkCount; ++i)
                if (g_context->GetData(f.stamps[i], &t[i], sizeof t[i], D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return false;
            UINT64 stage[2][kMaxStageMarks]{};
            for (int e = 0; e < 2; ++e)
                for (int i = 0; i < f.stageCount[e]; ++i)
                    if (g_context->GetData(f.stageStamps[e][i], &stage[e][i], sizeof stage[e][i], D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return false;
            f.inFlight = false;
            g_read = (g_read + 1) % kRing;
            if (dis.Disjoint || !dis.Frequency) { ++g_disjoint; return true; }
            const double toMs = 1000.0 / static_cast<double>(dis.Frequency);
            for (int i = 1; i < kMarkCount; ++i) g_sum[i] += static_cast<double>(t[i] - t[i - 1]) * toMs;
            g_total += static_cast<double>(t[kMarkCount - 1] - t[0]) * toMs;
            g_span = static_cast<float>(static_cast<double>(t[kMarkCount - 1] - t[0]) * toMs);
            g_lastSpan = g_span;
            for (int e = 0; e < 2; ++e) {
                g_stageMarks[e] = f.stageCount[e];
                for (int i = 1; i < f.stageCount[e]; ++i) {
                    g_stageSum[e][i] += static_cast<double>(stage[e][i] - stage[e][i - 1]) * toMs;
                    g_stageNames[e][i] = f.stageNames[e][i];
                }
            }
            if (++g_count < 600) return true;
            std::string line;
            for (int i = 1; i < kMarkCount; ++i) { line += std::format(" {} {:.2f}", kNames[i], g_sum[i] / g_count); g_sum[i] = 0; }
            REX::INFO("gpu: {:.2f} ms a frame over {} frames, window {}:{}{}", g_total / g_count, g_count, g_windows, line, g_disjoint ? std::format("; {} disjoint", g_disjoint) : std::string{});
            for (int e = 0; e < 2; ++e) {
                if (g_stageMarks[e] < 2) continue;
                std::string stages;
                for (int i = 1; i < g_stageMarks[e]; ++i) {
                    if (g_stageSum[e][i] / g_count >= 0.005) stages += std::format(" {} {:.2f}", g_stageNames[e][i], g_stageSum[e][i] / g_count);
                    g_stageSum[e][i] = 0;
                }
                REX::INFO("gpu: {} eye by stage:{}", e == 0 ? "left" : "right", stages);
            }
            g_total = 0; g_count = 0; g_disjoint = 0;
            ++g_windows;
            return true;
        }
    }

    // [Debug] bTraceGpuPasses: a ring of whole frames, each a run of marks with their labels.
    namespace passes
    {
        constexpr int kRing = 5;
        constexpr int kMax = 1024;
        struct PFrame
        {
            ID3D11Query* disjoint = nullptr;
            ID3D11Query* q[kMax]{};
            std::vector<std::string> labels;
            int n = 0;
            bool inFlight = false;
        };
        PFrame g_p[kRing];
        int g_w = 0, g_r = 0;
        bool g_open = false, g_on = false;
        struct Acc { double ms = 0; double marks = 0; };
        std::unordered_map<std::string, Acc> g_acc;
        int g_frames = 0, g_dropped = 0, g_full = 0, g_leftOut = 0;
        double g_total = 0;
        std::string g_section = "frame start";   // the last of the frame's main marks, which the other marks' names start with
        void Mark(std::string_view a_label)
        {
            if (!g_open) return;
            auto& f = g_p[g_w];
            if (f.n >= kMax - 1) { ++g_full; return; }   // the last is kept for the frame's end
            g_context->End(f.q[f.n]);
            if (static_cast<int>(f.labels.size()) <= f.n) f.labels.emplace_back(a_label);
            else f.labels[f.n].assign(a_label);
            ++f.n;
        }
        bool Collect()
        {
            auto& f = g_p[g_r];
            if (!f.inFlight) return false;
            D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dis{};
            if (g_context->GetData(f.disjoint, &dis, sizeof dis, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return false;
            std::vector<UINT64> t(static_cast<std::size_t>(f.n));
            for (int i = 0; i < f.n; ++i)
                if (g_context->GetData(f.q[i], &t[i], sizeof t[i], D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return false;
            f.inFlight = false;
            g_r = (g_r + 1) % kRing;
            if (dis.Disjoint || !dis.Frequency || f.n < 2) { ++g_dropped; return true; }
            const double toMs = 1000.0 / static_cast<double>(dis.Frequency);
            for (int i = 0; i + 1 < f.n; ++i) {
                auto& a = g_acc[f.labels[i]];
                a.ms += static_cast<double>(t[i + 1] - t[i]) * toMs;
                a.marks += 1;
            }
            g_total += static_cast<double>(t[f.n - 1] - t[0]) * toMs;
            // Once a run, the 300th frame's marks in their order, a run of the same name as one line: which pass comes after which.
            if (static bool s_ordered = false; !s_ordered && g_frames == 299) {
                s_ordered = true;
                REX::INFO("gpu passes in order, one frame: {} marks", f.n);
                for (int i = 0; i + 1 < f.n;) {
                    int j = i;
                    while (j + 2 < f.n && f.labels[j + 1] == f.labels[i]) ++j;
                    REX::INFO("gpu order: {:7.3f} ms at {:7.3f}  {:3}x  {}", static_cast<double>(t[j + 1] - t[i]) * toMs,
                        static_cast<double>(t[i] - t[0]) * toMs, j - i + 1, f.labels[i]);
                    i = j + 1;
                }
            }
            if (++g_frames < 600) return true;
            std::vector<std::pair<std::string, Acc>> all(g_acc.begin(), g_acc.end());
            std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.second.ms > b.second.ms; });
            double listed = 0;
            const std::size_t shown = std::min<std::size_t>(all.size(), 60);
            for (std::size_t i = 0; i < shown; ++i) listed += all[i].second.ms;
            REX::INFO("gpu passes: {:.2f} ms a frame over {} frames, start to start; {} names, the {} costliest {:.2f} ms{}{}{}", g_total / g_frames, g_frames,
                all.size(), shown, listed / g_frames, g_dropped ? std::format("; {} frames disjoint", g_dropped) : std::string{},
                g_full ? std::format("; {} marks past the {} a frame", g_full, kMax) : std::string{},
                g_leftOut ? std::format("; {} frames left out, the ring full", g_leftOut) : std::string{});
            for (std::size_t i = 0; i < shown; ++i)
                REX::INFO("gpu pass: {:6.3f} ms {:5.1f}x  {}", all[i].second.ms / g_frames, all[i].second.marks / g_frames, all[i].first);
            g_acc.clear(); g_frames = 0; g_total = 0; g_dropped = 0; g_full = 0; g_leftOut = 0;
            return true;
        }
        // At the frame's start: the frame before ends here, and a new one opens.
        void FrameStart()
        {
            if (g_open) {
                auto& f = g_p[g_w];
                g_context->End(f.q[f.n]);
                if (static_cast<int>(f.labels.size()) <= f.n) f.labels.emplace_back("(end)");
                else f.labels[f.n] = "(end)";
                ++f.n;
                g_context->End(f.disjoint);
                f.inFlight = true;
                g_w = (g_w + 1) % kRing;
                g_open = false;
            }
            while (Collect()) {}
            auto& f = g_p[g_w];
            if (f.inFlight) { ++g_leftOut; return; }   // the ring is full: this frame left out
            g_context->Begin(f.disjoint);
            f.n = 0;
            g_open = true;
            g_section = "frame start";
            Mark("frame start (the scope, before the left eye)");
        }
        void Init(ID3D11Device* a_device)
        {
            for (auto& f : g_p) {
                D3D11_QUERY_DESC d{ D3D11_QUERY_TIMESTAMP_DISJOINT, 0 };
                if (FAILED(a_device->CreateQuery(&d, &f.disjoint))) { REX::ERROR("gpu passes: can't make a query"); return; }
                d.Query = D3D11_QUERY_TIMESTAMP;
                for (auto& q : f.q)
                    if (FAILED(a_device->CreateQuery(&d, &q))) { REX::ERROR("gpu passes: can't make a query"); return; }
                f.labels.reserve(kMax);
            }
            g_on = true;
            REX::INFO("gpu passes: timer on, {} marks a frame at most ([Debug] bTraceGpuPasses)", kMax);
        }
    }
    bool PassTracing() { return passes::g_on; }
    void PassMark(std::string_view a_label) { if (passes::g_on) passes::Mark(std::format("{} | {}", passes::g_section, a_label)); }

    int Windows() { return g_windows; }

    float TakeSpanMs() { return std::exchange(g_span, -1.0f); }
    float LastSpanMs() { return g_lastSpan; }

    void Init(ID3D11Device* a_device, ID3D11DeviceContext* a_context)
    {
        for (auto& f : g_ring) {
            D3D11_QUERY_DESC d{ D3D11_QUERY_TIMESTAMP_DISJOINT, 0 };
            if (FAILED(a_device->CreateQuery(&d, &f.disjoint))) { REX::ERROR("gpu: can't make a query"); return; }
            d.Query = D3D11_QUERY_TIMESTAMP;
            for (auto& s : f.stamps)
                if (FAILED(a_device->CreateQuery(&d, &s))) { REX::ERROR("gpu: can't make a query"); return; }
            for (auto& eye : f.stageStamps)
                for (auto& s : eye)
                    if (FAILED(a_device->CreateQuery(&d, &s))) { REX::ERROR("gpu: can't make a query"); return; }
        }
        g_context = a_context;
        REX::INFO("gpu: timer on");
        if (GetSettings().traceGpuPasses) passes::Init(a_device);
    }

    void Stamp(Mark a_mark)
    {
        if (!g_context) return;
        auto& f = g_ring[g_write];
        if (passes::g_on) {
            if (a_mark == kStart) passes::FrameStart();
            else { passes::g_section = std::string("after ") + kNames[a_mark]; passes::Mark(passes::g_section); }
        }
        if (a_mark == kStart) {
            if (f.inFlight) while (Collect()) {}   // the read-back after the right eye's copy never runs while frames are left out, so a full ring drains here
            g_open = !f.inFlight;   // the ring is full: leave this frame out rather than wait
            if (!g_open) return;
            g_context->Begin(f.disjoint);
            f.stageCount[0] = f.stageCount[1] = 0;
        }
        if (!g_open) return;
        g_context->End(f.stamps[a_mark]);
        if (GetSettings().traceGpuFlush) g_context->Flush();
        if (a_mark == kCopyR) {
            g_context->End(f.disjoint);
            f.inFlight = true;
            g_write = (g_write + 1) % kRing;
            g_open = false;
            Collect();
        }
    }

    void StageStamp(int a_eye, const char* a_name)
    {
        if (passes::g_on && a_eye >= 0 && a_eye <= 1) passes::Mark(std::format("{} after stage {}", a_eye == 0 ? "L" : "R", a_name));
        if (!g_context || !g_open || a_eye < 0 || a_eye > 1) return;
        auto& f = g_ring[g_write];
        auto& n = f.stageCount[a_eye];
        if (n >= kMaxStageMarks) return;
        f.stageNames[a_eye][n] = a_name;
        g_context->End(f.stageStamps[a_eye][n]);
        if (GetSettings().traceGpuFlush) g_context->Flush();
        ++n;
    }
}
