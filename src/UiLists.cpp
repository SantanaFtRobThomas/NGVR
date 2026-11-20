#include "UiLists.h"
#include "Config.h"

#include <atomic>
#include <chrono>
#include <cstring>
#include <format>
#include <mutex>
#include <string>

namespace ngvr::uilists
{
    namespace
    {
        // The sites, each a call (or Disable's tail jump) whose target is checked before it's hooked.
        constexpr std::uintptr_t kWalkSite = 0xa3d054;      // in 0x140a3ce30: the walk of the renderer's attached root, its visitor adding glass shapes
        constexpr std::uintptr_t kWalkTarget = 0xa3f7d0;
        constexpr std::uintptr_t kRenderEmptySite = 0xa3d03a;   // in 0x140a3ce30: the render's own emptying, when the UI has no menus for it
        constexpr std::uintptr_t kDisableEmptySite = 0xa3a759;  // Renderer::Disable's tail jump to the emptying
        constexpr std::uintptr_t kEmptyTarget = 0xa3ec30;
        constexpr std::uintptr_t kCreateResetSite = 0xa3c1c0;   // Renderer::Create's reset (0x140a3c930: emptying, names, roots let go)
        constexpr std::uintptr_t kDestroyResetSite = 0xa3c722;  // the renderer's destructor's
        constexpr std::uintptr_t kResetTarget = 0xa3c930;

        std::recursive_timed_mutex g_lock;
        bool                       g_guard = false;
        bool                       g_trace = false;
        std::atomic<std::uint32_t> g_walkThread{ 0 };     // the thread inside a walk now, 0 for none
        std::atomic<std::uint32_t> g_emptyThread{ 0 };    // the thread inside an emptying now
        std::atomic<std::uint32_t> g_empties{ 0 }, g_walks{ 0 }, g_emptyDuringWalk{ 0 }, g_walkDuringEmpty{ 0 }, g_waitsGaveUp{ 0 };

        REL::THook<void(void*)>*                  g_renderEmpty = nullptr;
        REL::THook<void(void*)>*                  g_disableEmpty = nullptr;
        REL::THook<void(void*)>*                  g_createReset = nullptr;
        REL::THook<void(void*)>*                  g_destroyReset = nullptr;
        REL::THook<std::uint64_t(void*, void*)>*  g_walk = nullptr;

        std::string NameOf(const void* a_renderer)
        {
            const auto& name = *reinterpret_cast<const RE::BSFixedString*>(static_cast<const std::byte*>(a_renderer) + 0x208);
            return name.c_str() ? name.c_str() : "";
        }
        std::uint32_t CountOf(const void* a_renderer) { return *reinterpret_cast<const std::uint32_t*>(static_cast<const std::byte*>(a_renderer) + 0xa0); }

        // Held for the walk or an emptying when [Stereo] bGuardUiLists is on; a bounded wait, so neither side can hang the game.
        struct Guard
        {
            bool held = false;
            explicit Guard(int a_ms)
            {
                if (!g_guard) return;
                held = g_lock.try_lock_for(std::chrono::milliseconds(a_ms));
                if (!held) g_waitsGaveUp.fetch_add(1, std::memory_order_relaxed);
            }
            ~Guard() { if (held) g_lock.unlock(); }
        };

        void Emptying(void* a_renderer, const char* a_by, REL::THook<void(void*)>* a_hook)
        {
            const Guard guard(50);
            const auto me = REX::W32::GetCurrentThreadId();
            const std::uint32_t walker = g_walkThread.load(std::memory_order_acquire);
            const bool during = walker != 0 && walker != me;
            if (during) g_emptyDuringWalk.fetch_add(1, std::memory_order_relaxed);
            const std::uint32_t count = a_renderer ? CountOf(a_renderer) : 0;
            g_emptyThread.store(me, std::memory_order_release);
            (*a_hook)(a_renderer);
            g_emptyThread.store(0, std::memory_order_release);
            g_empties.fetch_add(1, std::memory_order_relaxed);
            if (g_trace && a_renderer && (count > 0 || during))
                REX::INFO("uilists: {}'s list of {} emptied by {} on thread {}{} (emptyings {}, during another thread's walk {}, walks during one {}, waits given up {}; "
                          "[Stereo] bGuardUiLists {})",
                    NameOf(a_renderer), count, a_by, me, during ? std::format(", while thread {} walked a list", walker) : std::string{}, g_empties.load(),
                    g_emptyDuringWalk.load(), g_walkDuringEmpty.load(), g_waitsGaveUp.load(), g_guard ? 1 : 0);
        }

        void RenderEmpty(void* a_r) { Emptying(a_r, "the render (no menus for it)", g_renderEmpty); }
        void DisableEmpty(void* a_r) { Emptying(a_r, "Disable", g_disableEmpty); }
        void CreateReset(void* a_r) { Emptying(a_r, "Create's reset", g_createReset); }
        void DestroyReset(void* a_r) { Emptying(a_r, "the destructor's reset", g_destroyReset); }

        std::uint64_t Walk(void* a_root, void* a_visitor)
        {
            const Guard guard(20);
            const auto me = REX::W32::GetCurrentThreadId();
            g_walkThread.store(me, std::memory_order_release);
            const auto before = g_empties.load(std::memory_order_acquire);
            const std::uint32_t emptier = g_emptyThread.load(std::memory_order_acquire);
            const auto result = (*g_walk)(a_root, a_visitor);
            g_walkThread.store(0, std::memory_order_release);
            g_walks.fetch_add(1, std::memory_order_relaxed);
            if ((emptier != 0 && emptier != me) || g_empties.load(std::memory_order_acquire) != before) {
                const auto n = g_walkDuringEmpty.fetch_add(1, std::memory_order_relaxed) + 1;
                if (g_trace) {
                    auto* const renderer = a_visitor ? *static_cast<void**>(a_visitor) : nullptr;
                    REX::INFO("uilists: {}'s walk on thread {} overlapped an emptying (thread {}); {} such walks in {}", renderer ? NameOf(renderer) : "?", me, emptier, n, g_walks.load());
                }
            }
            return result;
        }

        bool Calls(std::uintptr_t a_site, std::uint8_t a_op, std::uintptr_t a_target)
        {
            const auto at = REL::Offset{ a_site }.address();
            const auto* p = reinterpret_cast<const std::uint8_t*>(at);
            if (p[0] != a_op) return false;
            std::int32_t rel;
            std::memcpy(&rel, p + 1, 4);
            return at + 5 + rel == REL::Offset{ a_target }.address();
        }
    }

    void Install()
    {
        const auto& s = GetSettings();
        g_trace = s.traceUiLists;
        g_guard = s.guardUiLists;
        if (!g_trace && !g_guard) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
            REX::WARN("uilists: the renderers' lists are only known for 1.11.240: [Stereo] bGuardUiLists and [Debug] bTraceUiLists do nothing");
            return;
        }
        if (!Calls(kWalkSite, 0xE8, kWalkTarget) || !Calls(kRenderEmptySite, 0xE8, kEmptyTarget) || !Calls(kDisableEmptySite, 0xE9, kEmptyTarget) ||
            !Calls(kCreateResetSite, 0xE8, kResetTarget) || !Calls(kDestroyResetSite, 0xE8, kResetTarget)) {
            REX::WARN("uilists: a call site isn't as known: not hooked ([Stereo] bGuardUiLists, [Debug] bTraceUiLists)");
            return;
        }
        static REL::THook<std::uint64_t(void*, void*)> walk{ "Interface3D render: the glass shapes' walk", REL::Offset{ kWalkSite }, 0, &Walk };
        static REL::THook<void(void*)> renderEmpty{ "Interface3D render: its own emptying", REL::Offset{ kRenderEmptySite }, 0, &RenderEmpty };
        static REL::THook<void(void*)> disableEmpty{ "Interface3D Disable: the emptying", REL::Offset{ kDisableEmptySite }, 0, &DisableEmpty };
        static REL::THook<void(void*)> createReset{ "Interface3D Create: the reset", REL::Offset{ kCreateResetSite }, 0, &CreateReset };
        static REL::THook<void(void*)> destroyReset{ "Interface3D destructor: the reset", REL::Offset{ kDestroyResetSite }, 0, &DestroyReset };
        g_walk = &walk;
        g_renderEmpty = &renderEmpty;
        g_disableEmpty = &disableEmpty;
        g_createReset = &createReset;
        g_destroyReset = &destroyReset;
        const bool ok = walk.Init() && renderEmpty.Init() && disableEmpty.Init() && createReset.Init() && destroyReset.Init() &&
                        walk.Enable() && renderEmpty.Enable() && disableEmpty.Enable() && createReset.Enable() && destroyReset.Enable();
        REX::INFO("uilists: the renderers' list walk and emptyings {} ([Stereo] bGuardUiLists {}, [Debug] bTraceUiLists {})", ok ? "hooked" : "FAILED", g_guard ? 1 : 0, g_trace ? 1 : 0);
    }
}
