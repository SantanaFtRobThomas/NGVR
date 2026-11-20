// Vats.cpp - [VATS]: the game's VATS, changed where FO4VR changed it. See Vats.h and HANDOFF, "VATS as FO4VR has it".
//
// The flat game's VATSMenu (1.11.240; vtable ID 853256, 0x1425418c0, RTTI .?AVVATSMenu@@) keeps its work in a private object, a
// VATSMenuPrivate::VatsMenuObj (vtable 0x142541a80, RTTI .?AVVatsMenuObj@VATSMenuPrivate@@), at the menu's +0xe8: built there by the
// menu's constructor (0x140b15284, 0x140b15368), read there by the menu's methods (0x140b15921, 0x140b159ef, 0x140b15da0). The object
// makes the input layer as it's built (0x140b176da): every user event off, then kVATS, kMenu and kLooking (0x80a) on, and kMovement
// with [VATS] bVATSMovementEvents. FO4VR 1.2.72's builds the same layer with kFighting as well (0x84a). The layer is kept at the
// object's +0x1508: made there by AllocateNewLayer (0x140b17383, 0x1416688c0), turned off there for its playback (0x140b19920), let go
// there as the object goes (0x140b17eec). BSInputEnableManager::EnableUserEvent is 2268263 (0x14166a620), called with the menu's
// sender, 2, as the object's own calls are. The manager's own record of the layer (its debug name, 'VATS Menu Input Layer', and its
// wrapper at the layer's ID) is checked before the layer is touched.
#include "Vats.h"
#include "Forever.h"
#include "MenuRef.h"
#include "CallSite.h"
#include "Config.h"
#include "Debug.h"
#include "Camera.h"
#include "Hands.h"
#include "Headset.h"
#include "Actions.h"
#include "Input.h"
#include "Markers.h"
#include "VatsLogic.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <format>
#include <string>
#include <chrono>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace ngvr::vats
{
    namespace
    {
        constexpr std::uintptr_t kObjOffset = 0xe8;          // the menu's VatsMenuObj
        constexpr std::uintptr_t kObjVtable = 0x2541a80;     // VatsMenuObj's vtable, from the game's base
        constexpr std::uintptr_t kLayerOffset = 0x1508;      // the object's input layer

        std::atomic<bool> g_fires{ false };
        const void*       g_letThrough = nullptr;   // the menu whose layer has fighting let through
        std::uint32_t     g_layerId = 0;            // that menu's input layer, when g_layerOk
        bool              g_layerOk = false;
        bool              g_walking = false;        // [VATS] bWalk: movement let through that layer now
        bool              g_stickGiven = false;     // [VATS] bWalk: the moving stick sent as 'Move' events last frame
        std::atomic<const void*> g_ended{ nullptr }; // the menu [VATS] bEndAtNoAP ended, cleared as VATSMenu goes
        bool              g_known = false;          // the build checked once: 1.11.240
        bool              g_ok = false;

        bool Known()
        {
            if (!g_known) {
                g_known = true;
                g_ok = REX::FModule::GetExecutingModule().GetFileVersion() == REL::Version{ 1, 11, 240, 0 };
                if (!g_ok) REX::WARN("vats: VATSMenu's input layer is only known for 1.11.240; [VATS] bFire does nothing");
            }
            return g_ok;
        }

        // [VATS] bShowHands: the game culls the first person's root while VATS is up (vat1: 'skeleton.nif' culled, WEAPON not); FO4VR
        // keeps it drawn. Put back each frame after the game's update, before the eyes are drawn. The game shows it again as VATS goes.
        void ShowHands(const Settings& a_s, const char* a_where)
        {
            if (!a_s.vatsShowHands) return;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            auto* const root = player ? player->firstPerson3D.get() : nullptr;
            if (!root || !root->GetAppCulled()) return;
            root->SetAppCulled(false);
            static int s_said = 0;
            if (a_s.vatsLog && s_said < 20) {
                ++s_said;
                REX::INFO("vats: the first person's root was culled in VATS {}; drawn again", a_where);
            }
        }
    }

    // ---- [VATS] fShotAPMult: AP per shot, as FO4VR takes it ----
    // FO4VR 1.2.72's VatsMenuObj takes each shot's AP in its BSTEventSink<WeaponFiredEvent> (0x140beeef0): the weapon's
    // attackActionPointCost through the game's action cost (0x1406874c0), over the shots of a VATS attack for an automatic
    // (0x141068470), with the perk entry point kModVATSAttackAP, times fVATSFireWeaponActionPointsMultiplier:VATS (0.75), as damage
    // to the player's AP. The flat game's sink (ID 2224754, the second of the vtable VTABLE::VATSMenuPrivate__VatsMenuObj[3], ID
    // 252569) only takes fVATSAPCostWeaponThrown for a grenade or mine. Hooked here: the flat one first, then the rest of FO4VR's for
    // anything else, while the trigger fires in VATS. The flat twins: the action cost (ID 2209661, 0x1406f7900, the same code as
    // FO4VR's, calling ID 2209662 at +0x8d), the shots of an attack (ID 2224734, 0x140b16900, whose reads of uVATSNumAutoMeleeHits,
    // VATSLongBurstKeyword, uVATSNumAutoShots and uVATSNumLongBurstShots are checked against IDs 1263059, 4799685, 1529146 and 604937),
    // and the queued attack's own call of the perk entry point (0x140b1a32a): the weapon's instance, a BGSObjectInstance of the
    // target with no instance data, then the cost.
    namespace
    {
        struct FiredEvent
        {
            const RE::BGSObjectInstance* weapon;   // 00
            RE::Actor*                   actor;    // 08
        };
        using Fired_t = std::int32_t(void*, const FiredEvent*, void*);
        using ActionCost_t = float(std::int32_t, float, bool, bool);

        REL::THookVFT<Fired_t>* g_firedHook = nullptr;
        ActionCost_t*           g_actionCost = nullptr;
        RE::Setting*            g_autoMeleeHits = nullptr;
        RE::Setting*            g_autoShots = nullptr;
        RE::Setting*            g_longBurstShots = nullptr;
        RE::BGSKeyword**        g_longBurstKeyword = nullptr;

        // The action a weapon's type counts as (ActionPoints::Action), as the action cost's own wrapper maps it.
        std::int32_t ActionOf(int a_type)
        {
            if (a_type < 0 || a_type > 11) return 12;
            if (a_type == 0) return 0;
            if (a_type <= 4) return 1;
            if (a_type <= 6) return 2;
            return a_type == 7 || a_type == 9 ? 4 : 1;
        }

        // A rip-relative operand's target: the instruction at a_at, a_len long, its 32-bit displacement at a_disp.
        std::uintptr_t RipTarget(std::uintptr_t a_at, std::size_t a_disp, std::size_t a_len)
        {
            return a_at + a_len + *reinterpret_cast<const std::int32_t*>(a_at + a_disp);
        }
        bool BytesAre(std::uintptr_t a_at, std::initializer_list<std::uint8_t> a_bytes)
        {
            auto* p = reinterpret_cast<const std::uint8_t*>(a_at);
            for (const auto b : a_bytes)
                if (*p++ != b) return false;
            return true;
        }

        void ChargeShot(const FiredEvent* a_event)
        {
            const auto& s = GetSettings();
            if (s.vatsShotAPMult <= 0 || !g_fires.load() || !g_actionCost || !a_event || !a_event->weapon) return;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            if (!player || a_event->actor != player) return;
            auto* const form = a_event->weapon->object;
            auto* const weapon = form ? form->As<RE::TESObjectWEAP>() : nullptr;
            if (!weapon) return;
            const int type = static_cast<std::int8_t>(weapon->weaponData.type.underlying());
            if (type == 10 || type == 11) return;   // the flat sink has taken the thrown cost already
            const auto* inst = static_cast<const RE::TESObjectWEAP::InstanceData*>(a_event->weapon->instanceData.get());
            const float base = inst ? inst->attackActionPointCost : weapon->weaponData.attackActionPointCost;
            const float actionCost = g_actionCost(ActionOf(type), base, true, false);
            // The shots of a VATS attack, from the instance's flags or the form's, as 0x140b16900 counts them.
            const std::uint32_t flags = inst ? inst->flags.underlying() : weapon->weaponData.flags.underlying();
            std::uint32_t shots = 1;
            if (flags & static_cast<std::uint32_t>(RE::WEAPON_FLAGS::kAutomatic)) {
                if (type + 1 <= 7) shots = g_autoMeleeHits ? g_autoMeleeHits->GetUInt() : 1;
                else {
                    auto* const keyword = g_longBurstKeyword ? *g_longBurstKeyword : nullptr;
                    const bool longBurst = keyword && weapon->HasKeyword(keyword);
                    shots = longBurst ? (g_longBurstShots ? g_longBurstShots->GetUInt() : 1) : (g_autoShots ? g_autoShots->GetUInt() : 1);
                }
            }
            float cost = shots > 0 ? actionCost / static_cast<float>(shots) : actionCost;
            const float beforePerks = cost;
            auto* const vatsNow = RE::VATS::GetSingleton();
            RE::BGSObjectInstance target{ vatsNow ? vatsNow->VATSTarget.get() : nullptr, nullptr };
            RE::BGSEntryPoint::HandleEntryPoint(RE::BGSEntryPoint::ENTRY_POINT::kModVATSAttackAP, player, const_cast<RE::BGSObjectInstance*>(a_event->weapon),
                std::addressof(target), std::addressof(cost));
            const float take = cost * s.vatsShotAPMult;
            auto* const avs = RE::ActorValue::GetSingleton();
            if (!avs || !avs->actionPoints || !(take > 0)) return;
            const float before = player->GetActorValue(*avs->actionPoints);
            player->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, *avs->actionPoints, -take);
            const float after = player->GetActorValue(*avs->actionPoints);
            if (s.vatsLog)
                REX::INFO("vats: a shot in VATS from '{}': {:.1f} AP (its cost {:.1f}, through the action's {:.1f}, over {} shots an attack {:.1f}, the perks' {:.1f}) x {:.2f}; AP {:.1f} to {:.1f}",
                    weapon->GetFullName(), take, base, actionCost, shots, beforePerks, cost, s.vatsShotAPMult, before, after);
        }

        std::int32_t HookedFired(void* a_sink, const FiredEvent* a_event, void* a_source)
        {
            const auto result = (*g_firedHook)(a_sink, a_event, a_source);
            const auto& s = GetSettings();
            if (s.vatsLog && a_event) {
                static int s_said = 0;
                if (s_said < 40) {
                    ++s_said;
                    auto* const form = a_event->weapon ? a_event->weapon->object : nullptr;
                    const char* name = form ? RE::TESFullName::GetFullName(*form).data() : nullptr;
                    REX::INFO("vats: VATSMenu's weapon-fired sink: '{}' from {} (the player {}), the trigger firing {}", name ? name : "?",
                        static_cast<const void*>(a_event->actor), static_cast<const void*>(RE::PlayerCharacter::GetSingleton()), g_fires.load());
                }
            }
            ChargeShot(a_event);
            return result;
        }
    }

    namespace
    {
        // [VATS] bEndAtNoAP: FO4VR's VatsMenuObj update (0x140bf1060) reads the player's AP each frame and, at 0 or below, calls
        // 0x140beee50, which sends VATSMenu kHide through the UI message queue (0x1420d69e0, type 3), unless a perk's wait for a shot
        // in flight holds it (0x141064dc0: VATS's +0xa8 and a perk on the player, not mirrored here). Once a menu, while the trigger fires.
        // Run before the eyes, each frame drawn: the camera's update, where Update runs, isn't called again after VATS's first frame
        // (ven3: no camera line for the 7.8 s VATS was up, and this check ran once, at 70 AP).
        void EndAtNoAP(const Settings& a_s, const void* a_menu)
        {
            if (!a_s.vatsEndAtNoAP || a_menu == g_ended.load()) return;
            auto* const player = RE::PlayerCharacter::GetSingleton();
            auto* const avs = RE::ActorValue::GetSingleton();
            if (!player || !avs || !avs->actionPoints) return;
            const float ap = player->GetActorValue(*avs->actionPoints);
            if (ap > 0) return;
            g_ended = a_menu;
            const bool sent = QueueMenuMessage("VATSMenu", static_cast<int>(RE::UI_MESSAGE_TYPE::kHide));
            if (a_s.vatsLog) REX::INFO("vats: AP {:.1f}: VATS ended, as FO4VR ends it ({})", ap, sent ? "VATSMenu hidden" : "no message queue");
        }
    }

    namespace
    {
        void InstallGunPick();
        void InstallPartsOnOverlay();
        void InstallLeaveView();
        void InstallCrit();
    }

    void Install()
    {
        const auto& s = GetSettings();
        InstallGunPick();
        InstallPartsOnOverlay();
        InstallLeaveView();
        InstallCrit();
        if (s.vatsShotAPMult <= 0 && !s.vatsLog) return;
        if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
            REX::WARN("vats: VATSMenu's weapon-fired sink is only known for 1.11.240; [VATS] fShotAPMult does nothing");
            return;
        }
        const auto vtable = RE::VTABLE::VATSMenuPrivate__VatsMenuObj[3].address();
        const auto slot = *reinterpret_cast<const std::uintptr_t*>(vtable + 8);
        const auto cost = REL::ID{ 2209661 }.address();
        const auto shotsFn = REL::ID{ 2224734 }.address();
        const bool sinkOk = slot == REL::ID{ 2224754 }.address();
        const bool costOk = BytesAre(cost + 0x1f, { 0xF3, 0x41, 0x0F, 0x10, 0x89, 0xF4, 0x00, 0x00, 0x00 }) && BytesAre(cost + 0x8d, { 0xE8 }) &&
                            RipTarget(cost + 0x8d, 1, 5) == REL::ID{ 2209662 }.address();
        const bool shotsOk = BytesAre(shotsFn + 0x44, { 0x8B, 0x1D }) && BytesAre(shotsFn + 0x4c, { 0x48, 0x8B, 0x15 }) && BytesAre(shotsFn + 0x60, { 0x8B, 0x1D }) &&
                             BytesAre(shotsFn + 0x68, { 0x0F, 0x45, 0x1D }) &&
                             RipTarget(shotsFn + 0x44, 2, 6) == REL::ID{ 1263059 }.address() + 8 && RipTarget(shotsFn + 0x4c, 3, 7) == REL::ID{ 4799685 }.address() &&
                             RipTarget(shotsFn + 0x60, 2, 6) == REL::ID{ 1529146 }.address() + 8 && RipTarget(shotsFn + 0x68, 3, 7) == REL::ID{ 604937 }.address() + 8;
        const auto settingIs = [](std::uint64_t a_id, std::string_view a_name) -> RE::Setting* {
            auto* const setting = reinterpret_cast<RE::Setting*>(REL::ID{ a_id }.address());
            return setting->GetKey() == a_name ? setting : nullptr;
        };
        if (shotsOk) {
            g_autoMeleeHits = settingIs(1263059, "uVATSNumAutoMeleeHits:VATS");
            g_autoShots = settingIs(1529146, "uVATSNumAutoShots:VATS");
            g_longBurstShots = settingIs(604937, "uVATSNumLongBurstShots:VATS");
            g_longBurstKeyword = reinterpret_cast<RE::BGSKeyword**>(REL::ID{ 4799685 }.address());
        }
        if (!sinkOk || !costOk) {
            REX::WARN("vats: VATSMenu's weapon-fired sink ({}) or the action cost ({}) isn't as expected; [VATS] fShotAPMult does nothing", sinkOk, costOk);
            return;
        }
        g_actionCost = reinterpret_cast<ActionCost_t*>(REL::ID{ 2209662 }.address());
        static REL::THookVFT<Fired_t> hook{ "VatsMenuObj weapon fired", RE::VTABLE::VATSMenuPrivate__VatsMenuObj[3], 1, &HookedFired };
        g_firedHook = &hook;
        hook.Init();
        REX::INFO("vats: VATSMenu's weapon-fired sink hooked: {}; the shots of an attack {} (auto {}, long burst {}, melee {})", hook.Enable() ? "installed" : "FAILED",
            shotsOk ? "known" : "not known: 1 a shot", g_autoShots ? g_autoShots->GetUInt() : 0, g_longBurstShots ? g_longBurstShots->GetUInt() : 0,
            g_autoMeleeHits ? g_autoMeleeHits->GetUInt() : 0);
    }

    // ---- [VATS] bGunPick: the target the gun points at, as FO4VR picks it ----
    // The flat VatsMenuObj keeps VATS's targets as references at +0x220 (a BSTArray, its count at +0x230), in the order it shows them
    // at +0x238 (8 bytes each, the first 4 the reference's index at +0x220; their count at +0x248), and the one selected as an index
    // into that order at +0x1230. Its SelectTarget (ID 2224767, 0x140b1c620) takes the object and an index: it checks it against +0x248
    // and +0x1230, writes +0x1230, clears the part (+0x1234 to -1) and tells the menu's movie (SetSelectedPart, PartInfos). The pad's next
    // and previous target (ID 2224750, 0x140b1a9c0) adds 1 or -1 to +0x1230, wraps it by +0x230 and jumps to it. The object's update (ID
    // 2224763, 0x140b1b910; the object, then the frame's seconds) finds the selected reference again at its new place after sorting
    // (+0x1230, +0x248, +0x238, +0x220). That update is hooked where the menu's state function (ID 2224771) calls it, at +0x60c and
    // +0x8b8, so the pick runs on the menu's own thread after the game's work, and selects as the game's own calls do.
    namespace
    {
        using MenuUpdate_t = void(void*, float);
        using SelectTarget_t = void(void*, std::uint32_t);
        REL::THook<MenuUpdate_t>* g_menuUpdate[2]{};
        SelectTarget_t* g_selectTarget = nullptr;
        // [VATS] bGunPart. The selected target's parts are at +0x318 (inline when the int at +0x310 is below 0, else a pointer there),
        // 0x38 bytes each with the part's node at +0x8, their count at +0x698; the menu's state function (ID 2224771) projects each
        // node's world place (+0xa0) on this same thread (+0x1191 to +0x1206). The selected part is at +0x1234. SelectPart (ID 2224746,
        // 0x140b19b20; the object, then the index) checks it against +0x698, writes +0x1234 and tells the movie, as the pad's own does.
        SelectTarget_t* g_selectPart = nullptr;

        // The menu's thread is one of the UI's job threads, alongside the main thread's use of the actors' scene graphs; it doesn't
        // walk them. It publishes the targets' form IDs in its order; the main thread, before the eyes, finds each one's place and
        // the gun's muzzle and publishes those; the menu's thread picks from the copies (FromPlaced, VatsLogic.h).
        std::mutex                 g_pickMutex;
        std::vector<std::uint32_t> g_pickWanted;
        std::vector<Placed>        g_pickPlaced;
        math::Vec3                 g_pickMuzzle, g_pickAlong;
        bool                       g_pickMuzzleOk = false;

        void GunPart(void* a_obj, float a_dt, bool a_first)
        {
            const auto& s = GetSettings();
            if (!s.vatsGunPart || !g_selectPart) return;
            static Hold s_hold;
            static std::uint32_t s_lastTarget = 0xFFFFFFFF;
            static std::chrono::steady_clock::time_point s_said{};
            if (a_first) s_hold = {};
            const auto* const obj = static_cast<const std::uint8_t*>(a_obj);
            const auto read32 = [obj](std::size_t a_at) { std::uint32_t v; std::memcpy(&v, obj + a_at, 4); return v; };
            const std::uint32_t count = read32(0x698), target = read32(0x1230);
            if (count == 0 || count > 64) return;
            if (target != s_lastTarget) {
                s_lastTarget = target;
                s_hold = {};
            }
            std::int32_t inlineFlag;
            std::memcpy(&inlineFlag, obj + 0x310, 4);
            const std::uint8_t* parts = obj + 0x318;
            if (inlineFlag >= 0) {
                std::uintptr_t p;
                std::memcpy(&p, obj + 0x318, 8);
                parts = reinterpret_cast<const std::uint8_t*>(p);
            }
            if (!parts) return;
            std::vector<math::Vec3> at(count);
            std::vector<bool> have(count, false);
            for (std::uint32_t i = 0; i < count; ++i) {
                std::uintptr_t node;
                std::memcpy(&node, parts + i * 0x38 + 8, 8);
                if (!node) continue;
                float w[3];
                std::memcpy(w, reinterpret_cast<const void*>(node + 0xa0), 12);
                at[i] = { w[0], w[1], w[2] };
                have[i] = true;
            }
            math::Vec3 muzzle, along;
            {
                std::scoped_lock l(g_pickMutex);
                if (!g_pickMuzzleOk) return;
                muzzle = g_pickMuzzle;
                along = g_pickAlong;
            }
            const int current = static_cast<int>(read32(0x1234));
            const int best = PickPart(muzzle, along, at, have, current >= 0 && current < static_cast<int>(count) ? current : -1, s.vatsGunPartKeep,
                s.vatsGunPartKeepShare);
            const int pick = Settle(s_hold, best, current >= 0 && current < static_cast<int>(count) ? current : -1, a_dt, s.vatsGunPartDelay);
            const auto now = std::chrono::steady_clock::now();
            if (pick >= 0) {
                g_selectPart(a_obj, static_cast<std::uint32_t>(pick));
                if (s.vatsLog)
                    REX::INFO("vats: the gun picks part {} of {}, {:.2f} degrees off; was {} ({:.2f} off), now {} ([VATS] bGunPart)", pick, count,
                        DegreesOff(muzzle, along, Candidate{ at[pick], 0 }), current,
                        current >= 0 && current < static_cast<int>(count) && have[static_cast<std::size_t>(current)] ? DegreesOff(muzzle, along, Candidate{ at[static_cast<std::size_t>(current)], 0 }) : -1.0f,
                        static_cast<int>(read32(0x1234)));
            } else if (s.vatsLog && now - s_said > std::chrono::seconds(1)) {
                s_said = now;
                REX::INFO("vats: gun part: {} parts, the gun nearest part {} ({:.1f} degrees off), part {} selected", count, best,
                    best >= 0 ? DegreesOff(muzzle, along, Candidate{ at[best], 0 }) : -1.0f, current);
            }
        }

        void GunPick(void* a_obj)
        {
            const auto& s = GetSettings();
            if (!s.vatsGunPick || !a_obj || !g_selectTarget) return;
            using clock = std::chrono::steady_clock;
            static clock::time_point s_last{}, s_said{};
            static Hold s_hold;
            const auto now = clock::now();
            float dt = s_last == clock::time_point{} ? 0 : std::chrono::duration<float>(now - s_last).count();
            if (dt > 0 && dt < s.vatsGunPickEvery) return;
            s_last = now;
            if (dt > 1) {   // a VATS opened again: start the delay from nothing
                s_hold = {};
                dt = 0;
            }
            const bool first = dt == 0;
            const auto* const obj = static_cast<const std::uint8_t*>(a_obj);
            const auto read32 = [obj](std::size_t a_at) { std::uint32_t v; std::memcpy(&v, obj + a_at, 4); return v; };
            const auto readPtr = [obj](std::size_t a_at) { std::uintptr_t v; std::memcpy(&v, obj + a_at, 8); return v; };
            const auto refs = reinterpret_cast<RE::TESObjectREFR* const*>(readPtr(0x220));
            const auto order = reinterpret_cast<const std::uint32_t*>(readPtr(0x238));
            const std::uint32_t refCount = read32(0x230), count = read32(0x248), selected = read32(0x1230);
            if (!refs || !order || count == 0 || count > 512) return;
            std::vector<std::uint32_t> ids(count, 0);
            for (std::uint32_t i = 0; i < count; ++i) {
                const std::uint32_t at = order[i * 2];
                auto* const ref = at < refCount ? refs[at] : nullptr;
                ids[i] = ref ? ref->GetFormID() : 0;
            }
            math::Vec3 muzzle, along;
            std::vector<Candidate> candidates;
            {
                std::scoped_lock l(g_pickMutex);
                g_pickWanted = ids;
                if (!g_pickMuzzleOk) return;
                muzzle = g_pickMuzzle;
                along = g_pickAlong;
                candidates = FromPlaced(ids, g_pickPlaced, muzzle, along);
            }
            static bool s_told = false;
            if (first) s_told = false;
            if (!s_told && s.vatsLog) {
                s_told = true;
                REX::INFO("vats: gun pick: picking on thread {} from the places the main thread finds", REX::W32::GetCurrentThreadId());
            }
            const int best = Pick(muzzle, along, candidates, s.vatsGunPickDegrees);
            const int current = selected < count ? static_cast<int>(selected) : -1;
            const int pick = Settle(s_hold, best, current, dt, s.vatsGunPickDelay);
            const auto id = [&](int a_i) { return a_i >= 0 ? ids[a_i] : 0u; };
            if (pick < 0) GunPart(a_obj, dt, first);   // the part, of a target that's staying
            if (pick >= 0) {
                g_selectTarget(a_obj, static_cast<std::uint32_t>(pick));
                if (s.vatsLog)
                    REX::INFO("vats: the gun picks target {} of {} ({:08X}), {:.1f} degrees off its bound: selected, the game's {} ({:08X}) before; now {}", pick, count,
                        id(pick), DegreesOff(muzzle, along, candidates[pick]), current, id(current), static_cast<int>(read32(0x1230)));
            } else if (s.vatsLog && now - s_said > std::chrono::seconds(1)) {
                s_said = now;
                std::string each;
                for (std::uint32_t i = 0; i < count && i < 6; ++i)
                    each += std::format("; {} {:08X} at ({:.0f} {:.0f} {:.0f}) r {:.0f}, {:.1f} degrees off", i, id(static_cast<int>(i)), candidates[i].center.x,
                        candidates[i].center.y, candidates[i].center.z, candidates[i].radius, std::min(DegreesOff(muzzle, along, candidates[i]), 999.0f));
                REX::INFO("vats: gun pick: {} targets; the gun on {}, held {:.2f} s; selected {} ({:08X}); the muzzle at ({:.0f} {:.0f} {:.0f}) along ({:.2f} {:.2f} {:.2f}){}",
                    count, best, s_hold.held, current, id(current), muzzle.x, muzzle.y, muzzle.z, along.x, along.y, along.z, each);
            }
        }
        // [VATS] bFloatChance: the target selected now, as the menu's thread finds it after the game's update (+0x1230 into the
        // order at +0x238, into the references at +0x220): its form ID, 0 for none. The main thread finds its head (PlaceFloat).
        std::atomic<std::uint32_t> g_selectedId{ 0 };
        void NoteSelected(const void* a_obj)
        {
            if (!a_obj) return;
            const auto* const obj = static_cast<const std::uint8_t*>(a_obj);
            const auto read32 = [obj](std::size_t a_at) { std::uint32_t v; std::memcpy(&v, obj + a_at, 4); return v; };
            const auto readPtr = [obj](std::size_t a_at) { std::uintptr_t v; std::memcpy(&v, obj + a_at, 8); return v; };
            const auto refs = reinterpret_cast<RE::TESObjectREFR* const*>(readPtr(0x220));
            const auto order = reinterpret_cast<const std::uint32_t*>(readPtr(0x238));
            const std::uint32_t refCount = read32(0x230), count = read32(0x248), selected = read32(0x1230);
            std::uint32_t id = 0;
            if (refs && order && selected < count && count <= 512) {
                const std::uint32_t at = order[selected * 2];
                auto* const ref = at < refCount ? refs[at] : nullptr;
                id = ref ? ref->GetFormID() : 0;
            }
            g_selectedId = id;
        }
        void HookedMenuUpdate0(void* a_obj, float a_seconds)
        {
            (*g_menuUpdate[0])(a_obj, a_seconds);
            GunPick(a_obj);
            NoteSelected(a_obj);
        }
        void HookedMenuUpdate1(void* a_obj, float a_seconds)
        {
            (*g_menuUpdate[1])(a_obj, a_seconds);
            GunPick(a_obj);
            NoteSelected(a_obj);
        }

        // [VATS] bFloatChance, on the main thread before the eyes: FO4VR's WSVATSModel (Fallout4VR.exe 1.2.72, 0x140c916f0) places its
        // panel each frame at VATS's target: the node of body part 1 (Head1) of the target's part data (0x140dc0740 with 1), else its
        // place raised by its height (0x140dd7130), then fVATSZ:VRUI (45) up, facing the headset, with the world's up as its own, and
        // sized fVATSScale:VRUI (0.6) plus fDynamicScaleFactor:VRUI (0.003) a unit past fDynamicScaleMinDist:VRUI (40) from the headset.
        // Here the head is found the same way, else the top of the target's 3D's bound (its centre raised by its radius, no more than
        // fGunPickRadius), else its place.
        std::mutex      g_floatMutex;
        math::Vec3      g_floatHead;
        math::Vec3      g_floatFrom;   // the player's place, for the parts' still layout (HookedPartProject)
        bool            g_floatOk = false;
        std::atomic<bool> g_menuUp{ false };
        std::atomic<bool> g_critArmed{ false };   // [VATS] bFireCrit: the critical button pressed, the next shot not yet made

        void PlaceFloat(const Settings& a_s, bool a_open)
        {
            if (!a_open) g_selectedId = 0;   // not to hang one over the last target as VATS opens again
            const std::uint32_t id = a_open ? g_selectedId.load() : 0;
            auto* const ref = id ? RE::TESForm::GetFormByID<RE::TESObjectREFR>(id) : nullptr;
            math::Vec3 head;
            const char* how = nullptr;
            if (ref) {
                auto* const root = ref->Get3D();
                auto* const actor = ref->As<RE::Actor>();
                auto* const parts = actor ? actor->GetBodyPartData() : nullptr;
                auto* const part = parts ? parts->partArray[RE::BGSBodyPartData::Head1] : nullptr;
                const RE::NiAVObject* node = root && part && !part->nodeName.empty() ? root->GetObjectByName(part->nodeName) : nullptr;
                if (node) {
                    head = { node->world.translate.x, node->world.translate.y, node->world.translate.z };
                    how = "its head node";
                } else if (root) {
                    const auto& c = root->worldBound.center;
                    head = { c.x, c.y, c.z + std::min(root->worldBound.fRadius, a_s.vatsGunPickRadius) };
                    how = "the top of its bound";
                } else {
                    head = { ref->data.location.x, ref->data.location.y, ref->data.location.z };
                    how = "its place";
                }
            }
            static std::uint32_t s_saidId = 0;
            static const char* s_saidHow = nullptr;
            if (a_s.vatsLog && ref && (id != s_saidId || how != s_saidHow))
                REX::INFO("vats: the hit chance hangs above {:08X}, from {} at ({:.0f} {:.0f} {:.0f}), {:.0f} units up ([VATS] bFloatChance)", id, how, head.x, head.y, head.z,
                    a_s.vatsFloatUp);
            s_saidId = ref ? id : 0;
            s_saidHow = ref ? how : nullptr;
            std::scoped_lock l(g_floatMutex);
            g_floatOk = ref != nullptr;
            g_floatHead = head;
            if (auto* const player = RE::PlayerCharacter::GetSingleton()) g_floatFrom = { player->data.location.x, player->data.location.y, player->data.location.z };
        }

        // The main thread's half, before the eyes each frame while VATS is up: each target the menu's thread last named, by its
        // skeleton's COM, and no bigger than fGunPickRadius: an actor's 3D bound can reach far past it (vgp5: a raider's 168 to 231
        // units round a middle that wandered 150 units, so the gun on the other raider picked it too). A reference with no 3D is at
        // its place with no radius; one that's gone is left out (FromPlaced puts it behind the gun).
        void PlaceTargets(const Settings& a_s, bool a_open)
        {
            if (!a_open) {
                std::scoped_lock l(g_pickMutex);
                g_pickWanted.clear();
                g_pickPlaced.clear();
                g_pickMuzzleOk = false;
                return;
            }
            std::vector<std::uint32_t> wanted;
            {
                std::scoped_lock l(g_pickMutex);
                wanted = g_pickWanted;
            }
            static const RE::BSFixedString& kCom = Forever<RE::BSFixedString>("COM");
            std::vector<Placed> placed;
            placed.reserve(wanted.size());
            for (const auto id : wanted) {
                auto* const ref = id ? RE::TESForm::GetFormByID<RE::TESObjectREFR>(id) : nullptr;
                if (!ref) continue;
                if (auto* const node = ref->Get3D()) {
                    const auto* const com = node->GetObjectByName(kCom);
                    const auto& c = com ? com->world.translate : node->worldBound.center;
                    placed.push_back({ id, { { c.x, c.y, c.z }, std::min(node->worldBound.fRadius, a_s.vatsGunPickRadius) } });
                } else
                    placed.push_back({ id, { { ref->data.location.x, ref->data.location.y, ref->data.location.z }, 0 } });
            }
            math::Vec3 muzzle, along;
            const bool muzzleOk = hands::WorldMuzzle(muzzle, along);
            static std::uint32_t s_said = 0;
            const auto thread = static_cast<std::uint32_t>(REX::W32::GetCurrentThreadId());
            if (a_s.vatsLog && !wanted.empty() && s_said != thread) {
                s_said = thread;
                REX::INFO("vats: gun pick: the targets' places found on thread {}: {} of {} named, the muzzle {}", thread, placed.size(), wanted.size(),
                    muzzleOk ? "known" : "not known");
            }
            std::scoped_lock l(g_pickMutex);
            g_pickPlaced = std::move(placed);
            g_pickMuzzleOk = muzzleOk;
            if (muzzleOk) {
                g_pickMuzzle = muzzle;
                g_pickAlong = along;
            }
        }

        using callsite::CallsTo;

        // [VATS] bLeaveView. VATS's per-frame update (ID 2224723, in VATSMenu's vtable at 0x1425418e0, on the UI's job thread) calls its
        // camera's update (ID 2214907) with the menu object's +0x120 unless the free camera is on. That function, once its camera node
        // (+0x90) is set and +0xa0 isn't 0, writes the node's turn and place, updates it, writes PlayerCamera +0x168, makes the world
        // camera's frustum from that field of view (ID 2317601 at +0x303, through NiCamera::SetViewFrustum), and calls 0x142183870 with
        // it. vez3 and vez4 caught those frustum writes on job threads 528 to 548, about once a frame, the left eye's render racing them.
        // The guard's branch (+0x277, je to +0x320, the step's end) becomes a jmp: the function goes on as if the flag were 0.
        void InstallLeaveView()
        {
            if (!GetSettings().vatsLeaveView) return;
            if (!Known()) return;
            const auto step = REL::ID{ 2214907 }.address();
            const bool ok = BytesAre(step + 0x270, { 0x40, 0x38, 0xBB, 0xA0, 0x00, 0x00, 0x00, 0x0F, 0x84, 0xA3, 0x00, 0x00, 0x00 }) &&
                            CallsTo(2214907, 0x303, 2317601);
            if (!ok) {
                REX::WARN("vats: VATS's camera step (ID 2214907) isn't as expected; [VATS] bLeaveView does nothing");
                return;
            }
            const std::uint8_t jump[]{ 0xE9, 0xA4, 0x00, 0x00, 0x00, 0x90 };   // jmp +0x320, nop
            const bool written = REL::WriteSafe(step + 0x277, jump, sizeof jump);
            REX::INFO("vats: VATS's camera leaves the view alone (bLeaveView): {}", written ? "the step that moves it is skipped" : "FAILED to write");
        }

        // [VATS] bPartsOnOverlay. The menu's state function (ID 2224771) places the boxes over the target's parts by projecting
        // each part's node through the world camera (WorldRootCamera, ID 2228956, at +0x1131) with NiCamera's world-to-screen (ID
        // 2270343, 0x1416d2270: it reads only the camera's worldToCam and port), at +0x1215, in the loop over the parts that ends in
        // UpdatePartPositions. The camera holds the game's whole view, which the overlay shows at fHudScale of the eye. That call gets
        // a copy with the overlay's frustum (markers::OverlayCamera), as the quest markers do. The same projection of the target
        // itself (+0xab6) is left as the game has it: given the overlay's camera too, the menu showed the other raider as the
        // target while the selection stayed on the one the gun picked, 30 degrees right, inside the overlay near its edge (pof1).
        // Why isn't known.
        using Project_t = bool(RE::NiCamera*, const RE::NiPoint3*, float*, float*, float*, float);
        REL::THook<Project_t>* g_partProject[1]{};
        std::atomic<std::uint32_t> g_partsMoved{ 0 }, g_partsLeft{ 0 };

        // [VATS] bFloatChance: the parts laid out round the middle of the stage as they stand round the target, seen square from the
        // player (its right and the world's up, fFloatPartsSpread a unit), whatever the camera does. Left to the game, with a scope the
        // box jumped between two places from one update to the next, and was hidden at one, so the cut often met an empty square
        // (vfs1, vfs3). All of them at one point (vfs4) kept the box still, but the stick no longer changed the part (vfp1): the game
        // picks the next part by its direction on screen. Which way is right and up on the stage is taken from the game's own
        // projection of the target's head and points beside it, so only the camera's turn, never its place or zoom, counts.
        std::atomic<std::uint32_t> g_partsPinned{ 0 };
        std::atomic<int> g_stageRight{ 0 }, g_stageUp{ 0 };

        template <int I>
        bool HookedPartProject(RE::NiCamera* a_cam, const RE::NiPoint3* a_world, float* a_x, float* a_y, float* a_z, float a_tolerance)
        {
            const auto& s = GetSettings();
            if (s.vatsFloatChance) {
                const bool ahead = (*g_partProject[I])(a_cam, a_world, a_x, a_y, a_z, a_tolerance);
                math::Vec3 head, from;
                bool ok;
                {
                    std::scoped_lock l(g_floatMutex);
                    ok = g_floatOk;
                    head = g_floatHead;
                    from = g_floatFrom;
                }
                math::Vec3 fwd{ head.x - from.x, head.y - from.y, 0.0f };
                const float flat = std::sqrt(fwd.x * fwd.x + fwd.y * fwd.y);
                fwd = flat > 1.0f ? math::Vec3{ fwd.x / flat, fwd.y / flat, 0.0f } : math::Vec3{ 0.0f, 1.0f, 0.0f };
                const math::Vec3 right{ fwd.y, -fwd.x, 0.0f };
                if (ok && a_cam) {
                    // The stage's sense of right and up, from the game's camera; kept from the last time the head was ahead of it.
                    float hx = 0, hy = 0, hz = 0, rx = 0, ry = 0, rz = 0, ux = 0, uy = 0, uz = 0;
                    const RE::NiPoint3 h{ head.x, head.y, head.z }, r{ head.x + right.x * 64.0f, head.y + right.y * 64.0f, head.z }, u{ head.x, head.y, head.z + 64.0f };
                    if ((*g_partProject[I])(a_cam, &h, &hx, &hy, &hz, a_tolerance) && (*g_partProject[I])(a_cam, &r, &rx, &ry, &rz, a_tolerance) &&
                        (*g_partProject[I])(a_cam, &u, &ux, &uy, &uz, a_tolerance)) {
                        if (std::abs(rx - hx) > 1e-5f) g_stageRight = rx > hx ? 1 : -1;
                        if (std::abs(uy - hy) > 1e-5f) g_stageUp = uy > hy ? 1 : -1;
                    }
                }
                const int sr = g_stageRight.load(), su = g_stageUp.load();
                if (ok && a_world && sr && su) {
                    // About the chest, a little below the head, at the middle.
                    const math::Vec3 d{ a_world->x - head.x, a_world->y - head.y, a_world->z - (head.z - 50.0f) };
                    if (a_x) *a_x = std::clamp(0.5f + sr * (d.x * right.x + d.y * right.y) * s.vatsFloatPartsSpread, 0.05f, 0.95f);
                    if (a_y) *a_y = std::clamp(0.5f + su * d.z * s.vatsFloatPartsSpread, 0.05f, 0.95f);
                } else {
                    if (a_x) *a_x = 0.5f;
                    if (a_y) *a_y = 0.5f;
                }
                if (a_z && (!ahead || !(*a_z >= 0.0f && *a_z <= 1.0f))) *a_z = 0.5f;
                ++g_partsPinned;
                return true;
            }
            alignas(16) std::byte buffer[sizeof(RE::NiCamera)]{};
            auto* const copy = reinterpret_cast<RE::NiCamera*>(buffer);
            if (a_cam && markers::OverlayCamera(a_cam, copy)) {
                ++g_partsMoved;
                return (*g_partProject[I])(copy, a_world, a_x, a_y, a_z, a_tolerance);
            }
            ++g_partsLeft;
            return (*g_partProject[I])(a_cam, a_world, a_x, a_y, a_z, a_tolerance);
        }

        void InstallPartsOnOverlay()
        {
            const auto& s = GetSettings();
            if (!s.vatsPartsOnOverlay && !s.vatsFloatChance) return;
            if (!Known()) return;
            const bool ok = CallsTo(2224771, 0x1131, 2228956) && CallsTo(2224771, 0x1215, 2270343);
            if (!ok) {
                REX::WARN("vats: VATS's part placing (ID 2224771) isn't as expected; [VATS] bPartsOnOverlay and bFloatChance's still boxes do nothing");
                return;
            }
            static REL::THook<Project_t> parts{ "VATS menu, its parts' places on screen", REL::ID{ 2224771 }, 0x1215, &HookedPartProject<0> };
            g_partProject[0] = &parts;
            parts.Init();
            REX::INFO("vats: VATS's part boxes placed {}: {}", s.vatsFloatChance ? "still round the middle of the stage (bFloatChance)" : "for the overlay (bPartsOnOverlay)", parts.Enable() ? "installed" : "FAILED");
        }

        void InstallGunPick()
        {
            const auto& s = GetSettings();
            if (!s.vatsGunPick && !s.vatsFloatChance) return;
            if (!Known()) return;
            const auto select = REL::ID{ 2224767 }.address(), update = REL::ID{ 2224763 }.address(), cycle = REL::ID{ 2224750 }.address();
            const bool selectOk = BytesAre(select + 0x1b, { 0x3B, 0x91, 0x48, 0x02, 0x00, 0x00 }) && BytesAre(select + 0x27, { 0x3B, 0x91, 0x30, 0x12, 0x00, 0x00 }) &&
                                  BytesAre(select + 0x4b, { 0x89, 0x91, 0x30, 0x12, 0x00, 0x00 }) && CallsTo(2224750, 0x64, 2224767, 0xE9) &&
                                  BytesAre(cycle + 0x0a, { 0x44, 0x8B, 0x81, 0x30, 0x02, 0x00, 0x00 }) && BytesAre(cycle + 0x1e, { 0x03, 0x99, 0x30, 0x12, 0x00, 0x00 });
            const bool updateOk = BytesAre(update + 0x0a, { 0xF3, 0x0F, 0x58, 0x89, 0xB8, 0x15, 0x00, 0x00 }) && BytesAre(update + 0x62, { 0x8B, 0x87, 0x30, 0x12, 0x00, 0x00 }) &&
                                  BytesAre(update + 0x70, { 0x3B, 0x87, 0x48, 0x02, 0x00, 0x00 }) && BytesAre(update + 0x7a, { 0x48, 0x8B, 0x87, 0x38, 0x02, 0x00, 0x00 }) &&
                                  BytesAre(update + 0x84, { 0x48, 0x8B, 0x87, 0x20, 0x02, 0x00, 0x00 });
            const bool sitesOk = CallsTo(2224771, 0x60c, 2224763) && CallsTo(2224771, 0x8b8, 2224763);
            if (!selectOk || !updateOk || !sitesOk) {
                REX::WARN("vats: VATS's target selection (select {}, update {}, its calls {}) isn't as expected; [VATS] bGunPick and bFloatChance do nothing", selectOk, updateOk, sitesOk);
                return;
            }
            g_selectTarget = reinterpret_cast<SelectTarget_t*>(select);
            if (s.vatsGunPart) {
                const auto part = REL::ID{ 2224746 }.address(), state = REL::ID{ 2224771 }.address();
                const bool partOk = BytesAre(part + 0x0c, { 0x8B, 0x81, 0x30, 0x12, 0x00, 0x00 }) && BytesAre(part + 0x8d, { 0x3B, 0xAF, 0x98, 0x06, 0x00, 0x00 }) &&
                                    BytesAre(part + 0xe5, { 0x89, 0xAF, 0x34, 0x12, 0x00, 0x00 }) && BytesAre(state + 0x1136, { 0x41, 0x83, 0xBE, 0x98, 0x06, 0x00, 0x00, 0x00 }) &&
                                    BytesAre(state + 0x1191, { 0x45, 0x8B, 0x86, 0x10, 0x03, 0x00, 0x00 }) && BytesAre(state + 0x11c9, { 0x49, 0x83, 0x7C, 0x09, 0x08, 0x00 }) &&
                                    BytesAre(state + 0x1206, { 0x48, 0x81, 0xC2, 0xA0, 0x00, 0x00, 0x00 });
                if (partOk) g_selectPart = reinterpret_cast<SelectTarget_t*>(part);
                REX::INFO("vats: the part by the gun ([VATS] bGunPart): {}{}", partOk ? "on" : "VATS's parts aren't as expected: off", s.vatsGunPick ? "" : ", but it needs bGunPick");
            }
            static REL::THook<MenuUpdate_t> first{ "VATS menu, its object's update (1)", REL::ID{ 2224771 }, 0x60c, &HookedMenuUpdate0 };
            static REL::THook<MenuUpdate_t> second{ "VATS menu, its object's update (2)", REL::ID{ 2224771 }, 0x8b8, &HookedMenuUpdate1 };
            g_menuUpdate[0] = &first;
            g_menuUpdate[1] = &second;
            first.Init();
            second.Init();
            const bool a = first.Enable(), b = second.Enable();
            REX::INFO("vats: VATS's target update hooked for{}{}: {}, {}", s.vatsGunPick ? " bGunPick" : "", s.vatsFloatChance ? " bFloatChance" : "",
                a ? "installed" : "FAILED", b ? "installed" : "FAILED");
        }
    }

    void Update()
    {
        const auto& s = GetSettings();
        static const RE::BSFixedString& kVats = Forever<RE::BSFixedString>("VATSMenu");
        auto* const ui = RE::UI::GetSingleton();
        const bool open = ui && menus::IsOpen(ui, kVats);
        static bool s_wasOpen = false;
        if (!open) {
            if (s_wasOpen && s.vatsLog) REX::INFO("vats: VATSMenu gone");
            s_wasOpen = false;
            g_letThrough = nullptr;
            g_layerOk = false;
            g_walking = false;
            if (g_stickGiven) {
                // VATS closed with the stick held: one 'Move' event at rest, or the player walks on until the stick moves again.
                g_stickGiven = false;
                actions::Move(false, 0, 0);
            }
            g_ended = nullptr;
            g_fires = false;
            return;
        }
        s_wasOpen = true;
        ShowHands(s, "after the camera's update");
        if ((!s.vatsFire && !s.vatsWalk) || !Known()) {
            g_fires = false;
            return;
        }
        const auto menu = menus::Get(ui, kVats);
        if (!menu) {
            g_fires = false;
            return;
        }
        if (menu.get() != g_letThrough) {
            const auto address = reinterpret_cast<std::uintptr_t>(menu.get());
            if (*reinterpret_cast<const std::uintptr_t*>(address) != RE::VTABLE::VATSMenu[0].address()) {
                REX::WARN("vats: VATSMenu isn't the game's own menu; fighting not let through");
                g_letThrough = menu.get();
                g_fires = false;
                return;
            }
            const auto obj = *reinterpret_cast<const std::uintptr_t*>(address + kObjOffset);
            if (!obj || *reinterpret_cast<const std::uintptr_t*>(obj) != REL::Offset{ kObjVtable }.address()) {
                REX::WARN("vats: VATSMenu's +{:#x} isn't its VatsMenuObj; fighting not let through", kObjOffset);
                g_letThrough = menu.get();
                g_fires = false;
                return;
            }
            auto* const layer = *reinterpret_cast<RE::BSInputEnableLayer**>(obj + kLayerOffset);
            auto* const manager = RE::BSInputEnableManager::GetSingleton();
            if (!layer || !manager) {
                REX::WARN("vats: VATSMenu has no input layer yet");
                g_fires = false;
                return;
            }
            // The manager keeps each layer's flags, wrapper and debug name at the layer's ID: the menu's must be the one it named.
            const auto id = layer->layerID;
            static const RE::BSFixedString& kName = Forever<RE::BSFixedString>("VATS Menu Input Layer");
            const bool named = id < manager->debugNames.size() && id < manager->layerWrappers.size() && id < manager->layers.size() &&
                               manager->debugNames[id] == kName && manager->layerWrappers[id].get() == layer;
            if (!named) {
                REX::WARN("vats: VatsMenuObj's +{:#x} ({}, ID {}) isn't the manager's 'VATS Menu Input Layer'; fighting not let through",
                    kLayerOffset, static_cast<const void*>(layer), id);
                g_letThrough = menu.get();
                g_fires = false;
                return;
            }
            const auto before = manager->layers[id].inputUserEvents.underlying();
            if (s.vatsFire) {
                const bool done = manager->EnableUserEvent(id, RE::UserEvents::USER_EVENT_FLAG::kFighting, true, RE::UserEvents::SENDER_ID::kMenu);
                REX::INFO("vats: VATSMenu up; fighting let through its input layer {} ({}: {:#x} to {:#x}), as FO4VR's: the trigger fires", id,
                    done ? "done" : "refused", before, manager->layers[id].inputUserEvents.underlying());
            }
            g_letThrough = menu.get();
            g_layerId = id;
            g_layerOk = true;
            g_walking = false;
        }
        // [VATS] bWalk: the stick walks while targets are picked, and not while VATS plays the shots out, as in FO4VR (the user's play
        // test of 2026-11-17, item 20). VATS's layer blocks movement (0x80a: looking, menus and VATS); the game's own
        // bVATSMovementEvents:VATS lets nothing more through (vmw1). Let through, the pad's stick still didn't walk (vwk1), nor did
        // the stick written into the player's controls (PlayerControls' moveInputVec, vwl1).
        if (s.vatsWalk && g_layerOk) {
            auto* const vatsState = RE::VATS::GetSingleton();
            const bool walk = !(vatsState && vatsState->mode.any(RE::VATS::VATS_MODE_ENUM::kPlayback));
            auto* const manager = RE::BSInputEnableManager::GetSingleton();
            if (manager && walk != g_walking && g_layerId < manager->layers.size()) {
                const auto before = manager->layers[g_layerId].inputUserEvents.underlying();
                const bool done = manager->EnableUserEvent(g_layerId, RE::UserEvents::USER_EVENT_FLAG::kMovement, walk, RE::UserEvents::SENDER_ID::kMenu);
                g_walking = walk;
                if (s.vatsLog) REX::INFO("vats: movement {} VATS's input layer {} ({}: {:#x} to {:#x}) ([VATS] bWalk)", walk ? "let through" : "stopped at", g_layerId,
                    done ? "done" : "refused", before, manager->layers[g_layerId].inputUserEvents.underlying());
            }
            {
                // In VATS the pad's stick is 'ChangePart' (vwm2's input events), so it goes as NGVR's own 'Move' events, which the player's
                // movement handler takes as it takes the pad's outside VATS (the user, 2026-11-18). vwm2: 960 units in 4.5 s.
                const auto stick = walk ? input::LastMove() : input::Axes{};
                bool moving = stick.x != 0 || stick.y != 0;
                // [VATS] fWalkAPPerMetre: the walk costs AP by the ground it covers while the stick's sent (the user's play test of
                // 2026-11-19, items 3 and 25), and stops when there's too little for the next step. The walk's own metres are the
                // player's place from frame to frame across the ground, a metre 70 units; a frame's step is short, so it's taken at once.
                static RE::NiPoint3 s_from{};
                static bool s_fromSet = false;
                static float s_metres = 0, s_taken = 0;
                static std::chrono::steady_clock::time_point s_told{};
                auto* const player = RE::PlayerCharacter::GetSingleton();
                auto* const avs = RE::ActorValue::GetSingleton();
                if (s.vatsWalkAPPerMetre > 0 && player && avs && avs->actionPoints) {
                    const auto& at = player->data.location;
                    if (g_stickGiven && s_fromSet) {
                        const float dx = at.x - s_from.x, dy = at.y - s_from.y;
                        const float metres = std::sqrt(dx * dx + dy * dy) / 70.0f;
                        if (metres > 0 && metres < 5) {   // not a load's or a teleport's jump
                            const float take = metres * s.vatsWalkAPPerMetre;
                            player->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, *avs->actionPoints, -take);
                            s_metres += metres;
                            s_taken += take;
                        }
                    }
                    s_from = at;
                    s_fromSet = true;
                    const float ap = player->GetActorValue(*avs->actionPoints);
                    if (moving && ap <= 0) {   // the last step takes it to 0, so bEndAtNoAP ends VATS
                        moving = false;
                        if (s.vatsLog && g_stickGiven) REX::INFO("vats: AP {:.1f}, too little to walk on ([VATS] fWalkAPPerMetre)", ap);
                    }
                    if (s.vatsLog && s_metres > 0 && std::chrono::steady_clock::now() - s_told > std::chrono::seconds(1)) {
                        s_told = std::chrono::steady_clock::now();
                        REX::INFO("vats: walked {:.2f} m in VATS: {:.1f} AP, {:.1f} left ([VATS] fWalkAPPerMetre {:.1f})", s_metres, s_taken, ap, s.vatsWalkAPPerMetre);
                        s_metres = s_taken = 0;
                    }
                }
                if (!moving) s_fromSet = false;
                actions::Move(moving, moving ? stick.x : 0.0f, moving ? stick.y : 0.0f);
                if (moving != g_stickGiven && s.vatsLog) REX::INFO("vats: the moving stick {} as 'Move' events ([VATS] bWalk)", moving ? "sent" : "stopped");
                g_stickGiven = moving;
            }
        }
        g_fires = s.vatsFire;
    }

    namespace
    {
        // [Debug] bLogStretch: the user saw an NPC's head (its hair) stretch out further and further while VATS was up, and go back as it
        // closed (2026-11-16, F10 2332 to 2336). In the harness it's the hair's Havok cloth: FE009970's Hair_Cloth_Root 124 to 430 units
        // from its root (vh4), not in every load, as the dummies' looks are picked per load. Each frame in VATS, for each nearby actor
        // with cloth bones (a name with "Cloth"), the furthest of them from its head node; once a second the three that reached
        // furthest, with the least and most over that second. A head's own hair is within about 40 units of it.
        struct ClothSpan
        {
            float lo = 1e9f, hi = 0;
            const char* name = "";
        };
        std::unordered_map<std::uint32_t, ClothSpan> g_cloth;

        void ClothWalk(const RE::NiAVObject* a_obj, const RE::NiPoint3& a_head, float& a_far, const char*& a_name, int a_depth)
        {
            if (!a_obj || a_depth > 64) return;
            const std::string_view name = a_obj->name.empty() ? std::string_view{} : std::string_view{ a_obj->name.c_str() };
            if (name.find("Cloth") != std::string_view::npos) {
                const auto& t = a_obj->world.translate;
                const float dx = t.x - a_head.x, dy = t.y - a_head.y, dz = t.z - a_head.z;
                const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (d > a_far) { a_far = d; a_name = a_obj->name.c_str(); }
            }
            if (auto* const node = const_cast<RE::NiAVObject*>(a_obj)->IsNode())
                for (const auto& c : node->children) ClothWalk(c.get(), a_head, a_far, a_name, a_depth + 1);
        }

        void LogStretch()
        {
            auto* const lists = RE::ProcessLists::GetSingleton();
            auto* const me = RE::PlayerCharacter::GetSingleton();
            if (!lists || !me) return;
            static const RE::BSFixedString& kHead = Forever<RE::BSFixedString>("Head");
            for (const auto& h : lists->highActorHandles) {
                auto a = h.get();
                if (!a || a.get() == me) continue;
                auto* const root = a->Get3D();
                if (!root) continue;
                const auto* const head = root->GetObjectByName(kHead);
                float far = -1;
                const char* name = "";
                ClothWalk(root, head ? head->world.translate : root->world.translate, far, name, 0);
                if (far < 0) continue;
                auto& span = g_cloth[a->GetFormID()];
                span.lo = std::min(span.lo, far);
                if (far > span.hi) { span.hi = far; span.name = name; }
            }
            static auto s_last = std::chrono::steady_clock::now();
            const auto now = std::chrono::steady_clock::now();
            if (now - s_last < std::chrono::seconds(1)) return;
            s_last = now;
            std::vector<std::pair<std::uint32_t, ClothSpan>> rows(g_cloth.begin(), g_cloth.end());
            g_cloth.clear();
            std::sort(rows.begin(), rows.end(), [](const auto& x, const auto& y) { return x.second.hi > y.second.hi; });
            std::string line;
            for (std::size_t i = 0; i < rows.size() && i < 3; ++i)
                line += std::format("; {:08X} {} {:.0f} to {:.0f}", rows[i].first, rows[i].second.name, rows[i].second.lo, rows[i].second.hi);
            REX::INFO("stretch: in VATS, {} actors with cloth, their cloth's furthest from the head over the last second{}", rows.size(), line);
        }
    }

    void BeforeEyes()
    {
        const auto& s = GetSettings();
        if (s.logStretch) {
            static const RE::BSFixedString& kVatsMenu = Forever<RE::BSFixedString>("VATSMenu");
            auto* const u = RE::UI::GetSingleton();
            if (u && menus::IsOpen(u, kVatsMenu)) LogStretch();
        }
        if (!s.vatsShowHands && !s.vatsEndAtNoAP && !s.vatsLog && !s.vatsGunPick && !s.vatsFloatChance) return;
        static const RE::BSFixedString& kVats = Forever<RE::BSFixedString>("VATSMenu");
        auto* const ui = RE::UI::GetSingleton();
        static bool s_wasOpen = false;
        static auto s_logged = std::chrono::steady_clock::time_point{};
        if (!ui || !menus::IsOpen(ui, kVats)) {
            if (s_wasOpen && s.vatsLog) ngvr::LogSteps("VATS gone");
            if (s_wasOpen && s.vatsGunPick) PlaceTargets(s, false);
            if (s_wasOpen && s.vatsFloatChance) PlaceFloat(s, false);
            g_menuUp = false;
            if (s_wasOpen && g_critArmed.exchange(false)) REX::INFO("vats: VATS gone before a shot: the critical not spent, the meter as it was ([VATS] bFireCrit)");
            if (s_wasOpen && s.vatsLog && s.vatsPartsOnOverlay)
                REX::INFO("vats: VATS's boxes placed for the overlay {} times, as the game had them {} times", g_partsMoved.exchange(0), g_partsLeft.exchange(0));
            if (s_wasOpen && s.vatsLog && s.vatsFloatChance) REX::INFO("vats: VATS's part boxes laid out still round the middle of the stage {} times (the stage's right {}, up {})", g_partsPinned.exchange(0), g_stageRight.load(), g_stageUp.load());
            s_wasOpen = false;
            return;
        }
        g_menuUp = true;
        if (!s_wasOpen && s.vatsCritChargeTest >= 0)
            if (auto* const player = RE::PlayerCharacter::GetSingleton()) {
                REX::INFO("vats: the critical meter set to {:.1f} as VATS opens, was {:.1f} ([Debug] fVatsCritCharge)", s.vatsCritChargeTest, player->vatsCriticalCharge);
                player->vatsCriticalCharge = std::min(s.vatsCritChargeTest, 100.0f);
            }
        if (s.vatsGunPick && g_selectTarget) PlaceTargets(s, true);
        if (s.vatsFloatChance && g_selectTarget) PlaceFloat(s, true);
        if (s.vatsLog && (!s_wasOpen || std::chrono::steady_clock::now() - s_logged > std::chrono::seconds(1))) {
            ngvr::LogSteps(s_wasOpen ? "in VATS" : "VATS up");
            s_logged = std::chrono::steady_clock::now();
        }
        s_wasOpen = true;
        if (s.vatsShowHands) ShowHands(s, "before the eyes");
        // The trigger let through by Update on VATS's first frame; it's set false again as the camera's update returns after VATS.
        if (g_fires.load())
            if (const auto menu = menus::Get(ui, kVats)) EndAtNoAP(s, menu.get());
    }

    bool TriggerFires() { return g_fires.load(); }

    // ---- [VATS] bFireCrit: the critical button with bFire ----
    // VATSMenu's user-event handler (ID 2224757, 0x140b1ae90, the menu's input object at +0xb0) calls ApplyCritical (ID 2224752,
    // 0x140b1aa70) on its VatsMenuObj at +0x4db for the event of that name, which VATS's map puts on the pad's X (0x4000; "context 14
    // map, pad (3): Cancel=0x100 Cancel=0x2000 ApplyCritical=0x4000"). ApplyCritical goes on when the meter's full (the player's
    // vatsCriticalCharge at +0xd48 at 100.0, or vatsCriticalCount at +0xd4c above 0) and marks VATS's queued attacks; with bFire there
    // are none, so the button did nothing (the user, 2026-11-19, items 2 and 26). VATS's own launch for a critical attack ORs 0x1000000
    // into each projectile's flags (+0x260, 0x140e5d46c), and the hit's data (0x140e3aa4f) makes a hit from such a projectile critical:
    // the gun's critical damage and effect. Here the button arms the meter, and the next projectile of the player's in VATS gets that
    // flag; the meter's spent then. VATS closing first leaves it full.
    namespace
    {
        using ApplyCrit_t = void(void*);
        REL::THook<ApplyCrit_t>* g_applyCrit = nullptr;
        std::chrono::steady_clock::time_point g_critSpentAt{};   // the shot's other projectiles (a shotgun's) launch within the same call
        constexpr std::uint64_t kCriticalProjectile = 0x1000000;

        void HookedApplyCrit(void* a_obj)
        {
            const auto& s = GetSettings();
            if (!s.vatsFire || !s.vatsFireCrit) {
                (*g_applyCrit)(a_obj);
                return;
            }
            auto* const player = RE::PlayerCharacter::GetSingleton();
            const float charge = player ? player->vatsCriticalCharge : 0;
            const std::uint32_t banked = player ? player->vatsCriticalCount : 0;
            const bool full = charge >= 100.0f || banked > 0;
            const bool was = g_critArmed.exchange(g_critArmed.load() || full);
            REX::INFO("vats: the critical button (the game's ApplyCritical) with the meter at {:.1f} and {} banked: {} ([VATS] bFireCrit)", charge, banked,
                was ? "already armed" : full ? "armed, the next shot in VATS is a critical" : "not full, nothing");
        }

        void InstallCrit()
        {
            const auto& s = GetSettings();
            if (!s.vatsFire || !s.vatsFireCrit) return;
            if (REX::FModule::GetExecutingModule().GetFileVersion() != REL::Version{ 1, 11, 240, 0 }) {
                REX::WARN("vats: VATSMenu's ApplyCritical call is only known for 1.11.240; [VATS] bFireCrit does nothing");
                return;
            }
            if (!callsite::CallsTo(2224757, 0x4db, 2224752)) {
                REX::WARN("vats: VATSMenu's ApplyCritical call isn't where expected; [VATS] bFireCrit does nothing");
                return;
            }
            static REL::THook<ApplyCrit_t> hook{ "VATS menu, ApplyCritical", REL::ID{ 2224757 }, 0x4db, &HookedApplyCrit };
            g_applyCrit = &hook;
            hook.Init();
            REX::INFO("vats: the critical button with bFire: {}", hook.Enable() ? "installed" : "FAILED");
        }
    }

    bool CritPress(int a_hand, bool a_held)
    {
        static bool s_taken[2]{}, s_was[2]{};
        if (a_hand < 0 || a_hand > 1) return false;
        const bool down = a_held && !s_was[a_hand];
        s_was[a_hand] = a_held;
        if (!a_held) {
            s_taken[a_hand] = false;
            return false;
        }
        if (s_taken[a_hand]) return true;
        // Not full, or not the hand [VATS] sCritHand names: the press is the button's own.
        const int mask = GetSettings().vatsCritHands & (a_hand == GetSettings().gunHand ? 1 : 2);
        if (!down || !CritTakes() || mask == 0) return false;
        auto* const player = RE::PlayerCharacter::GetSingleton();
        const float charge = player ? player->vatsCriticalCharge : 0;
        const std::uint32_t banked = player ? player->vatsCriticalCount : 0;
        s_taken[a_hand] = true;
        const bool was = g_critArmed.exchange(true);
        REX::INFO("vats: the {} hand's lower button with the meter at {:.1f} and {} banked: {} ([VATS] bFireCrit)", a_hand == 0 ? "left" : "right", charge,
            banked, was ? "already armed" : "armed, the next shot in VATS is a critical");
        if (!was)
            if (auto* const headset = GetHeadset()) headset->Haptic(a_hand, 0.08f, 0.6f);
        return true;
    }

    bool CritTakes()
    {
        const auto& s = GetSettings();
        if (!s.vatsFire || !s.vatsFireCrit || !g_fires.load() || !g_menuUp.load()) return false;
        auto* const player = RE::PlayerCharacter::GetSingleton();
        return player && (player->vatsCriticalCharge >= 100.0f || player->vatsCriticalCount > 0);
    }

    bool CritArmed() { return g_critArmed.load(); }

    bool CritWanted()
    {
        const auto& s = GetSettings();
        return s.vatsFire && s.vatsFireCrit && g_applyCrit;
    }

    void Launched(RE::TESObjectREFR* a_projectile, RE::TESObjectREFR* a_shooter)
    {
        auto* const player = RE::PlayerCharacter::GetSingleton();
        if (!a_projectile || !player || a_shooter != player) return;
        const auto now = std::chrono::steady_clock::now();
        const bool sameShot = now - g_critSpentAt < std::chrono::milliseconds(5);
        if (!g_critArmed.load() && !sameShot) return;
        if (!g_menuUp.load()) return;
        const auto type = a_projectile->GetFormType();
        const bool projectile = type == RE::ENUM_FORM_ID::kPGRE || type == RE::ENUM_FORM_ID::kPMIS || type == RE::ENUM_FORM_ID::kPARW ||
                                type == RE::ENUM_FORM_ID::kPFLA || type == RE::ENUM_FORM_ID::kPCON || type == RE::ENUM_FORM_ID::kPBAR ||
                                type == RE::ENUM_FORM_ID::kPBEA || type == RE::ENUM_FORM_ID::kPHZD;
        if (!projectile) return;
        auto* const p = static_cast<RE::Projectile*>(a_projectile);
        p->flags |= kCriticalProjectile;
        if (sameShot && !g_critArmed.load()) {
            REX::INFO("vats: projectile {:08X} of the same shot marked critical too ([VATS] bFireCrit)", p->GetFormID());
            return;
        }
        g_critArmed = false;
        g_critSpentAt = now;
        const float charge = player->vatsCriticalCharge;
        const std::uint32_t banked = player->vatsCriticalCount;
        if (charge >= 100.0f) player->vatsCriticalCharge = 0;
        else if (banked > 0) player->vatsCriticalCount = banked - 1;
        REX::INFO("vats: projectile {:08X} marked critical; the meter {:.1f} to {:.1f}, {} to {} banked ([VATS] bFireCrit)", p->GetFormID(), charge,
            player->vatsCriticalCharge, banked, player->vatsCriticalCount);
    }

    bool MenuUp() { return g_menuUp.load(); }

    bool TargetHead(math::Vec3& a_head)
    {
        const auto& s = GetSettings();
        if (!s.vatsFloatChance || !g_menuUp.load()) return false;
        std::scoped_lock l(g_floatMutex);
        if (!g_floatOk) return false;
        a_head = g_floatHead;
        return true;
    }

    bool FloatAnchor(math::Vec3& a_at, math::Vec3& a_head)
    {
        const auto& s = GetSettings();
        if (!s.vatsFloatChance || !g_menuUp.load()) return false;
        std::scoped_lock l(g_floatMutex);
        if (!g_floatOk) return false;
        a_head = g_floatHead;
        a_at = { g_floatHead.x, g_floatHead.y, g_floatHead.z + s.vatsFloatUp };
        return true;
    }
}
