// Melee.cpp - a swing that lands where it touches. See HANDOFF, "Melee".
//
// Each frame a weapon is out and moving fast enough, rays go from where its far end and its middle were to where they are now, and along it as it is
// now. A ray that ends on a living actor lands a blow through the game's own function, the one its hit frame calls for each target it finds, so damage, perks, sneak attacks,
// crimes, hit reactions and sound all stay the game's.
#include "Melee.h"

#include "Camera.h"
#include "Config.h"
#include "GameState.h"
#include "Hands.h"
#include "Headset.h"
#include "MeleeLogic.h"
#include "Rays.h"

#include <cmath>
#include <numbers>

namespace ngvr::melee
{
    namespace
    {
        namespace m = math;

        // Actor's melee hit on one target: (attacker, target, equip index, the projectile if a thrown thing). The hit frame's own target loop calls
        // it at 0x140cd5564 and 0x140cd55a7. It makes the HitData at 0x140e36ad0 and queues DoHitMe.
        void LandBlow(RE::Actor* a_me, RE::Actor* a_target)
        {
            using Hit_t = void (*)(RE::Actor*, RE::Actor*, std::uint32_t, void*);
            static REL::Relocation<Hit_t> hit{ REL::ID{ 2231181 } };
            hit(a_me, a_target, 0, nullptr);
        }

        struct Striker
        {
            Segment was;
            bool    have = false;
        };

        Striker   g_strikers[2];
        m::Vec3   g_playerWas{};
        float     g_turnWas = 0;
        Cooldowns g_cooldowns;
        float     g_scale = 1;     // during LandBlow

        // Where and which way it landed, during LandBlow. The game's melee leaves these empty, and when a blow kills it looks for the body part nearest
        // the location, which for an empty one is whichever is nearest the world's origin. The normal goes against the swing: a ray's on a body reads
        // (0, 1, 0) however it arrives.
        struct Contact
        {
            bool    have = false;
            m::Vec3 point{}, normal{}, velocity{};
        };
        Contact   g_contact;

        // The game's own hit frame, for the player: nothing. Everyone else's goes on as it did.
        using NativeHit_t = void(RE::Actor*, std::uint32_t, bool);
        REL::THook<NativeHit_t>* g_nativeHook = nullptr;

        void HookedNativeHit(RE::Actor* a_actor, std::uint32_t a_equipIndex, bool a_flag)
        {
            const auto& s = GetSettings();
            const bool drop = a_actor == RE::PlayerCharacter::GetSingleton() && s.meleeEnabled && s.meleeNoNativeHit;
            if (s.meleeLog && a_actor) REX::INFO("melee: {:X}'s hit frame{}", a_actor->GetFormID(), drop ? ", which does nothing" : "");
            if (drop) return;
            (*g_nativeHook)(a_actor, a_equipIndex, a_flag);
        }

        // HitData's melee setup, so the blow's damage can go by the swing's speed.
        using InitMelee_t = void(RE::HitData*, RE::Actor*, RE::Actor*, void*, std::uint64_t, std::uint8_t);
        REL::THook<InitMelee_t>* g_initHook = nullptr;

        void HookedInitMelee(RE::HitData* a_hit, RE::Actor* a_attacker, RE::Actor* a_target, void* a_weapon, std::uint64_t a_equip, std::uint8_t a_flag)
        {
            (*g_initHook)(a_hit, a_attacker, a_target, a_weapon, a_equip, a_flag);
            const float fromGame = a_hit->healthDamage;
            if (g_scale != 1) {
                a_hit->healthDamage *= g_scale;
                a_hit->totalDamage *= g_scale;
                a_hit->physicalDamage *= g_scale;
            }
            if (g_contact.have) {
                // DamageImpactData at the start of it: location 00, normal 10, velocity 20, as three floats in each. Its members are private in the library.
                auto* const impact = reinterpret_cast<float*>(a_hit);
                const auto put = [&](int a_at, const m::Vec3& a_v) { impact[a_at] = a_v.x; impact[a_at + 1] = a_v.y; impact[a_at + 2] = a_v.z; };
                put(0, g_contact.point);
                put(4, g_contact.normal);
                put(8, g_contact.velocity);
            }
            if (GetSettings().meleeLog && a_attacker && a_target) {
                const auto* const health = RE::ActorValue::GetSingleton()->health;
                REX::INFO("melee: {:X} strikes {:X}: the game makes it {:.2f} of health, {:.2f} of that lands, flags {:X}; it has {:.1f}", a_attacker->GetFormID(), a_target->GetFormID(), fromGame, g_scale,
                    a_hit->flags.underlying(), health ? a_target->GetActorValue(*health) : 0);
            }
        }

        // Whoever that ray ended on, if it's someone living who isn't you.
        RE::Actor* ActorHit(const rays::Hit& a_hit, RE::Actor* a_me)
        {
            if (!a_hit.hit || !a_hit.object) return nullptr;
            auto* const ref = RE::TESObjectREFR::FindReferenceFor3D(a_hit.object);
            auto* const actor = ref ? ref->As<RE::Actor>() : nullptr;
            return actor && actor != a_me && !actor->IsDead(true) ? actor : nullptr;
        }
    }

    float DamageScaleNow() { return g_scale; }

    void Update()
    {
        const auto& s = GetSettings();
        auto* const me = RE::PlayerCharacter::GetSingleton();
        const auto reset = [] { g_strikers[0].have = g_strikers[1].have = false; };
        if (!s.meleeEnabled || g_gameLoading || !me || !me->GetWeaponMagicDrawn()) { reset(); return; }

        static auto s_last = std::chrono::steady_clock::now();
        static const auto s_start = s_last;
        const auto clock = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(clock - s_last).count();
        const float now = std::chrono::duration<float>(clock - s_start).count();
        s_last = clock;

        const m::Vec3 player{ me->data.location.x, me->data.location.y, me->data.location.z };
        const m::Vec3 moved = m::Sub(player, g_playerWas);
        g_playerWas = player;

        // Tracking space is turned into the game's by the anchor's yaw less the heading (HandLogic.h): a change in that is the stick or a snap turn taking
        // everything round the camera. Turning your head doesn't change it.
        const float turn = PlayYaw() - PlayHeading();
        const float turned = std::remainder(turn - g_turnWas, 2 * std::numbers::pi_v<float>);
        g_turnWas = turn;
        auto* const camera = RE::PlayerCamera::GetSingleton();
        auto* const root = camera ? camera->cameraRoot.get() : nullptr;
        if (!root) { reset(); return; }
        const m::Vec3 pivot{ root->world.translate.x, root->world.translate.y, root->world.translate.z };

        // What's striking: what's in the right hand, a gun if bashing is allowed, or both fists if nothing is.
        Segment now_[2];
        bool    on[2]{};
        hands::Xform frame;
        hands::WeaponLine line;
        if (hands::WorldWeapon(frame, line)) {
            if (!hands::GunOut() || s.meleeGunBash) {
                on[1] = true;
                now_[1] = { hands::Apply(frame, line.a), hands::Apply(frame, line.b) };
            }
        } else if (s.meleeFists && !line.any) {
            for (int i = 0; i < 2; ++i) {
                hands::Xform hand;
                if (!hands::WorldHand(i, hand)) continue;
                on[i] = true;
                now_[i] = { hand.t, hands::Apply(hand, { s.physicsHandLength, 0, 0 }) };
            }
        }

        // A line measured afresh jumps: that isn't a swing.
        static std::uint32_t s_serial = 0;
        if (line.serial != s_serial) { s_serial = line.serial; g_strikers[0].have = g_strikers[1].have = false; }

        const float slowest = s.meleeSlowestMetres * 70.0f, fastest = s.meleeFastestMetres * 70.0f;
        for (int i = 0; i < 2; ++i) {
            auto& striker = g_strikers[i];
            if (!on[i]) { striker.have = false; continue; }
            const Segment was = striker.was;
            const bool had = striker.have;
            striker.was = now_[i];
            striker.have = true;
            if (!had) continue;
            const Segment carried = Carried(was, moved, pivot, turned);
            const float speed = TipSpeed(carried, now_[i], dt);
            if (speed < slowest) continue;

            const Segment lines[] = { { Along(carried, 1), Along(now_[i], 1) }, { Along(carried, 0.6f), Along(now_[i], 0.6f) }, now_[i] };
            for (const Segment& ray : lines) {
                const auto hit = rays::Cast(ray.a, ray.b, static_cast<std::uint32_t>(s.meleeRayLayer));
                auto* const target = ActorHit(hit, me);
                if (s.meleeLog && hit.hit) {
                    REX::INFO("melee: ray {} ended on layer {} at ({:.1f} {:.1f} {:.1f}), fraction {:.2f}, normal ({:.2f} {:.2f} {:.2f}), '{}'{}", &ray - lines, hit.layer, hit.point.x, hit.point.y, hit.point.z, hit.fraction, hit.normal.x, hit.normal.y, hit.normal.z,
                        hit.object ? hit.object->name.c_str() : "nothing", target ? " on someone" : "");
                }
                if (!target || !g_cooldowns.Take(target->GetFormID(), now, s.meleeCooldownSeconds)) continue;

                const auto* const health = RE::ActorValue::GetSingleton()->health;
                const float before = health ? target->GetActorValue(*health) : 0;
                g_scale = DamageScale(speed, slowest, fastest, s.meleeDamageAtSlowest, s.meleeDamageAtFastest);
                const m::Vec3 tip = m::Sub(now_[i].b, carried.b);
                const float tipLength = m::Length(tip);
                g_contact = { s.meleeImpactAtContact, hit.point, tipLength > 1e-4f ? m::Scale(tip, -1.0f / tipLength) : m::Vec3{}, dt > 1e-5f ? m::Scale(tip, 1.0f / dt) : m::Vec3{} };
                LandBlow(me, target);
                REX::INFO("melee: a blow on {:X} at {:.1f} m/s, {:.2f} of the damage; it had {:.1f} health", target->GetFormID(), speed / 70.0f, g_scale, before);
                g_scale = 1;
                g_contact.have = false;
                if (auto* const headset = GetHeadset()) headset->Haptic(i, s.meleeHapticSeconds, s.meleeHapticStrength);
                break;
            }
        }
    }

    void InstallHooks()
    {
        // Hooks here are at a call. The hit frame (2231149) is called from one place, case 9 of the game's queue of deferred actor commands (2229323).
        static REL::THook<NativeHit_t> native{ "the queue's melee hit frame", REL::ID{ 2229323 }, 0x7BA, &HookedNativeHit };
        g_nativeHook = &native;
        native.Init();
        native.Enable();
        // And HitData's melee setup (2236845) from the blow itself (2231181), for a blow of ours or of the game's.
        static REL::THook<InitMelee_t> init{ "the blow's HitData setup", REL::ID{ 2231181 }, 0x28B, &HookedInitMelee };
        g_initHook = &init;
        init.Init();
        init.Enable();
        REX::INFO("melee: hooks on");
    }
}
