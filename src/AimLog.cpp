// AimLog.cpp - [Debug] bLogAim: each shot the player fires, where it was aimed, and where it landed against that.
//
// A shot is logged as it leaves (hands' launch hook: NGVR's muzzle and barrel, or the game's own origin and angles when NGVR doesn't aim
// it), with the scope's line when the drawn gun has an eyepiece: the eyepiece's middle, along the gun's own forward, which is what
// [Scope] bRender's picture looks down. Where it lands comes from the projectile's impacts, as the game adds each one: the contact
// point, on anything, floors and walls included, measured against the latest shot of the player's in the last 3 s (aim::Measure): how
// far along each line, and how far right and up of it, in units, centimetres and degrees. A shotgun's pellets are each an impact
// against the one shot.
//
// Projectile::AddImpact, slot 0xE4 of CommonLibF4's Projectile, (this, const ImpactCreation&), returning the new impact's index or
// 0xFFFFFFFF. Hooked on the two kinds a gun fires: BeamProjectile (the game's bullets, the 10mm's Projectile10mm among them, PROJ type
// 4) and MissileProjectile. Their vtables by CommonLibF4's ids, 700255 at 0x14257b2f0 and 1432029 at 0x14257efe8 in 1.11.240's
// database, are the ones whose RTTI is .?AVBeamProjectile@@ and .?AVMissileProjectile@@ in the exe. Their slot 0xE4s, 0x140e1fb50 and
// 0x140e3cbb0, each call 0x140e4e110, Projectile's own (its slot 0xE4), which appends a 0x60-byte ImpactData to the array at +0x110
// and copies the creation's +0x00 into its location and +0x10 into its normal, as CommonLibF4 has them (re/text.asm). Only known for
// 1.11.240, so put in as the game starts, there only.
//
// The game's hit event (TESHitEvent) was the first try: it comes for the floor too, but with no hit data, its location (0, 0, 0)
// (alog1).
#include "AimLog.h"
#include "AimLogic.h"
#include "Config.h"
#include "HavokUtil.h"
#include "Vats.h"
#include "RE/H/hknpBody.h"
#include "RE/P/Projectile.h"
#include "RE/A/AimModel.h"
#include <algorithm>
#include <chrono>
#include <deque>
#include <mutex>

namespace ngvr::aimlog
{
    namespace m = math;

    namespace
    {
        using Clock = std::chrono::steady_clock;

        struct Shot
        {
            int               n = 0;
            Clock::time_point at;
            m::Vec3           from, way;
            bool              sighted = false;
            m::Vec3           eye, eyeWay;
        };

        std::mutex       g_mutex;
        std::deque<Shot> g_shots;   // the last few, the newest last
        int              g_count = 0;

        const char* NameOf(RE::TESObjectREFR* a_ref)
        {
            auto* base = a_ref ? a_ref->GetObjectReference() : nullptr;
            const char* name = base ? RE::TESFullName::GetFullName(*base).data() : nullptr;
            return name && *name ? name : "(no name)";
        }

        void LogMiss(const char* a_line, int a_shot, const aim::Miss& a_miss)
        {
            REX::INFO("aim: shot {} against {}: {:.2f} m along it, {:+.2f} right and {:+.2f} up ({:+.1f} and {:+.1f} cm; {:+.3f} and {:+.3f} degrees)",
                a_shot, a_line, a_miss.along / m::kUnitsPerMetre, a_miss.right, a_miss.up, a_miss.right * 100 / m::kUnitsPerMetre,
                a_miss.up * 100 / m::kUnitsPerMetre, a_miss.rightDegrees, a_miss.upDegrees);
        }

        // [VATS] bFireFillsCrit: the game's critical charge for one VATS hit, with the player's gun, Luck and perks (0x140e62650 in
        // 1.11.240, no arguments: VATS's hit handling calls it for a player's hit that isn't blocked, 0x140e5d548 and two more). bFire's
        // shots aren't VATS's attacks, so nothing else fills the meter (the user, 2026-11-17, item 5: "it's not filling").
        std::atomic<int> g_critHits{ 0 };
        void CritCharge(RE::TESObjectREFR* a_what)
        {
            const auto& s = GetSettings();
            if (!s.vatsFire || !s.vatsFireFillsCrit || !vats::MenuUp() || !a_what || !a_what->IsActor() || a_what->IsDead(false)) return;
            auto* task = F4SE::GetTaskInterface();
            if (!task) return;
            const std::uint32_t target = a_what->GetFormID();
            task->AddTask([target] {
                auto* const player = RE::PlayerCharacter::GetSingleton();
                if (!player) return;
                static REL::Relocation<void (*)()> gain{ REL::Offset{ 0xe62650 } };
                const float was = player->vatsCriticalCharge;
                gain();
                if (g_critHits++ < 30)
                    REX::INFO("vats: a shot landed on {:08X} in VATS: the critical meter {:.1f} to {:.1f}, {} criticals ([VATS] bFireFillsCrit)", target, was,
                        player->vatsCriticalCharge, player->vatsCriticalCount);
            });
        }

        // Where one of the player's projectiles struck, measured against the latest shot.
        void Landed(RE::Projectile* a_projectile, const RE::Projectile::ImpactCreation& a_impact)
        {
            if (!a_projectile) return;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            if (!player || a_projectile->shooter.get().get() != player) return;
            CritCharge(a_impact.collidee);
            if (!GetSettings().logAim) return;
            const m::Vec3 hit{ a_impact.contactPoint.x, a_impact.contactPoint.y, a_impact.contactPoint.z };
            auto* const what = a_impact.collidee;
            auto* const base = a_projectile->GetObjectReference();
            REX::INFO("aim: projectile {:08X} ({:08X}) landed on {} ({:08X}) at ({:.1f} {:.1f} {:.1f}), layer {}", a_projectile->GetFormID(), base ? base->GetFormID() : 0,
                NameOf(what), what ? what->GetFormID() : 0, hit.x, hit.y, hit.z, a_impact.collisionFilter.filter & 0x7F);
            // A landing on no reference: the body it struck, its filter, and the scene object its user data names (+0x10, as the game's trigger
            // code reads it; Physics.cpp). Half the shots of the 8 December weapon test landed on "(no name) (00000000) ... layer 6" at the
            // player's own eyes, 0.4 to 0.76 m behind the muzzle.
            if (!what && a_impact.collisionBodyId.m_value < 0x7FFFFFFF) {
                if (auto* const world = havok::PlayerWorld()) {
                    const auto* const body = havok::BodyAt(world, a_impact.collisionBodyId.m_value);
                    const auto* const owner = reinterpret_cast<const std::byte*>(body->m_userData);
                    const auto* const scene = owner ? *reinterpret_cast<RE::NiAVObject* const*>(owner + 0x10) : nullptr;
                    std::string chain;
                    for (const RE::NiAVObject* n = scene; n && chain.size() < 200; n = n->parent) chain += std::format("'{}' ", n->name.c_str() ? n->name.c_str() : "");
                    const auto& t = body->m_transform.m_translation;
                    REX::INFO("aim:   the body struck: {} filter {:#x} at ({:.1f} {:.1f} {:.1f}); its scene object and up: {}", a_impact.collisionBodyId.m_value,
                        body->m_collisionFilterInfo, t[0] / havok::kPerUnit, t[1] / havok::kPerUnit, t[2] / havok::kPerUnit, chain.empty() ? std::string("none") : chain);
                }
            }
            Shot shot;
            bool have = false;
            {
                std::scoped_lock l(g_mutex);
                if (!g_shots.empty() && Clock::now() - g_shots.back().at < std::chrono::seconds(3)) { shot = g_shots.back(); have = true; }
            }
            if (!have) {
                REX::INFO("aim: no shot of the player's in the last 3 s to measure it against");
                return;
            }
            LogMiss("the barrel's line", shot.n, aim::Measure(shot.from, shot.way, hit));
            if (shot.sighted) LogMiss("the scope's line", shot.n, aim::Measure(shot.eye, shot.eyeWay, hit));
        }

        // The game's hit, after its hit data is made: whether it was critical, and what it did. Its event carries the data for a hit on
        // an actor (for the floor it has none: alog1).
        struct HitLog final : RE::BSTEventSink<RE::TESHitEvent>
        {
            RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent& a_event, RE::BSTEventSource<RE::TESHitEvent>*) override
            {
                static std::atomic<int> s_logged{ 0 };
                auto* const player = RE::PlayerCharacter::GetSingleton();
                if (!vats::MenuUp() || !player || a_event.cause.get() != player || !a_event.target || !a_event.usesHitData || s_logged >= 60)
                    return RE::BSEventNotifyControl::kContinue;
                ++s_logged;
                const auto& h = a_event.hitData;
                REX::INFO("vats: the game's hit on {:08X} from projectile {:08X}: {:.1f} damage, {:.1f} to health; critical {} (x{:.2f}){}", a_event.target->GetFormID(),
                    a_event.projectileFormID, h.totalDamage, h.healthDamage, h.flags.any(RE::HitData::Flag::kCritical) ? "yes" : "no", h.criticalDamageMult,
                    h.flags.any(RE::HitData::Flag::kSneakAttack) ? ", a sneak attack" : "");
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        using AddImpact_t = std::uint32_t(RE::Projectile*, const RE::Projectile::ImpactCreation&);
        REL::THookVFT<AddImpact_t>* g_beamHook = nullptr;
        REL::THookVFT<AddImpact_t>* g_missileHook = nullptr;
        std::uint32_t HookedBeamImpact(RE::Projectile* a_this, const RE::Projectile::ImpactCreation& a_impact)
        {
            const std::uint32_t index = (*g_beamHook)(a_this, a_impact);
            if (index != 0xFFFFFFFF) Landed(a_this, a_impact);
            return index;
        }
        std::uint32_t HookedMissileImpact(RE::Projectile* a_this, const RE::Projectile::ImpactCreation& a_impact)
        {
            const std::uint32_t index = (*g_missileHook)(a_this, a_impact);
            if (index != 0xFFFFFFFF) Landed(a_this, a_impact);
            return index;
        }
    }

    void Fired(const RE::AimModel* a_cone, const m::Vec3& a_from, const m::Vec3& a_way, const m::Vec3* a_eye, const m::Vec3* a_eyeWay,
        std::string_view a_how)
    {
        if (!GetSettings().logAim) return;
        Shot shot;
        shot.at = Clock::now();
        shot.from = a_from;
        shot.way = m::Normalized(a_way);
        if (a_eye && a_eyeWay) {
            shot.sighted = true;
            shot.eye = *a_eye;
            shot.eyeWay = m::Normalized(*a_eyeWay);
        }
        {
            std::scoped_lock l(g_mutex);
            shot.n = ++g_count;
            g_shots.push_back(shot);
            while (g_shots.size() > 8) g_shots.pop_front();
        }
        REX::INFO("aim: shot {} ({}) from ({:.1f} {:.1f} {:.1f}) along ({:.4f} {:.4f} {:.4f})", shot.n, a_how, shot.from.x, shot.from.y, shot.from.z, shot.way.x, shot.way.y, shot.way.z);
        // The game spreads a shot within its gun's cone, which grows with each shot and narrows at the sights; [Input] bBlockAim keeps the
        // game from its sights, and [Hands] fSpreadScale scales it. The player's copy of the aim model, as the game has it for this shot.
        if (a_cone) {
            const auto& c = a_cone->aimModelData;
            REX::INFO("aim: shot {}'s cone: {:.2f} degrees now, {:.2f} to {:.2f}, {:.2f} more a shot, {:.2f} times at the sights and {:.2f} sneaking",
                shot.n, a_cone->fireConeSize, c.aimModelMinConeDegrees, c.aimModelMaxConeDegrees, c.aimModelConeIncreasePerShot, c.aimModelConeIronSightsMultiplier,
                c.aimModelConeSneakMultiplier);
        }
        if (shot.sighted) {
            // The eyepiece against the barrel's line: how far off it, right and up, and the angle between the two lines.
            const auto off = aim::Measure(shot.from, shot.way, shot.eye);
            const float apart = m::Deg(std::acos(std::clamp(m::Dot(shot.way, shot.eyeWay), -1.0f, 1.0f)));
            REX::INFO("aim: shot {}'s scope: the eyepiece at ({:.1f} {:.1f} {:.1f}), {:+.2f} right and {:+.2f} up of the barrel's line, {:.2f} along it; "
                "the two lines {:.3f} degrees apart", shot.n, shot.eye.x, shot.eye.y, shot.eye.z, off.right, off.up, off.along, apart);
        }
    }

    void OnGameData()
    {
        const auto& s = GetSettings();
        if (s.vatsLog) {
            // [VATS] bLog: the game's hits of the player's on someone while VATS is up, as the hit's data has them (bFireCrit's proof).
            static HitLog hits;
            if (auto* const source = RE::TESHitEvent::GetEventSource()) source->RegisterSink(&hits);
        }
        if (!s.logAim && !(s.vatsFire && s.vatsFireFillsCrit)) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
            REX::WARN("aim: the projectiles' impacts are only known for 1.11.240: [Debug] bLogAim logs the shots only, and [VATS] bFireFillsCrit does nothing");
            return;
        }
        static REL::THookVFT<AddImpact_t> beam{ "BeamProjectile::AddImpact", REL::Offset{ RE::VTABLE::BeamProjectile[0].offset() }, 0xE4, &HookedBeamImpact };
        static REL::THookVFT<AddImpact_t> missile{ "MissileProjectile::AddImpact", REL::Offset{ RE::VTABLE::MissileProjectile[0].offset() }, 0xE4, &HookedMissileImpact };
        g_beamHook = &beam;
        g_missileHook = &missile;
        const bool ok = beam.Init() && beam.Enable() && missile.Init() && missile.Enable();
        REX::INFO("aim: the projectiles' impacts {}", ok ? "watched" : "NOT watched: the hooks failed");
    }
}
