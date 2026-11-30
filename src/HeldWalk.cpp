// HeldWalk.cpp - [Grab] bHeldWalks: PLANCK's UpdateGrabbedActorMovementState and its Actor_CheckAndHandleMotionOrAnimationDrivenChange,
// the part that can strafe, on Fallout 4's movement controller, which has Skyrim's interfaces: IMovementPlannerDirectControl at +0x140
// of MovementControllerNPC (its five calls, read again in 1.11.240: 0x140dc9a40 to 0x140dc9be0) and the controller at Actor +0x318
// (the console's ToggleMotionDriven reads it there, 0x140c9ab20).
//
// Where PLANCK fits the held ragdoll to its animation (a Kabsch fit), here it's the hand against where it took hold: the palm's place
// from the actor's root, in the actor's own turn, kept at the take. Pulled past fHeldWalkStartUnits from there (two hands
// fHeldWalkStartUnitsTwoHanded) they walk, the pull times fHeldWalkInfluence a second, till it's under fHeldWalkStopUnits; under
// fHeldWalkLeastUnitsPerSecond they stand. They keep their facing. Let go, the planner is cleared and their package evaluated again
// (Papyrus's Actor.EvaluatePackage), as PLANCK does.
#include "HeldWalk.h"
#include "CallSite.h"
#include "Config.h"
#include "GrabLogic.h"

#include <array>
#include <cmath>
#include <format>
#include <unordered_map>

namespace ngvr::heldwalk
{
    namespace m = math;

    namespace
    {
        struct Walker
        {
            RE::ObjectRefHandle handle;
            bool                has[2]{};      // a hand's take is kept
            m::Vec3             local[2]{};    // the palm from the root at the take, in the actor's turn (x right, y forward)
            m::Vec3             palm[2]{};     // this frame's
            bool                held[2]{};     // this frame
            bool                walking = false;
            bool                planner = false;   // ours now
            int                 said = 0;
            std::array<float, 4> speeds{};         // its forward stand, walk, run and sprint, read at the take
            bool                speedsRead = false;
        };
        std::unordered_map<std::uint32_t, Walker> g_walkers;   // the game's update thread only

        // The controller's planner interface, if it's the one read in 1.11.240: MovementControllerNPC's vtable (1428146) at +0, the
        // planner's (1321193) at +0x140.
        RE::IMovementPlannerDirectControl* PlannerOf(RE::Actor* a_actor)
        {
            auto* const controller = a_actor->movementController.get();
            if (!controller) return nullptr;
            static const std::uintptr_t main = REL::ID{ 1428146 }.address(), planner = REL::ID{ 1321193 }.address();
            const auto* const at = reinterpret_cast<const std::byte*>(controller);
            if (*reinterpret_cast<const std::uintptr_t*>(at) != main || *reinterpret_cast<const std::uintptr_t*>(at + 0x140) != planner) return nullptr;
            return controller->GetIMovementPlannerDirectControl();
        }

        // The controller's IMovementMotionDrivenControl, at +0x128 when its vtable there is MovementControllerNPC's third (630620). Its slots
        // read in 1.11.240 (0x14256fbb0): 1 0x140dc82f0 and 2 0x140dc80f0 and 3 0x140dc8360 each either change the movement type at the
        // controller's +0x198 or, mid-update, leave a request of 2, 1 or 3 at +0x19c; 2 picks flight (3) or land by the actor, so it's
        // SetMotionDriven, and PLANCK says that reads the direct control. 4 0x140dc8450 is IsMotionDriven (types 1, 2, 3, 7, 8, 10, 11,
        // 12, 15), 5 IsAnimationDriven (0, 4, 5, 9). Skyrim's order is different: PLANCK's misc.h has SetMotionDriven at 4.
        void* MotionOf(RE::Actor* a_actor)
        {
            auto* const controller = a_actor->movementController.get();
            if (!controller) return nullptr;
            static const std::uintptr_t motion = REL::ID{ 630620 }.address();
            auto* const at = reinterpret_cast<std::byte*>(controller);
            return *reinterpret_cast<const std::uintptr_t*>(at + 0x128) == motion ? at + 0x128 : nullptr;
        }

        // Its forward speeds (stand, walk, run, sprint) as its movement type has them now: IMovementState's DoGetCurrentMaxSpeeds, by
        // ActorState.
        bool ForwardSpeeds(RE::Actor* a_actor, std::array<float, 4>& a_out)
        {
            RE::Movement::MaxSpeeds speeds{};
            if (!static_cast<const RE::ActorState*>(a_actor)->DoGetCurrentMaxSpeeds(speeds)) return false;
            const auto& forward = speeds.speeds[static_cast<int>(RE::Movement::SPEED_DIRECTION::kForward)];
            for (std::size_t i = 0; i < 4; ++i) a_out[i] = forward[i];
            return true;
        }

        std::uint32_t MovementType(RE::Actor* a_actor)
        {
            auto* const controller = a_actor->movementController.get();
            return controller ? *reinterpret_cast<const std::uint32_t*>(reinterpret_cast<const std::byte*>(controller) + 0x198) : 0xFFFFFFFF;
        }

        bool MotionSlot(void* a_iface, int a_slot)
        {
            using Fn = bool (*)(void*);
            const auto* const table = *reinterpret_cast<Fn* const*>(a_iface);
            return table[a_slot](a_iface);
        }

        // Papyrus's Actor.EvaluatePackage (2251587): (vm, stack, self, reset AI), its body 2229805 unless self is deleted or disabled.
        void EvaluatePackage(RE::Actor* a_actor)
        {
            using Native_t = void(void*, std::uint32_t, RE::Actor*, bool);
            static Native_t* const fn = [] {
                const bool ok = callsite::CallsTo(2251587, 0x16, 2229805, 0xE9);   // 0x13 before 30 Nov: never matched, never called
                if (!ok) REX::WARN("held walk: Actor.EvaluatePackage isn't as expected, so a let-go NPC's package isn't evaluated again");
                return ok ? reinterpret_cast<Native_t*>(REL::ID{ 2251587 }.address()) : nullptr;
            }();
            if (fn) fn(nullptr, 0, a_actor, false);
        }

        m::Vec3 ToLocal(const m::Vec3& a_v, float a_heading)
        {
            const float c = std::cos(a_heading), s = std::sin(a_heading);   // heading: 0 north (+y), clockwise
            return { a_v.x * c - a_v.y * s, a_v.x * s + a_v.y * c, a_v.z };
        }

        m::Vec3 ToWorld(const m::Vec3& a_v, float a_heading)
        {
            const float c = std::cos(a_heading), s = std::sin(a_heading);
            return { a_v.x * c + a_v.y * s, -a_v.x * s + a_v.y * c, a_v.z };
        }

        void GiveBack(RE::Actor* a_actor, Walker& a_w, const char* a_why)
        {
            if (!a_w.planner) return;
            a_w.planner = false;
            if (auto* const planner = PlannerOf(a_actor)) planner->ClearPlannerDirectControl();
            EvaluatePackage(a_actor);
            if (GetSettings().grabLog) REX::INFO("held walk: {:08X} given back to its package: {}; its movement type {}", a_actor->GetFormID(), a_why, MovementType(a_actor));
        }
    }

    void Held(RE::Actor* a_actor, int a_side, const m::Vec3& a_palm)
    {
        if (!GetSettings().grabHeldWalks || !a_actor || a_side < 0 || a_side > 1) return;
        auto& w = g_walkers[a_actor->GetFormID()];
        w.handle = a_actor->GetHandle();
        const m::Vec3 root{ a_actor->data.location.x, a_actor->data.location.y, a_actor->data.location.z };
        if (!w.has[a_side]) {
            w.local[a_side] = ToLocal(m::Sub(a_palm, root), a_actor->data.angle.z);
            w.has[a_side] = true;
        }
        w.palm[a_side] = a_palm;
        w.held[a_side] = true;
    }

    bool Walking(RE::Actor* a_actor)
    {
        if (!a_actor) return false;
        const auto it = g_walkers.find(a_actor->GetFormID());
        return it != g_walkers.end() && it->second.planner && it->second.walking;
    }

    void LetGo(RE::Actor* a_actor, int a_side)
    {
        if (!a_actor || a_side < 0 || a_side > 1) return;
        const auto it = g_walkers.find(a_actor->GetFormID());
        if (it == g_walkers.end()) return;
        it->second.has[a_side] = false;
        if (!it->second.has[1 - a_side]) {
            GiveBack(a_actor, it->second, "let go");
            g_walkers.erase(it);
        }
    }

    void Update()
    {
        const auto& s = GetSettings();
        for (auto it = g_walkers.begin(); it != g_walkers.end();) {
            auto& w = it->second;
            const auto ref = w.handle.get();
            auto* const actor = ref ? ref->As<RE::Actor>() : nullptr;
            const bool heldNow = w.held[0] || w.held[1];
            if (!actor || actor->IsDead(false) || actor->knockState != 0 || !heldNow || !s.grabHeldWalks) {
                if (actor) GiveBack(actor, w, !heldNow ? "no hand holds it" : actor->IsDead(false) ? "dead" : actor->knockState != 0 ? "knocked down" : "bHeldWalks is off");
                it = g_walkers.erase(it);
                continue;
            }
            const float heading = actor->data.angle.z;
            const m::Vec3 root{ actor->data.location.x, actor->data.location.y, actor->data.location.z };
            m::Vec3 pull{};
            int hands = 0;
            for (int side = 0; side < 2; ++side) {
                if (!w.held[side] || !w.has[side]) continue;
                const m::Vec3 expected = m::Add(root, ToWorld(w.local[side], heading));
                const m::Vec3 off = m::Sub(w.palm[side], expected);
                pull = m::Add(pull, m::Vec3{ off.x, off.y, 0 });
                ++hands;
            }
            w.held[0] = w.held[1] = false;
            if (hands == 0) { ++it; continue; }
            pull = m::Scale(pull, 1.0f / static_cast<float>(hands));
            const float far = m::Length(pull);
            const float start = hands > 1 ? s.grabHeldWalkStartUnitsTwoHanded : s.grabHeldWalkStartUnits;
            const float stop = hands > 1 ? s.grabHeldWalkStopUnitsTwoHanded : s.grabHeldWalkStopUnits;
            if (!w.walking && far >= start) w.walking = true;
            else if (w.walking && far < stop) w.walking = false;
            float speed = w.walking ? std::min(far * s.grabHeldWalkInfluence, s.grabHeldWalkMostUnitsPerSecond) : 0.0f;
            if (speed < s.grabHeldWalkLeastUnitsPerSecond) speed = 0;
            auto* const planner = PlannerOf(actor);
            if (!planner) {
                if (s.grabLog && w.said++ == 0) REX::INFO("held walk: {:08X}'s movement controller isn't the one read in 1.11.240: it doesn't walk", it->first);
                ++it;
                continue;
            }
            if (!w.planner) {
                const std::uint32_t before = MovementType(actor);
                planner->SetPlannerDirectControl();
                w.planner = true;
                // [Grab] bHeldWalkMotionDriven: PLANCK's StartMotionDriven, after the planner's direct control, which it reads.
                void* const motion = s.grabHeldWalkMotionDriven ? MotionOf(actor) : nullptr;
                if (motion) MotionSlot(motion, 2);
                if (s.grabLog) REX::INFO("held walk: {:08X}'s planner taken ([Grab] bHeldWalks); its movement type {} to {}{}", it->first, before, MovementType(actor),
                    !s.grabHeldWalkMotionDriven ? ", not made motion-driven (bHeldWalkMotionDriven 0)" : motion ? std::format(", motion-driven {}", MotionSlot(motion, 4)) : ", its motion interface isn't the one read in 1.11.240");
            }
            // [Grab] bHeldWalkNormalised: the planner takes its speed as PLANCK gives it, against the NPC's own walk, run and sprint.
            if (s.grabHeldWalkNormalised && !w.speedsRead) {
                w.speedsRead = true;
                const bool read = ForwardSpeeds(actor, w.speeds);
                if (s.grabLog)
                    REX::INFO("held walk: {:08X}'s forward speeds {} ([Grab] bHeldWalkNormalised)", it->first,
                        read ? std::format("stand {:.0f}, walk {:.0f}, run {:.0f}, sprint {:.0f} units a second", w.speeds[0], w.speeds[1], w.speeds[2], w.speeds[3]) : std::string("not given: it stands"));
            }
            const float set = (s.grabHeldWalkNormalised ? grab::PlannerSpeed(speed, w.speeds) : speed) * s.grabHeldWalkSpeedScale;
            if (speed > 0) planner->SetTargetDirection(RE::NiPoint3{ 0, 0, std::atan2(pull.x, pull.y) });
            planner->SetTargetSpeed(set);
            planner->SetTargetAngle(actor->data.angle);
            if (s.grabLog && w.said++ % 30 == 0)
                REX::INFO("held walk: {:08X} pulled {:.1f} units ({} hand{}) toward heading {:.0f} deg; speed {:.0f} units a second, set {:.2f}; at ({:.0f} {:.0f})", it->first, far, hands,
                    hands > 1 ? "s" : "", std::atan2(pull.x, pull.y) * 57.29578f, speed, set, root.x, root.y);
            ++it;
        }
    }

    void OnLoadStarting()
    {
        g_walkers.clear();   // the controllers go with the load
    }
}
