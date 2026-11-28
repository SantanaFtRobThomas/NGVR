// Aggression.cpp - [Grab] bAggression: PLANCK's NPCData::StateUpdate, its states and times (planck::StepAggression), without its lines:
// Fallout 4 has none for it (docs/PLANCK.md, row 12). PLANCK's bump rebuilds Skyrim's GetBumpedEx; here it's the game's own
// ActionBumpedInto, as bShove's fallback. The assault is the game's: Papyrus's Actor.SendAssaultAlarm, called as PLANCK calls Skyrim's,
// and the forgiving Actor.StopCombatAlarm on the player.
//
// Who's counted: a living human, ghoul or synth (the race's ActorTypeNPC, PLANCK's test), not a child, not the player's teammate
// (PLANCK's followersSkipAggression). Not ported: PLANCK's relationship rank, calmed and in-a-vehicle tests, the player swimming or
// staggered, and its hand touches (bTouch's pushes count nothing).
#include "Aggression.h"
#include "CallSite.h"
#include "Config.h"
#include "Melee.h"
#include "PlanckLogic.h"

#include <chrono>
#include <cstddef>
#include <cstring>
#include <format>
#include <unordered_map>
#include <unordered_set>

namespace ngvr::aggression
{
    namespace
    {
        struct Tracked
        {
            RE::ObjectRefHandle handle;
            planck::Aggression  state;
            bool                held = false, shoved = false, knocked = false;   // since the last Update
            float               alarmAt = -1e9f;
        };

        std::unordered_map<std::uint32_t, Tracked> g_tracked;   // by form id; the game's update thread only
        std::unordered_set<std::uint32_t>          g_teammatesSaid;   // logged once each
        float g_last = -1;

        const auto g_start = std::chrono::steady_clock::now();
        float      Now() { return std::chrono::duration<float>(std::chrono::steady_clock::now() - g_start).count(); }

        const char* Name(planck::Mood a_mood)
        {
            switch (a_mood) {
            case planck::Mood::kNormal: return "normal";
            case planck::Mood::kSomewhatMiffed: return "somewhat miffed";
            case planck::Mood::kVeryMiffed: return "very miffed";
            case planck::Mood::kAssaulted: return "assaulted";
            case planck::Mood::kHostile: return "hostile";
            }
            return "?";
        }

        // Fallout4.esm's ActorTypeNPC (HumanRace, GhoulRace, the Gen 2 synths) and ActorTypeChild.
        constexpr RE::TESFormID kNpc = 0x00013794, kChild = 0x001157E8;

        bool Counted(const RE::Actor* a_actor)
        {
            const auto* const race = a_actor->race;
            return race && race->HasKeywordID(kNpc) && !race->HasKeywordID(kChild);
        }

        // The game's Papyrus natives, (vm, stack, self): neither of these reads the first two. Each is checked against what was read in
        // 1.11.240 before it's called.
        using Native_t = void(void*, std::uint32_t, RE::Actor*);

        Native_t* AssaultAlarm()
        {
            // Actor.SendAssaultAlarm (2251635): 2229832 (self, the player, 0), then the process's 2231840.
            static Native_t* const fn = [] {
                const bool ok = callsite::CallsTo(2251635, 0x16, 2229832) && callsite::CallsTo(2251635, 0x46, 2231840, 0xE9);
                if (!ok) REX::WARN("aggression: Actor.SendAssaultAlarm isn't as expected, so bAggression assaults no one");
                return ok ? reinterpret_cast<Native_t*>(REL::ID{ 2251635 }.address()) : nullptr;
            }();
            return fn;
        }

        Native_t* StopCombatAlarm()
        {
            // Actor.StopCombatAlarm (2251667): 2234049 (the crime's singleton, self, 0), then self's virtual, then 2229876.
            static Native_t* const fn = [] {
                const bool ok = callsite::CallsTo(2251667, 0x16, 2234049) && callsite::CallsTo(2251667, 0x31, 2229876, 0xE9);
                if (!ok) REX::WARN("aggression: Actor.StopCombatAlarm isn't as expected, so bAggression forgives no one");
                return ok ? reinterpret_cast<Native_t*>(REL::ID{ 2251667 }.address()) : nullptr;
            }();
            return fn;
        }

        // Actor.IsPlayerTeammate (2251864) reads bit 26 of the actor's flags at +0x2D0.
        bool Teammate(const RE::Actor* a_actor)
        {
            static const bool ok = [] {
                constexpr std::uint8_t kCode[] = { 0x41, 0x8B, 0x80, 0xD0, 0x02, 0x00, 0x00, 0xC1, 0xE8, 0x1A, 0x24, 0x01, 0xC3 };
                const bool same = std::memcmp(reinterpret_cast<const void*>(REL::ID{ 2251864 }.address()), kCode, sizeof(kCode)) == 0;
                if (!same) REX::WARN("aggression: Actor.IsPlayerTeammate isn't as expected, so bAggression counts teammates too");
                return same;
            }();
            static_assert(offsetof(RE::Actor, niFlags) == 0x2D0);
            std::uint32_t flags = 0;
            std::memcpy(&flags, reinterpret_cast<const std::byte*>(a_actor) + 0x2D0, sizeof(flags));
            return ok && ((flags >> 26) & 1) != 0;
        }

        Tracked* Track(RE::Actor* a_actor)
        {
            const auto& s = GetSettings();
            if (!s.grabAggression || !a_actor || a_actor == RE::PlayerCharacter::GetSingleton() || a_actor->IsDead(false) || !Counted(a_actor)) return nullptr;
            if (Teammate(a_actor)) {
                if (s.grabLog && g_teammatesSaid.insert(a_actor->GetFormID()).second)
                    REX::INFO("aggression: {:08X} is the player's teammate: nothing counted", a_actor->GetFormID());
                return nullptr;
            }
            auto [it, added] = g_tracked.try_emplace(a_actor->GetFormID());
            if (added) {
                it->second.handle = a_actor->GetHandle();
                it->second.state.lastInteraction = Now();
            }
            return &it->second;
        }
    }

    void Held(RE::Actor* a_actor)
    {
        if (auto* const t = Track(a_actor)) t->held = true;
    }

    void Shoved(RE::Actor* a_actor)
    {
        if (auto* const t = Track(a_actor)) t->shoved = true;
    }

    void KnockedDown(RE::Actor* a_actor)
    {
        if (auto* const t = Track(a_actor)) t->knocked = true;
    }

    void Update()
    {
        const auto& s = GetSettings();
        const float now = Now();
        const float dt = g_last < 0 ? 0.0f : std::clamp(now - g_last, 0.0f, 0.1f);
        g_last = now;
        if (g_tracked.empty()) return;
        auto* const player = RE::PlayerCharacter::GetSingleton();
        auto* const ui = RE::UI::GetSingleton();
        if (!s.grabAggression || !player) {
            g_tracked.clear();
            return;
        }
        // PLANCK's canPlayerAggress: a hold counts only while no menu has the game paused and the player is on their feet.
        const bool canAggress = ui && !ui->GameIsPaused() && player->knockState == 0;
        planck::AggressionSettings set;
        set.low = s.grabAggressionLowSeconds;
        set.high = s.grabAggressionHighSeconds;
        set.assault = s.grabAggressionAssaultSeconds;
        set.most = s.grabAggressionMostSeconds;
        set.stopDelay = s.grabAggressionForgetAfterSeconds;
        set.shove = s.grabAggressionShoveSeconds;
        set.ragdoll = s.grabAggressionKnockSeconds;
        set.bumpCooldown = s.grabAggressionBumpEverySeconds;
        set.forgiveDistance = s.grabAggressionForgiveUnits;
        for (auto it = g_tracked.begin(); it != g_tracked.end();) {
            auto& t = it->second;
            const auto ref = t.handle.get();
            auto* const actor = ref ? ref->As<RE::Actor>() : nullptr;
            if (!actor || ref->IsDeleted() || ref->IsDisabled() || actor->IsDead(false)) {
                if (s.grabLog) REX::INFO("aggression: {:08X} forgotten: {}", it->first, !actor ? "gone" : "dead or disabled");
                it = g_tracked.erase(it);
                continue;
            }
            if (Teammate(actor)) {   // made one since
                if (s.grabLog && g_teammatesSaid.insert(it->first).second) REX::INFO("aggression: {:08X} is the player's teammate: nothing counted", it->first);
                it = g_tracked.erase(it);
                continue;
            }
            const RE::NiPoint3 off = actor->data.location - player->data.location;
            planck::AggressionInput in;
            in.now = now;
            in.dt = dt;
            in.interacted = t.held && canAggress;
            in.shoved = t.shoved;
            in.ragdolled = t.knocked;
            in.distance = off.Length();
            in.exempt = in.distance < 2;   // PLANCK's closeActorMinDistance: one sharing the player's place is in a scene
            in.hostile = actor->GetHostileToActor(player);
            in.canBump = s.grabAggressionBump && !actor->GetGhost() && !actor->IsInCombat() && actor->knockState == 0;
            auto* const middle = actor->currentProcess ? actor->currentProcess->middleHigh : nullptr;
            in.inFurniture = middle && middle->occupiedFurniture.get();
            t.held = t.shoved = t.knocked = false;
            const planck::Mood was = t.state.mood;
            const float before = t.state.accumulated;
            const auto out = planck::StepAggression(t.state, set, in);
            if (out.bump) {
                auto* const bump = RE::TESForm::GetFormByEditorID<RE::BGSAction>(RE::BSFixedString("ActionBumpedInto"));
                const bool bumped = bump && actor->PerformAction(bump, player);
                if (bumped) melee::PainGrunt(actor, "bumped");   // [Melee] bPainGrunts
                if (s.grabLog)
                    REX::INFO("aggression: {:08X} bumped ({}, {:.2f} s){}: {}", it->first, Name(t.state.mood), t.state.accumulated, out.bumpLeavesFurniture && in.inFurniture ? " in furniture" : "",
                        bumped ? "the game took it" : bump ? "refused" : "no ActionBumpedInto");
            }
            if (out.assault && now - t.alarmAt >= 1) {   // NGVR's: once a second at most while the alarm doesn't take, where PLANCK sends it each frame
                t.alarmAt = now;
                if (auto* const alarm = AssaultAlarm()) {
                    alarm(nullptr, 0, actor);
                    const bool hostile = actor->GetHostileToActor(player);
                    planck::AfterAssault(t.state, hostile);
                    REX::INFO("aggression: {:08X} assaulted after {:.2f} s of being held, shoved or knocked down: hostile to the player {} ([Grab] bAggression)", it->first,
                        t.state.accumulated, hostile ? "no to yes" : "still no");
                }
            }
            if (out.forgive) {
                if (auto* const stop = StopCombatAlarm()) stop(nullptr, 0, player);
                REX::INFO("aggression: {:08X} {:.0f} units away: the player's combat alarm stopped ([Grab] fAggressionForgiveUnits)", it->first, in.distance);
            }
            if (s.grabLog && t.state.mood != was)
                REX::INFO("aggression: {:08X} {} to {} at {:.2f} s (from {:.2f}){}{}", it->first, Name(was), Name(t.state.mood), t.state.accumulated, before,
                    in.shoved ? ", shoved" : in.ragdolled ? ", knocked down" : in.interacted ? ", held" : "", in.hostile ? ", hostile" : "");
            // Back to nothing and left alone a while: forgotten, counted again from the next.
            if (t.state.mood == planck::Mood::kNormal && t.state.accumulated <= 0 && now - t.state.lastInteraction > set.stopDelay) {
                it = g_tracked.erase(it);
                continue;
            }
            ++it;
        }
    }

    void OnLoadStarting()
    {
        g_tracked.clear();
        g_teammatesSaid.clear();
        g_last = -1;
    }
}
