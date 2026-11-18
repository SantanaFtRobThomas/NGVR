// Forever.cpp - what Forever<T> made, destroyed at NGVR.dll's unload only with [Game] bFixQuitHang=0 (Forever.h).
#include "Forever.h"

#include <algorithm>
#include <array>
#include <atomic>

namespace ngvr::forever
{
    namespace
    {
        struct Made
        {
            void* what = nullptr;
            void (*destroy)(void*) = nullptr;
        };
        constinit std::array<Made, 512> g_made{};
        constinit std::atomic<int>      g_count{ 0 };
        constinit std::atomic<bool>     g_fix{ true };

        // It keeps nothing itself, so the order the DLL's statics are made in doesn't matter: the list above is constant-initialized,
        // and this only walks it at the unload.
        struct AtUnload
        {
            ~AtUnload()
            {
                if (g_fix.load()) return;
                for (int i = (std::min)(g_count.load(), static_cast<int>(g_made.size())) - 1; i >= 0; --i) {
                    if (g_made[i].destroy) g_made[i].destroy(g_made[i].what);
                }
            }
        } g_atUnload;
    }

    void Add(void* a_what, void (*a_destroy)(void*))
    {
        const int at = g_count.fetch_add(1);
        if (at < static_cast<int>(g_made.size())) g_made[at] = { a_what, a_destroy };
    }

    void AtLoad(bool a_fix) { g_fix.store(a_fix); }
}
