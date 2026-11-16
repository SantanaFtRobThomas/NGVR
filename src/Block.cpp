#include "Block.h"
#include "BlockLogic.h"
#include "Config.h"
#include "EquippedWeapon.h"
#include "Hands.h"
#include "Headset.h"

#include <atomic>
#include <chrono>
#include <format>

// The player's blocking is its animation graph's IsBlocking, which Actor::GetBlocking asks for through the player's
// IAnimationGraphManagerHolder (its base at +0x48), vtable slot 0x11, GetGraphVariableImpl(id, bool&), cache id 0xC (re/text.asm
// 0x140ca6820, Address Library 2230405; 20 callers). FO4VR answers it from the controller's pose instead (its PlayerCharacter slot 291).
// Here the slot of the player's own vtable for that base is replaced, read off the object, so other actors keep theirs, and the answer is
// the graph's or NGVR's. Measured (bkr9 to bkr13, ngvr.blockfor): with the answer true, the game makes a raider's normal melee hits from
// inside fCombatHitConeAngle (35 degrees) blocked ones (HitData flag 1) that do no damage; his power attacks (HitData +AC 3) still land.
namespace ngvr::block
{
    namespace
    {
        namespace m = ngvr::math;
        using GraphBool_t = bool(const void*, std::uint32_t, bool&);
        GraphBool_t*              g_graphBoolOld = nullptr;
        std::atomic<bool>         g_raised{ false };
        std::atomic<std::int64_t> g_forceUntil{ 0 };   // steady_clock ticks
        std::atomic<float>        g_hitDamage{ 0 };    // an unblocked melee hit's damage since the last update; 0 none
        State                     g_state;

        std::int64_t Ticks() { return std::chrono::steady_clock::now().time_since_epoch().count(); }

        bool HookedGraphBool(const void* a_this, std::uint32_t a_id, bool& a_out)
        {
            const bool had = g_graphBoolOld(a_this, a_id, a_out);
            if (a_id == 0xC && (g_raised.load() || Ticks() < g_forceUntil.load())) {
                a_out = true;
                return true;
            }
            return had;
        }

        bool Install()
        {
            static bool s_tried = false, s_done = false;
            if (s_tried) return s_done;
            auto* const me = RE::PlayerCharacter::GetSingleton();
            if (!me) return false;
            s_tried = true;
            auto** const vtable = *reinterpret_cast<void***>(reinterpret_cast<std::uintptr_t>(me) + 0x48);
            std::uint32_t old = 0;
            if (!REX::W32::VirtualProtect(&vtable[0x11], sizeof(void*), 0x04 /*PAGE_READWRITE*/, &old)) {
                REX::WARN("block: couldn't hook the player's graph variables, so bRaiseToBlock does nothing");
                return false;
            }
            g_graphBoolOld = reinterpret_cast<GraphBool_t*>(vtable[0x11]);
            vtable[0x11] = reinterpret_cast<void*>(&HookedGraphBool);
            REX::W32::VirtualProtect(&vtable[0x11], sizeof(void*), old, &old);
            s_done = true;
            REX::INFO("block: the player's IsBlocking answered from the pose (its graph-variable slot, vtable +{:#x})",
                reinterpret_cast<std::uintptr_t>(vtable) - REX::FModule::GetExecutingModule().GetBaseAddress());
            return true;
        }

        Params ParamsOf(const Settings& a_s)
        {
            Params k;
            k.yawMin = a_s.blockYawMin;
            k.yawMax = a_s.blockYawMax;
            k.pitchMin = a_s.blockPitchMin;
            k.pitchMax = a_s.blockPitchMax;
            k.forwardMin = a_s.blockForwardMinCm;
            k.forwardMax = a_s.blockForwardMaxCm;
            k.below = a_s.blockBelowCm;
            k.above = a_s.blockAboveCm;
            k.side = a_s.blockSideCm;
            k.margin = a_s.blockMargin;
            k.hold = a_s.blockHoldSeconds;
            k.maxSpeed = a_s.blockMaxSpeed;
            k.cooldown = a_s.blockCooldownSeconds;
            return k;
        }

        void Pulse()
        {
            const auto& s = GetSettings();
            if (s.blockHapticStrength > 0)
                if (auto* const headset = GetHeadset()) headset->Haptic(s.gunHand, s.meleeHapticSeconds, s.blockHapticStrength);
        }
    }

    void Update()
    {
        const auto& s = GetSettings();
        auto* const me = RE::PlayerCharacter::GetSingleton();
        static auto       s_last = std::chrono::steady_clock::now();
        static const auto s_start = s_last;
        const auto        clock = std::chrono::steady_clock::now();
        const float       dt = std::chrono::duration<float>(clock - s_last).count();
        const float       now = std::chrono::duration<float>(clock - s_start).count();
        s_last = clock;
        if (!s.raiseToBlock || !me) {
            if (g_state.raised) REX::INFO("block: lowered (bRaiseToBlock off)");
            g_state = {};
            g_raised = false;
            return;
        }
        if (!Install()) return;

        // A melee weapon out, not a gun, grenade or mine; bare fists have no blade to hold up.
        hands::Xform frame;
        hands::WeaponLine line;
        bool valid = me->GetWeaponMagicDrawn() && !hands::GunOut() && hands::WorldWeapon(frame, line) && line.any;
        if (valid) {
            // Any equipped melee weapon: a grenade's equipped beside it, and may come first.
            valid = static_cast<bool>(equipped::Find(me, [](const equipped::Weapon& a_w) {
                const int type = static_cast<int>(equipped::TypeOf(a_w));
                return type >= 1 && type <= 6;
            }));
        }
        hands::Xform head;
        if (valid && !hands::WorldHead(head)) valid = false;
        // WorldHead's place is the game's camera root as the camera's update has it, before the headset places it; the eyes are drawn
        // where the headset's root is, which ViewShift and DrawnShift between them add (one or the other has it, by [Physics] bHandsAtView).
        // Without it the blade measured 28 cm above the eyes while the still had it below them (bkg3, bkg6).
        head.t = m::Add(head.t, m::Add(hands::ViewShift(), hands::DrawnShift()));

        Pose pose;
        float speed = 0;
        static m::Vec3 s_midWas{};
        static bool    s_haveMid = false;
        if (valid) {
            m::Vec3 right, forward;
            HeadingFrame(m::Column(head.r, 2), m::Column(head.r, 1), right, forward);
            // Where the blade's drawn, as the head is: without [Physics] bHandsAtView WorldWeapon's frame has the game's camera root in it
            // (Melee.cpp's stab does the same).
            const m::Vec3 shift = hands::DrawnShift();
            const m::Vec3 hilt = m::Add(hands::Apply(frame, line.a), shift), tip = m::Add(hands::Apply(frame, line.b), shift);
            pose = Measure(head.t, right, forward, hilt, tip, s.gunHand == 0, m::kUnitsPerMetre / 100.0f);
            const m::Vec3 mid = m::Scale(m::Add(hilt, tip), 0.5f);
            if (s.meleeLogBlock) {
                static float s_saidAt = -1;
                hands::Xform hand;
                if (now - s_saidAt >= 2.0f && hands::WorldHand(s.gunHand, hand)) {
                    s_saidAt = now;
                    const auto cm = [&](const m::Vec3& a_p) { const m::Vec3 o = m::Sub(a_p, head.t); return std::format("{:.0f} ahead {:.0f} up",
                        m::Dot(o, forward) * 100 / m::kUnitsPerMetre, o.z * 100 / m::kUnitsPerMetre); };
                    REX::INFO("block: bLogBlock: from the eyes, cm: the hand {}, the hilt {}, the tip {}", cm(m::Add(hand.t, shift)), cm(hilt), cm(tip));
                }
            }
            if (s_haveMid && dt > 0) speed = m::Length(m::Sub(mid, s_midWas)) / m::kUnitsPerMetre / dt;
            s_midWas = mid;
            s_haveMid = true;
        } else {
            s_haveMid = false;
        }

        // A melee hit that does damage while raised breaks the guard, as FO4VR's does (its PlayerCharacter slot 271, 0x140ef8ec0, called
        // from the hit's damage). Only a melee hit: poison, fire and bleeding don't, and gunfire, which the guard doesn't stop, doesn't either.
        const Params k = ParamsOf(s);
        if (const float hit = g_hitDamage.exchange(0); hit > 0 && Broken(g_state, now, k))
            REX::INFO("block: lowered by a hit ({:.1f} of health); no block for {:.1f} s", hit, k.cooldown);

        const bool was = g_state.raised;
        const bool raised = Step(g_state, valid, pose, speed, now, dt, k);
        g_raised = raised;
        if (raised != was) {
            REX::INFO("block: {} (the blade {:.0f} degrees right of the face's way, {:.0f} up; its middle {:.0f} cm ahead, {:.0f} up, {:.0f} across)",
                raised ? "raised" : "lowered", pose.yaw, pose.pitch, pose.forward, pose.up, pose.right);
            if (raised) Pulse();
        }
        if (s.meleeLogBlock && valid) {
            static float s_saidAt = -1;
            if (now - s_saidAt >= 0.5f) {
                s_saidAt = now;
                REX::INFO("block: bLogBlock: yaw {:.0f}, pitch {:.0f}, ahead {:.0f} cm, up {:.0f}, across {:.0f}, {:.2f} m/s; {}; the player's blocking {}", pose.yaw,
                    pose.pitch, pose.forward, pose.up, pose.right, speed, raised ? "raised" : Inside(pose, k, 0) ? "in the pose" : "out of it", me->GetBlocking() ? 1 : 0);
            }
        }
    }

    void OnBlockedHit()
    {
        if (!GetSettings().raiseToBlock || !g_raised.load()) return;
        REX::INFO("block: a hit blocked");
        Pulse();
    }

    void OnUnblockedHit(float a_damage)
    {
        if (!GetSettings().raiseToBlock || !g_raised.load() || a_damage <= 0) return;
        g_hitDamage = a_damage;
    }

    void ForceFor(float a_seconds)
    {
        Install();
        g_forceUntil = Ticks() + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<float>(a_seconds)).count();
    }

    bool Raised() { return g_raised.load() || Ticks() < g_forceUntil.load(); }
}
