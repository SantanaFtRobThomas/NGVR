#include "BenchExit.h"
#include "Config.h"

#include <atomic>
#include <cstring>

namespace ngvr::benchexit
{
    namespace
    {
        // in ExamineMenu's AdvanceMovie at 0x140a5e1c0: mov rcx,[player]; add rcx,0x128; mov rax,[rcx]; call [rax+0x120]
        constexpr std::uintptr_t kSitCall = 0xa5e31b;
        // in the teardown at 0x140b276e0; state 3 runs furniture Activate (0x14044ca40), else an early exit leaves the player seated
        constexpr std::uintptr_t kStandCall = 0xb27774;
        constexpr std::uint8_t   kSitCallBytes[]{ 0xFF, 0x90, 0x20, 0x01, 0x00, 0x00 };   // call qword ptr [rax+0x120]
        constexpr std::uint8_t   kAround[]{ 0x48, 0x81, 0xC1, 0x28, 0x01, 0x00, 0x00, 0x48, 0x8B, 0x01 };   // add rcx,0x128; mov rax,[rcx]

        std::atomic<int>  g_said{ 0 };
        std::atomic<bool> g_early{ false };   // the exit just asked early: the teardown that follows stands the player up too

        // rcx is the player's ActorState; a sit under way reads as sitting
        std::uint32_t HookedSitState(void* a_state)
        {
            using Fn = std::uint32_t (*)(void*);
            const auto fn = reinterpret_cast<Fn>((*static_cast<void***>(a_state))[0x120 / 8]);
            const std::uint32_t state = fn(a_state);
            if (state != 1 && state != 2) return state;
            if (g_said.fetch_add(1) < 8) REX::INFO("bench exit: an exit asked at sit state {}: the bench closes now ([UI] bBenchQuickExit)", state);
            g_early = true;
            return 3;
        }

        // reads as sitting only right after an early exit, so the game stands the player up there and then
        std::uint32_t HookedStandState(void* a_state)
        {
            using Fn = std::uint32_t (*)(void*);
            const auto fn = reinterpret_cast<Fn>((*static_cast<void***>(a_state))[0x120 / 8]);
            const std::uint32_t state = fn(a_state);
            if (!g_early.exchange(false) || (state != 1 && state != 2)) return state;
            if (g_said.load() <= 8) REX::INFO("bench exit: the player stood up from sit state {} ([UI] bBenchQuickExit)", state);
            return 3;
        }

        bool Patch(std::uintptr_t a_offset, std::uintptr_t a_fn)
        {
            const auto at = REL::Offset{ a_offset }.address();
            if (std::memcmp(reinterpret_cast<const void*>(at), kSitCallBytes, sizeof kSitCallBytes) != 0 ||
                std::memcmp(reinterpret_cast<const void*>(at - sizeof kAround), kAround, sizeof kAround) != 0)
                return false;
            // ff 90 disp32 is as long as ff 15 through a trampoline slot, so it goes in place; rcx unchanged
            const REL::ASM::CALL6 call(at, REL::GetTrampoline().allocate_branch6(a_fn));
            return REL::WriteSafe(at, &call, sizeof(call));
        }
    }

    void Install()
    {
        if (!GetSettings().benchQuickExit) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
            REX::WARN("bench exit: ExamineMenu's exit is only known for 1.11.240: [UI] bBenchQuickExit does nothing");
            return;
        }
        const auto known = [](std::uintptr_t a_offset) {
            const auto at = REL::Offset{ a_offset }.address();
            return std::memcmp(reinterpret_cast<const void*>(at), kSitCallBytes, sizeof kSitCallBytes) == 0 &&
                   std::memcmp(reinterpret_cast<const void*>(at - sizeof kAround), kAround, sizeof kAround) == 0;
        };
        if (!known(kSitCall) || !known(kStandCall)) {
            REX::WARN("bench exit: ExamineMenu's sit-state calls aren't as known: [UI] bBenchQuickExit does nothing");
            return;
        }
        const bool ok = Patch(kStandCall, reinterpret_cast<std::uintptr_t>(&HookedStandState)) && Patch(kSitCall, reinterpret_cast<std::uintptr_t>(&HookedSitState));
        REX::INFO("bench exit: ExamineMenu's exit no longer waits for the sit to end ([UI] bBenchQuickExit){}", ok ? "" : ": FAILED to write");
    }
}
