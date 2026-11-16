#pragma once
// TreeGuard.h - [Camera] bTreeEditsBetweenRenders. Throw and Reload attach, detach and cull parts of the first-person tree from the
// camera's update, on a game job thread, and that update sometimes runs while the render thread draws the world (Stereo's "placed the
// camera during N of the last 600 world renders"; mrg6 23 of 7800). With the key on, the camera's update skips those modules for a
// frame while a world render is under way, and a world render waits for one already editing to finish, so the two never overlap.
// A Dekker pair on sequentially consistent atomics: each side writes its own flag, then reads the other's.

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

    // The camera's update, before the modules that edit the tree: true if they may run this frame. EndEdit after them, either way.
    inline bool BeginEdit(bool a_on)
    {
        if (!a_on) return true;
        g_editing.store(true);
        const auto since = g_renderSince.load();
        // A render that started over 50 ms ago and never said it ended doesn't hold edits off, and none is held off more than three
        // frames in a row, whatever the render does: a wait, never a stop.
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

    // The render thread, at the world render's start and end.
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
