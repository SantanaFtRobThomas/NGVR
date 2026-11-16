// GpuTimer.cpp - see GpuTimer.h. Results come back a few frames late, so there's a ring of frames and a frame still in flight
// when its turn comes is simply skipped. A stretch's time is when the GPU reached one mark after the last, so it includes
// any time the GPU spent idle waiting for work: compare the total with the frame time to see which side is the limit.
#include "GpuTimer.h"
#include "Config.h"

#include <d3d11.h>
#undef ERROR
#include <string>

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

        void Collect()
        {
            auto& f = g_ring[g_read];
            if (!f.inFlight) return;
            D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dis{};
            if (g_context->GetData(f.disjoint, &dis, sizeof dis, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return;
            UINT64 t[kMarkCount]{};
            for (int i = 0; i < kMarkCount; ++i)
                if (g_context->GetData(f.stamps[i], &t[i], sizeof t[i], D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return;
            UINT64 stage[2][kMaxStageMarks]{};
            for (int e = 0; e < 2; ++e)
                for (int i = 0; i < f.stageCount[e]; ++i)
                    if (g_context->GetData(f.stageStamps[e][i], &stage[e][i], sizeof stage[e][i], D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return;
            f.inFlight = false;
            g_read = (g_read + 1) % kRing;
            if (dis.Disjoint || !dis.Frequency) { ++g_disjoint; return; }
            const double toMs = 1000.0 / static_cast<double>(dis.Frequency);
            for (int i = 1; i < kMarkCount; ++i) g_sum[i] += static_cast<double>(t[i] - t[i - 1]) * toMs;
            g_total += static_cast<double>(t[kMarkCount - 1] - t[0]) * toMs;
            for (int e = 0; e < 2; ++e) {
                g_stageMarks[e] = f.stageCount[e];
                for (int i = 1; i < f.stageCount[e]; ++i) {
                    g_stageSum[e][i] += static_cast<double>(stage[e][i] - stage[e][i - 1]) * toMs;
                    g_stageNames[e][i] = f.stageNames[e][i];
                }
            }
            if (++g_count < 600) return;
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
        }
    }

    int Windows() { return g_windows; }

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
    }

    void Stamp(Mark a_mark)
    {
        if (!g_context) return;
        auto& f = g_ring[g_write];
        if (a_mark == kStart) {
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
