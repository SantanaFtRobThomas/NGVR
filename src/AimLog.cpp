// impacts hooked at AddImpact, slot 0xE4: TESHitEvent comes for floors too but with no hit data, at (0,0,0)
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
        std::deque<Shot> g_shots;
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

        // 0x140e62650 adds one VATS hit's critical charge, called from 0x140e5d548; bFire's shots aren't VATS attacks, so nothing else fills it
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
            // the body's user data names its scene object at +0x10, as the game's trigger code reads it (Physics.cpp)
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
        if (a_cone) {
            const auto& c = a_cone->aimModelData;
            REX::INFO("aim: shot {}'s cone: {:.2f} degrees now, {:.2f} to {:.2f}, {:.2f} more a shot, {:.2f} times at the sights and {:.2f} sneaking",
                shot.n, a_cone->fireConeSize, c.aimModelMinConeDegrees, c.aimModelMaxConeDegrees, c.aimModelConeIncreasePerShot, c.aimModelConeIronSightsMultiplier,
                c.aimModelConeSneakMultiplier);
        }
        if (shot.sighted) {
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
