#include "GameSpeed.h"
#include "Config.h"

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
