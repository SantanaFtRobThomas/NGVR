// TargetLock.cpp - [Scope] bTargetingLock. The game locks a targeting computer on only while the player's gun state is kSighted or
// kFireSighted (flat 0x140da2b80, ID 2233941; the weapon's own flag at its form +0xC0 bit 13 too). It stores the target's handle at
// player +0xC68 and plays UIVATSTargetLock. NGVR keeps the game's aim from it ([Input] bBlockAim), so the state never comes and it never
// locked (the user's weapon test of 27 November). Fallout 4 VR enters the state as the headset looks down the gun: its update
// (0x140ef7fbf on, 1.2.72) takes the angle from the view's middle to the weapon and from the weapon's line back to the eye, against
// fHmdToWeaponAngleEnterIronSightsConeDegrees 30 (35 to leave) and fWeaponAngleEnterIronSightsConeDegrees 80 (85), and sets iron
// sights through the actor state. Flat, setting iron sights would also turn the camera and the animations to the sights, so here the
// state is shown to the lock-on alone: for its call only, the player's gun state reads as sighted while the eye is down the gun.
// The user's answer, 27c question 7: "Whilst looking down the launcher". Fallout 4 VR's idea and its numbers, none of its code.

#include "TargetLock.h"
#include "CallSite.h"
#include "Config.h"
#include "Hands.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

namespace ngvr::targetlock
{
    namespace
    {
        namespace m = math;
        using Update_t = void(RE::PlayerCharacter*);
        REL::THook<Update_t>* g_hook = nullptr;
        bool g_looking = false;   // main thread: the eye down the gun, by the leaving cone once in

        float Degrees(const m::Vec3& a_a, const m::Vec3& a_b) { return std::acos(std::clamp(m::Dot(a_a, a_b), -1.0f, 1.0f)) * 57.29578f; }

        // Whether the eye looks down the drawn gun now: the muzzle within the view's cone, and the barrel pointing away from the eye.
        bool Looking()
        {
            const auto& s = GetSettings();
            m::Vec3 muzzle, along;
            hands::Xform head;
            if (!hands::WorldMuzzle(muzzle, along) || !hands::WorldHead(head)) return false;
            const m::Vec3 toGun = m::Sub(muzzle, head.t);
            const float distance = m::Length(toGun);
            if (distance < 1.0f) return false;
            const m::Vec3 way = m::Scale(toGun, 1.0f / distance);
            const m::Vec3 forward = m::Scale(m::Normalized(m::Column(head.r, 2)), -1.0f);   // the head's axes are x right, y up, z back
            const float view = Degrees(forward, way), away = Degrees(along, way);
            const bool in = view < (g_looking ? s.targetingLeaveDegrees : s.targetingEnterDegrees) &&
                            away < (g_looking ? s.targetingAwayLeaveDegrees : s.targetingAwayDegrees);
            if (in != g_looking && s.targetingLog)
                REX::INFO("target lock: the eye {} the gun: the muzzle {:.1f} degrees from the view's middle, the barrel {:.1f} from the eye's line",
                    in ? "down" : "off", view, away);
            return in;
        }

        void Hooked(RE::PlayerCharacter* a_player)
        {
            const auto& s = GetSettings();
            if (!a_player) {
                (*g_hook)(a_player);
                return;
            }
            // The lock's handle (+0xC68, homingTarget), logged as it changes with bTargetingLog whether bTargetingLock is on or not.
            const auto lockOf = [a_player] { return *reinterpret_cast<const std::uint32_t*>(reinterpret_cast<std::uintptr_t>(a_player) + 0xC68); };
            const auto lockWas = lockOf();
            g_looking = s.targetingLock && Looking();
            // [Scope] fTargetingSwitchSeconds: the lock-on takes the player's auto-aim actor (the handle at +0xC58, autoAimActor's value)
            // whenever it differs from the lock, and plays UIVATSTargetLock each time (decompiled). With two raiders ahead the auto-aim
            // actor changed every frame, and so did the lock (tlq1: 4,795 changes in 21 s). So while the lock's actor is still about, a new
            // auto-aim actor is shown to the lock-on as the lock's own until it has been the auto-aim's for this long.
            auto& autoAim = *reinterpret_cast<std::uint32_t*>(reinterpret_cast<std::uintptr_t>(a_player) + 0xC58);
            const std::uint32_t aimed = autoAim;
            static std::uint32_t s_aimedWas = 0;
            static std::chrono::steady_clock::time_point s_aimedSince{};
            const auto now = std::chrono::steady_clock::now();
            if (aimed != s_aimedWas) {
                if (s.targetingLog) {
                    static int s_said = 0;
                    if (s_said < 40) { ++s_said; REX::INFO("target lock: the auto-aim actor {:#x} -> {:#x}{}", s_aimedWas, aimed, s_said == 40 ? " (said 40 times, no more)" : ""); }
                }
                s_aimedWas = aimed;
                s_aimedSince = now;
            }
            bool shownLock = false;
            if (g_looking && s.targetingSwitchSeconds > 0 && lockWas != 0 && aimed != lockWas && std::chrono::duration<float>(now - s_aimedSince).count() < s.targetingSwitchSeconds) {
                RE::ObjectRefHandle handle;
                std::memcpy(&handle, &lockWas, sizeof lockWas);
                const auto locked = handle.get();
                if (locked && !locked->IsDead(true)) {
                    autoAim = lockWas;
                    shownLock = true;
                }
            }
            const auto was = static_cast<RE::GUN_STATE>(static_cast<std::uint32_t>(a_player->gunState));
            RE::GUN_STATE shown = was;
            if (g_looking) {
                if (was == RE::GUN_STATE::kDrawn || was == RE::GUN_STATE::kRelaxed || was == RE::GUN_STATE::kAlert) shown = RE::GUN_STATE::kSighted;
                else if (was == RE::GUN_STATE::kFire) shown = RE::GUN_STATE::kFireSighted;
            }
            if (shown != was) a_player->gunState = shown;
            (*g_hook)(a_player);
            if (shown != was && static_cast<RE::GUN_STATE>(static_cast<std::uint32_t>(a_player->gunState)) == shown) a_player->gunState = was;
            if (shownLock && autoAim == lockWas) autoAim = aimed;
            const auto lockNow = lockOf();
            if (lockNow != lockWas && s.targetingLog)
                REX::INFO("target lock: the lock's handle {:#x} -> {:#x} (gun state {} shown as {}; bTargetingLock {})", lockWas, lockNow, static_cast<int>(was),
                    static_cast<int>(shown), s.targetingLock ? 1 : 0);
        }
    }

    void Install()
    {
        // The player's update (ID 2227564) calls the lock-on (ID 2233941) at +0x51.
        static REL::THook<Update_t> hook{ "the player's lock-on update", REL::ID{ 2227564 }, 0x51, &Hooked };
        g_hook = &hook;
        if (!callsite::CallsTo(2227564, 0x51, 2233941)) {
            REX::WARN("target lock: the player's update doesn't call the lock-on where expected; [Scope] bTargetingLock does nothing");
            return;
        }
        REX::INFO("target lock: the lock-on's call {}", hook.Init() && hook.Enable() ? "hooked" : "NOT hooked");
    }
}
