#include "Melee.h"
#include "Aggression.h"
#include "Block.h"

#include "Camera.h"
#include "CallSite.h"
#include "HavokUtil.h"
#include "EquippedWeapon.h"
#include "Config.h"
#include "GameState.h"
#include "Grab.h"
#include "Hands.h"
#include "Headset.h"
#include "BoneTree.h"
#include "MeleeLogic.h"
#include "Rays.h"
#include "ReloadLogic.h"
#include "SoftBody.h"
#include "StabLogic.h"
#include "Throw.h"
#include "Vats.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <deque>
#include <mutex>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

namespace ngvr::melee
{
    namespace
    {
        namespace m = math;

        const RE::TESForm* g_blowWeapon = nullptr;
        RE::BSTSmartPointer<RE::TBO_InstanceData> g_blowInstance;   // during LandBlow
        std::uint32_t g_blowsMade = 0;   // counts setup calls, since the game makes no blow on a ghost or a disabled target

        // the hit frame's target loop calls it at 0x140cd5564 and 0x140cd55a7; it builds HitData at 0x140e36ad0 and queues DoHitMe
        void LandBlow(RE::Actor* a_me, RE::Actor* a_target)
        {
            using Hit_t = void (*)(RE::Actor*, RE::Actor*, std::uint32_t, void*);
            static REL::Relocation<Hit_t> hit{ REL::ID{ 2231181 } };
            const std::uint32_t made = g_blowsMade;
            hit(a_me, a_target, 0, nullptr);
            if (g_blowsMade != made && g_blowWeapon) vats::BlowLanded({ const_cast<RE::TESForm*>(g_blowWeapon), g_blowInstance.get() }, a_target);
            g_blowInstance.reset();
        }

        struct Striker
        {
            Segment was;
            bool    have = false;
        };

        Striker   g_strikers[2];
        Striker   g_heldStrikers[2];
        float     g_heldSince[2]{ -1, -1 };
        // kept in the hand's frame, as someone walking into a held thing pushed it, reading as a 2.4 m/s swing
        Striker   g_heldCarried[2];
        Segment   g_heldInHand[2];
        bool      g_heldInHandSet[2]{};
        // peak held 0.1 s: the body follows the hand a frame or more behind, so they don't peak together
        float     g_handPeak[2]{};
        float     g_handPeakAt[2]{ -1, -1 };
        m::Vec3   g_playerWas{};
        float     g_turnWas = 0;
        Cooldowns g_cooldowns;
        Cooldowns g_shoves;   // a hand letting go of someone starts it too (LetGoOf)
        Cooldowns g_shoveLogs;
        Cooldowns g_thrustLogs;

        // a sliding window, as one frame's centimetre step in a millisecond or two reads as metres a second
        struct TipPlace
        {
            m::Vec3 at{};
            float   age = 0;
        };
        std::deque<TipPlace> g_shoveTips[2];
        m::Vec3              g_pivotWas{};   // places carried by the root's moves: its height jumped 8.5 units between frames and shoved
        bool                 g_pivotHave = false;
        constexpr float kShoveWindowSeconds = 1.0f / 30;
        constexpr std::size_t kShoveTipsMost = 64;

        const auto g_start = std::chrono::steady_clock::now();
        float      Now() { return std::chrono::duration<float>(std::chrono::steady_clock::now() - g_start).count(); }

        // id 2230135 (0x140c92870) sets staggerMagnitude via 2231846; +0x134 bit 9 is staggered; way set first, as 2231138 via 2231844
        bool StaggerLikeGame(RE::Actor* a_target, int a_level, float a_direction, RE::BGSAction* a_action, bool& a_already)
        {
            static const bool there = callsite::CallsTo(2230135, 0xe8, 2231846) && callsite::CallsTo(2231138, 0xb7, 2231844);
            if (static bool said = false; !there && !said) { said = true; REX::WARN("melee: the game's stagger isn't where expected; [Melee] iShoveStagger as 0"); }
            auto* const process = a_target->currentProcess;
            if (!there || !process || !process->high) return false;
            const auto bits = [&] { return *reinterpret_cast<const std::uint32_t*>(reinterpret_cast<const std::uint8_t*>(a_target) + 0x134); };
            a_already = (bits() >> 9) & 1;
            if (a_already) return false;
            using SetDirection_t = void(RE::AIProcess*, float);
            static REL::Relocation<SetDirection_t*> setDirection{ REL::ID{ 2231844 } };
            setDirection(process, a_direction);
            auto* const holder = static_cast<RE::IAnimationGraphManagerHolder*>(a_target);
            holder->SetGraphVariableFloat(RE::BSFixedString("staggerDirection"), a_direction);
            holder->SetGraphVariableInt(RE::BSFixedString("cHitReactionDir"), static_cast<int>(a_direction * 4 + 0.5f) % 4);
            using Stagger_t = void(RE::Actor*, std::int32_t, RE::BGSAction*, void*);
            static REL::Relocation<Stagger_t*> stagger{ REL::ID{ 2230135 } };
            stagger(a_target, a_level, a_action, nullptr);
            return (bits() >> 9) & 1;
        }

        // as PLANCK's StaggerActor and UpdateActorShove; staggerDirection is a turn share from facing, 0 and 1 back, 0.5 forward
        void Shove(RE::Actor* a_target, const m::Vec3& a_way, float a_speed)
        {
            const auto& s = GetSettings();
            const float heading = std::atan2(-a_way.x, -a_way.y);   // the way it's pushed from, as a heading (0 north, clockwise)
            const float turn = 2 * std::numbers::pi_v<float>;
            float rel = std::fmod(heading - a_target->data.angle.z, turn);
            if (rel < 0) rel += turn;
            const float direction = std::min(rel / turn, 0.9999f);
            auto* const stagger = RE::TESForm::GetFormByEditorID<RE::BGSAction>(RE::BSFixedString("ActionStaggerStart"));
            auto* const bump = RE::TESForm::GetFormByEditorID<RE::BGSAction>(RE::BSFixedString("ActionBumpedInto"));
            bool staggered = false, already = false;
            const bool likeGame = s.meleeShoveStagger > 0 && stagger;
            if (likeGame) {
                // the game's stagger reads the way with its sides swapped, so a turn the other way: 1 less the share
                const float way = s.meleeShoveStaggerMirrored && direction > 0 ? 1.0f - direction : direction;
                staggered = StaggerLikeGame(a_target, s.meleeShoveStagger, std::min(way, 0.9999f), stagger, already);
            } else {
                auto* const holder = static_cast<RE::IAnimationGraphManagerHolder*>(a_target);
                holder->SetGraphVariableFloat(RE::BSFixedString("staggerMagnitude"), s.meleeShoveMagnitude);
                holder->SetGraphVariableFloat(RE::BSFixedString("staggerDirection"), direction);
                staggered = stagger && a_target->PerformAction(stagger, nullptr);
            }
            const bool bumped = !staggered && !already && bump && a_target->PerformAction(bump, RE::PlayerCharacter::GetSingleton());
            if (staggered || bumped) aggression::Shoved(a_target);
            if (staggered || bumped) PainGrunt(a_target, "shoved");
            REX::INFO("melee: a shove on {:X} at {:.1f} m/s from heading {:.0f} deg, {:.2f} of a turn from its facing: {}{} ([Melee] bShove)", a_target->GetFormID(), a_speed / 70.0f,
                heading * 180.0f / std::numbers::pi_v<float>, direction,
                staggered ? "staggered" : already ? "staggered already" : bumped ? "bumped, the stagger refused" : !stagger ? "no ActionStaggerStart" : "refused",
                likeGame ? std::format(", the game's stagger at level {} (iShoveStagger)", s.meleeShoveStagger) : std::format(", magnitude {:.2f} (fShoveMagnitude)", s.meleeShoveMagnitude));
        }
        // any thread may call PainGrunt
        std::mutex g_gruntMutex;
        Cooldowns  g_grunts;
        struct Said { std::uint32_t id = 0; float at = 0; bool grunt = true; };
        std::vector<Said> g_saidLog;

        float     g_scale = 1;     // during LandBlow
        bool      g_power = false; // during LandBlow
        float     g_damage = 0;
        bool      g_blowInstanceData = false;
        float     g_blowFromGame = 0;
        // the race's unarmed weapon, as the game makes a blow with nothing equipped (UnarmedHuman 000C2C27 for the player)
        bool      g_heldPunch = false;
        // a stab damages once: who it was in can't be struck until the blade clears them, a second at most
        std::uint32_t g_stuckIn = 0;
        bool          g_stuckWas = false;
        float         g_clearUntil = -1;

        // filled because the game's melee leaves it empty, and a killing blow picks the body part nearest the world's origin
        struct Contact
        {
            bool    have = false;
            m::Vec3 point{}, normal{}, velocity{};
            bool    first = false;
        };
        Contact   g_contact;

        struct PendingStab
        {
            std::uint32_t target = 0;
            float         scale = 1;
            Contact       contact;
            float         at = 0;
            bool          power = false;
        };
        std::optional<PendingStab> g_pendingStab;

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

        // attack data flags: bit 2 is a power attack, bit 1 a bash
        RE::BGSAttackData* PowerAttackData(RE::Actor* a_actor)
        {
            static RE::TESRace* s_race = nullptr;
            static std::string  s_want;
            static RE::BGSAttackData* s_data = nullptr;
            const auto& s = GetSettings();
            auto* const race = a_actor ? a_actor->race : nullptr;
            if (!race) return nullptr;
            if (race == s_race && s_want == s.meleePowerAttackEvent) return s_data;
            s_race = race;
            s_want = s.meleePowerAttackEvent;
            s_data = nullptr;
            const RE::BGSAttackDataMap* map = race->attackDataMap.get();
            if (map && map->attackDataMap.empty() && map->defaultDataRace && map->defaultDataRace->attackDataMap) map = map->defaultDataRace->attackDataMap.get();
            std::vector<std::pair<std::string, RE::BGSAttackData*>> powers;
            if (map)
                for (const auto& entry : map->attackDataMap) {
                    const auto& name = entry.first;
                    const auto& data = entry.second;
                    if (!data) continue;
                    const auto flags = data->data.flags;
                    if (s.meleeLog)
                        REX::INFO("melee: {:08X}'s attack data '{}': flags {:X}, damage x{:.2f}, action points x{:.2f}, stagger {}", race->GetFormID(), name.c_str(), flags,
                            data->data.damageMult, data->data.actionPointsMult, data->data.staggerOffset);
                    if ((flags & 4) && !(flags & 2)) powers.emplace_back(name.c_str(), data.get());
                }
            std::ranges::sort(powers, {}, &decltype(powers)::value_type::first);
            for (const auto& [name, data] : powers)
                if (_stricmp(name.c_str(), s_want.c_str()) == 0) { s_data = data; break; }
            if (!s_data && !powers.empty()) {
                if (!s_want.empty()) REX::WARN("melee: {:08X} has no power attack '{}': the first by name instead ([Melee] sPowerAttackEvent)", race->GetFormID(), s_want);
                s_data = powers.front().second;
            }
            if (s_data) {
                const auto it = std::ranges::find(powers, s_data, &decltype(powers)::value_type::second);
                REX::INFO("melee: a power attack is {:08X}'s '{}' (damage x{:.2f}, stagger {}), of {} power attacks ([Melee] bTriggerPowerAttack)", race->GetFormID(), it->first,
                    s_data->data.damageMult, s_data->data.staggerOffset, powers.size());
            } else {
                REX::WARN("melee: {:08X} has no power attack: [Melee] bTriggerPowerAttack does nothing", race->GetFormID());
            }
            return s_data;
        }

        RE::BGSObjectInstance EquippedWeapon(RE::Actor* a_actor)
        {
            auto* const process = a_actor ? a_actor->currentProcess : nullptr;
            auto* const data = process ? process->middleHigh : nullptr;
            if (!data) return { nullptr, nullptr };
            RE::BSAutoLock lock{ data->equippedItemsLock };
            for (const auto& item : data->equippedItems)
                if (item.item.object && item.item.object->GetFormType() == RE::ENUM_FORM_ID::kWEAP) return item.item;
            return { nullptr, nullptr };
        }

        // as the game's attack at 0x140cec656: refused short of the cost, which is GetAttackActionPointsCost at 0x1406cbca0
        bool PowerUp(RE::Actor* a_attacker, RE::HitData* a_hit, float& a_cost)
        {
            auto* const data = PowerAttackData(a_attacker);
            auto* const avs = RE::ActorValue::GetSingleton();
            auto* const apInfo = avs ? avs->actionPoints : nullptr;
            if (!data || !apInfo) return false;
            auto* const owner = static_cast<RE::ActorValueOwner*>(a_attacker);
            if (reinterpret_cast<std::byte*>(owner) - reinterpret_cast<std::byte*>(a_attacker) != 0x58) return false;   // where the game's calls take it
            RE::BGSObjectInstance weapon = EquippedWeapon(a_attacker);
            using Cost_t = float (*)(RE::ActorValueOwner*, RE::BGSAttackData*, RE::BGSObjectInstance*);
            static REL::Relocation<Cost_t> cost{ REL::ID{ 2209015 } };
            a_cost = cost(owner, data, &weapon);
            const float ap = owner->GetActorValue(*apInfo);
            if (a_cost > 0 && (ap <= 0 || ap < a_cost)) {
                static REL::Relocation<void (*)(RE::ActorValueInfo*)> warn{ REL::ID{ 2222449 } };   // the HUD's warning on that meter
                warn(apInfo);
                REX::INFO("melee: not a power attack: {:.1f} action points of the {:.1f} it costs ([Melee] bTriggerPowerAttack)", ap, a_cost);
                return false;
            }
            a_hit->attackData = RE::NiPointer<RE::BGSAttackData>(data);
            return true;
        }

        // hooked so the blow's damage can go by the swing's speed
        using InitMelee_t = void(RE::HitData*, RE::Actor*, RE::Actor*, void*, std::uint64_t, std::uint8_t);
        REL::THook<InitMelee_t>* g_initHook = nullptr;
        using CritDamage_t = float(RE::HitData*);
        REL::THook<CritDamage_t>* g_critDamageHook = nullptr;
        bool g_blowCrit = false;   // during the setup of a blow that has the armed critical

        // raw, as the library keeps DamageImpactData's members private: location at 00, normal 10, velocity 20 in HitData
        void PutContact(RE::HitData* a_hit)
        {
            auto* const impact = reinterpret_cast<float*>(a_hit);
            const auto put = [&](int a_at, const m::Vec3& a_v) { impact[a_at] = a_v.x; impact[a_at + 1] = a_v.y; impact[a_at + 2] = a_v.z; };
            put(0, g_contact.point);
            put(4, g_contact.normal);
            put(8, g_contact.velocity);
        }

        // limb at +D0, not CommonLib's D4, as 0x140c92bd0 under DoHitMe reads it; set via limb finder 2236863
        std::int32_t LimbOf(const RE::HitData* a_hit) { return *reinterpret_cast<const std::int32_t*>(reinterpret_cast<const std::byte*>(a_hit) + 0xD0); }

        // limb finder's eye pick missed every NPC tried, falling back near the attacker, so both move to the contact
        bool g_eyeAtContact = false;
        constexpr float kEyeBack = 24.0f;
        constexpr float kHavokPerUnit = havok::kPerUnit;   // the finder scales its point by it
        using EyeVector_t = void(const RE::Actor*, RE::NiPoint3&, RE::NiPoint3&, bool);

        void HookedEyeVector(const RE::Actor* a_actor, RE::NiPoint3& a_origin, RE::NiPoint3& a_direction, bool a_cameraOffset)
        {
            const auto* const vtable = *reinterpret_cast<EyeVector_t* const* const*>(a_actor);
            vtable[0xE7](a_actor, a_origin, a_direction, a_cameraOffset);
            if (!g_eyeAtContact || m::Length(g_contact.normal) < 0.5f) return;
            const m::Vec3 along = m::Scale(g_contact.normal, -1.0f);   // the normal is against the swing
            const m::Vec3 from = m::Sub(g_contact.point, m::Scale(along, kEyeBack));
            if (GetSettings().meleeLog) {
                REX::INFO("melee: the limb finder looks from ({:.1f} {:.1f} {:.1f}) along ({:.2f} {:.2f} {:.2f}), not from the eye at ({:.1f} {:.1f} {:.1f}) along ({:.2f} {:.2f} {:.2f})",
                    from.x, from.y, from.z, along.x, along.y, along.z, a_origin.x, a_origin.y, a_origin.z, a_direction.x, a_direction.y, a_direction.z);
            }
            a_origin = { from.x, from.y, from.z };
            a_direction = { along.x, along.y, along.z };
        }

        // the limb finder's calls: pick 0x140e47570 at +0x54D, nearest node 0x1406ad670 at +0x727, node to limb 0x140c87e40 at +0x752
        using FinderPick_t = RE::NiAVObject*(RE::NiAVObject*, RE::NiPoint3*, RE::NiPoint3*, float*, bool);
        using FinderNearest_t = RE::NiAVObject*(RE::NiAVObject*, const float*, std::uint32_t);
        using FinderLimb_t = std::int32_t(RE::Actor*, RE::NiAVObject*);
        REL::THook<FinderPick_t>*    g_finderPick = nullptr;
        REL::THook<FinderNearest_t>* g_finderNearest = nullptr;
        REL::THook<FinderLimb_t>*    g_finderLimb = nullptr;

        RE::NiAVObject* HookedFinderPick(RE::NiAVObject* a_root, RE::NiPoint3* a_origin, RE::NiPoint3* a_direction, float* a_reach, bool a_flag)
        {
            const float reach = a_reach ? *a_reach : 0;
            auto* const found = (*g_finderPick)(a_root, a_origin, a_direction, a_reach, a_flag);
            REX::INFO("melee: the limb finder's pick into '{}' from ({:.1f} {:.1f} {:.1f}), {:.0f} units, finds '{}' at {:.1f}", a_root ? a_root->name.c_str() : "nothing",
                a_origin ? a_origin->x : 0, a_origin ? a_origin->y : 0, a_origin ? a_origin->z : 0, reach, found ? found->name.c_str() : "nothing", a_reach ? *a_reach : 0);
            return found;
        }

        RE::NiAVObject* HookedFinderNearest(RE::NiAVObject* a_root, const float* a_point, std::uint32_t a_flag)
        {
            alignas(16) float point[4]{};
            if (g_eyeAtContact && a_point) {
                std::memcpy(point, a_point, sizeof(point));
                point[0] = g_contact.point.x * kHavokPerUnit;
                point[1] = g_contact.point.y * kHavokPerUnit;
                point[2] = g_contact.point.z * kHavokPerUnit;
                a_point = point;
            }
            auto* const found = (*g_finderNearest)(a_root, a_point, a_flag);
            if (!GetSettings().meleeLog) return found;
            REX::INFO("melee: the limb finder's nearest node in '{}' to ({:.1f} {:.1f} {:.1f}) is '{}'", a_root ? a_root->name.c_str() : "nothing",
                a_point ? a_point[0] : 0, a_point ? a_point[1] : 0, a_point ? a_point[2] : 0, found ? found->name.c_str() : "nothing");
            return found;
        }

        std::int32_t HookedFinderLimb(RE::Actor* a_actor, RE::NiAVObject* a_node)
        {
            const auto limb = (*g_finderLimb)(a_actor, a_node);
            REX::INFO("melee: the limb finder makes '{}' limb {}", a_node ? a_node->name.c_str() : "nothing", limb);
            return limb;
        }

        // the game makes a critical from luck, a marked projectile or a VATS order; an armed blow shows it one
        float HookedCritDamage(RE::HitData* a_hit)
        {
            if (!std::exchange(g_blowCrit, false) || !a_hit) return (*g_critDamageHook)(a_hit);
            alignas(RE::VATSCommand) static std::byte s_order[sizeof(RE::VATSCommand)]{};   // the function reads only its flags2
            auto* const order = reinterpret_cast<RE::VATSCommand*>(s_order);
            order->flags2.criticalAttack = 1;
            static_assert(sizeof(a_hit->VATSCommand) == sizeof(order));
            std::array<std::byte, sizeof(order)> was{};
            std::memcpy(was.data(), &a_hit->VATSCommand, sizeof(order));
            std::memcpy(static_cast<void*>(&a_hit->VATSCommand), &order, sizeof(order));
            const float extra = (*g_critDamageHook)(a_hit);
            std::memcpy(static_cast<void*>(&a_hit->VATSCommand), was.data(), sizeof(order));
            return extra;
        }

        void HookedInitMelee(RE::HitData* a_hit, RE::Actor* a_attacker, RE::Actor* a_target, void* a_weapon, std::uint64_t a_equip, std::uint8_t a_flag)
        {
            ++g_blowsMade;
            RE::BGSObjectInstance punch{ nullptr, nullptr };
            if (g_heldPunch && a_attacker && a_attacker->race && a_attacker->race->unarmedWeapon) {
                punch.object = a_attacker->race->unarmedWeapon;
                a_weapon = &punch;
            }
            g_blowWeapon = a_weapon ? static_cast<const RE::BGSObjectInstance*>(a_weapon)->object : nullptr;
            g_blowInstanceData = a_weapon && static_cast<const RE::BGSObjectInstance*>(a_weapon)->instanceData;
            const bool mine = a_attacker && a_attacker == RE::PlayerCharacter::GetSingleton();
            if (mine) g_blowInstance = a_weapon ? static_cast<const RE::BGSObjectInstance*>(a_weapon)->instanceData : nullptr;
            g_blowCrit = mine && a_hit && g_critDamageHook && vats::TakeCritForBlow();
            g_eyeAtContact = g_contact.have && g_contact.first;
            // the setup takes attack data only if the hit has none (0x140e36cee), then sets the power flag itself (0x140e3708f)
            float powerCost = 0;
            const bool power = g_power && a_hit && !a_hit->attackData && a_attacker == RE::PlayerCharacter::GetSingleton() && PowerUp(a_attacker, a_hit, powerCost);
            // stagger id 2209012, called at 0x140e3704f, reads the process's attack data, not the hit's; slot from id 2231102
            RE::NiPointer<RE::BGSAttackData>* slot = nullptr;
            RE::NiPointer<RE::BGSAttackData>  was;
            if (power && a_attacker->currentProcess && a_attacker->currentProcess->middleHigh) {
                static REL::Relocation<RE::NiPointer<RE::BGSAttackData>* (*)(RE::Actor*)> current{ REL::ID{ 2231102 } };
                slot = current(a_attacker);
                was = *slot;
                *slot = a_hit->attackData;
            }
            (*g_initHook)(a_hit, a_attacker, a_target, a_weapon, a_equip, a_flag);
            g_blowCrit = false;
            if (slot) *slot = was;
            g_eyeAtContact = false;
            if (power) {
                auto* const apInfo = RE::ActorValue::GetSingleton()->actionPoints;
                auto* const owner = static_cast<RE::ActorValueOwner*>(a_attacker);
                const float before = owner->GetActorValue(*apInfo);
                if (powerCost > 0) owner->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, *apInfo, -powerCost);
                REX::INFO("melee: a power attack: flags {:X} (power {}), {:.2f} of health from the game, stagger {} (+AC), {:.1f} action points of {:.1f}{} ([Melee] bTriggerPowerAttack)",
                    a_hit->flags.underlying(), (a_hit->flags.underlying() >> 17) & 1, a_hit->healthDamage, *reinterpret_cast<const std::int32_t*>(reinterpret_cast<const std::byte*>(a_hit) + 0xAC),
                    powerCost, before, slot ? "" : "; the process had no slot for its attack data, so no stagger from it");
            }
            const float fromGame = a_hit->healthDamage;
            g_blowFromGame = fromGame;
            if (g_scale != 1) {
                a_hit->healthDamage *= g_scale;
                a_hit->totalDamage *= g_scale;
                a_hit->physicalDamage *= g_scale;
            }
            g_damage = a_hit->totalDamage;
            // flag 1 is blocked, set in the hit's block step 2236862 at 0x140e38eb5
            if (a_target && a_target == RE::PlayerCharacter::GetSingleton()) {
                if (a_hit->flags.underlying() & 1) block::OnBlockedHit();
                else block::OnUnblockedHit(a_hit->totalDamage);
            }
            if (g_contact.have) PutContact(a_hit);
            if (GetSettings().meleeLog && a_attacker && a_target) {
                const auto* const health = RE::ActorValue::GetSingleton()->health;
                const auto atD4 = *reinterpret_cast<const std::int32_t*>(reinterpret_cast<const std::byte*>(a_hit) + 0xD4);
                // nonzero +0xAC keeps a blocking target from blocking the hit (re/text.asm 0x140e38ea7)
                const auto atAC = *reinterpret_cast<const std::int32_t*>(reinterpret_cast<const std::byte*>(a_hit) + 0xAC);
                // hit +50 is the attack data (0x140e3712d): event at +10, damage multiplier at +18; ammo at +80 (0x140e36d81)
                const auto* const attack = reinterpret_cast<const std::byte*>(a_hit->attackData.get());
                const auto* const event = attack ? reinterpret_cast<const RE::BSFixedString*>(attack + 0x10) : nullptr;
                REX::INFO("melee: {:X} strikes {:X}: the game makes it {:.2f} of health, {:.2f} of that lands, flags {:X}, limb {} (+D4 holds {}, +AC {}) with {:.2f} of limb damage; it has {:.1f}, facing {:.1f} deg; "
                    "equip index {}, flag {}, attack data '{}' times {:.2f}, ammo {:08X}",
                    a_attacker->GetFormID(), a_target->GetFormID(), fromGame, g_scale, a_hit->flags.underlying(), LimbOf(a_hit), atD4, atAC, a_hit->targetedLimbDamage,
                    health ? a_target->GetActorValue(*health) : 0, a_target->data.angle.z * 57.29578f, a_equip, a_flag, event ? event->c_str() : "none",
                    attack ? *reinterpret_cast<const float*>(attack + 0x18) : 0.0f, a_hit->ammo ? a_hit->ammo->GetFormID() : 0);
            }
        }

        struct LimbWatch
        {
            std::uint32_t form = 0;
            float         at = -1;
        };
        LimbWatch g_limbWatch;

        void LogLimbs(RE::Actor* a_actor, const char* a_when)
        {
            auto* const avs = RE::ActorValue::GetSingleton();
            if (!avs || !a_actor) return;
            const auto of = [&](RE::ActorValueInfo* a_av) { return a_av ? a_actor->GetActorValue(*a_av) : -1.0f; };
            REX::INFO("melee: {:X}'s limbs {}: head {:.1f}, torso {:.1f}, left arm {:.1f}, right arm {:.1f}, left leg {:.1f}, right leg {:.1f}; health {:.1f}", a_actor->GetFormID(), a_when,
                of(avs->perceptionCondition), of(avs->enduranceCondition), of(avs->leftAttackCondition), of(avs->rightAttackCondition), of(avs->leftMobiltyCondition),
                of(avs->rightMobilityCondition), of(avs->health));
        }

        void NearestNode(RE::NiAVObject* a_object, const m::Vec3& a_point, int a_depth, const RE::NiAVObject*& a_best, float& a_bestGap)
        {
            if (!a_object || a_depth < 0) return;
            const auto& t = a_object->world.translate;
            const float gap = m::Length(m::Sub(m::Vec3{ t.x, t.y, t.z }, a_point));
            auto* const node = a_object->IsNode();
            if (!node) return;   // a mesh's own place isn't where its part of the body is
            if (gap < a_bestGap && a_object->name.c_str() && *a_object->name.c_str()) { a_best = a_object; a_bestGap = gap; }
            for (auto& child : node->children) NearestNode(child.get(), a_point, a_depth - 1, a_best, a_bestGap);
        }

        std::string KeyOf(const RE::TESForm* a_form) { return hands::FormKey(a_form); }
        bool WeaponOnList(RE::Actor* a_me, const std::string& a_list)
        {
            const auto& list = a_list;
            if (list.empty()) return false;
            const auto listed = [&](const RE::BGSKeywordForm* a_keywords) {
                bool found = false;
                if (a_keywords) a_keywords->ForEachKeyword([&](RE::BGSKeyword* a_keyword) {
                    found = reload::OnKeys(list, KeyOf(a_keyword));
                    return found ? RE::BSContainer::ForEachResult::kStop : RE::BSContainer::ForEachResult::kContinue;
                });
                return found;
            };
            const auto w = equipped::First(a_me);
            return w && (reload::OnKeys(list, KeyOf(w.form)) || listed(w.form) || (w.instance && listed(w.instance->keywords)));
        }
        bool StabWeaponOut(RE::Actor* a_me) { return WeaponOnList(a_me, GetSettings().stabWeapons); }

        std::string WeaponNamed(RE::Actor* a_me)
        {
            const auto w = equipped::First(a_me);
            if (!w || !w.form) return "no weapon";
            return std::format("{} ({})", RE::TESFullName::GetFullName(*w.form), KeyOf(w.form));
        }

        std::atomic<bool> g_triggerWeapon{ false };   // read on the input thread

        RE::Actor* ActorHit(const rays::Hit& a_hit, RE::Actor* a_me)
        {
            if (!a_hit.hit || !a_hit.object) return nullptr;
            auto* const ref = RE::TESObjectREFR::FindReferenceFor3D(a_hit.object);
            auto* const actor = ref ? ref->As<RE::Actor>() : nullptr;
            return actor && actor != a_me && !actor->IsDead(true) ? actor : nullptr;
        }

        // the walking capsule stands up to 25 units off the body, so the ray goes on to a limb
        rays::Hit StrikeCast(const Segment& a_ray, RE::Actor* a_me)
        {
            const auto& s = GetSettings();
            const auto layer = static_cast<std::uint32_t>(s.meleeRayLayer);
            auto hit = rays::Cast(a_ray.a, a_ray.b, layer);
            if (!s.meleePastCapsule) return hit;
            for (int n = 0; n < 4; ++n) {   // 4: three people's capsules in one line at most
                auto* const target = ActorHit(hit, a_me);
                if (!target || hit.object != target->Get3D() || !softbody::HasLimbs(target)) return hit;
                const m::Vec3 rest = m::Sub(a_ray.b, hit.point);
                const float left = m::Length(rest);
                if (left < 1.0f) break;
                hit = rays::Cast(m::Add(hit.point, m::Scale(rest, 0.5f / left)), a_ray.b, layer);   // 0.5 units in, past its face
            }
            return {};
        }
    }

    void LetGoOf(RE::Actor* a_actor)
    {
        const auto& s = GetSettings();
        if (a_actor && s.meleeShove) g_shoves.Take(a_actor->GetFormID(), Now(), s.meleeShoveCooldownSeconds);
    }

    bool TriggerWeaponOut() { return g_triggerWeapon; }

    namespace
    {
        void HeldStrikes(RE::Actor* a_me, bool a_on, const m::Vec3& a_moved, const m::Vec3& a_pivot, float a_turned, float a_dt, float a_now, float a_slowest, float a_fastest)
        {
            const auto& s = GetSettings();
            for (int i = 0; i < 2; ++i) {
                auto& striker = g_heldStrikers[i];
                Segment seg;
                std::uint32_t held = 0;
                hands::Xform hand;
                if (!a_on || !grab::HeldLine(i, seg.a, seg.b, held) || !hands::WorldHand(i, hand)) {
                    striker.have = g_heldCarried[i].have = g_heldInHandSet[i] = false;
                    g_heldSince[i] = g_handPeakAt[i] = -1;
                    g_handPeak[i] = 0;
                    continue;
                }
                const Segment was = striker.was;
                const bool had = striker.have;
                striker.was = seg;
                striker.have = true;
                if (!had) continue;
                // not while coming into the hand: a caught thing's last stretch to the palm read as a 27 m/s swing
                if (g_heldSince[i] < 0) g_heldSince[i] = a_now;
                if (a_now - g_heldSince[i] < 0.3f) continue;
                const m::Mat3 back = m::Transpose(hand.r);
                if (!g_heldInHandSet[i]) {
                    g_heldInHand[i] = { m::Mul(back, m::Sub(seg.a, hand.t)), m::Mul(back, m::Sub(seg.b, hand.t)) };
                    g_heldInHandSet[i] = true;
                }
                const Segment inHand{ m::Add(m::Mul(hand.r, g_heldInHand[i].a), hand.t), m::Add(m::Mul(hand.r, g_heldInHand[i].b), hand.t) };
                auto& byHand = g_heldCarried[i];
                const Segment handWas = byHand.was;
                const bool handHad = byHand.have;
                byHand.was = inHand;
                byHand.have = true;
                if (!handHad) continue;
                const Segment carried = Carried(was, a_moved, a_pivot, a_turned);
                const float bodySpeed = TipSpeed(carried, seg, a_dt);
                const float handNow = TipSpeed(Carried(handWas, a_moved, a_pivot, a_turned), inHand, a_dt);
                if (handNow >= g_handPeak[i] || a_now - g_handPeakAt[i] > 0.1f) { g_handPeak[i] = handNow; g_handPeakAt[i] = a_now; }
                const float handSpeed = std::max(handNow, g_handPeak[i]);
                const float speed = std::min(bodySpeed, handSpeed);
                if (s.meleeLog && std::max(bodySpeed, handSpeed) >= a_slowest)
                    REX::INFO("melee: what hand {} holds ({:X}) swung at {:.1f} m/s, the hand carrying it at up to {:.1f} in the last 0.1 s, from ({:.1f} {:.1f} {:.1f}) to ({:.1f} {:.1f} {:.1f}) ([Grab] bHeldHits)", i, held,
                        bodySpeed / 70.0f, handSpeed / 70.0f, seg.a.x, seg.a.y, seg.a.z, seg.b.x, seg.b.y, seg.b.z);
                if (speed < a_slowest) continue;
                const Segment lines[] = { { Along(carried, 1), Along(seg, 1) }, { Along(carried, 0.6f), Along(seg, 0.6f) }, seg };
                for (const Segment& ray : lines) {
                    const auto hit = StrikeCast(ray, a_me);
                    auto* const target = ActorHit(hit, a_me);
                    if (s.meleeLog && hit.hit)
                        REX::INFO("melee: held ray {} ended on layer {} at ({:.1f} {:.1f} {:.1f}), '{}'{}", &ray - lines, hit.layer, hit.point.x, hit.point.y, hit.point.z,
                            hit.object ? hit.object->name.c_str() : "nothing", target ? " on someone" : "");
                    if (!target || target->GetFormID() == held) continue;
                    if (!g_cooldowns.Take(target->GetFormID(), a_now, s.meleeCooldownSeconds)) continue;
                    const auto* const health = RE::ActorValue::GetSingleton()->health;
                    const float before = health ? target->GetActorValue(*health) : 0;
                    g_scale = DamageScale(speed, a_slowest, a_fastest, s.meleeDamageAtSlowest, s.meleeDamageAtFastest);
                    const m::Vec3 tip = m::Sub(seg.b, carried.b);
                    const float tipLength = m::Length(tip);
                    g_contact = { s.meleeImpactAtContact || s.meleeLimbAtContact, hit.point, tipLength > 1e-4f ? m::Scale(tip, -1.0f / tipLength) : m::Vec3{},
                        a_dt > 1e-5f ? m::Scale(tip, 1.0f / a_dt) : m::Vec3{}, s.meleeLimbAtContact };
                    g_damage = 0;
                    const std::uint32_t made = g_blowsMade;
                    g_heldPunch = s.grabHeldHitsAsPunch;
                    LandBlow(a_me, target);
                    g_heldPunch = false;
                    if (g_blowsMade == made)
                        REX::INFO("melee: the game made no blow of it on {:X}: a ghost {}, its flags {:X} ([Grab] bHeldHits)", target->GetFormID(), target->GetGhost(), target->formFlags);
                    softbody::Struck(target, hit.body, hit.point, tipLength > 1e-4f ? m::Scale(tip, 1.0f / tipLength) : m::Vec3{}, g_damage);
                    const RE::TESForm* const with = g_blowsMade != made ? g_blowWeapon : nullptr;
                    const RE::TESForm* const equipped = EquippedWeapon(a_me).object;
                    REX::INFO("melee: a blow with what hand {} holds ({:X}) on {:X} at {:.1f} m/s, {:.2f} of the damage, the weapon '{}' {:08X} {}, the game's blow made as '{}' {:08X} ({}), "
                        "{:.2f} health from the game before the scale; it had {:.1f} health, which the game takes off later ([Grab] bHeldHits, bHeldHitsAsPunch {})",
                        i, held, target->GetFormID(), speed / 70.0f, g_scale, equipped ? RE::TESFullName::GetFullName(*equipped) : std::string_view{ "none" }, equipped ? equipped->GetFormID() : 0,
                        a_me->GetWeaponMagicDrawn() ? "out" : "put away", with ? RE::TESFullName::GetFullName(*with) : std::string_view{ "none" }, with ? with->GetFormID() : 0,
                        g_blowInstanceData ? "its instance data" : "no instance data", g_blowFromGame, before, s.grabHeldHitsAsPunch ? 1 : 0);
                    g_scale = 1;
                    g_contact.have = false;
                    g_limbWatch = { target->GetFormID(), a_now + 0.5f };   // 0.5 s later, when the game has applied the blow
                    if (auto* const headset = GetHeadset()) headset->Haptic(i, s.meleeHapticSeconds, s.meleeHapticStrength);
                    break;
                }
            }
        }
    }

    void Update()
    {
        const auto& s = GetSettings();
        auto* const me = RE::PlayerCharacter::GetSingleton();
        {
            std::scoped_lock lock(g_gruntMutex);
            for (auto it = g_saidLog.begin(); it != g_saidLog.end();) {
                if (Now() - it->at < 0.5f) { ++it; continue; }
                auto* const who = RE::TESForm::GetFormByID<RE::Actor>(it->id);
                REX::INFO("melee: {:08X} 0.5 s after {}: {} ([Melee] bPainGrunts)", it->id, it->grunt ? "its grunt" : "it was handled, with no grunt",
                    !who ? "gone" : who->IsTalking() ? "talking" : "not talking");
                it = g_saidLog.erase(it);
            }
        }
        const auto reset = [] { g_shoveTips[0].clear(); g_shoveTips[1].clear(); g_pivotHave = false; g_strikers[0].have = g_strikers[1].have = g_heldStrikers[0].have = g_heldStrikers[1].have = g_heldCarried[0].have = g_heldCarried[1].have = g_heldInHandSet[0] = g_heldInHandSet[1] = false;
            g_heldSince[0] = g_heldSince[1] = g_handPeakAt[0] = g_handPeakAt[1] = -1; g_handPeak[0] = g_handPeak[1] = 0; };
        {
            // on the game's thread, for the input thread's TriggerWeaponOut
            const bool on = s.meleeEnabled && !g_gameLoading && me && me->GetWeaponMagicDrawn() && WeaponOnList(me, s.meleeTriggerWeapons);
            if (on != g_triggerWeapon.exchange(on))
                REX::INFO("melee: the drawn weapon {} on [Melee] sTriggerWeapons: the trigger {} the game", on ? "is" : "is no longer", on ? "goes to" : "is kept from");
        }
        if (me && (g_triggerWeapon || s.meleeLog)) {
            static int s_state = -1;
            if (const int state = static_cast<int>(me->meleeAttackState); state != s_state) {
                s_state = state;
                REX::INFO("melee: the game's melee attack state is {}", state);
            }
        }
        const bool heldHits = s.grabHeldHits && !g_gameLoading && me && !throwing::Active() && (grab::Holding(0) || grab::Holding(1));
        const bool weaponHits = s.meleeEnabled && !g_gameLoading && me && me->GetWeaponMagicDrawn() && !throwing::Active();
        const bool shoves = s.meleeShove && s.meleeEnabled && !g_gameLoading && me && !me->GetWeaponMagicDrawn() && !throwing::Active();
        if (!weaponHits && !heldHits && !shoves) { reset(); return; }
        if (!weaponHits && !shoves) g_strikers[0].have = g_strikers[1].have = false;

        static auto s_last = std::chrono::steady_clock::now();
        const auto clock = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(clock - s_last).count();
        const float now = std::chrono::duration<float>(clock - g_start).count();
        s_last = clock;

        if (g_limbWatch.form && now >= g_limbWatch.at) {
            if (auto* const watched = RE::TESForm::GetFormByID<RE::Actor>(g_limbWatch.form)) LogLimbs(watched, "half a second after");
            g_limbWatch.form = 0;
        }

        const m::Vec3 player{ me->data.location.x, me->data.location.y, me->data.location.z };
        const m::Vec3 moved = m::Sub(player, g_playerWas);
        g_playerWas = player;

        // a change in yaw less heading is a stick or snap turn, never a head turn
        const float turn = PlayYaw() - PlayHeading();
        const float turned = std::remainder(turn - g_turnWas, 2 * std::numbers::pi_v<float>);
        g_turnWas = turn;
        auto* const camera = RE::PlayerCamera::GetSingleton();
        auto* const root = camera ? camera->cameraRoot.get() : nullptr;
        if (!root) { reset(); return; }
        // with [Physics] bHandsAtView, turns take the segments round the headset's root, not the game's
        const m::Vec3 pivot = m::Add({ root->world.translate.x, root->world.translate.y, root->world.translate.z }, hands::ViewShift());
        const m::Vec3 rootMoved = g_pivotHave ? m::Sub(pivot, g_pivotWas) : m::Vec3{};
        g_pivotWas = pivot;
        g_pivotHave = true;

        Segment now_[2];
        bool    on[2]{};
        bool    fists = false;
        bool    shoving = false;
        hands::Xform frame;
        hands::WeaponLine line;
        if (!weaponHits) {
            if (shoves) {
                fists = shoving = true;
                for (int i = 0; i < 2; ++i) {
                    hands::Xform hand;
                    if (!hands::WorldHand(i, hand) || grab::Holding(i) || grab::Dragging(i)) continue;
                    on[i] = true;
                    now_[i] = { hand.t, hands::Apply(hand, { s.physicsHandLength, 0, 0 }) };
                }
            }
        } else if (hands::WorldWeapon(frame, line)) {
            if (!hands::GunOut() || s.meleeGunBash) {
                on[1] = true;
                now_[1] = { hands::Apply(frame, line.a), hands::Apply(frame, line.b) };
            }
        } else if (s.meleeFists && !line.any) {
            fists = true;
            for (int i = 0; i < 2; ++i) {
                hands::Xform hand;
                if (!hands::WorldHand(i, hand)) continue;
                if (heldHits && grab::Holding(i)) continue;   // [Grab] bHeldHits: what it holds strikes instead
                on[i] = true;
                now_[i] = { hand.t, hands::Apply(hand, { s.physicsHandLength, 0, 0 }) };
            }
        }

        if (s.meleeLog && on[1]) {
            static float s_saidAt = -1;
            if (now - s_saidAt >= 1.0f) {
                s_saidAt = now;
                const m::Vec3 way = m::Normalized(m::Sub(now_[1].b, now_[1].a));
                REX::INFO("melee: the weapon's line from ({:.1f} {:.1f} {:.1f}) to ({:.1f} {:.1f} {:.1f}), pointing ({:.2f} {:.2f} {:.2f}){}", now_[1].a.x, now_[1].a.y, now_[1].a.z,
                    now_[1].b.x, now_[1].b.y, now_[1].b.z, way.x, way.y, way.z, hands::BladeStuck() ? "; a blade's stuck" : "");
            }
        }
        // a line measured afresh jumps: that isn't a swing
        static std::uint32_t s_serial = 0;
        if (line.serial != s_serial) { s_serial = line.serial; g_strikers[0].have = g_strikers[1].have = false; }

        if (g_pendingStab) {
            const auto p = *g_pendingStab;
            const float share = hands::BladeDepthShare();
            auto* const target = RE::TESForm::GetFormByID<RE::Actor>(p.target);
            if (target && share >= s.stabDamageDepth) {
                g_pendingStab.reset();
                const auto* const health = RE::ActorValue::GetSingleton()->health;
                const float before = health ? target->GetActorValue(*health) : 0;
                g_scale = p.scale;
                g_power = p.power;
                g_contact = p.contact;
                g_damage = 0;
                LandBlow(me, target);
                g_scale = 1;
                g_power = false;
                g_contact.have = false;
                REX::INFO("melee: the stab's blow on {:X}, the blade {:.2f} of its most in, {:.2f} s after it met them ([Melee] fStabDamageDepth {:.2f}); it had {:.1f} health",
                    p.target, share, now - p.at, s.stabDamageDepth, before);
            } else if (!target || (!hands::BladeStuck() && now - p.at > 0.25f)) {
                g_pendingStab.reset();
                REX::INFO("melee: no blow from the stab on {:X}: the blade came out {:.2f} s after it met them, short of fStabDamageDepth {:.2f}", p.target, now - p.at, s.stabDamageDepth);
            }
        }

        if (const bool stuck = hands::BladeStuck(); stuck != g_stuckWas) {
            g_stuckWas = stuck;
            if (!stuck && g_stuckIn) g_clearUntil = now + 1.0f;
        }
        if (g_clearUntil >= 0) {
            RE::Actor* still = nullptr;
            if (on[1]) still = ActorHit(rays::Cast(now_[1].a, now_[1].b, static_cast<std::uint32_t>(s.meleeRayLayer)), me);
            if (!still || still->GetFormID() != g_stuckIn || now > g_clearUntil) {
                if (s.meleeLog) REX::INFO("melee: the blade's clear of {:X}{}", g_stuckIn, now > g_clearUntil ? ", a second after it was let go" : "");
                g_clearUntil = -1;
                g_stuckIn = 0;
            }
        }

        const float slowest = s.meleeSlowestMetres * 70.0f, fastest = s.meleeFastestMetres * 70.0f;
        for (int i = 0; i < 2; ++i) {
            auto& striker = g_strikers[i];
            auto& tips = g_shoveTips[i];
            if (!on[i] || (i == 1 && hands::BladeStuck())) { striker.have = false; tips.clear(); continue; }
            float shoveSpeed = 0;
            m::Vec3 shoveWay{};
            if (!shoving) tips.clear();
            else {
                for (auto& tip : tips) {
                    tip.at = Carried({ tip.at, tip.at }, rootMoved, pivot, turned).b;
                    tip.age += dt;
                }
                while (tips.size() >= 2 && tips[1].age >= kShoveWindowSeconds) tips.pop_front();   // the oldest is the one just past the window
                if (!tips.empty()) {
                    shoveWay = m::Sub(now_[i].b, tips.front().at);
                    shoveSpeed = m::Length(shoveWay) / std::max(tips.front().age, kShoveWindowSeconds);
                }
                tips.push_back({ now_[i].b, 0 });
                if (tips.size() > kShoveTipsMost) tips.pop_front();
            }
            const Segment was = striker.was;
            const bool had = striker.have;
            striker.was = now_[i];
            striker.have = true;
            if (!had) continue;
            const Segment carried = Carried(was, moved, pivot, turned);
            const float speed = shoving ? shoveSpeed : TipSpeed(carried, now_[i], dt);
            // a gun's muzzle is far from the wrist, so a mere flick of it is past fSlowestMetresPerSecond
            const bool gun = !fists && i == 1 && hands::GunOut();
            const float least = shoving ? s.meleeShoveMetresPerSecond * 70.0f : gun ? std::max(slowest, s.meleeGunBashSlowestMetres * 70.0f) : slowest;
            const bool logThrusts = s.stab && s.stabLogThrusts && i == 1 && !shoving && !fists && !gun && line.any;
            if (speed < least) {
                if (logThrusts && speed >= 0.2f * 70.0f) {
                    const auto touch = StrikeCast(now_[i], me);
                    if (auto* const target = ActorHit(touch, me); target && g_thrustLogs.Take(target->GetFormID(), now, 1.0f) && StabWeaponOut(me)) {
                        REX::INFO("melee: thrust check: {} touches {:X} at {:.2f} m/s, under the {:.2f} a hit takes ([Melee] fSlowestMetresPerSecond): no hit. "
                                  "Its tip moved {:.0f} degrees off the blade's way, its hilt {:.0f}",
                            WeaponNamed(me), target->GetFormID(), speed / 70.0f, least / 70.0f, stab::ThrustDegrees(carried.b, now_[i].a, now_[i].b),
                            stab::ThrustDegrees(carried.a, now_[i].a, now_[i].b, true));
                    }
                }
                continue;
            }

            const Segment lines[] = { { Along(carried, 1), Along(now_[i], 1) }, { Along(carried, 0.6f), Along(now_[i], 0.6f) }, now_[i] };
            for (const Segment& ray : lines) {
                const auto hit = shoving ? rays::Cast(ray.a, ray.b, static_cast<std::uint32_t>(s.meleeRayLayer)) : StrikeCast(ray, me);
                auto* const target = ActorHit(hit, me);
                if (s.meleeLog && hit.hit) {
                    REX::INFO("melee: ray {} ended on layer {} at ({:.1f} {:.1f} {:.1f}), fraction {:.2f}, normal ({:.2f} {:.2f} {:.2f}), '{}'{}", &ray - lines, hit.layer, hit.point.x, hit.point.y, hit.point.z, hit.fraction, hit.normal.x, hit.normal.y, hit.normal.z,
                        hit.object ? hit.object->name.c_str() : "nothing", target ? " on someone" : "");
                }
                if (!target) continue;
                if (shoving) {
                    const char* const why = softbody::WhyNotShoved(target);
                    if (why && s.meleeLog && g_shoveLogs.Take(target->GetFormID(), now, s.meleeShoveCooldownSeconds))
                        REX::INFO("melee: no shove on {:X}: {}", target->GetFormID(), why);
                    if (!why && g_shoves.Take(target->GetFormID(), now, s.meleeShoveCooldownSeconds)) {
                        auto* const avs = RE::ActorValue::GetSingleton();
                        const float points = avs && avs->actionPoints ? me->GetActorValue(*avs->actionPoints) : 0;
                        if (s.meleeShoveActionPoints > 0 && points < s.meleeShoveActionPoints) {
                            REX::INFO("melee: no shove on {:X}: {:.1f} action points of the {:.1f} it takes ([Melee] fShoveActionPoints)", target->GetFormID(), points, s.meleeShoveActionPoints);
                        } else {
                            if (s.meleeShoveActionPoints > 0) me->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, *avs->actionPoints, -s.meleeShoveActionPoints);
                            Shove(target, shoveWay, speed);
                        }
                        if (auto* const headset = GetHeadset()) headset->Haptic(i, s.meleeHapticSeconds, s.meleeHapticStrength * 0.5f);
                    }
                    break;
                }
                if (i == 1 && g_clearUntil >= 0 && target->GetFormID() == g_stuckIn) {
                    if (s.meleeLog || (logThrusts && g_thrustLogs.Take(target->GetFormID(), now, 1.0f)))
                        REX::INFO("melee: no blow on {:X}: the blade's coming out of them (a stab's blade strikes them again once it's clear of them)", target->GetFormID());
                    continue;
                }
                if (!g_cooldowns.Take(target->GetFormID(), now, s.meleeCooldownSeconds)) {
                    if (logThrusts && g_thrustLogs.Take(target->GetFormID(), now, s.meleeCooldownSeconds)) {
                        REX::INFO("melee: thrust check: {} meets {:X} again at {:.2f} m/s within {:.2f} s of a hit on them ([Melee] fCooldownSeconds): no hit. "
                                  "Its tip moved {:.0f} degrees off the blade's way, its hilt {:.0f}",
                            WeaponNamed(me), target->GetFormID(), speed / 70.0f, s.meleeCooldownSeconds, stab::ThrustDegrees(carried.b, now_[i].a, now_[i].b),
                            stab::ThrustDegrees(carried.a, now_[i].a, now_[i].b, true));
                    }
                    continue;
                }
                // the hilt too, as a wrist turn moves a long blade's tip across its way; a near-still hilt can't judge
                const float hiltSpeed = dt > 1e-5f ? m::Length(m::Sub(now_[i].a, carried.a)) / dt / 70.0f : 0;
                const bool hiltMoves = hiltSpeed >= s.stabHiltLeastSpeed;
                // a push, not a slash's swing round the hand: four slashes stuck in when only the hilt's way was judged
                constexpr float kTurnRadius = 30.0f;
                const bool tipThrust = stab::IsThrust(carried.b, now_[i].a, now_[i].b, s.stabConeDegrees);
                const bool thrust = tipThrust ||
                                    (s.stabByHilt && hiltMoves && stab::IsPush(carried.a, carried.b, now_[i].a, now_[i].b, s.stabHiltConeDegrees, s.stabHiltMostTurn, kTurnRadius));
                const bool listed = s.stab && i == 1 && line.any && StabWeaponOut(me);
                const bool stabbing = listed && thrust;
                if (logThrusts) {
                    const float tipDegrees = stab::ThrustDegrees(carried.b, now_[i].a, now_[i].b);
                    const float hiltDegrees = stab::ThrustDegrees(carried.a, now_[i].a, now_[i].b, true);
                    const float turnShare = stab::TurnShare(carried.a, carried.b, now_[i].a, now_[i].b, kTurnRadius);
                    std::string why;
                    if (!thrust) {
                        why += ", the tip's move past fStabConeDegrees";
                        if (s.stabByHilt) {
                            if (!hiltMoves) why += std::format(", the hilt's under fStabHiltLeastMetresPerSecond {:.2f}", s.stabHiltLeastSpeed);
                            else if (hiltDegrees > s.stabHiltConeDegrees) why += ", the hilt's past fStabHiltConeDegrees";
                            else why += ", the tip turning past fStabHiltMostTurn";
                        }
                    }
                    if (!listed) why += ", the weapon not on sStabWeapons";
                    REX::INFO("melee: thrust check: {} on {:X}, ray {}: {}. The tip moved {:.0f} degrees off the blade's way at {:.2f} m/s, the hilt {:.0f} at {:.2f} m/s, "
                              "the tip turning {:.2f} times the hilt's move (fStabConeDegrees {:.0f}, bStabByHilt {}, fStabHiltConeDegrees {:.0f}, fStabHiltMostTurn {:.2f}); "
                              "the blade {:.0f} units{}",
                        WeaponNamed(me), target->GetFormID(), &ray - lines,
                        stabbing ? std::string(tipThrust ? "a stab, the tip's thrust" : "a stab, the hilt's push") : "a blow" + why, tipDegrees, speed / 70.0f, hiltDegrees,
                        hiltSpeed, turnShare, s.stabConeDegrees, s.stabByHilt ? 1 : 0, s.stabHiltConeDegrees, s.stabHiltMostTurn, m::Length(m::Sub(now_[i].b, now_[i].a)),
                        listed ? ", on sStabWeapons" : "");
                }

                const auto* const health = RE::ActorValue::GetSingleton()->health;
                const float before = health ? target->GetActorValue(*health) : 0;
                g_scale = DamageScale(speed, slowest, fastest, s.meleeDamageAtSlowest, s.meleeDamageAtFastest);
                // not a gun bash, whose trigger fires; not on sTriggerWeapons, or every touch while revving a Ripper would power attack
                if (s.meleeTriggerPowerAttack && !s.meleeTrigger && !(!fists && g_triggerWeapon) && (fists || hands::SwungOut())) {
                    const int hand = fists ? i : s.gunHand;
                    g_power = GetLatestFrame().hand[hand].trigger >= s.meleePowerAttackTrigger;
                }
                const m::Vec3 tip = m::Sub(now_[i].b, carried.b);
                const float tipLength = m::Length(tip);
                g_contact = { s.meleeImpactAtContact || s.meleeLimbAtContact, hit.point, tipLength > 1e-4f ? m::Scale(tip, -1.0f / tipLength) : m::Vec3{}, dt > 1e-5f ? m::Scale(tip, 1.0f / dt) : m::Vec3{},
                    s.meleeLimbAtContact };
                if (s.meleeLog) {
                    const RE::NiAVObject* nearest = nullptr;
                    float gap = 1e9f;
                    NearestNode(target->Get3D(), hit.point, 64, nearest, gap);
                    REX::INFO("melee: the blow lands on '{}' at ({:.1f} {:.1f} {:.1f}), {:.1f} above its feet; the nearest node '{}', {:.1f} away", hit.object ? hit.object->name.c_str() : "nothing",
                        hit.point.x, hit.point.y, hit.point.z, hit.point.z - target->data.location.z, nearest ? nearest->name.c_str() : "none", gap);
                    LogLimbs(target, "before the blow");
                    g_limbWatch = { target->GetFormID(), now + 0.5f };
                }
                g_damage = 0;
                const bool waits = stabbing && s.stabDamageDepth > 0;
                if (waits) g_pendingStab = PendingStab{ target->GetFormID(), g_scale, g_contact, now, g_power };
                else LandBlow(me, target);
                if (!stabbing || s.stabPush) softbody::Struck(target, hit.body, hit.point, tipLength > 1e-4f ? m::Scale(tip, 1.0f / tipLength) : m::Vec3{}, g_damage);
                REX::INFO("melee: a {} on {:X} at {:.1f} m/s, {:.2f} of the damage{}{}; it had {:.1f} health", stabbing ? "stab" : "blow", target->GetFormID(), speed / 70.0f, g_scale,
                    g_power ? ", the trigger held (a power attack if there are the action points)" : "", waits ? ", its blow once the blade's in" : "", before);
                if (stabbing) {
                    // a hit on the whole body is its root capsule, 'skeleton.nif', which a stagger moves while the chest stays
                    RE::NiAVObject* into = hit.object != target->Get3D() ? hit.object : nullptr;
                    float gap = 0;
                    if (!into) {
                        const RE::NiAVObject* nearest = nullptr;
                        gap = 1e9f;
                        NearestNode(target->Get3D(), hit.point, 64, nearest, gap);
                        into = const_cast<RE::NiAVObject*>(nearest);
                    }
                    if (into) {
                        // without [Physics] bHandsAtView, WorldWeapon's has the game's camera root in it, not the headset's
                        const m::Vec3 shift = hands::DrawnShift();
                        hands::Xform drawn = frame;
                        drawn.t = m::Add(frame.t, shift);
                        const stab::Pin pin = stab::PinAt(drawn, hands::ToXform(into->world), m::Add(hit.point, shift), line.a, line.b, s.stabDepth);
                        hands::StickBlade(pin, into);
                        g_stuckIn = target->GetFormID();
                        g_clearUntil = -1;
                        REX::INFO("melee: the blade went into '{}' ({:.1f} from where it met them) at ({:.1f} {:.1f} {:.1f}), {:.1f} units in of {:.1f} at most; drawn {:.1f} {:.1f} {:.1f} off that",
                            into->name.c_str(), gap, hit.point.x, hit.point.y, hit.point.z, pin.depth, pin.most, shift.x, shift.y, shift.z);
                    }
                }
                if (waits && !hands::BladeStuck()) {   // it didn't stick (no part of them to go into): the blow now
                    g_pendingStab.reset();
                    LandBlow(me, target);
                }
                g_scale = 1;
                g_power = false;
                g_contact.have = false;
                // a weapon is always 1 here, whichever hand has it
                if (auto* const headset = GetHeadset()) headset->Haptic(fists ? i : s.gunHand, s.meleeHapticSeconds, s.meleeHapticStrength);
                break;
            }
        }
        HeldStrikes(me, heldHits, moved, pivot, turned, dt, now, slowest, fastest);
    }

    void InstallHooks()
    {
        // each call site is checked against text.asm (1.11.240) first, so a moved call isn't hooked with the wrong signature
        int failed = 0;
        const auto at = [&](REL::FHook& a_hook, std::uint64_t a_in, std::ptrdiff_t a_offset, std::uint64_t a_to, const char* a_what) {
            if (!callsite::CallsTo(a_in, a_offset, a_to)) { REX::WARN("melee: {} isn't where expected ({} +{:#x} to {}); not hooked", a_what, a_in, a_offset, a_to); ++failed; return false; }
            if (!a_hook.Init() || !a_hook.Enable()) { REX::WARN("melee: {}'s hook didn't go on", a_what); ++failed; return false; }
            return true;
        };
        // the hit frame 2231149 has one caller: case 9 of the deferred actor command queue 2229323
        static REL::THook<NativeHit_t> native{ "the queue's melee hit frame", REL::ID{ 2229323 }, 0x7BA, &HookedNativeHit };
        g_nativeHook = &native;
        at(native, 2229323, 0x7BA, 2231149, "the queue's melee hit frame");
        // the HitData melee setup 2236845, called from the blow 2231181, ours or the game's
        static REL::THook<InitMelee_t> init{ "the blow's HitData setup", REL::ID{ 2231181 }, 0x28B, &HookedInitMelee };
        g_initHook = &init;
        at(init, 2231181, 0x28B, 2236845, "the blow's HitData setup");
        static REL::THook<CritDamage_t> crit{ "the blow's critical", REL::ID{ 2236845 }, 0x3BD, &HookedCritDamage };
        if (at(crit, 2236845, 0x3BD, 2236866, "the blow's critical")) g_critDamageHook = &crit;
        // the limb finder 2236863: nearest node 2208700; with bLog, pick 2237016 and node to limb 2230052
        static REL::THook<FinderNearest_t> nearest{ "the limb finder's nearest node", REL::ID{ 2236863 }, 0x727, &HookedFinderNearest };
        g_finderNearest = &nearest;
        at(nearest, 2236863, 0x727, 2208700, "the limb finder's nearest node");
        if (GetSettings().meleeLog) {
            static REL::THook<FinderPick_t> pick{ "the limb finder's pick", REL::ID{ 2236863 }, 0x54D, &HookedFinderPick };
            static REL::THook<FinderLimb_t> limb{ "the limb finder's node to limb", REL::ID{ 2236863 }, 0x752, &HookedFinderLimb };
            g_finderPick = &pick;
            g_finderLimb = &limb;
            at(pick, 2236863, 0x54D, 2237016, "the limb finder's pick");
            at(limb, 2236863, 0x752, 2230052, "the limb finder's node to limb");
        }
        // call [rax+0x738], vfunc 0xE7: THook knows only FF 15 and FF 25, so an as-long FF 15 goes in place
        const auto eyeAt = REL::ID{ 2236863 }.address() + 0x51D;
        static constexpr std::uint8_t kEyeCall[]{ 0xFF, 0x90, 0x38, 0x07, 0x00, 0x00 };
        if (std::memcmp(reinterpret_cast<const void*>(eyeAt), kEyeCall, sizeof(kEyeCall)) == 0) {
            const REL::ASM::CALL6 call(eyeAt, REL::GetTrampoline().allocate_branch6(reinterpret_cast<std::uintptr_t>(&HookedEyeVector)));
            REL::WriteSafe(eyeAt, &call, sizeof(call));
        } else {
            REX::WARN("melee: the limb finder's eye call isn't as expected, so bLimbAtContact does nothing");
        }
        REX::INFO("melee: hooks on{}", failed ? std::format(", {} of them not", failed) : std::string{});
    }

    namespace
    {
        std::uint32_t PainTopicOf(RE::Actor* a_actor, std::string_view a_list)
        {
            const char* const race = a_actor->race ? a_actor->race->formEditorID.c_str() : "";   // a race keeps its editor ID
            std::uint32_t fallback = 0;
            for (std::size_t at = 0; at <= a_list.size();) {
                const std::size_t comma = std::min(a_list.find(',', at), a_list.size());
                std::string_view one = a_list.substr(at, comma - at);
                at = comma + 1;
                while (!one.empty() && one.front() == ' ') one.remove_prefix(1);
                while (!one.empty() && one.back() == ' ') one.remove_suffix(1);
                if (one.empty()) continue;
                const std::size_t colon = one.find(':');
                const std::string_view id = colon == std::string_view::npos ? one : one.substr(colon + 1);
                std::uint32_t form = 0;
                for (const char c : id) {
                    const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
                    if (v < 0) { form = 0; break; }
                    form = form * 16 + static_cast<std::uint32_t>(v);
                }
                if (colon == std::string_view::npos) { if (!fallback) fallback = form; continue; }
                if (race && _strnicmp(race, one.data(), colon) == 0 && race[colon] == 0) return form;
            }
            return fallback;
        }
    }

    // the game's Say: native id 2253528 jumps to id 2254291 (speaker, topic, null, speak-as, target, in-head)
    void PainGrunt(RE::Actor* a_actor, const char* a_why)
    {
        const auto& s = GetSettings();
        if (!a_actor || a_actor->IsDead(false) || a_actor->IsPlayerRef()) return;
        if (!s.meleePainGrunts) {
            if (s.meleeLog) {
                REX::INFO("melee: {:08X} {}, talking {}; no grunt ([Melee] bPainGrunts off)", a_actor->GetFormID(), a_why, a_actor->IsTalking());
                std::scoped_lock lock(g_gruntMutex);
                g_saidLog.push_back({ a_actor->GetFormID(), Now(), false });
            }
            return;
        }
        static const bool there = callsite::CallsTo(2253528, 0x2c, 2254291, 0xE9);
        if (static bool said = false; !there && !said) { said = true; REX::WARN("melee: the game's Say isn't where expected; no pain grunts ([Melee] bPainGrunts)"); }
        if (!there) return;
        {
            std::scoped_lock lock(g_gruntMutex);
            if (!g_grunts.Take(a_actor->GetFormID(), Now(), s.meleePainGruntCooldownSeconds)) return;
        }
        const std::uint32_t id = PainTopicOf(a_actor, s.meleePainTopics);
        if (s.meleeLog) REX::INFO("melee: {:08X}'s race '{}': sPainTopics gives {:08X}", a_actor->GetFormID(), a_actor->race ? a_actor->race->formEditorID.c_str() : "", id);
        auto* const form = id ? RE::TESForm::GetFormByID(id) : nullptr;
        auto* const topic = form && form->GetFormType() == RE::ENUM_FORM_ID::kDIAL ? static_cast<RE::TESTopic*>(form) : nullptr;
        if (!topic) {
            if (s.meleeLog) REX::INFO("melee: {:08X} {}, but sPainTopics has no topic for its race '{}' ({:08X} isn't one)", a_actor->GetFormID(), a_why,
                a_actor->race ? a_actor->race->formEditorID.c_str() : "", id);
            return;
        }
        using Say_t = void(RE::TESObjectREFR*, RE::TESTopic*, void*, RE::Actor*, RE::TESObjectREFR*, bool);
        static REL::Relocation<Say_t*> say{ REL::ID{ 2254291 } };
        const bool before = a_actor->IsTalking();
        say(a_actor, topic, nullptr, nullptr, nullptr, false);
        REX::INFO("melee: {:08X} {}: says {:08X} ([Melee] bPainGrunts), talking {} then {}", a_actor->GetFormID(), a_why, id, before, a_actor->IsTalking());
        if (s.meleeLog) {
            std::scoped_lock lock(g_gruntMutex);
            g_saidLog.push_back({ a_actor->GetFormID(), Now() });
        }
    }
}
