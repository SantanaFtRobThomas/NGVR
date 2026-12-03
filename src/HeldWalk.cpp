// HeldWalk.cpp - [Grab] bHeldWalks: PLANCK's UpdateGrabbedActorMovementState and its Actor_CheckAndHandleMotionOrAnimationDrivenChange,
// the part that can strafe, on Fallout 4's movement controller, which has Skyrim's interfaces: IMovementPlannerDirectControl at +0x140
// of MovementControllerNPC (its five calls, read again in 1.11.240: 0x140dc9a40 to 0x140dc9be0) and the controller at Actor +0x318
// (the console's ToggleMotionDriven reads it there, 0x140c9ab20).
//
// Where PLANCK fits the held ragdoll to its animation (a Kabsch fit), here it's the hand against where it took hold: the palm's place
// from the actor's root, in the actor's own turn, kept at the take. Pulled past fHeldWalkStartUnits from there (two hands
// fHeldWalkStartUnitsTwoHanded) they walk, the pull times fHeldWalkInfluence a second, till it's under fHeldWalkStopUnits; under
// fHeldWalkLeastUnitsPerSecond they stand. They keep their facing, and standing they're sent the way they face. Let go, the planner is
// cleared and their package evaluated again (Papyrus's Actor.EvaluatePackage), as PLANCK does.
//
// [Grab] bHeldWalkThroughClips: PLANCK's hook keeps a held one motion-driven, the walk's, unless its graph wants it animation-driven
// and it isn't about to start moving. Fallout 4's graph wants that for its start and turn clips, which walk it the way it faces, away
// from a hand pulling it sideways (hwg0, hwg1, 3 December). Here the controller's own switches to animation-driven are hooked and
// skipped for one NGVR walks, unless it attacks, staggers, is knocked down, sits or is in a paired animation, which play as PLANCK lets
// an attack. NGVR's own rule, not PLANCK's.
//
// [Grab] bLog: what drives a held one is logged as it changes (the controller's movement type, the planner's flag, the graph's
// bAnimationDriven), its animation graph's events, its travel against where it's sent and its facing, and PLANCK's whole-body fit beside
// the pull. With bHeldWalks off it's only watched: logged, its planner never taken.
#include "HeldWalk.h"
#include "CallSite.h"
#include "Config.h"
#include "GrabLogic.h"
#include "PlanckLogic.h"
#include "SoftBody.h"

#include <windows.h>
#undef far   // minwindef.h's: Update has a local of that name
#undef near
#include <intrin.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <format>
#include <string>
#include <unordered_map>
#include <vector>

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
            void*               kept = nullptr;   // [Grab] bHeldWalkThroughClips: its motion interface, its switches skipped
            std::string         clipsWhy = "-";   // why its clips play now, empty if held off; "-" before the first frame
            bool                turning = false;  // [Grab] bHeldWalkTurns: standing, turning to face the pull
            std::uintptr_t      turnAt = 0;       // the address its turn is kept by, to clear it if its reference goes
            float               turnTo = 0;       // the pull's heading when the turn began, radians: kept, as the pull swings with the body
            bool                halted = false;   // [Grab] bHeldWalkTurns: the pull behind it, so the hook keeps it where it stands
            // [Grab] bLog: what its controller and graph say, logged when it changes; its root and the time at the last line; the
            // parts its ragdoll has bodies for, found once, for the whole-body fit logged beside the pull.
            std::string                             drive;
            m::Vec3                                 lastRoot{};
            double                                  lastAt = -1;
            bool                                    fitFound = false;
            std::vector<std::string>                fitBones;
            std::vector<RE::NiPointer<RE::NiAVObject>> fitNodes;
        };
        std::unordered_map<std::uint32_t, Walker> g_walkers;   // the game's update thread only

        // [Grab] bLog: the held actors' animation graph events, logged as they come (on the animation's threads). Their sink is the
        // reference's BSTEventSink<BSAnimationGraphEvent> at +0x38, slot 1, ProcessEvent, as AimBlock's for the player; every Character
        // shares its vtable, so the held ones are picked out by form id.
        using GraphEvent_t = std::uint32_t(void*, const RE::BSAnimationGraphEvent&, void*);
        GraphEvent_t*                             g_graphEventOld = nullptr;
        std::array<std::atomic<std::uint32_t>, 4> g_graphWatched{};
        std::atomic<int>                          g_graphLogged{ 0 };

        std::uint32_t HookedGraphEvent(void* a_this, const RE::BSAnimationGraphEvent& a_event, void* a_source)
        {
            const auto* const ref = reinterpret_cast<const RE::TESObjectREFR*>(reinterpret_cast<const std::byte*>(a_this) - 0x38);
            const auto form = ref->GetFormID();
            for (const auto& w : g_graphWatched)
                if (form != 0 && w.load(std::memory_order_relaxed) == form && g_graphLogged.fetch_add(1) < 2000) {
                    REX::INFO("held walk: {:08X}'s graph event '{}' ('{}')", form, a_event.tag.c_str(), a_event.payload.c_str());
                    break;
                }
            return g_graphEventOld(a_this, a_event, a_source);
        }

        void Unwatch(std::uint32_t a_form)
        {
            for (auto& w : g_graphWatched) {
                std::uint32_t expected = a_form;
                w.compare_exchange_strong(expected, 0);
            }
        }

        void Watch(RE::Actor* a_actor)
        {
            const auto form = a_actor->GetFormID();
            if (!g_graphEventOld && a_actor != RE::PlayerCharacter::GetSingleton()) {
                auto** const vtable = *reinterpret_cast<void***>(reinterpret_cast<std::uintptr_t>(a_actor) + 0x38);
                std::uint32_t old = 0;
                if (REX::W32::VirtualProtect(&vtable[1], sizeof(void*), 0x04, &old)) {
                    g_graphEventOld = reinterpret_cast<GraphEvent_t*>(vtable[1]);
                    vtable[1] = reinterpret_cast<void*>(&HookedGraphEvent);
                    REX::W32::VirtualProtect(&vtable[1], sizeof(void*), old, &old);
                    REX::INFO("held walk: NPCs' graph events hooked ([Grab] bLog)");
                }
            }
            for (const auto& w : g_graphWatched)
                if (w.load() == form) return;
            for (auto& w : g_graphWatched) {
                std::uint32_t expected = 0;
                if (w.compare_exchange_strong(expected, form)) return;
            }
        }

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

        // [Grab] bHeldWalkThroughClips: the motion interface's two switches to animation-driven, slot 1 (0x140dc82f0, movement type 0)
        // and slot 3 (0x140dc8360, type 4), hooked in its vtable (630620), which every NPC's controller shares. In 1.11.240 nothing calls
        // either but through it, the controller's own deferred request (0x140dca4d0) too. The graph's events call them, through the
        // actor's table of animation event handlers (0x140cc87b3), not the reference's sink, which never sees these: slot 1 from
        // AnimationDrivenHandler (0x140dfee80, StartAnimationDriven), slot 3 from AllowRotationHandler (0x140dfef40, StartAllowRotation),
        // as the callers logged in batch-2017 show. For an interface kept here they're skipped unless WhyClipsPlay gave a reason on the
        // update thread. The game's animation threads call them, so what's kept is in atomics, and the hook reads no actor.
        using Switch_t = void(void*);
        Switch_t*                                   g_toAnimationOld = nullptr;
        Switch_t*                                   g_toRotationOld = nullptr;
        bool                                        g_switchesTried = false;
        struct Kept
        {
            std::atomic<void*>         iface{ nullptr };
            std::atomic<bool>          letPlay{ false };
            std::atomic<std::uint32_t> form{ 0 };   // for the log
        };
        std::array<Kept, 4>                         g_kept{};
        std::atomic<std::uint32_t>                  g_skips{ 0 };      // switches skipped, for the log's travel lines
        std::array<std::atomic<std::uintptr_t>, 16> g_skipCallers{};  // each caller logged once ([Grab] bLog)

        std::uintptr_t GameBase()
        {
            static const auto s_base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
            return s_base;
        }

        // An address as re/text.asm has it (the game's preferred base), or 0 if it isn't the game's.
        std::uintptr_t AsGame(const void* a_at)
        {
            const auto at = reinterpret_cast<std::uintptr_t>(a_at);
            return at >= GameBase() && at < GameBase() + 0x5000000 ? at - GameBase() + 0x140000000 : 0;
        }

        // Why its clips are let take the walk over, or nullptr: its attack (as PLANCK lets an attack play), a stagger, a knockdown,
        // furniture, a paired animation the game is running (a placed actor's inSyncAnim can stay set; hwn0 skipped nothing, likely that,
        // not logged then), a kill move. Worked out once an update: the switches are one-shot events, so one that comes before the gate
        // opens is skipped for its whole clip and not sent again. None of these came up in a test run.
        const char* WhyClipsPlay(RE::Actor* a_actor)
        {
            if (a_actor->meleeAttackState != 0) return "it attacks";
            if (a_actor->staggered) return "it's staggered";
            if (a_actor->knockState != 0) return "it's knocked down";
            if (a_actor->DoGetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal) return "it's sitting or sleeping";
            if (a_actor->boolFlags.all(RE::Actor::BOOL_FLAGS::kIsInKillMove)) return "it's in a kill move";
            if (softbody::InPairedAnimation(a_actor)) return "it's in a paired animation";
            return nullptr;
        }

        void NoteSkip(int a_slot, std::uint32_t a_form, const void* a_from)
        {
            g_skips.fetch_add(1, std::memory_order_relaxed);
            if (!GetSettings().grabLog) return;
            const auto from = reinterpret_cast<std::uintptr_t>(a_from);
            for (auto& c : g_skipCallers) {
                std::uintptr_t seen = c.load(std::memory_order_relaxed);
                if (seen == from) return;
                if (seen == 0 && c.compare_exchange_strong(seen, from)) {
                    void* frames[8]{};
                    const USHORT count = RtlCaptureStackBackTrace(2, static_cast<DWORD>(std::size(frames)), frames, nullptr);
                    std::string chain;
                    for (USHORT i = 0; i < count; ++i) chain += std::format(" {:#x}", AsGame(frames[i]));
                    REX::INFO("held walk: {:08X}'s switch to animation-driven (slot {}) skipped, called from {:#x} on thread {}; above it{}", a_form, a_slot,
                        AsGame(a_from), GetCurrentThreadId(), chain);
                    return;
                }
                if (seen == from) return;
            }
        }

        template <int Slot>
        void HookedSwitch(void* a_iface)
        {
            for (auto& k : g_kept) {
                if (k.iface.load(std::memory_order_acquire) != a_iface) continue;
                if (!k.letPlay.load(std::memory_order_acquire)) {
                    NoteSkip(Slot, k.form.load(std::memory_order_relaxed), _ReturnAddress());
                    return;
                }
                break;
            }
            (Slot == 1 ? g_toAnimationOld : g_toRotationOld)(a_iface);
        }

        // Both slots patched once, if they hold 1.11.240's switches; otherwise neither, and it's said once.
        bool HookSwitches()
        {
            if (g_switchesTried) return g_toAnimationOld != nullptr;
            g_switchesTried = true;
            auto** const table = reinterpret_cast<void**>(REL::ID{ 630620 }.address());
            if (reinterpret_cast<std::uintptr_t>(table[1]) != GameBase() + 0xdc82f0 || reinterpret_cast<std::uintptr_t>(table[3]) != GameBase() + 0xdc8360) {
                REX::WARN("held walk: the motion interface's switches aren't 1.11.240's ({:#x}, {:#x}), so [Grab] bHeldWalkThroughClips does nothing", AsGame(table[1]), AsGame(table[3]));
                return false;
            }
            std::uint32_t old = 0;
            if (!REX::W32::VirtualProtect(&table[1], 3 * sizeof(void*), 0x04, &old)) return false;
            g_toAnimationOld = reinterpret_cast<Switch_t*>(table[1]);
            g_toRotationOld = reinterpret_cast<Switch_t*>(table[3]);
            table[1] = reinterpret_cast<void*>(&HookedSwitch<1>);
            table[3] = reinterpret_cast<void*>(&HookedSwitch<3>);
            REX::W32::VirtualProtect(&table[1], 3 * sizeof(void*), old, &old);
            REX::INFO("held walk: the motion interface's switches to animation-driven hooked ([Grab] bHeldWalkThroughClips)");
            return true;
        }

        // [Grab] bHeldWalkTurns: an NPC that can't strafe (a settler's left, right and back walks are 0) turns to face a pull from one side
        // before it walks, as PLANCK's walk for one turns it (refs/planck, Character_ModifyMovementData_Hook, GPL-3.0): the turn is set in
        // Actor::ModifyMovementData's angle delta (the Actor vtable's slot 0x125, which NPCs use), after the game's own, so the angle
        // controller doesn't hold back a small turn a frame (the planner's target angle moved a little each frame stalled it: hwj0-2,
        // 3 December). The turning actor and its target heading are kept in atomics: the hook may run on the game's movement threads, and
        // it compares the actor's address only.
        using Modify_t = void(RE::Actor*, float, RE::NiPoint3&, RE::NiPoint3&);
        REL::THookVFT<Modify_t>* g_modifyHook = nullptr;
        struct Turning
        {
            std::atomic<std::uintptr_t> actor{ 0 };
            std::atomic<float>          to{ 0 };      // the heading it turns to
            std::atomic<float>          rate{ 0 };    // radians a second
        };
        std::array<Turning, 4>     g_turning{};
        std::atomic<std::uint32_t> g_turnFrames{ 0 };   // frames the hook turned one, for the log's travel lines

        float Wrap(float a_angle)   // to -pi..pi
        {
            constexpr float kPi = 3.14159265f;
            while (a_angle > kPi) a_angle -= 2 * kPi;
            while (a_angle < -kPi) a_angle += 2 * kPi;
            return a_angle;
        }

        // A rate of 0 is a halt: no turn and no step, so a walk given speed 0 stops where it is instead of coasting on (hwq4-6).
        void HookedModify(RE::Actor* a_this, float a_delta, RE::NiPoint3& a_move, RE::NiPoint3& a_angle)
        {
            (*g_modifyHook)(a_this, a_delta, a_move, a_angle);
            const auto self = reinterpret_cast<std::uintptr_t>(a_this);
            for (auto& t : g_turning) {
                if (t.actor.load(std::memory_order_acquire) != self) continue;
                const float most = t.rate.load(std::memory_order_relaxed) * std::max(a_delta, 0.0f);
                a_angle.z = std::clamp(Wrap(t.to.load(std::memory_order_relaxed) - a_this->data.angle.z), -most, most);
                a_move = RE::NiPoint3{ 0, 0, 0 };   // it turns where it stands
                g_turnFrames.fetch_add(1, std::memory_order_relaxed);
                return;
            }
        }

        bool HookModify()
        {
            static bool s_tried = false;
            if (std::exchange(s_tried, true)) return g_modifyHook != nullptr;
            const auto* const table = reinterpret_cast<void* const*>(RE::VTABLE::Actor[0].address());
            if (AsGame(table[0x125]) == 0) {
                REX::WARN("held walk: Actor's slot 0x125 (ModifyMovementData) isn't in the game's code ({:#x}), so [Grab] bHeldWalkTurns does nothing",
                    reinterpret_cast<std::uintptr_t>(table[0x125]));
                return false;
            }
            static REL::THookVFT<Modify_t> hook{ "Actor::ModifyMovementData, for the held walk's turn", REL::Offset{ RE::VTABLE::Actor[0].offset() }, 0x125, &HookedModify };
            g_modifyHook = &hook;
            hook.Init();
            hook.Enable();
            REX::INFO("held walk: Actor::ModifyMovementData ({:#x}) hooked ([Grab] bHeldWalkTurns)", AsGame(table[0x125]));
            return true;
        }

        // a_actor turned to a_to (radians) at a_rate a second, or not turned (a_on false). False if it can't be (four at once, no hook).
        bool SetTurn(RE::Actor* a_actor, bool a_on, float a_to, float a_rate)
        {
            const auto self = reinterpret_cast<std::uintptr_t>(a_actor);
            for (auto& t : g_turning)
                if (t.actor.load(std::memory_order_acquire) == self) {
                    if (!a_on) { t.actor.store(0, std::memory_order_release); return true; }
                    t.to.store(a_to, std::memory_order_relaxed);
                    t.rate.store(a_rate, std::memory_order_relaxed);
                    return true;
                }
            if (!a_on) return true;
            if (!HookModify()) return false;
            for (auto& t : g_turning) {
                if (t.actor.load() != 0) continue;
                t.to.store(a_to, std::memory_order_relaxed);
                t.rate.store(a_rate, std::memory_order_relaxed);
                std::uintptr_t expected = 0;
                if (t.actor.compare_exchange_strong(expected, self, std::memory_order_acq_rel)) return true;
            }
            return false;
        }

        // Its motion interface kept, a_letPlay as WhyClipsPlay has it now; the interface, or nullptr if it can't be (four at once).
        void* Keep(RE::Actor* a_actor, bool a_letPlay)
        {
            void* const iface = MotionOf(a_actor);
            if (!iface || !HookSwitches()) return nullptr;
            for (auto& k : g_kept)
                if (k.iface.load() == iface) {
                    k.letPlay.store(a_letPlay, std::memory_order_release);
                    return iface;
                }
            for (auto& k : g_kept) {
                if (k.iface.load() != nullptr) continue;
                k.letPlay.store(a_letPlay, std::memory_order_release);
                k.form.store(a_actor->GetFormID(), std::memory_order_relaxed);
                void* expected = nullptr;
                if (k.iface.compare_exchange_strong(expected, iface)) return iface;
            }
            return nullptr;
        }

        void Unkeep(void* a_iface)
        {
            for (auto& k : g_kept)
                if (k.iface.load() == a_iface) k.iface.store(nullptr, std::memory_order_release);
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

        double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

        // [Grab] bLog: what drives it now. The controller's movement type (+0x198) and pending request (+0x19c); the planner's own flag,
        // the byte SetPlannerDirectControl sets and ClearPlannerDirectControl clears (its interface's +0x63, 0x140dc9a40 and 0x140dc9be0,
        // read in 1.11.240); the motion interface's slots 4 and 5 (motion-driven, animation-driven); and the behaviour graph's
        // bAnimationDriven and bAllowRotation, which PLANCK's ShouldDoMotionDriven reads (-1: not found).
        std::string DriveOf(RE::Actor* a_actor)
        {
            auto* const controller = a_actor->movementController.get();
            if (!controller) return "no movement controller";
            const auto* const at = reinterpret_cast<const std::byte*>(controller);
            const auto type = *reinterpret_cast<const std::uint32_t*>(at + 0x198), request = *reinterpret_cast<const std::uint32_t*>(at + 0x19c);
            const int direct = PlannerOf(a_actor) ? static_cast<int>(*reinterpret_cast<const std::uint8_t*>(at + 0x1A3)) : -1;
            int motion = -1, animation = -1;
            if (void* const iface = MotionOf(a_actor)) {
                motion = MotionSlot(iface, 4);
                animation = MotionSlot(iface, 5);
            }
            const auto* const holder = static_cast<const RE::IAnimationGraphManagerHolder*>(a_actor);
            bool b = false;
            const int graphAnimation = holder->GetGraphVariableImplBool(RE::BSFixedString("bAnimationDriven"), b) ? b : -1;
            b = false;
            const int graphRotation = holder->GetGraphVariableImplBool(RE::BSFixedString("bAllowRotation"), b) ? b : -1;
            return std::format("movement type {}, request {}, planner flag {}, motion-driven {}, animation-driven {}; graph bAnimationDriven {}, bAllowRotation {}",
                type, request, direct, motion, animation, graphAnimation, graphRotation);
        }

        // [Grab] bLog: the parts of its 3D with a ragdoll body (a bhkNPCollisionObject), as PLANCK fits each of the ragdoll's bodies.
        void FindFitBones(RE::NiAVObject* a_object, int a_depth, Walker& a_w)
        {
            if (!a_object) return;
            if (auto* const own = a_object->collisionObject.get(); own && netimmerse_cast<RE::bhkNPCollisionObject*>(own) && !a_object->name.empty()) {
                a_w.fitBones.emplace_back(a_object->name.c_str());
                a_w.fitNodes.emplace_back(a_object);
            }
            if (a_depth <= 0) return;
            if (auto* const node = a_object->IsNode())
                for (auto& child : node->children) FindFitBones(child.get(), a_depth - 1, a_w);
        }

        // [Grab] bLog: PLANCK's whole-body fit (SolvePlanarYaw) of where the ragdoll's parts are against where the animation has them,
        // both from the root: its move in the plane and its turn. False if the animation's pose isn't known.
        bool BodyFit(RE::Actor* a_actor, Walker& a_w, const m::Vec3& a_root, planck::PlanarFit& a_fit, int& a_parts)
        {
            if (!a_w.fitFound) {
                a_w.fitFound = true;
                FindFitBones(a_actor->Get3D(), 64, a_w);
            }
            std::vector<m::Vec3> animated;
            std::vector<std::uint8_t> known;
            if (!softbody::AnimatedBones(a_actor, a_w.fitBones, animated, known)) return false;
            std::vector<planck::Vec> rest, phys;
            for (std::size_t i = 0; i < a_w.fitBones.size(); ++i) {
                if (!known[i] || !a_w.fitNodes[i]) continue;
                const auto& t = a_w.fitNodes[i]->world.translate;
                rest.push_back({ animated[i].x - a_root.x, animated[i].y - a_root.y, animated[i].z - a_root.z });
                phys.push_back({ t.x - a_root.x, t.y - a_root.y, t.z - a_root.z });
            }
            a_parts = static_cast<int>(rest.size());
            const std::vector<float> weights(rest.size(), 1.0f);
            a_fit = planck::SolvePlanarYaw(rest, phys, weights);
            return a_fit.fitted;
        }

        // [Grab] bLog, at the take: its walk speed each way (left, right, forward, back). One that can't sidestep has none to the sides:
        // NGVR's stand-in for PLANCK's IMovementState_CanStrafe, whose Fallout 4 address isn't known.
        std::string WalkSpeedsOf(RE::Actor* a_actor)
        {
            RE::Movement::MaxSpeeds speeds{};
            if (!static_cast<const RE::ActorState*>(a_actor)->DoGetCurrentMaxSpeeds(speeds)) return "not given";
            const auto walk = [&](RE::Movement::SPEED_DIRECTION a_d) { return speeds.speeds[static_cast<int>(a_d)][1]; };
            const float left = walk(RE::Movement::SPEED_DIRECTION::kLeft), right = walk(RE::Movement::SPEED_DIRECTION::kRight);
            return std::format("left {:.0f}, right {:.0f}, forward {:.0f}, back {:.0f} units a second: {}", left, right, walk(RE::Movement::SPEED_DIRECTION::kForward),
                walk(RE::Movement::SPEED_DIRECTION::kBack), left > 0 && right > 0 ? "it can sidestep" : "it can't sidestep");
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
            if (a_w.kept) Unkeep(a_w.kept);   // before the planner's given back: the game's clips play again
            a_w.kept = nullptr;
            if (std::exchange(a_w.turning, false) | std::exchange(a_w.halted, false)) SetTurn(a_actor, false, 0, 0);
            a_w.turnAt = 0;
            if (auto* const planner = PlannerOf(a_actor)) planner->ClearPlannerDirectControl();
            EvaluatePackage(a_actor);
            if (GetSettings().grabLog) REX::INFO("held walk: {:08X} given back to its package: {}; its movement type {}", a_actor->GetFormID(), a_why, MovementType(a_actor));
        }
    }

    void Held(RE::Actor* a_actor, int a_side, const m::Vec3& a_palm)
    {
        // With bHeldWalks off and [Grab] bLog on, it's only watched: what drives it logged, its planner never taken.
        if ((!GetSettings().grabHeldWalks && !GetSettings().grabLog) || !a_actor || a_side < 0 || a_side > 1) return;
        const bool fresh = !g_walkers.contains(a_actor->GetFormID());
        auto& w = g_walkers[a_actor->GetFormID()];
        w.handle = a_actor->GetHandle();
        if (fresh && GetSettings().grabLog) Watch(a_actor);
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
            Unwatch(it->first);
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
            const bool watchOnly = !s.grabHeldWalks;   // with [Grab] bLog: watched, not walked
            if (!actor || actor->IsDead(false) || actor->knockState != 0 || !heldNow || (watchOnly && !s.grabLog) || (watchOnly && w.planner)) {
                if (actor) GiveBack(actor, w, !heldNow ? "no hand holds it" : actor->IsDead(false) ? "dead" : actor->knockState != 0 ? "knocked down" : "bHeldWalks is off");
                if (w.kept) Unkeep(w.kept);   // gone from the world too
                for (auto& t : g_turning)      // by the address it was turned by, whatever's left of it
                    if (w.turnAt && t.actor.load() == w.turnAt) t.actor.store(0, std::memory_order_release);
                Unwatch(it->first);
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
            if (watchOnly) {
                if (auto drive = DriveOf(actor); drive != w.drive) {
                    REX::INFO("held walk: {:08X}'s drive: {} (watched only: bHeldWalks is off)", it->first, drive);
                    w.drive = std::move(drive);
                }
                if (w.said++ % 30 == 0) {
                    const double now = Seconds();
                    const float dx = root.x - w.lastRoot.x, dy = root.y - w.lastRoot.y;
                    REX::INFO("held walk: {:08X} pulled {:.1f} units toward heading {:.0f} deg; facing {:.0f}; went {:.1f} units in {:.2f} s; at ({:.0f} {:.0f}) (watched only)", it->first,
                        far, std::atan2(pull.x, pull.y) * 57.29578f, heading * 57.29578f, w.lastAt < 0 ? 0.0f : std::sqrt(dx * dx + dy * dy), w.lastAt < 0 ? 0.0 : now - w.lastAt, root.x, root.y);
                    w.lastRoot = root;
                    w.lastAt = now;
                }
                ++it;
                continue;
            }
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
                if (s.grabLog) {
                    REX::INFO("held walk: {:08X}'s planner taken ([Grab] bHeldWalks); its movement type {} to {}{}", it->first, before, MovementType(actor),
                        !s.grabHeldWalkMotionDriven ? ", not made motion-driven (bHeldWalkMotionDriven 0)" : motion ? std::format(", motion-driven {}", MotionSlot(motion, 4)) : ", its motion interface isn't the one read in 1.11.240");
                    REX::INFO("held walk: {:08X}'s walk speeds {}", it->first, WalkSpeedsOf(actor));
                }
            }
            // [Grab] bHeldWalkNormalised: the planner takes its speed as PLANCK gives it, against the NPC's own walk, run and sprint.
            if (s.grabHeldWalkNormalised && !w.speedsRead) {
                w.speedsRead = true;
                const bool read = ForwardSpeeds(actor, w.speeds);
                if (s.grabLog)
                    REX::INFO("held walk: {:08X}'s forward speeds {} ([Grab] bHeldWalkNormalised)", it->first,
                        read ? std::format("stand {:.0f}, walk {:.0f}, run {:.0f}, sprint {:.0f} units a second", w.speeds[0], w.speeds[1], w.speeds[2], w.speeds[3]) : std::string("not given: it stands"));
            }
            if (s.grabHeldWalkThroughClips) {
                const char* const why = WhyClipsPlay(actor);
                if (s.grabLog && w.clipsWhy != (why ? why : "")) {
                    REX::INFO("held walk: {:08X}'s start and turn clips {}", it->first, why ? std::format("play: {}", why) : std::string("held off ([Grab] bHeldWalkThroughClips)"));
                    w.clipsWhy = why ? why : "";
                }
                w.kept = Keep(actor, why != nullptr);
            } else if (w.kept) {
                Unkeep(w.kept);
                w.kept = nullptr;
            }
            // [Grab] bHeldWalkTurns: pulled more than fHeldWalkTurnStartDegrees off the way it faces, by fHeldWalkTurnStartUnits or more, it
            // stands and turns to face the pull, and walks once it faces it within fHeldWalkTurnStopDegrees. With the pull behind it, it
            // never walks: it can't step back, so it walked on forward, away from the hand, after overshooting a sideways pull (hwq0, hwq3:
            // the pull swung behind it, 28 units, and the arm was let go 3.4 s after the take). The units keep a small overshoot from
            // turning it round. The heading it turns to is the pull's when the turn began: the held part moves as the body turns, so the
            // pull swung after it, and the turn stopped 13 deg short of a pull that had moved 70 deg (hwq0).
            const float pullHeading = std::atan2(pull.x, pull.y);
            const float offDeg = std::abs(Wrap(pullHeading - heading)) * 57.29578f;
            const float toDeg = std::abs(Wrap(w.turnTo - heading)) * 57.29578f;
            const bool pulledOff = w.walking && offDeg > s.grabHeldWalkTurnStartDegrees && far >= s.grabHeldWalkTurnStartUnits;
            const bool turnNow = s.grabHeldWalkTurns && w.walking && (w.turning ? toDeg > s.grabHeldWalkTurnStopDegrees : pulledOff);
            if (turnNow != w.turning) {
                if (turnNow) w.turnTo = pullHeading;
                if (s.grabLog)
                    REX::INFO("held walk: {:08X} {} (the pull {:.0f} deg off its facing {:.0f}, {:.1f} units; turning to {:.0f})", it->first,
                        turnNow ? "stands and turns to face the pull ([Grab] bHeldWalkTurns)" : "faces the pull or isn't pulled: walks", offDeg, heading * 57.29578f,
                        far, w.turnTo * 57.29578f);
                w.turning = turnNow;
            }
            // Behind it and short of a turn, the pull halts it: given speed 0, its walk coasted on some 20 units past the hand stopped
            // beside it, which put the pull behind it, turned it round, and it rocked back and forth (hwq4-6). From 95 deg off and the
            // walk's stop distance, kept to 60 deg and half that: kept to 85, it went on and off every few frames (hwq8, hwr2).
            const bool halt = s.grabHeldWalkTurns && !w.turning && offDeg > (w.halted ? 60.0f : 95.0f) && far >= (w.halted ? stop * 0.5f : stop);
            if (halt != w.halted && s.grabLog)
                REX::INFO("held walk: {:08X} {} (the pull {:.0f} deg off its facing {:.0f}, {:.1f} units)", it->first,
                    halt ? "halts where it stands: the pull behind it ([Grab] bHeldWalkTurns)" : "no longer halted", offDeg, heading * 57.29578f, far);
            w.halted = halt;
            if (const bool on = w.turning || w.halted; on || w.turnAt != 0) {
                const bool set = SetTurn(actor, on, w.turning ? w.turnTo : heading, w.turning ? s.grabHeldWalkTurnDegreesPerSecond / 57.29578f : 0.0f);
                static int s_cant = 0;
                if (on && !set && s.grabLog && s_cant < 10 && ++s_cant) REX::INFO("held walk: {:08X} can't be turned or halted (four at once, or no hook)", it->first);
                w.turnAt = on && set ? reinterpret_cast<std::uintptr_t>(actor) : 0;
                if (!w.turnAt) w.turning = w.halted = false;
            }
            // More than fHeldWalkTurnStartDegrees off, short of a turn, it stands: walking on along its facing took it sideways past the
            // hand (hwr2, 85 deg off at 7 units).
            if (w.turning || w.halted || (s.grabHeldWalkTurns && offDeg > s.grabHeldWalkTurnStartDegrees)) speed = 0;
            // Standing, it's sent the way it faces: never given a direction, a taken settler turned in place for 3 s, animation-driven,
            // its held part left behind (hwe1, hwe2, 3 December).
            const float set = (s.grabHeldWalkNormalised ? grab::PlannerSpeed(speed, w.speeds) : speed) * s.grabHeldWalkSpeedScale;
            planner->SetTargetDirection(RE::NiPoint3{ 0, 0, speed > 0 ? std::atan2(pull.x, pull.y) : heading });
            planner->SetTargetSpeed(set);
            planner->SetTargetAngle(actor->data.angle);
            if (s.grabLog) {
                if (auto drive = DriveOf(actor); drive != w.drive) {
                    REX::INFO("held walk: {:08X}'s drive: {}", it->first, drive);
                    w.drive = std::move(drive);
                }
            }
            if (s.grabLog && w.said++ % 30 == 0) {
                REX::INFO("held walk: {:08X} pulled {:.1f} units ({} hand{}) toward heading {:.0f} deg; speed {:.0f} units a second, set {:.2f}; at ({:.0f} {:.0f})", it->first, far, hands,
                    hands > 1 ? "s" : "", std::atan2(pull.x, pull.y) * 57.29578f, speed, set, root.x, root.y);
                // Where it went since the last line, against where it was sent and where it faces; and the whole-body fit beside the pull.
                const double now = Seconds();
                std::string went = "first line";
                if (w.lastAt >= 0) {
                    const float dx = root.x - w.lastRoot.x, dy = root.y - w.lastRoot.y, moved = std::sqrt(dx * dx + dy * dy);
                    const auto off = [](float a_deg) { return std::remainder(a_deg, 360.0f); };
                    const float wentDeg = std::atan2(dx, dy) * 57.29578f, sentDeg = std::atan2(pull.x, pull.y) * 57.29578f, facing = heading * 57.29578f;
                    went = moved < 1 ? std::format("went {:.1f} units in {:.2f} s, facing {:.0f}", moved, now - w.lastAt, facing)
                                     : std::format("went {:.1f} units in {:.2f} s toward {:.0f} deg: {:.0f} off where it's sent, {:.0f} off its facing ({:.0f}); sent {:.0f} off its facing",
                                           moved, now - w.lastAt, wentDeg, off(wentDeg - sentDeg), off(wentDeg - facing), facing, off(sentDeg - facing));
                }
                w.lastRoot = root;
                w.lastAt = now;
                planck::PlanarFit fit;
                int parts = 0;
                const std::string body = BodyFit(actor, w, root, fit, parts)
                    ? std::format("the body fit of {} of {} parts: {:.1f} units toward heading {:.0f} deg, turned {:.0f} deg", parts, w.fitBones.size(),
                          std::sqrt(fit.offset.x * fit.offset.x + fit.offset.y * fit.offset.y), std::atan2(fit.offset.x, fit.offset.y) * 57.29578f, fit.yaw * 57.29578f)
                    : std::format("no body fit ({} parts, the animation's pose not known)", w.fitBones.size());
                const std::uint32_t skips = g_skips.exchange(0, std::memory_order_relaxed);
                const std::uint32_t turned = g_turnFrames.exchange(0, std::memory_order_relaxed);
                REX::INFO("held walk: {:08X} {}; {}{}{}", it->first, went, body,
                    s.grabHeldWalkThroughClips ? std::format("; {} switches to animation-driven skipped since the last line", skips) : std::string{},
                    s.grabHeldWalkTurns ? std::format("; turned by the hook in {} frames", turned) : std::string{});
            }
            ++it;
        }
    }

    void OnLoadStarting()
    {
        g_walkers.clear();   // the controllers go with the load
        for (auto& w : g_graphWatched) w.store(0);
        for (auto& k : g_kept) k.iface.store(nullptr);
        for (auto& t : g_turning) t.actor.store(0);
    }
}
