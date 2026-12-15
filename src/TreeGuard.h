#pragma once
// camera's job-thread tree edits can overlap the world render: a Dekker pair, so the atomics must stay sequentially consistent

#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>

namespace ngvr::treeguard
{
    inline std::atomic<bool>          g_editing{ false };
    inline std::atomic<std::int64_t>  g_renderSince{ 0 };   // steady clock ticks at the world render's start; 0 between renders
    inline std::atomic<std::uint32_t> g_skipped{ 0 }, g_waited{ 0 }, g_forced{ 0 };
    inline std::uint32_t              g_skipRun = 0;   // the camera's thread's own: frames skipped in a row

    inline std::int64_t Now() { return std::chrono::steady_clock::now().time_since_epoch().count(); }

    // before the tree-editing modules; call EndEdit after them either way
    inline bool BeginEdit(bool a_on)
    {
        if (!a_on) return true;
        g_editing.store(true);
        const auto since = g_renderSince.load();
        // a render 50 ms old holds nothing off, nor are edits held over three frames: a wait, never a stop
        const bool rendering = since != 0 && Now() - since < std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::milliseconds(50)).count();
        if (rendering && g_skipRun < 3) {
            g_editing.store(false);
            ++g_skipRun;
            ++g_skipped;
            return false;
        }
        if (rendering) ++g_forced;
        g_skipRun = 0;
        return true;
    }
    inline void EndEdit() { g_editing.store(false); }

    // render thread, at the world render's start
    inline void RenderStarts(bool a_on)
    {
        if (!a_on) { g_renderSince.store(0); return; }
        g_renderSince.store(Now());
        if (!g_editing.load()) return;
        ++g_waited;
        const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(5);   // an edit is microseconds; never stall a frame on one
        while (g_editing.load() && std::chrono::steady_clock::now() < until) std::this_thread::yield();
    }
    inline void RenderEnds() { g_renderSince.store(0); }
}
