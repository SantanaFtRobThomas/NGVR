#include "GameSpeed.h"
#include "Forever.h"
#include "CallSite.h"
#include "Config.h"
#include "GameSpeedLogic.h"
#include "MenuRef.h"

#include <atomic>

namespace ngvr
{
    namespace
    {
        float g_lastDays = -1;
        std::chrono::steady_clock::time_point g_lastReal{};
    }

    bool InstallGameSpeedPatches()
    {
        const auto& s = GetSettings();
        if (!s.untieSpeedFromFPS) { REX::INFO("gamespeed: [Game] bUntieSpeedFromFPS=0, the 8 ms minimum frame delta stays"); return false; }
        // The frame timer (CommonLibF4 has no name; Address Library 2267969, 0x14165ba10 in 1.11.240; High FPS Physics
        // Fix's AID::Untie) computes the frame's delta in ms and clamps it: `mov eax,0xa6` (166 ms max), then
        // `mov r10d,0x8` at +0x5F (8 ms min), `cmp rcx,r10; cmovb rax,r10`. The immediate's low byte is at +0x61.
        const auto site = REL::Relocation<std::uintptr_t>{ REL::ID{ 2267969 } }.address() + 0x5F;
        const std::uint8_t expected[]{ 0x41, 0xBA, 0x08, 0x00, 0x00, 0x00 };
        if (std::memcmp(reinterpret_cast<const void*>(site), expected, sizeof expected) != 0) {
            REX::WARN("gamespeed: the frame timer's minimum-delta instruction isn't where expected ({:#x}); not patched", site);
            return false;
        }
        std::uint32_t old = 0;
        if (!REX::W32::VirtualProtect(reinterpret_cast<void*>(site + 2), 1, 0x40 /*PAGE_EXECUTE_READWRITE*/, &old)) {
            REX::WARN("gamespeed: VirtualProtect failed at {:#x}", site + 2);
            return false;
        }
        *reinterpret_cast<std::uint8_t*>(site + 2) = 0;
        REX::W32::VirtualProtect(reinterpret_cast<void*>(site + 2), 1, old, &old);
        REX::INFO("gamespeed: frame delta minimum 8 ms -> 0 ms at {:#x}", site);
        return true;
    }

    namespace
    {
        // The three patches of InstallPhysicsStepPatches, kept with the game's own bytes so [Game] bPhysicsStepGameInVats can put the
        // game's back while VATS is up and NGVR's again after.
        struct StepPatch
        {
            std::uintptr_t at = 0;
            std::size_t    n = 0;
            std::uint8_t   game[8]{}, ngvr[8]{};
        };
        StepPatch g_stepPatch[3];
        bool      g_stepPatched = false;   // NGVR's bytes are in; the main thread only after the install

        bool WriteCode(std::uintptr_t a_at, const std::uint8_t* a_bytes, std::size_t a_n)
        {
            std::uint32_t old = 0;
            if (!REX::W32::VirtualProtect(reinterpret_cast<void*>(a_at), a_n, 0x40, &old)) return false;
            std::memcpy(reinterpret_cast<void*>(a_at), a_bytes, a_n);
            REX::W32::VirtualProtect(reinterpret_cast<void*>(a_at), a_n, old, &old);
            REX::W32::FlushInstructionCache(REX::W32::GetCurrentProcess(), reinterpret_cast<void*>(a_at), a_n);
            return true;
        }

        bool PatchBytes(std::uintptr_t a_at, const std::uint8_t* a_expect, const std::uint8_t* a_new, std::size_t a_n, const char* a_what)
        {
            if (std::memcmp(reinterpret_cast<const void*>(a_at), a_expect, a_n) != 0) {
                REX::WARN("gamespeed: {} at {:#x}: bytes not as expected; not patched", a_what, a_at);
                return false;
            }
            std::uint32_t old = 0;
            if (!REX::W32::VirtualProtect(reinterpret_cast<void*>(a_at), a_n, 0x40, &old)) return false;
            std::memcpy(reinterpret_cast<void*>(a_at), a_new, a_n);
            REX::W32::VirtualProtect(reinterpret_cast<void*>(a_at), a_n, old, &old);
            REX::INFO("gamespeed: {} patched at {:#x}", a_what, a_at);
            return true;
        }
    }

    // Havok's step: the engine keeps an adaptive fixed step (0x143d87e90, between 1/60 and 1/30 s), takes
    // floor(frame delta / step) substeps (at most 6) and carries the remainder (0x143d87e94). At 72 Hz that is 0 or 1
    // substeps on alternating frames: physics judder. High FPS Physics Fix (MIT, "FixStuttering") makes it one
    // substep of the frame's own length; these are its three patches, at the same offsets in 1.11.240 (re/text.asm):
    //   2277709+0x122  minss xmm4,[1/30]      ->  movss xmm4,xmm6 (the frame time), nop
    //   2277709+0x169  cvttss2si rcx,xmm5     ->  mov ecx,1 (one substep)
    //   2277710+0x19B  movss [remainder],xmm1 ->  nop (no remainder carried)
    bool InstallPhysicsStepPatches()
    {
        if (!GetSettings().physicsStepPerFrame) { REX::INFO("gamespeed: [Game] bPhysicsStepPerFrame=0, Havok keeps its 60 Hz substeps"); return false; }
        const auto f1 = REL::Relocation<std::uintptr_t>{ REL::ID{ 2277709 } }.address();
        const auto f2 = REL::Relocation<std::uintptr_t>{ REL::ID{ 2277710 } }.address();
        const std::uint8_t minss[]{ 0xF3, 0x0F, 0x5D, 0x25 };          // minss xmm4, [rip+disp32]
        const std::uint8_t movssNop[]{ 0xF3, 0x0F, 0x10, 0xE6, 0x0F, 0x1F, 0x40, 0x00 };  // movss xmm4,xmm6; nop4
        const std::uint8_t cvt[]{ 0xF3, 0x48, 0x0F, 0x2C, 0xCD };      // cvttss2si rcx, xmm5
        const std::uint8_t one[]{ 0xB9, 0x01, 0x00, 0x00, 0x00 };      // mov ecx, 1
        const std::uint8_t store[]{ 0xF3, 0x0F, 0x11, 0x0D };          // movss [rip+disp32], xmm1
        const std::uint8_t nop8[]{ 0x0F, 0x1F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00 };
        bool ok = true;
        const auto keep = [](int a_i, std::uintptr_t a_at, const std::uint8_t* a_new, std::size_t a_n) {
            auto& k = g_stepPatch[a_i];
            k.at = a_at;
            k.n = a_n;
            std::memcpy(k.game, reinterpret_cast<const void*>(a_at), a_n);
            std::memcpy(k.ngvr, a_new, a_n);
        };
        if (std::memcmp(reinterpret_cast<const void*>(f1 + 0x122), minss, 4) == 0) keep(0, f1 + 0x122, movssNop, 8);
        keep(1, f1 + 0x169, one, 5);
        if (std::memcmp(reinterpret_cast<const void*>(f2 + 0x19B), store, 4) == 0) keep(2, f2 + 0x19B, nop8, 8);
        // the first four bytes identify the instruction; the whole 8 are replaced
        if (std::memcmp(reinterpret_cast<const void*>(f1 + 0x122), minss, 4) == 0) {
            std::uint8_t cur[8]; std::memcpy(cur, reinterpret_cast<const void*>(f1 + 0x122), 8);
            ok &= PatchBytes(f1 + 0x122, cur, movssNop, 8, "Havok step = frame time");
        } else { REX::WARN("gamespeed: Havok step clamp not found at {:#x}", f1 + 0x122); ok = false; }
        ok &= PatchBytes(f1 + 0x169, cvt, one, 5, "Havok one substep");
        if (std::memcmp(reinterpret_cast<const void*>(f2 + 0x19B), store, 4) == 0) {
            std::uint8_t cur[8]; std::memcpy(cur, reinterpret_cast<const void*>(f2 + 0x19B), 8);
            ok &= PatchBytes(f2 + 0x19B, cur, nop8, 8, "Havok no remainder");
        } else { REX::WARN("gamespeed: Havok remainder store not found at {:#x}", f2 + 0x19B); ok = false; }
        g_stepPatched = ok;
        if (!ok) for (auto& k : g_stepPatch) k = {};
        return ok;
    }

    // [Game] bPhysicsStepFractional: Havok's step from the frame's real length, not the game's whole milliseconds. The step function
    // (2277709, 0x141874260, the one bPhysicsStepPerFrame patches) takes the frame's time as its one float, then two bools. Main::OnIdle
    // (2228917, CommonLibF4's name) calls it at +0xEB, and 2228926 at +0x92, each with BSTimer's delta (2703181, CommonLibF4's
    // QGameDeltaTime): the timer's +0x10, its whole-ms delta times the time multiplier, beside +0x14, the delta before it (CommonLibF4's
    // realTimeDelta; BSTimer's update, 2267969, writes both). The hook times the calls itself and hands on that, times the same multiplier
    // (gamespeed::FractionalStep, tested). The other three calls, on loads, keep the game's.
    namespace
    {
        using HavokStep_t = void(float, bool, bool);
        REL::THook<HavokStep_t>* g_stepHooks[2]{};
        std::atomic<int> g_fracUsed{ 0 }, g_fracFell{ 0 };

        // [Game] bPhysicsStepGameInVats. With NGVR's one step a frame, VATS's slowed world (x0.04) gave Havok a step of a fraction of a
        // millisecond every frame, and the NPCs' hair cloth (Hair_Cloth_Root, Ponytail_C_Cloth) drifted further from their heads each
        // second VATS was up: 778 to 2680 units in batch-506's three runs with the patch, 11 throughout its three without (the user's
        // play test, 2026-11-16, F10 2332 to 2336: hair stretched into the sky). While VATS is up the game's bytes go back, its 60 Hz
        // substeps with the remainder carried; as it goes NGVR's come back, the remainder (ID 2704760) cleared, as it never carries one.
        void StepGameWhileVats()
        {
            if (!GetSettings().physicsStepGameInVats || !GetSettings().physicsStepPerFrame || !g_stepPatch[0].at) return;
            static const RE::BSFixedString& kVats = Forever<RE::BSFixedString>("VATSMenu");
            auto* const ui = RE::UI::GetSingleton();
            const bool vats = ui && menus::IsOpen(ui, kVats);
            if (vats == !g_stepPatched) return;
            bool ok = true;
            for (const auto& k : g_stepPatch) ok &= WriteCode(k.at, vats ? k.game : k.ngvr, k.n);
            if (!vats) {
                static REL::Relocation<float*> s_rem{ REL::ID{ 2704760 } };
                *s_rem = 0.0f;
            }
            g_stepPatched = !vats;
            REX::INFO("gamespeed: VATS {}: Havok {} ([Game] bPhysicsStepGameInVats){}", vats ? "up" : "gone", vats ? "takes the game's 60 Hz substeps" : "steps once a frame again",
                ok ? "" : "; a write FAILED");
        }

        void Step(int a_which, float a_seconds, bool a_b, bool a_c)
        {
            StepGameWhileVats();
            static std::chrono::steady_clock::time_point s_last{};
            const auto now = std::chrono::steady_clock::now();
            const float measured = s_last.time_since_epoch().count() ? std::chrono::duration<float>(now - s_last).count() : -1.0f;
            s_last = now;
            float seconds = a_seconds;
            if (GetSettings().physicsStepFractional && g_stepPatched) {
                const auto* const timer = reinterpret_cast<const std::byte*>(RE::BSTimer::GetSingleton());
                const float real = timer ? *reinterpret_cast<const float*>(timer + 0x14) : 0.0f;
                const float within = GetSettings().physicsStepFractionalWithin;
                seconds = gamespeed::FractionalStep(measured, a_seconds, real, within);
                ++(gamespeed::ClocksAgree(measured, real, within) ? g_fracUsed : g_fracFell);
            }
            (*g_stepHooks[a_which])(seconds, a_b, a_c);
        }
        void StepA(float a_seconds, bool a_b, bool a_c) { Step(0, a_seconds, a_b, a_c); }
        void StepB(float a_seconds, bool a_b, bool a_c) { Step(1, a_seconds, a_b, a_c); }
    }

    bool InstallFractionalStep()
    {
        const auto& s = GetSettings();
        const bool vats = s.physicsStepPerFrame && s.physicsStepGameInVats && g_stepPatched;
        if (!s.physicsStepFractional && !vats) return false;
        const auto calls = [](std::uint64_t a_id, std::ptrdiff_t a_at, std::uint64_t a_to) { return callsite::CallsTo(a_id, a_at, a_to); };
        if (!calls(2228917, 0xEB, 2277709) || !calls(2228926, 0x92, 2277709)) {
            REX::WARN("gamespeed: the calls to Havok's step aren't as expected; bPhysicsStepFractional is off");
            return false;
        }
        static REL::THook<HavokStep_t> a{ "Havok's step from Main::OnIdle", REL::ID{ 2228917 }, 0xEB, &StepA };
        static REL::THook<HavokStep_t> b{ "Havok's step from 2228926", REL::ID{ 2228926 }, 0x92, &StepB };
        g_stepHooks[0] = &a;
        g_stepHooks[1] = &b;
        a.Init(); a.Enable();
        b.Init(); b.Enable();
        if (s.physicsStepFractional) REX::INFO("gamespeed: Havok's step from the frame's real length, within {:.1f} ms of the game's", s.physicsStepFractionalWithin * 1000.0f);
        if (vats) REX::INFO("gamespeed: Havok's steps hooked to take the game's 60 Hz substeps while VATS is up ([Game] bPhysicsStepGameInVats)");
        return true;
    }

    // What Havok did: substeps and the step length, from the engine's globals (Address Library 2704764, 2704758 and
    // 2704760: 0x143d87ea4, 0x143d87e8c, 0x143d87e94 in 1.11.240, written by the step code above). HIGGS's row 14
    // (docs/HIGGS.md) asks how long a step is at the headset's rate, and how many a frame: so every frame is counted.
    namespace
    {
        REL::Relocation<const std::int32_t*>& CountPtr() { static REL::Relocation<const std::int32_t*> p{ REL::ID{ 2704764 } }; return p; }
        REL::Relocation<const float*>& StepPtr() { static REL::Relocation<const float*> p{ REL::ID{ 2704758 } }; return p; }
        REL::Relocation<const float*>& RemPtr() { static REL::Relocation<const float*> p{ REL::ID{ 2704760 } }; return p; }

        struct StepWindow
        {
            int   frames = 0;
            int   counts[4]{};   // frames with 0, 1, 2, and 3 or more substeps
            int   stepped = 0;   // frames with any
            float least = 1e9f, most = 0, sum = 0;   // the step's length on those, s
        };
        StepWindow g_steps;   // the present hook's thread only
    }

    void SampleHavokStep()
    {
        const auto count = *CountPtr();
        const auto step = *StepPtr();
        auto& w = g_steps;
        ++w.frames;
        ++w.counts[std::clamp(count, 0, 3)];
        if (count > 0) {
            if (const float limit = GetSettings().logSlowWorkMs; limit > 0 && step * 1000.0f > limit * 3)
                REX::INFO("slow work: the game's step {:.1f} ms ([Debug] fLogSlowWorkMs)", step * 1000.0f);
            ++w.stepped;
            w.least = std::min(w.least, step);
            w.most = std::max(w.most, step);
            w.sum += step;
        }
    }

    std::string HavokStepInfo()
    {
        const auto count = *CountPtr();
        const auto step = *StepPtr();
        const auto rem = *RemPtr();
        std::string out = std::format("{} x {:.2f} ms (+{:.2f})", count, step * 1000.0f, rem * 1000.0f);
        auto& w = g_steps;
        if (w.frames > 0) {
            out += std::format("; over {} frames, substeps 0/1/2/3+: {}/{}/{}/{}", w.frames, w.counts[0], w.counts[1], w.counts[2], w.counts[3]);
            if (w.stepped > 0) out += std::format(", step {:.2f} to {:.2f} ms, mean {:.2f}", w.least * 1000.0f, w.most * 1000.0f, w.sum / w.stepped * 1000.0f);
        }
        if (GetSettings().physicsStepFractional) out += std::format("; real-length steps {}, the game's {}", g_fracUsed.exchange(0), g_fracFell.exchange(0));
        w = {};
        return out;
    }

    float GameClockRate()
    {
        auto* cal = RE::Calendar::GetSingleton();
        if (!cal) return -1;
        const float days = cal->gameDaysPassed ? cal->gameDaysPassed->value : cal->rawDaysPassed;
        const auto now = std::chrono::steady_clock::now();
        float rate = -1;
        if (g_lastDays >= 0) {
            const float real = std::chrono::duration<float>(now - g_lastReal).count();
            if (real > 1.0f) rate = (days - g_lastDays) * 86400.0f / real;
        }
        g_lastDays = days; g_lastReal = now;
        return rate;
    }
}
