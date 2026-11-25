// FirstPersonCull.cpp - the first person's root (the hands and the held gun) kept culled or shown as the game last set it, and who
// hides it and shows it again, logged.
//
// [Game] bGuardFirstPersonCull. Each frame, on the render's thread, the game decides whether the first person is drawn (0x140c38e30,
// ID 2228974, called from Main's draw at 0x140c3342a): only while the root isn't culled (0x140c38eaa), MainMenu isn't open and the
// camera isn't the free one (state 3), into the switch at 0x142f97b40. Each world render starts by showing the root, bringing it up
// to date and culling it again if that switch is off (0x1421f0e90, its last SetAppCulled a tail call), hides it for the world's
// passes (0x1421f2397), shows it for the first person's own (0x1421f2b3e) and at the end (0x1421f823e) only while the switch is on.
// So a root culled as a frame starts stays culled: the decision turns the switch off, and then each render culls it again. NGVR's
// scope render turns the switch off for itself and always puts it back. The root's flags word is written by three threads at once,
// each a read, a change and a write with no lock (batch-1264, a hardware write watch over 3 s with a scoped rifle drawn): the
// render's SetAppCulled on the render thread, the game's update on its own (0x14217e063, 0x14217ed3e, 0x14217ed9b), and a job on the
// job threads (0x140c5652d). One that read the word while a render had the root hidden and wrote it back after the render showed it
// again would leave the root culled, and the game keep it so (inferred: under a dozen instructions from read to write, so only a
// thread switch between them; the end state reproduced by ngvr.cullfpraw, such a write never caught). That may be item 82: the hands
// and gun went for a second, 0.28 s after a magazine was seated in a scoped rifle (2026-11-24 18:58:42), until [Scope]
// fUnstickFirstPersonSeconds showed them again; and 2026-11-22 23:08:39 and 23:47:20, scoped too. The game hides and shows the root
// through SetAppCulled (0x1416c86c0, one body, its one direct caller 0x1417c5c75, the rest through the table), so the value it last
// gave is the one the game meant. Bit 0 is written outside it too: NiAVObject's constructor (0x1416c91f0) clears it, and hundreds of
// whole-word writes from registers can't be told apart in the code. So the guard only shows: as each frame starts, before the
// decision, in first person, a root culled though the game's last SetAppCulled showed it has bit 0 cleared, with SetAppCulled's own
// mark of a change (bit 29, on it and up its parents), by interlocked writes, so no other bit another thread is writing is lost. A
// root shown though the game last culled it is only a WARN. The next time the hands go, the log says which way: a put-back WARN
// (another thread's write), a line naming the SetAppCulled that culled it, or a WARN that the game chose not to draw a root that was
// shown.
//
// [Debug] bLogFirstPersonCull: each of the game's nine queued hides and shows of the player's roots (its task queue, 0x140c4af90:
// ScopeMenu's, VATSMenu's, the zoom to a scope's sights and the camera's) with its place and the gun, weapon and camera states; and
// each time the root is found culled or shown as a frame starts when it wasn't as the last one started, the SetAppCulled that last
// changed it, with the thread and the return addresses above it. The put-backs and the WARN are logged either way.
#include "FirstPersonCull.h"

#include "Config.h"

#include <windows.h>
#undef ERROR
#include <intrin.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <format>
#include <iterator>
#include <string>

namespace ngvr::fpcull
{
    namespace
    {
        constexpr int        kMostQueueLines = 100;   // [Debug] bLogFirstPersonCull's lines a session for the game's queued hides and shows
        constexpr int        kMostTurnLines = 200;    // and for the root's turns as frames start, apart, so neither starves the other
        std::atomic<int>     g_queueLines{ 0 };
        std::atomic<int>     g_turnLines{ 0 };
        bool                 g_versionKnown = false;

        bool MayLog(std::atomic<int>& a_lines, int a_most)
        {
            return GetSettings().logFirstPersonCull && a_lines.fetch_add(1, std::memory_order_relaxed) < a_most;
        }

        std::uintptr_t GameBase()
        {
            static const auto s_base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
            return s_base;
        }

        // An address as the game's own (as re/text.asm has it at the preferred base), or as a module's name and offset.
        std::string Where(std::uintptr_t a_address)
        {
            HMODULE module = nullptr;
            if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(a_address), &module) || !module)
                return std::format("{:#x}", a_address);
            const auto base = reinterpret_cast<std::uintptr_t>(module);
            if (base == GameBase()) return std::format("{:#x}", a_address - base + 0x140000000);
            wchar_t path[MAX_PATH]{};
            GetModuleFileNameW(module, path, MAX_PATH);
            std::wstring_view name{ path };
            if (const auto slash = name.find_last_of(L"\\/"); slash != std::wstring_view::npos) name.remove_prefix(slash + 1);
            std::string ascii;
            for (const wchar_t c : name) ascii += c < 128 ? static_cast<char>(c) : '?';
            return std::format("{}+{:#x}", ascii, a_address - base);
        }

        // The player's states, read as plain values: safe on any thread, unlike the menus (their lock may be the caller's).
        std::string States()
        {
            auto* const player = RE::PlayerCharacter::GetSingleton();
            auto* const cam = RE::PlayerCamera::GetSingleton();
            return std::format("gun state {}, weapon state {}, camera state {}", player ? static_cast<int>(player->gunState) : -1,
                player ? static_cast<int>(player->weaponState) : -1, cam && cam->currentState ? static_cast<int>(cam->currentState->id.get()) : -1);
        }

        // ---- The game's task queue for a root of the player's, hidden or shown (0x140c4af90) ----
        using QueueFn = void(void*, bool, bool);
        struct Site
        {
            std::uintptr_t call;   // the call's address in 1.11.240
            const char*    name;
        };
        constexpr Site kSites[] = {
            { 0x140afcd49, "ScopeMenu's view (0x140afcd00)" },
            { 0x140afd55e, "ScopeMenu's fade, step 2 (0x140afd370)" },
            { 0x140afd472, "ScopeMenu's fade, step 4 (0x140afd370)" },
            { 0x140afcec2, "ScopeMenu (0x140afce40)" },
            { 0x140b16c2a, "VATSMenu, step 2 (0x140b16a40)" },
            { 0x140b1985b, "VATSMenu (0x140b18cd0)" },
            { 0x140e648f5, "the zoom to a scope's sights, its overlay (0x140e642e0)" },
            { 0x140e64bd7, "the zoom to a scope's sights, the gun sighted (0x140e642e0)" },
            { 0x1410272ef, "the camera (0x141027250)" },
        };
        constexpr int kSiteCount = static_cast<int>(std::size(kSites));

        template <int N>
        REL::THook<QueueFn>* g_queue = nullptr;

        template <int N>
        void Queued(void* a_queue, bool a_firstPerson, bool a_hidden)
        {
            if (MayLog(g_queueLines, kMostQueueLines))
                REX::INFO("first person: the game asks for the {} person's root {}, from {} at {:#x}; {}", a_firstPerson ? "first" : "third",
                    a_hidden ? "hidden" : "shown", kSites[N].name, kSites[N].call, States());
            (*g_queue<N>)(a_queue, a_firstPerson, a_hidden);
        }

        template <int N>
        bool HookSite()
        {
            static REL::THook<QueueFn> s_hook{ kSites[N].name, REL::Offset{ kSites[N].call - 0x140000000 }, 0, &Queued<N> };
            g_queue<N> = &s_hook;
            s_hook.Init();
            return s_hook.Enable();
        }

        template <int... N>
        int HookSites(std::integer_sequence<int, N...>)
        {
            return (static_cast<int>(HookSite<N>()) + ...);
        }

        // ---- The root's class's SetAppCulled (NiAVObject's virtual 0x2D): what the game last meant for the root ----
        using SetCulledFn = void(RE::NiAVObject*, bool);
        REL::THookVFT<SetCulledFn>*  g_culled = nullptr;
        std::uintptr_t               g_hookedTable = 0;
        std::atomic<RE::NiAVObject*> g_root{ nullptr };   // the root whose meant value is kept
        std::atomic<int>             g_meant{ -1 };       // 1 culled, 0 shown, -1 not known yet

        // The render's own hides and shows of the root (return addresses in 1.11.240): no return addresses kept for them.
        constexpr std::uintptr_t kRenderSites[] = { 0x1421f0ea6, 0x1421f9f5e, 0x1421f23a9, 0x1421f2b69, 0x1421f2bb5, 0x1421f8259 };

        // The last SetAppCulled that changed the root, for the frame's start to name.
        struct Change
        {
            int            culled = -1;
            DWORD          thread = 0;
            std::uintptr_t from = 0;   // the return address
            void*          frames[12]{};
            USHORT         count = 0;  // return addresses above it, 0 for the render's own
        };
        SRWLOCK g_changeLock = SRWLOCK_INIT;
        Change  g_change;

        void HookedSetAppCulled(RE::NiAVObject* a_this, bool a_culled)
        {
            if (a_this && a_this == g_root.load(std::memory_order_relaxed)) {
                g_meant.store(a_culled ? 1 : 0, std::memory_order_relaxed);
                if (a_this->GetAppCulled() != a_culled && GetSettings().logFirstPersonCull) {
                    Change c;
                    c.culled = a_culled ? 1 : 0;
                    c.thread = GetCurrentThreadId();
                    c.from = reinterpret_cast<std::uintptr_t>(_ReturnAddress());
                    if (std::ranges::find(kRenderSites, c.from - GameBase() + 0x140000000) == std::end(kRenderSites))
                        c.count = RtlCaptureStackBackTrace(1, static_cast<DWORD>(std::size(c.frames)), c.frames, nullptr);
                    AcquireSRWLockExclusive(&g_changeLock);
                    g_change = c;
                    ReleaseSRWLockExclusive(&g_changeLock);
                }
            }
            (*g_culled)(a_this, a_culled);
        }

        // ---- The frame's start, on the render's thread, before the game decides whether the first person is drawn ----
        using FrameFn = void(void*, std::uint32_t);
        REL::THook<FrameFn>* g_frame = nullptr;
        int                  g_putBacks = 0;

        std::uint64_t volatile* FlagsOf(RE::NiAVObject* a_object)
        {
            return reinterpret_cast<std::uint64_t volatile*>(reinterpret_cast<std::uint8_t*>(a_object) + 0x108);
        }

        RE::NiAVObject* g_frameRoot = nullptr;
        int             g_frameCulled = -1;   // the root's bit as the last frame started, after any put-back
        int             g_switchWarns = 0;

        bool InFirstPerson()
        {
            auto* const cam = RE::PlayerCamera::GetSingleton();
            return cam && cam->currentState && cam->currentState->id.get() == RE::CameraStates::kFirstPerson;
        }

        // Returns the root's bit for the game's decision to read. Only a root culled though the game's last SetAppCulled showed it, in
        // first person, is shown again: bit 0 is also written outside SetAppCulled (the constructor 0x1416c91f0 clears it, and whole-word
        // writes from registers can't be told apart in the code), so the guard never culls. The other way is only a WARN.
        int PutBack(RE::NiAVObject* a_root)
        {
            auto* const word = FlagsOf(a_root);
            const int   meant = g_meant.load(std::memory_order_relaxed);
            const int   now = static_cast<int>(*word & 1);
            if (meant < 0 || now == meant || g_meant.load(std::memory_order_relaxed) != meant) return now;   // a SetAppCulled in between
            const bool guard = GetSettings().guardFirstPersonCull;
            const bool firstPerson = InFirstPerson();
            const bool show = guard && now == 1 && firstPerson;
            if (show) {
                _InterlockedAnd64(reinterpret_cast<__int64 volatile*>(word), ~static_cast<__int64>(1));
                // SetAppCulled's mark of a change, bit 29, on the root and up its parents until one has it.
                constexpr __int64 kChanged = static_cast<__int64>(1) << 29;
                for (RE::NiAVObject* n = a_root; n; n = n->parent) {
                    auto* const w = reinterpret_cast<__int64 volatile*>(FlagsOf(n));
                    if ((*w & kChanged) && n != a_root) break;
                    _InterlockedOr64(w, kChanged);
                }
            }
            ++g_putBacks;
            if (g_putBacks <= 20 || g_putBacks % 100 == 0)
                REX::WARN("first person: the root {} as the frame began, though the game last set it {}: another thread's write; {}, {} times now; {}",
                    now ? "culled" : "shown", meant ? "culled" : "shown",
                    show ? "shown again ([Game] bGuardFirstPersonCull)" : !guard ? "left ([Game] bGuardFirstPersonCull off)" : now ? "left (not in first person)" : "left (the guard only shows)",
                    g_putBacks, States());
            return show ? 0 : now;
        }

        // [Debug] bLogFirstPersonCull: the root culled or shown as this frame starts when it wasn't as the last one did.
        void LogTurn(int a_culled)
        {
            AcquireSRWLockShared(&g_changeLock);
            const Change c = g_change;
            ReleaseSRWLockShared(&g_changeLock);
            if (!MayLog(g_turnLines, kMostTurnLines)) return;
            std::string by;
            if (c.culled != a_culled) by = "not by a SetAppCulled";
            else {
                by = std::format("by SetAppCulled on thread {}, from {}", c.thread, Where(c.from));
                if (!c.count) by += " (the render's own)";
                for (USHORT i = 1; i < c.count; ++i) by += " < " + Where(reinterpret_cast<std::uintptr_t>(c.frames[i]));
            }
            REX::INFO("first person: the root {} as the frame began, {} as the last did: {}; {}", a_culled ? "culled" : "shown", a_culled ? "shown" : "culled", by, States());
        }

        void HookedFrameStart(void* a_main, std::uint32_t a_arg)
        {
            auto* const player = RE::PlayerCharacter::GetSingleton();
            auto* const root = player ? player->firstPerson3D.get() : nullptr;
            int culled = -1;
            if (root && root == g_root.load(std::memory_order_relaxed)) {
                culled = PutBack(root);
                if (root != g_frameRoot) g_frameCulled = -1;
                if (g_frameCulled >= 0 && culled != g_frameCulled && GetSettings().logFirstPersonCull) LogTurn(culled);
                g_frameRoot = root;
                g_frameCulled = culled;
            }
            (*g_frame)(a_main, a_arg);
            // The game's other two reasons not to draw the first person, MainMenu and the free camera, aren't play: a shown root left
            // undrawn in first person is a way the hands go that the guard doesn't cover.
            static auto* const s_switch = reinterpret_cast<const volatile std::uint8_t*>(REL::Offset{ 0x2f97b40 }.address());
            if (culled == 0 && !*s_switch) {
                if (InFirstPerson() && ++g_switchWarns <= 20)
                    REX::WARN("first person: the game chose not to draw the first person though its root was shown, {} times now; {}", g_switchWarns, States());
            }
        }
    }

    void Install()
    {
        const auto& s = GetSettings();
        if (!s.guardFirstPersonCull && !s.logFirstPersonCull) return;
        g_versionKnown = REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 };
        if (!g_versionKnown) {
            REX::WARN("first person: this version of the game isn't known: [Game] bGuardFirstPersonCull and [Debug] bLogFirstPersonCull do nothing");
            return;
        }
        static REL::THook<FrameFn> s_frame{ "the frame's start, before the first person's draw is decided", REL::Offset{ 0xc3342a }, 0, &HookedFrameStart };
        g_frame = &s_frame;
        s_frame.Init();
        const bool frame = s_frame.Enable();
        const int  hooked = s.logFirstPersonCull ? HookSites(std::make_integer_sequence<int, kSiteCount>{}) : 0;
        REX::INFO("first person: [Game] bGuardFirstPersonCull {} (the frame's start {}), [Debug] bLogFirstPersonCull {} ({} of the game's {} queued hides and shows "
                  "hooked); the root's own SetAppCulled once it's there", s.guardFirstPersonCull, frame ? "hooked" : "NOT hooked", s.logFirstPersonCull, hooked, kSiteCount);
    }

    void Update()
    {
        if (!g_versionKnown) return;
        auto* const player = RE::PlayerCharacter::GetSingleton();
        auto* const fp = player ? player->firstPerson3D.get() : nullptr;
        if (!fp) {   // gone: nothing kept for whatever is built at its address next
            if (g_root.load(std::memory_order_relaxed)) {
                g_root.store(nullptr, std::memory_order_relaxed);
                g_meant.store(-1, std::memory_order_relaxed);
                REX::INFO("first person: the root gone");
            }
            return;
        }
        const auto table = *reinterpret_cast<const std::uintptr_t*>(fp);
        if (!g_hookedTable) {
            // Hooked on the game's thread as the root first shows up, in its class's table: every object of that class goes through it.
            static REL::THookVFT<SetCulledFn> s_hook{ "the first person root's SetAppCulled", REL::Offset{ table - GameBase() }, 0x2D, &HookedSetAppCulled };
            g_culled = &s_hook;
            s_hook.Init();
            const bool ok = s_hook.Enable();
            g_hookedTable = ok ? table : 1;
            REX::INFO("first person: the root's class's table {} hooked for its SetAppCulled: {}", Where(table), ok ? "installed" : "FAILED");
        }
        if (table != g_hookedTable) {
            static bool s_said = false;
            if (!std::exchange(s_said, true)) REX::WARN("first person: the root's class isn't the one hooked ({}): what the game meant for it isn't known", Where(table));
            g_root.store(nullptr, std::memory_order_relaxed);
            g_meant.store(-1, std::memory_order_relaxed);
            return;
        }
        if (auto* const was = g_root.load(std::memory_order_relaxed); was != fp) {   // a new root (a load, a new skeleton): what it has now is what's meant
            g_meant.store(-1, std::memory_order_relaxed);
            g_root.store(fp, std::memory_order_relaxed);
            g_meant.store(fp->GetAppCulled() ? 1 : 0, std::memory_order_relaxed);
            REX::INFO("first person: the root now {} ({}), was {}", static_cast<void*>(fp), fp->GetAppCulled() ? "culled" : "shown", static_cast<void*>(was));
        }
    }
}
