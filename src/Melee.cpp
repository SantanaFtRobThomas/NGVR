// Melee.cpp - a swing that lands where it touches. See HANDOFF, "Melee".
//
// Each frame a weapon is out and moving fast enough, rays go from where its far end and its middle were to where they are now, and along it as it is
// now. A ray that ends on a living actor lands a blow through the game's own function, the one its hit frame calls for each target it finds, so damage, perks, sneak attacks,
// crimes, hit reactions and sound all stay the game's.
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

#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <mutex>
#include <numbers>
#include <string>
#include <vector>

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
        Striker   g_heldStrikers[2];   // [Grab] bHeldHits: what each hand holds
        float     g_heldSince[2]{ -1, -1 };   // [Grab] bHeldHits: when each hand's held thing was first seen as held, -1 for none
        // [Grab] bHeldHits: the held line as the hand carries it, fixed in the hand's frame once the hold settles. A swing is the hand's as
        // well as the body's: someone walking into what's held pushes it about in the hand, which read as a 2.4 m/s swing (hhN3).
        Striker   g_heldCarried[2];
        Segment   g_heldInHand[2];
        bool      g_heldInHandSet[2]{};
        // The carried line's fastest in the last 0.1 s, and when: the body follows the hand a frame or more behind, so the two don't peak in
        // the same frame (hhN5: the hand 10.5 m/s, then the body 6.7 with the hand 1.6).
        float     g_handPeak[2]{};
        float     g_handPeakAt[2]{ -1, -1 };
        m::Vec3   g_playerWas{};
        float     g_turnWas = 0;
        Cooldowns g_cooldowns;
        Cooldowns g_shoves;   // [Melee] bShove's, by fShoveCooldownSeconds; a hand letting go of someone starts it too (LetGoOf)
        Cooldowns g_shoveLogs;   // bLog's "no shove" lines, one a target each fShoveCooldownSeconds
        Cooldowns g_thrustLogs;  // [Melee] bLogThrusts' lines of a touch too slow to hit, or within the cooldown, one a target at a time

        // [Melee] bShove's speed: each hand's tip over the last kShoveWindowSeconds or a little more, its places carried along with the
        // camera root and its turns. One frame's can be a step of a centimetre in a frame of a millisecond or two, which reads as metres a
        // second: the harness's fake hand stepping without bHandDamping did it (swn0, 11.3 m/s from a hand moving at 0.2). The window
        // slides, so a push is measured as it meets someone, not a window late (apc4 missed with a window that only ended every 1/30 s).
        struct TipPlace
        {
            m::Vec3 at{};
            float   age = 0;
        };
        std::deque<TipPlace> g_shoveTips[2];
        m::Vec3              g_pivotWas{};   // the places are carried by the camera root's moves, so the speed is the hand's in the room, as
        bool                 g_pivotHave = false;   // PLANCK's: the root's height jumped 8.5 units between frames in swn5, and shoved
        constexpr float kShoveWindowSeconds = 1.0f / 30;
        constexpr std::size_t kShoveTipsMost = 64;

        // The cooldowns' clock: seconds since the plugin loaded.
        const auto g_start = std::chrono::steady_clock::now();
        float      Now() { return std::chrono::duration<float>(std::chrono::steady_clock::now() - g_start).count(); }

        // [Melee] iShoveStagger: the game's own stagger, as its hits make one (ID 2230135, 0x140c92870 in 1.11.240). It takes a level, 1
        // (small) to 4 (extra large), the action and a hit, which may be null. It refuses an actor staggered already (ActorState +0x134
        // bit 9) or dead, sets staggerMagnitude in the graph and the high process (ID 2231846), performs the action, and marks the actor
        // staggered. FO4's staggerMagnitude is that level: PLANCK's 0.35, Skyrim's share of 1, was less than the smallest, and the user's
        // 28 Nov shoves "staggered" with the settler not moving. The way is set first, as the game's own from a hit's source (ID 2231138):
        // the high process's (ID 2231844, which GetActorStaggerDirection reads), the graph's staggerDirection, and cHitReactionDir, the
        // quarter it's from (direction times 4 plus a half, mod 4).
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

        // [Melee] bShove: PLANCK's StaggerActor and UpdateActorShove. The game's stagger takes staggerDirection, a share of a turn from
        // where the actor faces (0 and 1 back, 0.5 forward), and staggerMagnitude, then the race's ActionStaggerStart; a refusal tries
        // ActionBumpedInto. a_way: the hand's way, in the world.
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
                // bShoveStaggerMirrored: the game's stagger reads the way with its sides swapped. The raider facing south, pushed east
                // from its west: 0.25 took it 73 units west (shs2), 0.75 74 east (shs5); pushed north from its front, 0 took it 74 north
                // (shf0). So a turn the other way: 1 less the share.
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
        // [Melee] bPainGrunts: one a target each fPainGruntCooldownSeconds, from any thread that calls PainGrunt.
        std::mutex g_gruntMutex;
        Cooldowns  g_grunts;
        struct Said { std::uint32_t id = 0; float at = 0; bool grunt = true; };
        std::vector<Said> g_saidLog;   // with bLog: each grunt's speaker is looked at again 0.5 s later, while its line plays; with
                                       // bPainGrunts off, the one handled, so a stagger's own voice shows

        float     g_scale = 1;     // during LandBlow
        bool      g_power = false; // during LandBlow: [Melee] bTriggerPowerAttack, the striking hand's trigger held
        float     g_damage = 0;    // the last blow's, as LandBlow made it
        const RE::TESForm* g_blowWeapon = nullptr;   // the weapon the last blow's HitData was made with
        std::uint32_t g_blowsMade = 0;   // the HitData setup's calls: whether LandBlow made a blow at all (the game skips a ghost or a disabled target)
        bool      g_blowInstanceData = false;   // whether the last blow's weapon came with its own instance data
        float     g_blowFromGame = 0;   // the last blow's health damage as the game made it, before the swing's scale
        // [Grab] bHeldHitsAsPunch: during a held thing's LandBlow, the blow made as the attacker's race's unarmed weapon, as the game makes it
        // with nothing equipped (UnarmedHuman 000C2C27 for the player, hhN1), whatever weapon's equipped or drawn.
        bool      g_heldPunch = false;
        // [Melee] bStab: who the blade was last stuck in, and until when it's still coming out of them (-1 once it's out). A blade drawn
        // out strikes nothing it's still in: once it's let go, the one it was in can't be struck until the weapon's whole line doesn't
        // end on them, or for a second at most. Damage once (the user's decisions).
        std::uint32_t g_stuckIn = 0;
        bool          g_stuckWas = false;
        float         g_clearUntil = -1;

        // Where and which way it landed, during LandBlow. The game's melee leaves these empty, and when a blow kills it looks for the body part nearest
        // the location, which for an empty one is whichever is nearest the world's origin. The normal goes against the swing: a ray's on a body reads
        // (0, 1, 0) however it arrives.
        struct Contact
        {
            bool    have = false;
            m::Vec3 point{}, normal{}, velocity{};
            bool    first = false;   // bLimbAtContact: the setup's limb finder looks along the swing (HookedEyeVector)
        };
        Contact   g_contact;

        // [Melee] fStabDamageDepth: a stab's blow waits for the blade to get that far in (the user, 2026-11-17, item 63: "the hit is
        // counted before the knife plunges in"). Who, and the blow as it met them.
        struct PendingStab
        {
            std::uint32_t target = 0;
            float         scale = 1;
            Contact       contact;
            float         at = 0;
            bool          power = false;
        };
        std::optional<PendingStab> g_pendingStab;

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

        // [Melee] bTriggerPowerAttack: the player's race's power attack, as the flat game's attack data has it (its flags' bit 2, not a
        // bash's bit 1). sPowerAttackEvent names one; empty or not the race's, the first by name. Read once per race; bLog lists them all.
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
            // A race without its own attack data has a default race's (BGSAttackDataMap::defaultDataRace).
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

        // The equipped weapon as the hit has it (the first weapon among the equipped items); none for bare fists.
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

        // The blow a power attack if the player has the action points for it, as the game's attack does (0x140cec656: refused with fewer
        // than its cost, and the meter flashes). Its cost is the game's (GetAttackActionPointsCost, 0x1406cbca0): (fActionPointsAttackWeaponBase
        // + the weapon's weight × fActionPointsAttackWeaponMult) × fPowerAttackActionPointsPenalty and the perks' entry point 0x1b.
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

        // HitData's melee setup, so the blow's damage can go by the swing's speed.
        using InitMelee_t = void(RE::HitData*, RE::Actor*, RE::Actor*, void*, std::uint64_t, std::uint8_t);
        REL::THook<InitMelee_t>* g_initHook = nullptr;

        // DamageImpactData at the start of HitData: location 00, normal 10, velocity 20, as three floats in each. Its members are private in the library.
        void PutContact(RE::HitData* a_hit)
        {
            auto* const impact = reinterpret_cast<float*>(a_hit);
            const auto put = [&](int a_at, const m::Vec3& a_v) { impact[a_at] = a_v.x; impact[a_at + 1] = a_v.y; impact[a_at + 2] = a_v.z; };
            put(0, g_contact.point);
            put(4, g_contact.normal);
            put(8, g_contact.velocity);
        }

        // The limb a blow damages and by how much, where the setup leaves them: the limb at +D0 (CommonLib's header has it at D4) and the limb's
        // damage at +9C (targetedLimbDamage), both from the setup's call at +0x677 to its limb finder (2236863). 0x140c92bd0, called by DoHitMe,
        // reads +D0 as a limb for the body part data's lookup 0x140617b40.
        std::int32_t LimbOf(const RE::HitData* a_hit) { return *reinterpret_cast<const std::int32_t*>(reinterpret_cast<const std::byte*>(a_hit) + 0xD0); }

        // bLimbAtContact. A blow has no projectile, so for the player the limb finder looks along the player's eye: GetEyeVector (Actor's vfunc
        // 0xE7, CommonLib) called at 2236863+0x51D, then a pick into the target's 3D (0x140e47570) up to 512 units, and the limb is the one of the
        // node the pick ends on. On every NPC tried that pick finds nothing, along the eye or along the swing (lc4k, lc5k), and the finder takes
        // the node nearest a point by the attacker instead (0x1406ad670 at +0x727, the point from 0x140cd0ad0 in Havok units): the left upper arm
        // of a raider facing the player, wherever the blow landed. The impact's location isn't read. So while the setup runs for a blow of
        // NGVR's, the eye is put kEyeBack units back along the swing, looking along it through the contact, and the point is the contact.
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

        // What the limb finder's own path finds, at its calls: the pick along the eye into the target's 3D (0x140e47570, +0x54D), else the
        // node nearest a point by the attacker (0x1406ad670, +0x727; bLimbAtContact moves the point), and the limb of the node found
        // (0x140c87e40, +0x752). Logged with bLog.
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
            g_eyeAtContact = g_contact.have && g_contact.first;
            // [Melee] bTriggerPowerAttack: given the power attack's data, the setup makes the blow one itself: it takes the data only if the hit
            // has none (0x140e36cee; else the attacker's current attack's), sets the power attack flag (+C4 bit 17, from the data's flags,
            // 0x140e3708f), runs the perks' power attack damage entry point (0x1c, 0x140e370cb) and multiplies the damage by the data's
            // (0x140e370f8).
            float powerCost = 0;
            const bool power = g_power && a_hit && !a_hit->attackData && a_attacker == RE::PlayerCharacter::GetSingleton() && PowerUp(a_attacker, a_hit, powerCost);
            // Its stagger (ID 2209012, called at 0x140e3704f) reads the attacker's current attack data from its process, not the hit's
            // (pow4: +AC 0): the power attack's is put there for the setup, and what was there put back after. The game's own getter
            // (ID 2231102: the middle-high process's +0x320 in 1.11.240) gives the slot.
            RE::NiPointer<RE::BGSAttackData>* slot = nullptr;
            RE::NiPointer<RE::BGSAttackData>  was;
            if (power && a_attacker->currentProcess && a_attacker->currentProcess->middleHigh) {
                static REL::Relocation<RE::NiPointer<RE::BGSAttackData>* (*)(RE::Actor*)> current{ REL::ID{ 2231102 } };
                slot = current(a_attacker);
                was = *slot;
                *slot = a_hit->attackData;
            }
            (*g_initHook)(a_hit, a_attacker, a_target, a_weapon, a_equip, a_flag);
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
            // [Melee] bRaiseToBlock: a blow the game made a blocked one (flag 1, set in the hit's block step 2236862 at 0x140e38eb5) on the player.
            if (a_target && a_target == RE::PlayerCharacter::GetSingleton()) {
                if (a_hit->flags.underlying() & 1) block::OnBlockedHit();
                else block::OnUnblockedHit(a_hit->totalDamage);   // and one that wasn't breaks the guard
            }
            if (g_contact.have) PutContact(a_hit);
            if (GetSettings().meleeLog && a_attacker && a_target) {
                const auto* const health = RE::ActorValue::GetSingleton()->health;
                const auto atD4 = *reinterpret_cast<const std::int32_t*>(reinterpret_cast<const std::byte*>(a_hit) + 0xD4);
                const auto atAC = *reinterpret_cast<const std::int32_t*>(reinterpret_cast<const std::byte*>(a_hit) + 0xAC);   // with the target blocking, nonzero keeps the hit from being blocked (re/text.asm 0x140e38ea7)
                // The attack data the setup used (+50: its event at +10, the damage it multiplies by at +18, 0x140e3712d) and the ammo it took
                // from the equip index (+80, 0x140e36d81): what else of the equipped weapon goes into a blow.
                const auto* const attack = reinterpret_cast<const std::byte*>(a_hit->attackData.get());
                const auto* const event = attack ? reinterpret_cast<const RE::BSFixedString*>(attack + 0x10) : nullptr;
                REX::INFO("melee: {:X} strikes {:X}: the game makes it {:.2f} of health, {:.2f} of that lands, flags {:X}, limb {} (+D4 holds {}, +AC {}) with {:.2f} of limb damage; it has {:.1f}, facing {:.1f} deg; "
                    "equip index {}, flag {}, attack data '{}' times {:.2f}, ammo {:08X}",
                    a_attacker->GetFormID(), a_target->GetFormID(), fromGame, g_scale, a_hit->flags.underlying(), LimbOf(a_hit), atD4, atAC, a_hit->targetedLimbDamage,
                    health ? a_target->GetActorValue(*health) : 0, a_target->data.angle.z * 57.29578f, a_equip, a_flag, event ? event->c_str() : "none",
                    attack ? *reinterpret_cast<const float*>(attack + 0x18) : 0.0f, a_hit->ammo ? a_hit->ammo->GetFormID() : 0);
            }
        }

        // bLog: a target's limbs' conditions at a blow and half a second later, when the game has applied it.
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

        // bLog: the target's node nearest where the blow landed, to compare with the limb the game picks.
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

        // The drawn weapon is on a_list (sStabWeapons, sTriggerWeapons), by itself or by a keyword it or its mods carry, as plugin|id.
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

        // [Melee] bLogThrusts: the drawn weapon's name and plugin|id, for its lines.
        std::string WeaponNamed(RE::Actor* a_me)
        {
            const auto w = equipped::First(a_me);
            if (!w || !w.form) return "no weapon";
            return std::format("{} ({})", RE::TESFullName::GetFullName(*w.form), KeyOf(w.form));
        }

        std::atomic<bool> g_triggerWeapon{ false };   // [Melee] sTriggerWeapons: the drawn weapon is on it, for the input thread

        // Whoever that ray ended on, if it's someone living who isn't you.
        RE::Actor* ActorHit(const rays::Hit& a_hit, RE::Actor* a_me)
        {
            if (!a_hit.hit || !a_hit.object) return nullptr;
            auto* const ref = RE::TESObjectREFR::FindReferenceFor3D(a_hit.object);
            auto* const actor = ref ? ref->As<RE::Actor>() : nullptr;
            return actor && actor != a_me && !actor->IsDead(true) ? actor : nullptr;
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
        // [Grab] bHeldHits: each hand's held thing, from its middle to its far side, swung into someone lands a blow as a fist's does: the
        // game's own blow (LandBlow), scaled by the swing's speed, once per [Melee] fCooldownSeconds on each. Not on what it holds.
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
                // Not while it's coming into the hand: a caught thing's last stretch to the palm read as a swing of 27 m/s (hhI1).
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
                    const auto hit = rays::Cast(ray.a, ray.b, static_cast<std::uint32_t>(s.meleeRayLayer));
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
                    g_limbWatch = { target->GetFormID(), a_now + 0.5f };   // its health once the game's blow is in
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
        // A throwable in the hand ([Throw]): the swing is a throw, and the gun's out of sight, so neither hand strikes.
        {
            // [Melee] sTriggerWeapons: read here, on the game's thread, for the input's (TriggerWeaponOut).
            const bool on = s.meleeEnabled && !g_gameLoading && me && me->GetWeaponMagicDrawn() && WeaponOnList(me, s.meleeTriggerWeapons);
            if (on != g_triggerWeapon.exchange(on))
                REX::INFO("melee: the drawn weapon {} on [Melee] sTriggerWeapons: the trigger {} the game", on ? "is" : "is no longer", on ? "goes to" : "is kept from");
        }
        // The game's own melee attack state (ActorState), as it changes, with a weapon on sTriggerWeapons or [Melee] bLog: whether the
        // trigger the game has starts its attack (the Ripper's rev).
        if (me && (g_triggerWeapon || s.meleeLog)) {
            static int s_state = -1;
            if (const int state = static_cast<int>(me->meleeAttackState); state != s_state) {
                s_state = state;
                REX::INFO("melee: the game's melee attack state is {}", state);
            }
        }
        // [Grab] bHeldHits: what a hand holds strikes too, with or without a weapon out.
        const bool heldHits = s.grabHeldHits && !g_gameLoading && me && !throwing::Active() && (grab::Holding(0) || grab::Holding(1));
        const bool weaponHits = s.meleeEnabled && !g_gameLoading && me && me->GetWeaponMagicDrawn() && !throwing::Active();
        // [Melee] bShove: with no weapon drawn, a bare hand moving fast into someone shoves them (PLANCK's disableShoveWhileWeaponsDrawn).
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

        // Tracking space is turned into the game's by the anchor's yaw less the heading (HandLogic.h): a change in that is the stick or a snap turn taking
        // everything round the camera. Turning your head doesn't change it.
        const float turn = PlayYaw() - PlayHeading();
        const float turned = std::remainder(turn - g_turnWas, 2 * std::numbers::pi_v<float>);
        g_turnWas = turn;
        auto* const camera = RE::PlayerCamera::GetSingleton();
        auto* const root = camera ? camera->cameraRoot.get() : nullptr;
        if (!root) { reset(); return; }
        // With [Physics] bHandsAtView the segments are on the headset's root, which a turn takes them round, not the game's (hands::ViewShift).
        const m::Vec3 pivot = m::Add({ root->world.translate.x, root->world.translate.y, root->world.translate.z }, hands::ViewShift());
        const m::Vec3 rootMoved = g_pivotHave ? m::Sub(pivot, g_pivotWas) : m::Vec3{};
        g_pivotWas = pivot;
        g_pivotHave = true;

        // What's striking: what's in the right hand, a gun if bashing is allowed, or both fists if nothing is.
        Segment now_[2];
        bool    on[2]{};
        bool    fists = false;   // the strikers are bare fists, each its own hand's
        bool    shoving = false; // [Melee] bShove: bare hands with no weapon drawn, which shove
        hands::Xform frame;
        hands::WeaponLine line;
        if (!weaponHits) {
            if (shoves) {
                fists = shoving = true;
                for (int i = 0; i < 2; ++i) {
                    hands::Xform hand;
                    if (!hands::WorldHand(i, hand) || grab::Holding(i) || grab::Dragging(i)) continue;   // a hand that holds a thing or a body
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

        // With bLog, about once a second: the weapon's line in the world and the way it points, hilt to tip.
        if (s.meleeLog && on[1]) {
            static float s_saidAt = -1;
            if (now - s_saidAt >= 1.0f) {
                s_saidAt = now;
                const m::Vec3 way = m::Normalized(m::Sub(now_[1].b, now_[1].a));
                REX::INFO("melee: the weapon's line from ({:.1f} {:.1f} {:.1f}) to ({:.1f} {:.1f} {:.1f}), pointing ({:.2f} {:.2f} {:.2f}){}", now_[1].a.x, now_[1].a.y, now_[1].a.z,
                    now_[1].b.x, now_[1].b.y, now_[1].b.z, way.x, way.y, way.z, hands::BladeStuck() ? "; a blade's stuck" : "");
            }
        }
        // A line measured afresh jumps: that isn't a swing.
        static std::uint32_t s_serial = 0;
        if (line.serial != s_serial) { s_serial = line.serial; g_strikers[0].have = g_strikers[1].have = false; }

        // [Melee] fStabDamageDepth: the stab's blow once the blade's in far enough; none if it came out first.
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

        // [Melee] bStab: a blade let go of is coming out of whoever it was in until the weapon's whole line clears them.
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
            if (!on[i] || (i == 1 && hands::BladeStuck())) { striker.have = false; tips.clear(); continue; }   // [Melee] bStab: a stuck blade strikes nothing
            float shoveSpeed = 0;
            m::Vec3 shoveWay{};   // the window's move, room carried: the stagger's way, as PLANCK's averaged velocity is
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
            // [Melee] fGunBashSlowestMetresPerSecond: a gun's muzzle is far from the wrist, so a flick of it is past fSlowestMetresPerSecond
            // (the play test of 28 Nov: blows at 1.6 to 1.8 m/s as the barrel was moved slowly into someone).
            const bool gun = !fists && i == 1 && hands::GunOut();
            const float least = shoving ? s.meleeShoveMetresPerSecond * 70.0f : gun ? std::max(slowest, s.meleeGunBashSlowestMetres * 70.0f) : slowest;
            // [Melee] bLogThrusts: a blade touching someone too slowly to hit: the blade's own line, once a second a target, if it's on
            // sStabWeapons. A push of a blade into someone is no hit at all, stab or blow, under fSlowestMetresPerSecond.
            const bool logThrusts = s.stab && s.stabLogThrusts && i == 1 && !shoving && !fists && !gun && line.any;
            if (speed < least) {
                if (logThrusts && speed >= 0.2f * 70.0f) {
                    const auto touch = rays::Cast(now_[i].a, now_[i].b, static_cast<std::uint32_t>(s.meleeRayLayer));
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
                const auto hit = rays::Cast(ray.a, ray.b, static_cast<std::uint32_t>(s.meleeRayLayer));
                auto* const target = ActorHit(hit, me);
                if (s.meleeLog && hit.hit) {
                    REX::INFO("melee: ray {} ended on layer {} at ({:.1f} {:.1f} {:.1f}), fraction {:.2f}, normal ({:.2f} {:.2f} {:.2f}), '{}'{}", &ray - lines, hit.layer, hit.point.x, hit.point.y, hit.point.z, hit.fraction, hit.normal.x, hit.normal.y, hit.normal.z,
                        hit.object ? hit.object->name.c_str() : "nothing", target ? " on someone" : "");
                }
                if (!target) continue;
                if (shoving) {
                    // softbody::WhyNotShoved: a living human, ghoul or super mutant on its feet, not a child, not in power armor or furniture
                    // (PLANCK's ShouldShoveActor goes by race size instead).
                    const char* const why = softbody::WhyNotShoved(target);
                    if (why && s.meleeLog && g_shoveLogs.Take(target->GetFormID(), now, s.meleeShoveCooldownSeconds))
                        REX::INFO("melee: no shove on {:X}: {}", target->GetFormID(), why);
                    if (!why && g_shoves.Take(target->GetFormID(), now, s.meleeShoveCooldownSeconds)) {
                        // [Melee] fShoveActionPoints: PLANCK's shoveStaminaCost; short of it, the hand meets them and nothing more.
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
                if (i == 1 && g_clearUntil >= 0 && target->GetFormID() == g_stuckIn) {   // [Melee] bStab: still coming out of them
                    // [Melee] bLogThrusts: a thrust here is refused too, once a second a target.
                    if (s.meleeLog || (logThrusts && g_thrustLogs.Take(target->GetFormID(), now, 1.0f)))
                        REX::INFO("melee: no blow on {:X}: the blade's coming out of them (a stab's blade strikes them again once it's clear of them)", target->GetFormID());
                    continue;
                }
                if (!g_cooldowns.Take(target->GetFormID(), now, s.meleeCooldownSeconds)) {
                    // [Melee] bLogThrusts: only a hit's first frame is judged; the frames after it, within the cooldown, are none.
                    if (logThrusts && g_thrustLogs.Take(target->GetFormID(), now, s.meleeCooldownSeconds)) {
                        REX::INFO("melee: thrust check: {} meets {:X} again at {:.2f} m/s within {:.2f} s of a hit on them ([Melee] fCooldownSeconds): no hit. "
                                  "Its tip moved {:.0f} degrees off the blade's way, its hilt {:.0f}",
                            WeaponNamed(me), target->GetFormID(), speed / 70.0f, s.meleeCooldownSeconds, stab::ThrustDegrees(carried.b, now_[i].a, now_[i].b),
                            stab::ThrustDegrees(carried.a, now_[i].a, now_[i].b, true));
                    }
                    continue;
                }
                // [Melee] bStab: a thrust with a blade on the list goes in and stays (StabLogic.h).
                // [Melee] bStabByHilt: or the hilt's move. On a long blade a little turn of the wrist moves the tip across its way: the Super Mutant
                // Shishkebab is 137 units long, and its tip went down and back at 1.7 to 1.8 m/s on each thrust, three blows and no stab (the
                // user's play test of 4 December, 12:34:52 to 12:34:56).
                // [Melee] fStabHiltLeastMetresPerSecond: a hilt that hardly moves has no way to judge: the Chinese Greatsword's moved 29
                // degrees off its blade at 0.11 m/s while its tip swung across at 1.8 (the user's play test of 6 December, 15:18:55).
                const float hiltSpeed = dt > 1e-5f ? m::Length(m::Sub(now_[i].a, carried.a)) / dt / 70.0f : 0;
                const bool hiltMoves = hiltSpeed >= s.stabHiltLeastSpeed;
                // [Melee] fStabHiltConeDegrees, fStabHiltMostTurn: the hilt's move is a push, the whole blade going along point first, whichever
                // way it points (the user's play test of 6 December: "surely it should be any thrusting motion?"), and not a slash's swing
                // round a hand that moves a little along it: four of the Chinese Greatsword's slashes stuck in when only the hilt's way was judged.
                constexpr float kTurnRadius = 30.0f;   // units along the blade the tip's turn is taken at (stab::TurnShare)
                const bool tipThrust = stab::IsThrust(carried.b, now_[i].a, now_[i].b, s.stabConeDegrees);
                const bool thrust = tipThrust ||
                                    (s.stabByHilt && hiltMoves && stab::IsPush(carried.a, carried.b, now_[i].a, now_[i].b, s.stabHiltConeDegrees, s.stabHiltMostTurn, kTurnRadius));
                const bool listed = s.stab && i == 1 && line.any && StabWeaponOut(me);
                const bool stabbing = listed && thrust;
                // [Melee] bLogThrusts: each gate of the stab, as this hit met it.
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
                // [Melee] bTriggerPowerAttack: the striking hand's trigger held, with a melee weapon (the weapon's hand) or bare fists (each
                // its own) out, not a gun's bash (its trigger fires it), and not while the trigger swings the game's own (bTriggerSwings),
                // nor with a weapon on sTriggerWeapons, whose trigger is the game's (the Ripper's rev): every touch while revving would be one.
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
                // [Melee] fStabDamageDepth: a stab's blow waits till the blade's in (above, each frame).
                const bool waits = stabbing && s.stabDamageDepth > 0;
                if (waits) g_pendingStab = PendingStab{ target->GetFormID(), g_scale, g_contact, now, g_power };
                else LandBlow(me, target);
                if (!stabbing || s.stabPush) softbody::Struck(target, hit.body, hit.point, tipLength > 1e-4f ? m::Scale(tip, 1.0f / tipLength) : m::Vec3{}, g_damage);
                REX::INFO("melee: a {} on {:X} at {:.1f} m/s, {:.2f} of the damage{}{}; it had {:.1f} health", stabbing ? "stab" : "blow", target->GetFormID(), speed / 70.0f, g_scale,
                    g_power ? ", the trigger held (a power attack if there are the action points)" : "", waits ? ", its blow once the blade's in" : "", before);
                if (stabbing) {
                    // What it went into: the part of the body the ray met, or the node nearest where it met it when that's none or the whole
                    // of them (a living body's capsule is on its root, 'skeleton.nif', which a stagger moves while the chest stays: stb2).
                    RE::NiAVObject* into = hit.object != target->Get3D() ? hit.object : nullptr;
                    float gap = 0;
                    if (!into) {
                        const RE::NiAVObject* nearest = nullptr;
                        gap = 1e9f;
                        NearestNode(target->Get3D(), hit.point, 64, nearest, gap);
                        into = const_cast<RE::NiAVObject*>(nearest);
                    }
                    if (into) {
                        // The weapon's frame now and its line on it, where it's drawn, which is the hold's place (Hands.cpp): without
                        // [Physics] bHandsAtView, WorldWeapon's has the game's camera root in it, not the headset's (hands::DrawnShift).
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
                if (auto* const headset = GetHeadset()) headset->Haptic(i, s.meleeHapticSeconds, s.meleeHapticStrength);
                break;
            }
        }
        HeldStrikes(me, heldHits, moved, pivot, turned, dt, now, slowest, fastest);
    }

    void InstallHooks()
    {
        // Hooks here are at a call, each checked to go where text.asm has it (1.11.240) before it goes in: a call that's moved is left
        // alone, with a warning, not hooked with the wrong signature.
        int failed = 0;
        const auto at = [&](REL::FHook& a_hook, std::uint64_t a_in, std::ptrdiff_t a_offset, std::uint64_t a_to, const char* a_what) {
            if (!callsite::CallsTo(a_in, a_offset, a_to)) { REX::WARN("melee: {} isn't where expected ({} +{:#x} to {}); not hooked", a_what, a_in, a_offset, a_to); ++failed; return false; }
            if (!a_hook.Init() || !a_hook.Enable()) { REX::WARN("melee: {}'s hook didn't go on", a_what); ++failed; return false; }
            return true;
        };
        // The hit frame (2231149) is called from one place, case 9 of the game's queue of deferred actor commands (2229323).
        static REL::THook<NativeHit_t> native{ "the queue's melee hit frame", REL::ID{ 2229323 }, 0x7BA, &HookedNativeHit };
        g_nativeHook = &native;
        at(native, 2229323, 0x7BA, 2231149, "the queue's melee hit frame");
        // And HitData's melee setup (2236845) from the blow itself (2231181), for a blow of ours or of the game's.
        static REL::THook<InitMelee_t> init{ "the blow's HitData setup", REL::ID{ 2231181 }, 0x28B, &HookedInitMelee };
        g_initHook = &init;
        at(init, 2231181, 0x28B, 2236845, "the blow's HitData setup");
        // The limb finder (2236863): its nearest node (2208700), and with bLog its pick (2237016) and node to limb (2230052).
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
        // And the eye the setup's limb finder looks along (above): FF 90 38 07 00 00, call [rax+0x738]. THook knows only FF 15 and FF 25 calls;
        // FF 15 through a trampoline slot is as long, so it goes in place. Read in text.asm and against CommonLib's vfunc 0xE7.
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
        // sPainTopics' topic for a_actor: its race's entry (the race's editor ID, a colon, the topic's form ID in hex), or the first
        // entry with no race. 0 for none.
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

    // [Melee] bPainGrunts: the one handled says its race's Hit topic, as a hit makes it: the game's ObjectReference.Say (its native,
    // ID 2253528, jumps to ID 2254291 with the speaker, the topic, null, whom it speaks as, a target and whether in the player's head).
    // The 28 Nov answer to "shoves and holds say nothing": "Pain grunts". Fallout4.esm's DialogueGeneric Hit topic (219CC) has six
    // lines with no conditions, each voiced by the generic voice types; the super mutants' and the feral ghouls' are their own.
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
