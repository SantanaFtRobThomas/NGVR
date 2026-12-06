// SoftBody.cpp - [Melee] bSoftBody: the body part a blow of NGVR's lands on gives, and is pulled back to its animation while the one
// struck carries on. It's Dynamic Ragdoll System's hit reaction (docs/DRS.md, row 1), written for NGVR from DRS's notes and its map of
// the game's addresses, with each call site read again in text.asm; the formulas are DrsLogic.h's, from DRS.
//
// On a blow, on the next frame and under the world's write lock:
//   the actor's graph is enrolled with the world as a knockdown does it: AddRagdollToWorld (2230588), then the register visitor (2230583);
//   its ragdoll's bodies go on layer 33, BipedNoCC (2278105), or its own character controller climbs them, and are made dynamic
//   (2277723, CommonLib's bhkUtilFunctions SetMotion).
// Once they're dynamic, each is pushed along the swing, the one struck most and those joined to it less (drs::PushSpeed), as a change
// of velocity. For fSoftBodySeconds, at the behaviour graph's call to driveToPose (2256836+0x144, to 2258034), the generator output's
// track 13, the rigid-body controls, is written, so the engine's own controller pulls the bodies to the animation, softly at first
// (drs::Stiffness), the feet at full strength. Track 15, the powered controls, is off, and track 16's mode is USE_INPUT, so the root
// keeps coming from the animation. The graph's "is the ragdoll active?" (its vtable slot 19, 2256904) answers no to the graph's own
// update (2256850+0x6F) and to the movement update (2229934+0x4F3), so the NPC walks on.
// At the end: keyframed, layer 8 (Biped), and the remove visitor (2230587). Without that the NPC never moves again.
// bSoftBodyFitJoints: once enrolled, a skeleton sized away from 1 has its ragdoll's joints sized to it (SizeJoints below).
#include "SoftBody.h"
#include "Aggression.h"

#include "BoneTree.h"
#include "CallSite.h"
#include "HavokUtil.h"
#include "Config.h"
#include "DrsLogic.h"
#include "GameState.h"
#include "GrabLogic.h"
#include "Hands.h"
#include "MeleeLogic.h"
#include "PlanckLogic.h"

#include <algorithm>
#include <array>
#include <bitset>
#include <chrono>
#include <cstring>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

#include <windows.h>

namespace ngvr::softbody
{
    namespace
    {
        namespace m = math;

        constexpr std::uint32_t kNoBody = 0x7FFFFFFF;
        constexpr float         kHavokPerUnit = havok::kPerUnit;
        constexpr std::uint32_t kBiped = 8;
        constexpr std::uint32_t kBipedNoCC = 33;
        // [Grab] bStanding: a held one's ragdoll goes on the dead's layer, which the game's table has no character controller meet: on 33 a
        // part held at the palm pushed the player's own controller, and the player slid back from it at 75 units a second, the palm
        // following (std0, 2026-11-28). PLANCK has the player's capsule ignore the held actor's group. The hands don't meet 32 either.
        constexpr std::uint32_t kDeadBip = 32;
        constexpr float kHeldLetSeconds = 0.2f;   // and for this long after the hand lets go (PLANCK's droppedActorIgnoreCollisionTime)
        constexpr int           kMaxBones = 128;

        float Now()
        {
            static const auto start = std::chrono::steady_clock::now();
            return std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
        }

        // The ragdoll's layout is DRS's reading, not CommonLib's, so it's read without faulting.
        template <class T>
        bool Read(std::uintptr_t a_at, T& a_out)
        {
            SIZE_T got = 0;
            return a_at >= 0x10000 && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(a_at), &a_out, sizeof(T), &got) && got == sizeof(T);
        }

        // An hkArray: its data, then a 32-bit size.
        template <class T>
        bool ReadArray(std::uintptr_t a_at, std::vector<T>& a_out)
        {
            std::uintptr_t data = 0;
            std::int32_t   size = 0;
            if (!Read(a_at, data) || !Read(a_at + 8, size) || data < 0x10000 || size <= 0 || size > kMaxBones) return false;
            a_out.resize(static_cast<std::size_t>(size));
            SIZE_T got = 0;
            const auto bytes = a_out.size() * sizeof(T);
            return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(data), a_out.data(), bytes, &got) && got == bytes;
        }

        // The ragdoll driver of the actor's graph that has one: graph+0x208 the driver, +0x210 its ragdoll interface, which the driver holds at +0x70.
        std::uintptr_t DriverOf(RE::Actor* a_actor)
        {
            auto* const middle = a_actor->currentProcess ? a_actor->currentProcess->middleHigh : nullptr;
            auto* const manager = middle ? middle->animationGraphManager.get() : nullptr;
            if (!manager || manager->graph.empty() || manager->graph.size() > 8) return 0;
            for (const auto& g : manager->graph) {
                const auto graph = reinterpret_cast<std::uintptr_t>(g.get());
                std::uintptr_t driver = 0, face = 0, driverFace = 0;
                if (graph && Read(graph + 0x208, driver) && Read(graph + 0x210, face) && driver && face && Read(driver + 0x70, driverFace) && driverFace == face) return driver;
            }
            return 0;
        }

        // The ragdoll's bones: each one's body (kNoBody if none) and the nearest bone above it with a body (-1 if none). The interface at
        // driver+0x70 holds the ragdoll at +0x18; the ragdoll its body ids at +0x20, each bone's index into them at +0x48 (-1 none), and its
        // skeleton at +0x40, whose bones' parents (16-bit) are at +0x18.
        struct Ragdoll
        {
            std::vector<std::uint32_t> body;
            std::vector<int>           up;
        };

        bool RagdollOf(std::uintptr_t a_driver, Ragdoll& a_out)
        {
            std::uintptr_t face = 0, ragdoll = 0, skeleton = 0;
            std::vector<std::uint32_t> ids;
            std::vector<std::int32_t>  boneToBody;
            std::vector<std::int16_t>  parents;
            if (!Read(a_driver + 0x70, face) || !Read(face + 0x18, ragdoll) || !Read(ragdoll + 0x40, skeleton) || !ReadArray(ragdoll + 0x20, ids) ||
                !ReadArray(ragdoll + 0x48, boneToBody) || !ReadArray(skeleton + 0x18, parents) || boneToBody.size() != parents.size()) {
                return false;
            }
            const int bones = static_cast<int>(parents.size());
            a_out.body.assign(parents.size(), kNoBody);
            a_out.up.assign(parents.size(), -1);
            for (int bone = 0; bone < bones; ++bone) {
                if (parents[bone] < -1 || parents[bone] >= bones || parents[bone] == bone) return false;
                const auto at = boneToBody[bone];
                if (at >= 0 && at < static_cast<int>(ids.size())) a_out.body[bone] = ids[at];
            }
            for (int bone = 0; bone < bones; ++bone) {
                int above = parents[bone];
                for (int steps = 0; above >= 0 && a_out.body[above] == kNoBody && steps < bones; ++steps) above = parents[above];
                a_out.up[bone] = above >= 0 && a_out.body[above] != kNoBody ? above : -1;
            }
            return true;
        }

        using havok::WorldOf;

        // The body at a_id, if it's the one at that index: a freed slot's id isn't its index.
        RE::hknpBody* BodyOf(RE::hknpWorld* a_world, std::uint32_t a_id)
        {
            auto* const body = havok::BodyAt(a_world, a_id);
            return body->m_id.m_value == a_id ? body : nullptr;
        }

        m::Vec3 PlaceOf(const RE::hknpBody& a_body)
        {
            const auto& t = a_body.m_transform.m_translation;
            return { t[0], t[1], t[2] };
        }

        // Moved by the simulation: it has mass. A keyframed body carries hknp's dynamic flag too, with no mass (an inverse mass of 0 at +0x26).
        bool Moving(RE::hknpBSWorld* a_world, const RE::hknpBody& a_body)
        {
            if (!a_body.m_flags.all(RE::hknpCollisionFlagsEnum::kIsDynamic)) return false;
            const auto* const motion = reinterpret_cast<const std::byte*>(a_world->AccessMotion(a_body.m_motionId));
            return motion && grab::FromHalf(*reinterpret_cast<const std::int16_t*>(motion + 0x26)) > 0;
        }

        struct WriteLock
        {
            explicit WriteLock(RE::hknpBSWorld* a_world) : lock(&a_world->m_worldLock), held(lock->try_lock_write()) {}
            ~WriteLock() { if (held) lock->unlock_write(); }
            WriteLock(const WriteLock&) = delete;
            WriteLock& operator=(const WriteLock&) = delete;
            RE::BSReadWriteLock* lock;
            bool                 held;
        };

        RE::IAnimationGraphManagerHolder* HolderOf(RE::Actor* a_actor) { return static_cast<RE::IAnimationGraphManagerHolder*>(a_actor); }

        void SetLayer(RE::NiAVObject* a_root, std::uint32_t a_layer)
        {
            static REL::Relocation<void (*)(RE::NiAVObject*, std::uint32_t)> set{ REL::ID{ 2278105 } };
            set(a_root, a_layer);
        }

        void SetMotion(RE::NiAVObject* a_root, RE::hknpMotionPropertiesId::Preset a_preset)
        {
            static REL::Relocation<bool (*)(RE::NiAVObject*, RE::hknpMotionPropertiesId::Preset, bool, bool, bool)> set{ REL::ID{ 2277723 } };
            set(a_root, a_preset, true, true, true);
        }

        void Enrol(RE::Actor* a_actor, RE::bhkWorld* a_world)
        {
            struct Args { RE::bhkWorld* world; bool flag; } args{ a_world, false };
            static REL::Relocation<bool (*)(void*, Args*)> add{ REL::ID{ 2230588 } };
            static REL::Relocation<bool (*)(void*, bool*)> enrol{ REL::ID{ 2230583 } };
            add(HolderOf(a_actor), &args);
            bool done = false;
            enrol(HolderOf(a_actor), &done);
        }

        void Unenrol(RE::Actor* a_actor)
        {
            static REL::Relocation<bool (*)(void*, bool*)> remove{ REL::ID{ 2230587 } };
            bool done = false;
            remove(HolderOf(a_actor), &done);
        }

        bool Humanoid(const RE::Actor* a_actor)
        {
            const auto* const race = a_actor->race;
            if (!race) return false;
            // Fallout4.esm's ActorTypeHuman, ActorTypeGhoul, ActorTypeFeralGhoul, ActorTypeSuperMutant, ActorTypeRobot and ActorTypeChild.
            constexpr RE::TESFormID kHuman = 0x0002CB72, kGhoul = 0x000EAFB7, kFeral = 0x0006B4F2, kMutant = 0x0006D7B6, kRobot = 0x0002CB73, kChild = 0x001157E8;
            return (race->HasKeywordID(kHuman) || race->HasKeywordID(kGhoul) || race->HasKeywordID(kFeral) || race->HasKeywordID(kMutant)) &&
                   !race->HasKeywordID(kRobot) && !race->HasKeywordID(kChild);
        }

        // Whether the actor is in a paired animation the game is running. Its inSyncAnim bit can stay set after one ends badly, as on an
        // actor just placed, so the game's sync manager is asked, as DRS does: the manager (CommonLib's singleton 4798289) holds its
        // instances at +0x18 and their count at +0x28; 2214404 (instance, &handle, false) looks under the instance's lock without changing it.
        bool InRunningSync(RE::Actor* a_actor)
        {
            static REL::Relocation<std::uintptr_t*> manager{ REL::ID{ 4798289 } };
            static REL::Relocation<bool (*)(std::uintptr_t, const std::uint32_t*, bool)> isIn{ REL::ID{ 2214404 } };
            const auto mgr = *manager.get();
            std::uintptr_t list = 0;
            std::uint32_t  count = 0;
            if (!mgr || !Read(mgr + 0x18, list) || !Read(mgr + 0x28, count) || count > 256) return true;   // can't tell: as if it is
            const std::uint32_t handle = a_actor->GetHandle().get_handle();
            for (std::uint32_t i = 0; i < count; ++i) {
                std::uintptr_t instance = 0;
                if (Read(list + i * sizeof(instance), instance) && instance && isIn(instance, &handle, false)) return true;
            }
            return false;
        }

        // Why a living actor isn't to be moved, or nothing: what the reaction and [Melee] bShove both ask. Where its animation is locked
        // (furniture, a paired animation, a kill move) the engine snaps it out of any ragdoll. Without a_furniture, its furniture isn't asked.
        const char* WhyNotLiving(RE::Actor* a_actor, bool a_furniture = true)
        {
            if (a_actor->IsDead(false) || a_actor->lifeState != static_cast<std::uint32_t>(RE::ACTOR_LIFE_STATE::kAlive)) return "it isn't alive";
            if (a_actor->knockState != 0) return "it's knocked down";
            auto* const middle = a_actor->currentProcess ? a_actor->currentProcess->middleHigh : nullptr;
            if (!middle) return "it isn't fully processed";
            if (!Humanoid(a_actor)) return "it isn't a human, ghoul or super mutant";
            if (a_furniture && middle->occupiedFurniture.get()) return "it's in furniture";
            if (a_furniture && a_actor->DoGetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal) return "it's sitting or sleeping";
            if (a_actor->inSyncAnim && InRunningSync(a_actor)) return "it's in a paired animation";
            if (a_furniture && a_actor->interactingState != static_cast<RE::INTERACTING_STATE>(0)) return "it's interacting";
            if (a_actor->boolFlags.all(RE::Actor::BOOL_FLAGS::kIsInKillMove)) return "it's in a kill move";
            return nullptr;
        }

        // Why an actor isn't to react, or nothing.
        const char* WhyNot(RE::Actor* a_actor)
        {
            if (const char* const why = WhyNotLiving(a_actor)) return why;
            auto* const root = a_actor->Get3D();
            if (!root) return "it has no 3D";
            if (std::fabs(root->world.scale - 1.0f) > GetSettings().softBodySizeWithin) return "its skeleton is sized further from 1 than fSoftBodySizeWithin";
            return nullptr;
        }

        struct Pending
        {
            std::uint32_t form = 0, body = kNoBody;
            m::Vec3       point{}, along{};
            float         damage = 0;
            float         scale = -1;   // the push's, given; below 0 from the damage
            int           tries = 0;
        };
        std::vector<Pending> g_pending;   // the game thread's

        // [Grab] bFootTrip: a bone's place from its parent in an animation pose, Havok's hkQsTransform: its offset, its turn (x y z w)
        // and its scale.
        struct Qs
        {
            float t[4]{}, r[4]{ 0, 0, 0, 1 }, s[4]{ 1, 1, 1, 1 };
        };
        static_assert(sizeof(Qs) == 0x30);
        constexpr int kTripBones = 8;

        struct Reaction
        {
            std::uint32_t          form = 0;
            std::uintptr_t         driver = 0;
            float                  start = 0, end = 0;
            float                  softness = 0.1f, recover = 0.8f, blendOut = 0.3f, catchUp = 7, most = 1, damping = 0;
            float                  scale = 1;   // the skeleton's
            std::bitset<kMaxBones> feet;
            bool                   pushed = false, refused = false;
            bool                   touch = false;   // [Melee] bTouch's: held solid while a hand is near, at fTouchStiffness, no push
            float                  heldUntil = -1;  // [Grab] bStanding: a hand holds a part of it till then
            bool                   heldLayer = false;   // its bodies are on kDeadBip
            Pending                blow;
            std::uint32_t          calls = 0, injected = 0, answered = 0;
            struct Span { std::uint32_t first, second; float bodies, bones; };
            std::vector<Span>      spans;   // bLog: each joint's two bodies apart at the blow, and their bones
            bool                   spansLogged = false;
            // [Grab] bFootTrip and bStretchLetGo: while it's held, where the last driveToPose's animation has each bone of its animation
            // skeleton, in the actor's own frame (game units), as of animatedAt.
            std::vector<Qs>        animated;
            float                  animatedAt = -1;
            std::uintptr_t         animSkeleton = 0;   // its animation skeleton, found once
            int                    animTries = 0;
        };
        std::mutex            g_mutex;   // g_reactions: driveToPose and slot 19 are called on the animation's threads
        std::vector<Reaction> g_reactions;
        std::atomic<int>      g_count{ 0 };

        // [Grab] bYank: a yanked one's speed change, given once, on the first frame the engine's own ragdoll has it: given at the let-go
        // too, the knock-down that followed took the held part from 360 units a second to 184 within 4 ms, and the second gave it 272 (yk0).
        // At `until` it's given to whatever has the bodies. Game thread only.
        struct YankLeft { std::uint32_t form, held; m::Vec3 hand; float until; };
        std::vector<YankLeft> g_yanks;

        // [Melee] bTouch: actors the game has just moved elsewhere (SetPosition) aren't touched again until then. Under g_mutex.
        struct Aside { std::uint32_t form; float until; };
        std::vector<Aside> g_aside;

        bool SetAside(std::uint32_t a_form, float a_now)
        {
            std::scoped_lock lock(g_mutex);
            std::erase_if(g_aside, [&](const Aside& a_a) { return a_a.until <= a_now; });
            return std::any_of(g_aside.begin(), g_aside.end(), [&](const Aside& a_a) { return a_a.form == a_form; });
        }

        // bLog: a struck body's place against its actor's, at these seconds after the blow, on or off.
        struct Watch
        {
            std::uint32_t form = 0, body = kNoBody;
            float         start = 0;
            std::size_t   next = 0;
            m::Vec3       last{}, atMark{};   // from its feet, in game units
            float         path = 0;           // how far it went, frame by frame, since the last mark
            bool          have = false;
        };
        // Finer in the first half second, with the actor's own place on each: whether the actor steps away and comes back (the user's
        // play test of 6 December: a struck guard "stagger then snap back to their original position, like they are made out of rubber").
        constexpr float    kMarks[]{ 0.0f, 0.05f, 0.1f, 0.15f, 0.25f, 0.35f, 0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 2.0f };
        std::vector<Watch> g_watches;

        // bLog: where an actor is every 2 s for 30 s from a blow, and for 20 s from when its reaction ends, to see that it still moves.
        struct After
        {
            std::uint32_t form = 0;
            float         next = 0;
            int           left = 10;
        };
        std::vector<After> g_after;

        bool                         g_installed = false;
        using DriveToPose_t = void(void*, float, void*, void*);
        REL::THook<DriveToPose_t>*   g_driveHook = nullptr;
        REL::THookVFT<bool(void*)>*  g_activeHook = nullptr;
        std::uintptr_t               g_graphReturn = 0, g_moveReturn = 0;

        // The generator output's tracks: their count at +4, then from +0x10 a 16-byte header each.
        struct Track
        {
            std::int16_t capacity, numData, dataOffset, elementSize;
            float        onFraction;
            std::uint8_t flags, type, pad[2];
        };
        static_assert(sizeof(Track) == 0x10);

        // [Grab] bFootTrip: where the animation has a held one's feet. Its bones can't say: with its ragdoll solid they follow the
        // bodies (fpr4, 2026-11-28: a held head's node went 31 units with its body). So it's read from the pose the graph hands
        // driveToPose, before the driver has it: track 2, each bone's hkQsTransform from its parent, in game units, in the actor's own
        // frame (track 0, the world from the model, is the identity: fpr6). The bones are the hkbCharacter's (the context's first word)
        // setup's (+0x78) animation skeleton (+0x20), an hkaSkeleton: its parents (16-bit) at +0x18, its bones (a name first, 16 bytes
        // each) at +0x28. Each is checked by its vtable.
        Qs Compose(const Qs& a_parent, const Qs& a_child)
        {
            const auto turn = [](const float q[4], const m::Vec3& v) {
                const m::Vec3 u{ q[0], q[1], q[2] };
                const m::Vec3 c1 = m::Cross(u, v);
                return m::Add(v, m::Add(m::Scale(c1, 2 * q[3]), m::Scale(m::Cross(u, c1), 2)));
            };
            Qs o;
            const m::Vec3 t = m::Add({ a_parent.t[0], a_parent.t[1], a_parent.t[2] },
                turn(a_parent.r, { a_child.t[0] * a_parent.s[0], a_child.t[1] * a_parent.s[1], a_child.t[2] * a_parent.s[2] }));
            o.t[0] = t.x;
            o.t[1] = t.y;
            o.t[2] = t.z;
            const float* const p = a_parent.r;
            const float* const q = a_child.r;
            o.r[0] = p[3] * q[0] + p[0] * q[3] + p[1] * q[2] - p[2] * q[1];
            o.r[1] = p[3] * q[1] - p[0] * q[2] + p[1] * q[3] + p[2] * q[0];
            o.r[2] = p[3] * q[2] + p[0] * q[1] - p[1] * q[0] + p[2] * q[3];
            o.r[3] = p[3] * q[3] - p[0] * q[0] - p[1] * q[1] - p[2] * q[2];
            for (int i = 0; i < 4; ++i) o.s[i] = a_parent.s[i] * a_child.s[i];
            return o;
        }

        bool IsA(std::uintptr_t a_object, std::uintptr_t a_vtable)
        {
            std::uintptr_t vtable = 0;
            return a_object && Read(a_object, vtable) && vtable == a_vtable;
        }

        // sFootTripBones, split at its commas; the game thread's settings, read on any thread as the rest are.
        std::vector<std::string> TripBones()
        {
            std::vector<std::string> out;
            const std::string& all = GetSettings().grabFootTripBones;
            std::size_t at = 0;
            while (at <= all.size() && static_cast<int>(out.size()) < kTripBones) {
                const auto comma = all.find(',', at);
                std::string name = all.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
                while (!name.empty() && name.front() == ' ') name.erase(name.begin());
                while (!name.empty() && name.back() == ' ') name.pop_back();
                if (!name.empty()) out.push_back(std::move(name));
                if (comma == std::string::npos) break;
                at = comma + 1;
            }
            return out;
        }

        // An animation skeleton: each bone's parent and name. Under g_mutex.
        struct AnimSkeleton
        {
            std::uintptr_t                    skeleton = 0;
            std::vector<std::int16_t>         parents;
            std::vector<std::string>          names;
            bool                              ordered = true;   // each bone's parent comes before it, so one pass finds them all
        };
        std::vector<AnimSkeleton> g_animSkeletons;

        const AnimSkeleton* AnimSkeletonOf(void* a_context)
        {
            static const auto characterType = RE::VTABLE::hkbCharacter[0].address();
            static const auto setupType = RE::VTABLE::hkbCharacterSetup[0].address();
            static const auto skeletonType = RE::VTABLE::hkaSkeleton[0].address();
            std::uintptr_t character = 0, setup = 0, skeleton = 0;
            if (!a_context || !Read(reinterpret_cast<std::uintptr_t>(a_context), character) || !IsA(character, characterType) || !Read(character + 0x78, setup) ||
                !IsA(setup, setupType) || !Read(setup + 0x20, skeleton) || !IsA(skeleton, skeletonType)) {
                return nullptr;
            }
            for (const auto& k : g_animSkeletons)
                if (k.skeleton == skeleton) return &k;
            AnimSkeleton k;
            k.skeleton = skeleton;
            std::uintptr_t parents = 0, bones = 0;
            std::int32_t count = 0;
            if (!Read(skeleton + 0x18, parents) || !Read(skeleton + 0x20, count) || !Read(skeleton + 0x28, bones) || count <= 0 || count > 1024) return nullptr;
            k.parents.resize(static_cast<std::size_t>(count));
            SIZE_T got = 0;
            if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(parents), k.parents.data(), k.parents.size() * 2, &got) || got != k.parents.size() * 2) return nullptr;
            k.names.reserve(static_cast<std::size_t>(count));
            for (int i = 0; i < count; ++i) {
                std::uintptr_t name = 0;
                if (!Read(bones + static_cast<std::uintptr_t>(i) * 0x10, name)) return nullptr;
                char text[64]{};
                got = 0;
                ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(name & ~std::uintptr_t{ 1 }), text, sizeof(text) - 1, &got);
                k.names.emplace_back(text, strnlen(text, sizeof(text) - 1));
                if (k.parents[static_cast<std::size_t>(i)] >= count) return nullptr;
                if (k.parents[static_cast<std::size_t>(i)] >= i) k.ordered = false;
            }
            if (g_animSkeletons.size() > 32) g_animSkeletons.erase(g_animSkeletons.begin());
            g_animSkeletons.push_back(std::move(k));
            return &g_animSkeletons.back();
        }

        // Under g_mutex, before the driver has the pose: every bone's place in the actor's own frame, into a_r.
        void Animate(Reaction& a_r, void* a_context, void* a_output, float a_now)
        {
            const AnimSkeleton* k = nullptr;
            for (const auto& c : g_animSkeletons)
                if (a_r.animSkeleton && c.skeleton == a_r.animSkeleton) { k = &c; break; }
            if (!k && a_r.animTries < 3) {
                ++a_r.animTries;
                k = AnimSkeletonOf(a_context);
                if (k) a_r.animSkeleton = k->skeleton;
            }
            auto* const output = *static_cast<std::byte**>(a_output);
            if (!k || !output || *reinterpret_cast<const std::int32_t*>(output + 4) <= 2) return;
            const auto& local = reinterpret_cast<const Track*>(output + 0x10)[2];
            if (local.elementSize != static_cast<std::int16_t>(sizeof(Qs)) || local.dataOffset <= 0 || local.numData < static_cast<int>(k->parents.size())) return;
            const auto* const pose = reinterpret_cast<const Qs*>(output + local.dataOffset);
            const std::size_t count = k->parents.size();
            a_r.animated.resize(count);
            for (std::size_t bone = 0; bone < count; ++bone) {
                const int parent = k->parents[bone];
                if (k->ordered) {
                    a_r.animated[bone] = parent < 0 ? pose[bone] : Compose(a_r.animated[static_cast<std::size_t>(parent)], pose[bone]);
                    continue;
                }
                Qs model = pose[bone];
                int steps = 0;
                for (int up = parent; up >= 0 && steps < 1024; up = k->parents[static_cast<std::size_t>(up)], ++steps) model = Compose(pose[up], model);
                a_r.animated[bone] = model;
            }
            a_r.animatedAt = a_now;
        }

        // Track 13's data: its palette of controls, then from the next 16 bytes each bone's index into it.
        bool Inject(void* a_output, float a_stiffness, float a_weight, float a_dt, float a_catchUp, float a_damping, const std::bitset<kMaxBones>& a_feet)
        {
            auto* const output = *static_cast<std::byte**>(a_output);
            if (!output) return false;
            const auto count = *reinterpret_cast<const std::int32_t*>(output + 4);
            if (count < 16) return false;
            auto* const tracks = reinterpret_cast<Track*>(output + 0x10);
            auto& rigid = tracks[13];
            if (rigid.elementSize != static_cast<std::int16_t>(sizeof(drs::Control)) || rigid.capacity <= 0 || rigid.capacity > kMaxBones || rigid.dataOffset <= 0) return false;
            auto* const data = output + rigid.dataOffset;
            auto* const map = data + ((static_cast<std::size_t>(rigid.capacity) * rigid.elementSize + 0xF) & ~std::size_t{ 0xF });
            const auto soft = drs::Soften(a_stiffness, a_dt, a_catchUp, a_damping);
            std::memcpy(data, &soft, sizeof(soft));
            std::memset(map, 0, static_cast<std::size_t>(rigid.capacity));
            std::int16_t entries = 1;
            if (a_feet.any() && rigid.capacity > 1) {
                const auto full = drs::Soften(1.0f, a_dt, a_catchUp);
                std::memcpy(data + rigid.elementSize, &full, sizeof(full));
                for (int bone = 0; bone < rigid.capacity; ++bone)
                    if (a_feet[static_cast<std::size_t>(bone)]) map[bone] = std::byte{ 1 };
                entries = 2;
            }
            rigid.numData = entries;
            rigid.onFraction = a_weight;
            tracks[15].onFraction = 0;
            if (count > 16) {
                auto& rootMode = tracks[16];
                if (rootMode.elementSize == 8 && rootMode.capacity >= 1 && rootMode.dataOffset > 0) {
                    reinterpret_cast<std::uint8_t*>(output + rootMode.dataOffset)[6] = 1;
                    rootMode.numData = 1;
                    rootMode.onFraction = 1;
                }
            }
            return true;
        }

        // driveToPose's targets come from track 2, the local pose (a 0x30-byte hkQsTransform a bone, its translation first), which doesn't
        // have the skeleton's scale: a smaller NPC was pulled to a grown-up's size. So for the call each bone's offset is scaled by it, as DRS
        // does, and put back after. Not when track 2's flags have 0x10, which DRS leaves alone.
        struct PoseScale
        {
            float*                         pose = nullptr;
            int                            count = 0;
            std::array<float, 3 * 256>     saved{};

            void Apply(void* a_output, float a_scale)
            {
                auto* const output = *static_cast<std::byte**>(a_output);
                if (!output || std::fabs(a_scale - 1.0f) <= 0.01f || *reinterpret_cast<const std::int32_t*>(output + 4) <= 2) return;
                const auto& local = reinterpret_cast<const Track*>(output + 0x10)[2];
                if ((local.flags & 0x10) || local.dataOffset <= 0) return;
                count = std::clamp<int>(local.numData, 0, 256);
                pose = reinterpret_cast<float*>(output + local.dataOffset);
                for (int i = 0; i < count; ++i)
                    for (int k = 0; k < 3; ++k) {
                        saved[static_cast<std::size_t>(i * 3 + k)] = pose[i * 12 + k];
                        pose[i * 12 + k] *= a_scale;
                    }
            }

            void Restore()
            {
                for (int i = 0; pose && i < count; ++i)
                    for (int k = 0; k < 3; ++k) pose[i * 12 + k] = saved[static_cast<std::size_t>(i * 3 + k)];
            }
        };

        void HookedDriveToPose(void* a_driver, float a_dt, void* a_context, void* a_output)
        {
            float scale = 1;
            if (g_count.load(std::memory_order_relaxed) > 0 && a_output && a_dt > 0) {
                std::scoped_lock lock(g_mutex);
                for (auto& r : g_reactions) {
                    if (r.driver != reinterpret_cast<std::uintptr_t>(a_driver) || r.refused) continue;
                    ++r.calls;
                    const float now = Now();
                    const float stiffness = r.most * drs::Stiffness(now - r.start, r.softness / r.most, r.recover);   // from the softness up to r.most
                    // [Grab] bFootTrip and bStretchLetGo: before the driver has the pose (and before PoseScale's sizing).
                    if ((GetSettings().grabFootTrip || GetSettings().grabStretchLetGo) && now < r.heldUntil) Animate(r, a_context, a_output, now);
                    if (Inject(a_output, stiffness, drs::Weight(r.end - now, r.blendOut), a_dt, r.catchUp, r.damping, r.feet)) ++r.injected;
                    else r.refused = true;
                    scale = r.scale;
                    break;
                }
            }
            thread_local PoseScale pose;
            pose.pose = nullptr;
            pose.count = 0;
            if (scale != 1) pose.Apply(a_output, scale);
            (*g_driveHook)(a_driver, a_dt, a_context, a_output);
            pose.Restore();
        }

        bool HookedRagdollActive(void* a_graph)
        {
            const auto back = reinterpret_cast<std::uintptr_t>(_ReturnAddress());
            if (g_count.load(std::memory_order_relaxed) > 0 && a_graph && (back == g_graphReturn || back == g_moveReturn)) {
                const auto driver = *reinterpret_cast<const std::uintptr_t*>(static_cast<const std::byte*>(a_graph) + 0x208);
                std::scoped_lock lock(g_mutex);
                for (auto& r : g_reactions) {
                    if (r.driver == driver) {
                        ++r.answered;
                        return false;
                    }
                }
            }
            return (*g_activeHook)(a_graph);
        }

        // bSoftBodyFitJoints, and its measure under bLog. The measure is DRS's FitJointsToSkeleton (drs::JointGap), written for NGVR from
        // DRS's notes with each part read again in the decompile. The ragdoll (the interface's +0x18) holds its joints' constraint ids at
        // +0x30. The world's constraints are 0x38-byte entries (CommonLib's m_constraintManager): +0 and +4 the two bodies, +8 the joint's
        // data, +0x10 its id. Both kinds of joint a ragdoll has, hkpRagdollConstraintData (0x1A0 bytes) and hkpLimitedHingeConstraintData
        // (0x130), hold the two pivots, each in its own body's space, at +0x60 and +0xA0 (their isValid, 0x141506FF0 and 0x141502660).
        // The fit isn't DRS's. DRS moves one pivot onto the other where the bodies are at the blow, but a ragdoll has no clavicle, so a
        // shoulder's pivots are apart with the pose, 13 to 29 % on a raider of size 1 (sbj9); DRS's fit kept that pose's shoulder for the
        // NPC's life, and in a later pose it was 57 % apart. Here, where melee::JointsWantSizing says so, both pivots of every joint are
        // multiplied by the skeleton's size, which holds in any pose: each pivot is held from its body's origin, the bone, and the bones are
        // that much nearer each other.
        // A sized joint gets a copy of its data from Havok's heap: its size in the high 16 bits of +8 and one reference, so the deleter frees
        // it as the size says (0x1415071D0, 0x141502880). The copy's destructor releases the motors it points to (+0x100, +0x108 and +0x110
        // of a ragdoll joint, 0x141506760; +0xD0 of a hinge, 0x141502100), so each motor gets a reference (hkReferencedObject::addReference,
        // 2259213), which DRS doesn't take. Every pointer of the entry into the data, the atoms' at +0x18 among them, is moved to the copy.
        // The original keeps the reference the entry held, as DRS leaves it: other NPCs share it. Each copy is remembered with its original
        // and the pivots written, so a copy is never sized twice; if the skeleton's size changes, the original is sized afresh and the old
        // copy let go (hkReferencedObject::removeReference, 2195747).
        constexpr std::int32_t kRagdollJointSize = 0x1A0, kHingeJointSize = 0x130;
        constexpr float        kSpansAt = 0.3f;   // bLog: the joints' spans are measured again this long after the blow

        using Pivots = std::array<float, 8>;   // +0x60 and +0xA0, four floats each

        struct Copy
        {
            std::uintptr_t copy = 0, original = 0;
            float          size = 1;
            Pivots         pivots{};
        };
        std::vector<Copy> g_copies;   // the game thread's

        bool PivotsOf(std::uintptr_t a_data, Pivots& a_out)
        {
            std::array<float, 4> a{}, b{};
            if (!Read(a_data + 0x60, a) || !Read(a_data + 0xA0, b)) return false;
            std::copy(a.begin(), a.end(), a_out.begin());
            std::copy(b.begin(), b.end(), a_out.begin() + 4);
            return true;
        }

        // The copy NGVR made that's at a_data now, if it's one: at that address, with the pivots NGVR wrote.
        const Copy* CopyAt(std::uintptr_t a_data)
        {
            Pivots now{};
            for (const auto& c : g_copies)
                if (c.copy == a_data) return PivotsOf(a_data, now) && now == c.pivots ? &c : nullptr;
            return nullptr;
        }

        struct Joint
        {
            std::byte*     entry = nullptr;
            std::uintptr_t data = 0;
            std::int32_t   bytes = 0;
            float          gap = 0;
            std::uint32_t  first = 0, second = 0;
        };

        struct Joints
        {
            int                joints = 0, unread = 0;
            int                unknown = 0;   // of a kind that can't be copied
            float              worst = 0;     // the widest gap, of the longer pivot
            std::vector<Joint> known;         // the two kinds that can be
            std::vector<float> gaps;          // every read joint's
            std::vector<std::pair<std::uint32_t, std::uint32_t>> bodies;   // each read joint's two
        };

        drs::Frame FrameOf(const RE::hknpBody& a_body)
        {
            drs::Frame f;
            const auto& r = a_body.m_transform.m_rotation;
            for (std::size_t i = 0; i < 3; ++i) f.axis[i] = { r.m_col[i][0], r.m_col[i][1], r.m_col[i][2] };
            const auto& t = a_body.m_transform.m_translation;
            f.at = { t[0], t[1], t[2] };
            return f;
        }

        // Its joints' gaps, under the world's lock. False: its joints couldn't be found.
        bool MeasureJoints(std::uintptr_t a_driver, RE::hknpBSWorld* a_world, Joints& a_out)
        {
            std::uintptr_t face = 0, ragdoll = 0;
            std::vector<std::uint32_t> bodies, ids;
            const auto& manager = a_world->m_constraintManager;
            auto* const table = reinterpret_cast<std::byte*>(manager.constraintBuffer);
            if (!Read(a_driver + 0x70, face) || !Read(face + 0x18, ragdoll) || !ReadArray(ragdoll + 0x20, bodies) || !ReadArray(ragdoll + 0x30, ids) || !table ||
                manager.capacity == 0 || manager.capacity > 0x100000) {
                return false;
            }
            static const auto ragdollType = RE::VTABLE::hkpRagdollConstraintData[0].address();
            static const auto hingeType = RE::VTABLE::hkpLimitedHingeConstraintData[0].address();
            const auto ours = [&](std::uint32_t a_id) { return std::find(bodies.begin(), bodies.end(), a_id) != bodies.end(); };
            for (const auto id : ids) {
                ++a_out.joints;
                std::byte* const entry = id < manager.capacity ? table + static_cast<std::size_t>(id) * 0x38 : nullptr;
                const auto at = reinterpret_cast<std::uintptr_t>(entry);
                std::uint32_t  first = 0, second = 0, entryId = 0;
                std::uintptr_t data = 0, type = 0;
                drs::Vec       a{}, b{};
                // Another kind of joint is measured as DRS does, at the same places.
                if (!entry || !Read(at, first) || !Read(at + 4, second) || !Read(at + 8, data) || !Read(at + 0x10, entryId) || entryId != id || !ours(first) ||
                    !ours(second) || !Read(data, type) || !Read(data + 0x60, a) || !Read(data + 0xA0, b)) {
                    ++a_out.unread;
                    continue;
                }
                const auto* const one = BodyOf(a_world, first);
                const auto* const two = BodyOf(a_world, second);
                if (!one || !two) { ++a_out.unread; continue; }
                a_out.bodies.emplace_back(first, second);
                const auto gap = drs::JointGap(FrameOf(*one), FrameOf(*two), a, b).gap;
                a_out.gaps.push_back(gap);
                a_out.worst = std::max(a_out.worst, gap);
                if (type == ragdollType || type == hingeType) a_out.known.push_back({ entry, data, type == ragdollType ? kRagdollJointSize : kHingeJointSize, gap, first, second });
                else ++a_out.unknown;
            }
            return true;
        }

        // What SizeJoints did.
        struct Sized
        {
            int  sized = 0, kept = 0;               // copies made now; joints sized to this size already
            int  motors = 0, counted = 0, up = 0;   // motors referenced; those with a count (a size); those whose count went up one
            int  heldOnce = 0;                      // of those kept, the ones whose count is 1, the entry's
            bool failed = false;                    // the heap gave no copies: none made
        };

        // Under the world's lock: every joint of a known kind gets its pivots times a_size, from its original, where a_want says the joints
        // show the ragdoll's own size, or where a copy of NGVR's is at another size. All or none.
        Sized SizeJoints(const Joints& a_joints, float a_size, bool a_want)
        {
            static REL::Relocation<void (*)(std::uintptr_t)> addReference{ REL::ID{ 2259213 } };
            static REL::Relocation<void (*)(std::uintptr_t)> removeReference{ REL::ID{ 2195747 } };
            Sized out;
            struct Plan { const Joint* joint; std::uintptr_t from; bool replaces; std::byte* copy; };
            std::vector<Plan> plans;
            for (const auto& j : a_joints.known) {
                if (const Copy* const was = CopyAt(j.data)) {
                    if (std::fabs(was->size - a_size) < 1.0e-4f) {
                        ++out.kept;
                        std::uint32_t count = 0;
                        if (Read(j.data + 8, count) && (count & 0xFFFF) == 1) ++out.heldOnce;
                        continue;
                    }
                    plans.push_back({ &j, was->original, true, nullptr });
                } else if (a_want) {
                    plans.push_back({ &j, j.data, false, nullptr });
                }
            }
            if (plans.empty()) return out;
            auto* const router = RE::hkMemoryRouter::GetInstancePtr();
            auto* const heap = router ? router->heap : nullptr;
            for (auto& plan : plans) {
                plan.copy = heap ? static_cast<std::byte*>(heap->BlockAlloc(plan.joint->bytes)) : nullptr;
                if (plan.copy) continue;
                for (const auto& made : plans)
                    if (made.copy) heap->BlockFree(made.copy, made.joint->bytes);
                out.failed = true;
                return out;
            }
            for (const auto& plan : plans) {
                const auto& j = *plan.joint;
                std::memcpy(plan.copy, reinterpret_cast<const void*>(plan.from), static_cast<std::size_t>(j.bytes));
                const std::uint32_t sizeAndCount = (static_cast<std::uint32_t>(j.bytes) << 16) | 1;
                std::memcpy(plan.copy + 8, &sizeAndCount, sizeof(sizeAndCount));
                const std::vector<std::size_t> motors = j.bytes == kRagdollJointSize ? std::vector<std::size_t>{ 0x100, 0x108, 0x110 } : std::vector<std::size_t>{ 0xD0 };
                for (const auto motor : motors) {
                    std::uintptr_t at = 0;
                    std::uint32_t  before = 0, after = 0;
                    std::memcpy(&at, plan.copy + motor, sizeof(at));
                    if (!at || !Read(at + 8, before)) continue;
                    addReference(at);
                    ++out.motors;
                    if ((before >> 16) != 0) ++out.counted;
                    if (Read(at + 8, after) && (after & 0xFFFF) == ((before & 0xFFFF) + 1)) ++out.up;
                }
                Copy record{ reinterpret_cast<std::uintptr_t>(plan.copy), plan.from, a_size, {} };
                for (const std::size_t pivot : { std::size_t{ 0x60 }, std::size_t{ 0xA0 } }) {
                    auto* const xyz = reinterpret_cast<float*>(plan.copy + pivot);
                    for (int i = 0; i < 3; ++i) xyz[i] *= a_size;
                }
                PivotsOf(record.copy, record.pivots);
                for (std::size_t off = 8; off + 8 <= 0x38; off += 8) {
                    std::uintptr_t p = 0;
                    std::memcpy(&p, j.entry + off, sizeof(p));
                    if (p < j.data || p >= j.data + static_cast<std::uintptr_t>(j.bytes)) continue;
                    p = p - j.data + record.copy;
                    std::memcpy(j.entry + off, &p, sizeof(p));
                }
                if (plan.replaces) {   // the entry's reference to NGVR's old copy, let go
                    std::erase_if(g_copies, [&](const Copy& a_c) { return a_c.copy == j.data; });
                    removeReference(j.data);
                }
                g_copies.push_back(record);
                ++out.sized;
            }
            return out;
        }

        // bLog: how far apart each joint's two bodies are, and the bones they're drawn as, in units.
        std::vector<Reaction::Span> SpansOf(RE::hknpBSWorld* a_world, const std::vector<std::pair<std::uint32_t, std::uint32_t>>& a_bodies)
        {
            std::vector<Reaction::Span> out;
            for (const auto& [first, second] : a_bodies) {
                const auto* const one = BodyOf(a_world, first);
                const auto* const two = BodyOf(a_world, second);
                RE::hknpBodyId oneId, twoId;
                oneId.m_value = first;
                twoId.m_value = second;
                auto* const oneBone = RE::bhkUtilFunctions::GetAVObjectFromBodyID(a_world, oneId);
                auto* const twoBone = RE::bhkUtilFunctions::GetAVObjectFromBodyID(a_world, twoId);
                if (!one || !two || !oneBone || !twoBone) continue;
                const auto& p = oneBone->world.translate;
                const auto& q = twoBone->world.translate;
                out.push_back({ first, second, m::Length(m::Sub(PlaceOf(*one), PlaceOf(*two))) / kHavokPerUnit, m::Length(m::Vec3{ p.x - q.x, p.y - q.y, p.z - q.z }) });
            }
            return out;
        }

        // bLog, kSpansAt into a reaction: each joint's span against the blow's, and its gap now. False: the world's lock was busy.
        bool LogSpans(RE::Actor* a_actor, const Reaction& a_r, float a_now)
        {
            auto* const world = WorldOf(a_actor);
            if (!world) return true;
            WriteLock lock(world);
            if (!lock.held) return false;
            Joints joints;
            const bool measured = MeasureJoints(a_r.driver, world, joints);
            std::vector<std::pair<std::uint32_t, std::uint32_t>> pairs;
            for (const auto& s : a_r.spans) pairs.emplace_back(s.first, s.second);
            const auto now = SpansOf(world, pairs);
            float bodiesSum = 0, bodiesMost = 0, bonesSum = 0, bonesMost = 0;
            std::pair<std::uint32_t, std::uint32_t> most{ kNoBody, kNoBody }, widest{ kNoBody, kNoBody };
            float widestGap = -1;
            for (const auto& j : joints.known)
                if (j.gap > widestGap) { widestGap = j.gap; widest = { j.first, j.second }; }
            int n = 0;
            for (const auto& s : now) {
                const auto was = std::find_if(a_r.spans.begin(), a_r.spans.end(), [&](const Reaction::Span& a_s) { return a_s.first == s.first && a_s.second == s.second; });
                if (was == a_r.spans.end() || was->bodies < 1 || was->bones < 1) continue;
                const float bodies = s.bodies / was->bodies, bones = s.bones / was->bones;
                bodiesSum += bodies;
                bonesSum += bones;
                if (bodies > bodiesMost) { bodiesMost = bodies; most = { s.first, s.second }; }
                bonesMost = std::max(bonesMost, bones);
                ++n;
            }
            const auto name = [&](std::uint32_t a_body) {
                RE::hknpBodyId id;
                id.m_value = a_body;
                auto* const bone = a_body != kNoBody ? RE::bhkUtilFunctions::GetAVObjectFromBodyID(world, id) : nullptr;
                return std::string(bone ? bone->name.c_str() : "?");
            };
            if (n) {
                REX::INFO("soft body: {:X} at {:.2f} s: its {} joints' bodies {:.2f} times as far apart as at the blow on average, {:.2f} at most ('{}' and '{}'); "
                    "their bones {:.2f}, {:.2f} at most; the widest joint's gap {:.0f} % of its pivot ('{}' and '{}'){}", a_r.form, a_now - a_r.start, n, bodiesSum / n,
                    bodiesMost, name(most.first), name(most.second), bonesSum / n, bonesMost, joints.worst * 100, name(widest.first), name(widest.second),
                    measured ? "" : " (not read)");
            }
            return true;
        }

        void LogOnce(std::uint32_t a_form, const char* a_why)
        {
            static std::vector<std::pair<std::uint32_t, const char*>> said;
            if (!GetSettings().meleeLog || std::find(said.begin(), said.end(), std::pair{ a_form, a_why }) != said.end()) return;
            said.emplace_back(a_form, a_why);
            REX::INFO("soft body: {:X} doesn't react: {}", a_form, a_why);
        }

        // Starts a reaction, or begins one again. False: try again next frame (the world's lock was busy). a_touch: [Melee] bTouch's, a
        // hand near: held at fTouchStiffness, no push, for fTouchSeconds from the last frame a hand was near; a blow during it is a blow's.
        bool Start(const Pending& a_blow, float a_now, bool a_touch = false)
        {
            auto* const actor = RE::TESForm::GetFormByID<RE::Actor>(a_blow.form);
            if (!actor) return true;
            if (const char* why = WhyNot(actor)) { LogOnce(a_blow.form, why); return true; }
            const auto& s = GetSettings();
            RE::bhkWorld* bhk = nullptr;
            auto* const world = WorldOf(actor, &bhk);
            const auto driver = DriverOf(actor);
            Ragdoll ragdoll;
            if (!world || !driver || !RagdollOf(driver, ragdoll)) { LogOnce(a_blow.form, "it has no ragdoll to drive"); return true; }
            {
                std::scoped_lock lock(g_mutex);
                for (auto& r : g_reactions) {
                    if (r.form != a_blow.form) continue;
                    if (a_touch) {
                        r.end = std::max(r.end, a_now + s.touchSeconds);
                        return true;
                    }
                    if (r.touch) {   // a blow on a body held by a touch: the blow's softness, recovery and damping from now
                        r.touch = false;
                        r.softness = RE::PowerArmor::ActorInPowerArmor(*actor) ? s.softBodyPowerArmorSoftness : s.softBodySoftness;
                        r.recover = s.softBodyRecoverSeconds;
                        r.most = std::max(s.softBodyMostStiffness, r.softness);
                        r.damping = s.softBodyDamping;
                    }
                    r.start = a_now;
                    r.end = std::max(r.end, a_now + s.softBodySeconds);
                    r.blow = a_blow;
                    r.pushed = false;
                    return true;
                }
            }
            auto* const root = actor->Get3D();
            Joints joints;
            bool   measured = false;
            Sized  sized;
            std::vector<Reaction::Span> spans;
            {
                WriteLock lock(world);
                if (!lock.held) return false;
                Enrol(actor, bhk);
                // The joints, as DRS does it: once enrolled, while the bodies still follow the animation. A joint of a kind with no copy
                // leaves them all as they are, and the NPC reacts with them.
                if (s.softBodyFitJoints || s.meleeLog) measured = MeasureJoints(driver, world, joints);
                if (s.softBodyFitJoints && measured) {
                    const bool want = melee::JointsWantSizing(joints.gaps, root->world.scale);
                    if (want && joints.unknown > 0) LogOnce(a_blow.form, "its ragdoll has a joint of a kind NGVR can't size, so its joints are left (bSoftBodyFitJoints)");
                    else sized = SizeJoints(joints, root->world.scale, want);
                    if (sized.failed) LogOnce(a_blow.form, "Havok's heap gave no copies of its joints, so they're left (bSoftBodyFitJoints)");
                }
                if (s.meleeLog) spans = SpansOf(world, joints.bodies);
                SetLayer(root, kBipedNoCC);
                SetMotion(root, RE::hknpMotionPropertiesId::Preset::kDynamic);
            }
            Reaction r;
            r.form = a_blow.form;
            r.driver = driver;
            r.start = a_now;
            r.end = a_now + s.softBodySeconds;
            r.softness = RE::PowerArmor::ActorInPowerArmor(*actor) ? s.softBodyPowerArmorSoftness : s.softBodySoftness;
            r.recover = s.softBodyRecoverSeconds;
            r.most = std::max(s.softBodyMostStiffness, r.softness);
            r.blendOut = s.softBodyBlendOut;
            r.catchUp = s.softBodyCatchUp;
            r.damping = s.softBodyDamping;
            r.blow = a_blow;
            if (a_touch) {   // a touch as before fSoftBodyDamping: it's a blow's swing back that was the rubber
                r.touch = true;
                r.pushed = true;
                r.damping = 0;
                r.softness = r.most = std::clamp(s.touchStiffness, 0.01f, 1.0f);
                r.end = a_now + s.touchSeconds;
            }
            r.scale = root->world.scale;
            r.spans = std::move(spans);
            float lowest = 1e9f;
            for (const auto id : ragdoll.body)
                if (const auto* const body = id != kNoBody ? BodyOf(world, id) : nullptr) lowest = std::min(lowest, PlaceOf(*body).z);
            for (std::size_t bone = 0; bone < ragdoll.body.size() && bone < kMaxBones; ++bone)
                if (const auto* const body = ragdoll.body[bone] != kNoBody ? BodyOf(world, ragdoll.body[bone]) : nullptr; body && PlaceOf(*body).z - lowest < drs::kFootHeight) r.feet.set(bone);
            {
                std::scoped_lock lock(g_mutex);
                g_reactions.push_back(r);
                g_count = static_cast<int>(g_reactions.size());
            }
            if (s.meleeLog) {
                REX::INFO("soft body: {:X} {}, its ragdoll's {} bones on layer {}, dynamic; {} feet", a_blow.form, a_touch ? "is touched ([Melee] bTouch)" : "reacts",
                    ragdoll.body.size(), kBipedNoCC, r.feet.count());
            }
            if (s.meleeLog) {
                if (measured) {
                    auto middle = joints.gaps;
                    float mid = 0;
                    if (!middle.empty()) {
                        const auto at = middle.begin() + static_cast<std::ptrdiff_t>(middle.size() / 2);
                        std::nth_element(middle.begin(), at, middle.end());
                        mid = *at;
                    }
                    const auto apart = std::count_if(joints.gaps.begin(), joints.gaps.end(), [](float a_g) { return a_g >= drs::kJointGapFit; });
                    REX::INFO("soft body: {:X}'s skeleton at size {:.2f}: {} joints, {} not read, {} of a kind NGVR can't size; {} apart by {:.0f} % of the pivot or more, "
                        "the middle joint {:.0f} %, the widest {:.0f} %{}; {} sized now, {} sized already ({} of those held once){}", a_blow.form, r.scale, joints.joints,
                        joints.unread, joints.unknown, apart, drs::kJointGapFit * 100, mid * 100, joints.worst * 100,
                        joints.worst > drs::kJointGapWrong ? ", more than half: its ragdoll may not match it" : "", sized.sized, sized.kept, sized.heldOnce,
                        s.softBodyFitJoints ? "" : " (bSoftBodyFitJoints is off)");
                    if (sized.sized)
                        REX::INFO("soft body: {:X}'s copies: {} motors given a reference, {} of them counted, {} counted one more", a_blow.form, sized.motors, sized.counted, sized.up);
                    for (const auto& j : joints.known) {
                        if (j.gap < drs::kJointGapFit) continue;
                        RE::hknpBodyId one, two;
                        one.m_value = j.first;
                        two.m_value = j.second;
                        auto* const oneBone = RE::bhkUtilFunctions::GetAVObjectFromBodyID(world, one);
                        auto* const twoBone = RE::bhkUtilFunctions::GetAVObjectFromBodyID(world, two);
                        REX::INFO("soft body: {:X}'s joint of '{}' and '{}' apart by {:.0f} % of its pivot, a {} joint", a_blow.form, oneBone ? oneBone->name.c_str() : "?",
                            twoBone ? twoBone->name.c_str() : "?", j.gap * 100, j.bytes == kRagdollJointSize ? "ragdoll" : "hinge");
                    }
                } else {
                    REX::INFO("soft body: {:X}'s joints couldn't be read", a_blow.form);
                }
            }
            return true;
        }

        // The push along the swing, once the bodies are dynamic. False: not yet.
        bool Push(RE::Actor* a_actor, const Pending& a_blow)
        {
            const auto& s = GetSettings();
            auto* const world = WorldOf(a_actor);
            const auto driver = DriverOf(a_actor);
            Ragdoll ragdoll;
            if (!world || !driver || !RagdollOf(driver, ragdoll)) return true;
            WriteLock lock(world);
            if (!lock.held) return false;
            struct Part { std::uint32_t id; m::Vec3 at; };
            std::vector<Part> parts;
            std::vector<std::pair<std::uint32_t, std::uint32_t>> tree;
            std::size_t total = 0;
            float lowest = 1e9f;
            for (std::size_t bone = 0; bone < ragdoll.body.size(); ++bone) {
                const auto id = ragdoll.body[bone];
                if (id == kNoBody) continue;
                ++total;
                tree.emplace_back(id, ragdoll.up[bone] >= 0 ? ragdoll.body[static_cast<std::size_t>(ragdoll.up[bone])] : kNoBody);
                const auto* const body = BodyOf(world, id);
                if (!body || !Moving(world, *body)) continue;
                parts.push_back({ id, PlaceOf(*body) });
                lowest = std::min(lowest, parts.back().at.z);
            }
            if (parts.empty() || parts.size() * 2 < total) return false;
            // The body struck: the one the weapon's ray ended on, if it's the ragdoll's, or else the one nearest where it landed.
            const m::Vec3 point = m::Scale(a_blow.point, kHavokPerUnit);
            std::uint32_t struck = kNoBody;
            float nearest = 1e9f;
            for (const auto& p : parts) {
                if (p.id == a_blow.body) { struck = p.id; break; }
                if (const float d = m::Length(m::Sub(p.at, point)); d < nearest) { nearest = d; struck = p.id; }
            }
            const float scale = a_blow.scale >= 0 ? a_blow.scale : drs::PushScale(a_blow.damage, s.softBodyDamageRef, s.softBodyLeastScale, s.softBodyMostScale);
            int pushed = 0;
            for (const auto& p : parts) {
                const float speed = drs::PushSpeed(drs::JointsBetween(tree, struck, p.id), s.softBodyHitPush, s.softBodyNearPush) * scale;
                if (speed <= 0) continue;
                m::Vec3 dv = m::Scale(a_blow.along, speed);
                dv.z = drs::KeepOffFloor(dv.z, p.at.z - lowest, drs::kFloorHeight);
                const auto* const body = BodyOf(world, p.id);
                const auto* const motion = reinterpret_cast<const float*>(world->AccessMotion(body->m_motionId));
                if (!motion) continue;
                const RE::hkVector4f linear{ motion[16] + dv.x, motion[17] + dv.y, motion[18] + dv.z, 0 };   // the motion's linear velocity at +0x40, angular at +0x50
                const RE::hkVector4f angular{ motion[20], motion[21], motion[22], 0 };
                const m::Vec3 was{ motion[16], motion[17], motion[18] };
                RE::hknpBodyId id;
                id.m_value = p.id;
                world->SetBodyVelocity(id, linear, angular);
                if (p.id == struck && s.meleeLog) {
                    const auto* const now = reinterpret_cast<const float*>(world->AccessMotion(body->m_motionId));
                    REX::INFO("soft body: the struck body was going ({:.0f} {:.0f} {:.0f}) a second, now ({:.0f} {:.0f} {:.0f})", was.x / kHavokPerUnit, was.y / kHavokPerUnit,
                        was.z / kHavokPerUnit, now[16] / kHavokPerUnit, now[17] / kHavokPerUnit, now[18] / kHavokPerUnit);
                }
                ++pushed;
            }
            if (s.meleeLog) {
                auto* const struckBone = RE::bhkUtilFunctions::GetAVObjectFromBodyID(world, [&] { RE::hknpBodyId id; id.m_value = struck; return id; }());
                REX::INFO("soft body: {:X} pushed: {} of {} bodies along ({:.2f} {:.2f} {:.2f}) x{:.2f}, the struck one {} '{}' ({})", a_blow.form, pushed, parts.size(), a_blow.along.x,
                    a_blow.along.y, a_blow.along.z, scale, struck, struckBone ? struckBone->name.c_str() : "?", struck == a_blow.body ? "the ray's" : "nearest the contact");
            }
            return true;
        }

        // Whether the engine has the ragdoll now: dead, or knocked down. Not a downed essential NPC, nor knock state 7, the legless crawl of
        // a feral ghoul that's lost a leg: both are animated, and DRS found each fell through the floor when left dynamic.
        constexpr std::uint32_t kLeglessCrawl = 7;

        bool EnginesRagdoll(RE::Actor* a_actor)
        {
            using State = RE::ACTOR_LIFE_STATE;
            const auto life = a_actor->lifeState;
            const bool dead = a_actor->IsDead(false) && !a_actor->boolFlags.all(RE::Actor::BOOL_FLAGS::kEssential) &&
                              life != static_cast<std::uint32_t>(State::kEssentialDown) && life != static_cast<std::uint32_t>(State::kBleedout);
            return dead || (a_actor->knockState != 0 && a_actor->knockState != kLeglessCrawl);
        }

        // Back to following the animation. Not when the engine has the ragdoll now, nor with the 3D gone.
        // False: try again next frame (the world's lock was busy).
        bool End(const Reaction& a_r)
        {
            auto* const actor = RE::TESForm::GetFormByID<RE::Actor>(a_r.form);
            auto* const root = actor ? actor->Get3D() : nullptr;
            auto* const world = actor ? WorldOf(actor) : nullptr;
            const bool engine = actor && EnginesRagdoll(actor);
            if (root && world && !engine && actor->currentProcess && actor->currentProcess->middleHigh) {
                WriteLock lock(world);
                if (!lock.held) return false;
                SetMotion(root, RE::hknpMotionPropertiesId::Preset::kKeyframed);
                SetLayer(root, kBiped);
                Unenrol(actor);
            }
            if (GetSettings().meleeLog) {
                std::erase_if(g_after, [&](const After& a_a) { return a_a.form == a_r.form; });
                g_after.push_back({ a_r.form, Now(), 10 });
                REX::INFO("soft body: {:X} done{}: driveToPose {} times, controls written {}, 'not ragdolled' {} times{}", a_r.form, engine ? ", the engine's ragdoll now" : "", a_r.calls, a_r.injected,
                    a_r.answered, a_r.refused ? "; its controls' track wasn't as expected" : "");
            }
            return true;
        }

        void Watching(float a_now)
        {
            for (auto& w : g_watches) {
                if (w.next >= std::size(kMarks)) continue;
                auto* const actor = RE::TESForm::GetFormByID<RE::Actor>(w.form);
                auto* const world = actor ? WorldOf(actor) : nullptr;
                const auto* const body = world && w.body != kNoBody ? BodyOf(world, w.body) : nullptr;
                if (!body) { w.next = std::size(kMarks); continue; }
                const m::Vec3 at = m::Scale(PlaceOf(*body), 1.0f / kHavokPerUnit);
                const m::Vec3 from{ actor->data.location.x, actor->data.location.y, actor->data.location.z };
                const m::Vec3 off = m::Sub(at, from);
                if (w.have) w.path += m::Length(m::Sub(off, w.last));
                w.last = off;
                w.have = true;
                if (a_now - w.start < kMarks[w.next]) continue;
                ++w.next;
                const float net = m::Length(m::Sub(off, w.atMark));
                const float path = w.path;
                w.atMark = off;
                w.path = 0;
                const auto* const motion = reinterpret_cast<const float*>(world->AccessMotion(body->m_motionId));
                const m::Vec3 v = motion ? m::Scale(m::Vec3{ motion[16], motion[17], motion[18] }, 1.0f / kHavokPerUnit) : m::Vec3{};
                REX::INFO("soft body: {:X}'s body {} at {:.2f} s: ({:.1f} {:.1f} {:.1f}) from its feet, going ({:.0f} {:.0f} {:.0f}) a second, layer {}, {}; since the last mark {:.1f} "
                    "units frame by frame for {:.1f} net; its feet at ({:.1f} {:.1f} {:.1f}) facing {:.0f} deg", w.form, w.body, a_now - w.start, off.x, off.y, off.z, v.x, v.y, v.z,
                    body->m_collisionFilterInfo & 0x7F, Moving(world, *body) ? "moving" : "keyframed", path, net, from.x, from.y, from.z, actor->data.angle.z * 57.29578f);
            }
            std::erase_if(g_watches, [](const Watch& a_w) { return a_w.next >= std::size(kMarks); });
            for (auto& a : g_after) {
                if (a_now < a.next) continue;
                a.next += 2.0f;
                --a.left;
                if (auto* const actor = RE::TESForm::GetFormByID<RE::Actor>(a.form))
                    REX::INFO("soft body: {:X} after its reaction: at ({:.1f} {:.1f} {:.1f}), facing {:.0f} deg", a.form, actor->data.location.x, actor->data.location.y, actor->data.location.z,
                        actor->data.angle.z * 57.29578f);
            }
            std::erase_if(g_after, [](const After& a_a) { return a_a.left <= 0; });
        }
    }

    namespace
    {
        // [Melee] bTouch: PLANCK's active ragdoll (docs/PLANCK.md rows 1 and 2), for the bodies near a hand. PLANCK keeps every actor within
        // 50 m in the world, driven to its animation; here one is, while a hand or the weapon in it is within fTouchReachUnits of one of
        // its ragdoll's bodies, and fTouchSeconds after. The hands' and the weapon's layers touch layer 33 then (Physics.cpp), so a part
        // they meet is pushed, and the engine's controller pulls it back at fTouchStiffness. Each frame, on the game thread.
        struct TouchSaid { std::uint32_t form = 0; float at = 0; };
        std::vector<TouchSaid> g_touchSaid;
        float                  g_scanSaid = 0;   // bLog: the nearest body to a hand, every kScanEvery, on or off
        constexpr float        kScanEvery = 0.1f;

        void Touching(float a_now)
        {
            const auto& s = GetSettings();
            std::vector<m::Vec3> points;
            for (int side = 0; side < 2; ++side) {
                hands::Xform hand;
                if (hands::WorldHand(side, hand)) points.push_back(hand.t);
            }
            hands::Xform weapon;
            hands::WeaponLine line;
            if (hands::WorldWeapon(weapon, line) && line.any) {
                const m::Vec3 a = hands::Apply(weapon, line.a), b = hands::Apply(weapon, line.b);
                points.push_back(a);
                points.push_back(b);
                points.push_back(m::Scale(m::Add(a, b), 0.5f));
            }
            auto* const tes = RE::TES::GetSingleton();
            auto* const me = RE::PlayerCharacter::GetSingleton();
            if (points.empty() || !tes || !me) return;
            m::Vec3 centre{};
            for (const auto& p : points) centre = m::Add(centre, p);
            centre = m::Scale(centre, 1.0f / static_cast<float>(points.size()));
            float spread = 0;
            for (const auto& p : points) spread = std::max(spread, m::Length(m::Sub(p, centre)));
            std::vector<RE::Actor*> nearby;
            tes->ForEachReferenceInRange(RE::NiPoint3{ centre.x, centre.y, centre.z }, spread + s.touchReachUnits + 100.0f, [&](RE::TESObjectREFR* a_ref) {
                if (a_ref && a_ref != me && a_ref->IsActor() && !a_ref->IsDeleted() && !a_ref->IsDisabled() && !a_ref->IsDead(false)) nearby.push_back(static_cast<RE::Actor*>(a_ref));
                return RE::BSContainer::ForEachResult::kContinue;
            });
            const float reach = s.touchReachUnits * kHavokPerUnit;
            const bool scanSay = s.meleeLog && a_now - g_scanSaid >= kScanEvery;
            for (auto* const actor : nearby) {
                auto* const world = WorldOf(actor);
                const auto driver = DriverOf(actor);
                Ragdoll ragdoll;
                if (!world || !driver || !RagdollOf(driver, ragdoll)) continue;
                float nearest = 1e9f;
                std::uint32_t nearestId = kNoBody;
                m::Vec3 nearestPoint{};
                for (const auto id : ragdoll.body) {
                    const auto* const body = id != kNoBody ? BodyOf(world, id) : nullptr;
                    if (!body) continue;
                    for (const auto& p : points)
                        if (const float d = m::Length(m::Sub(PlaceOf(*body), m::Scale(p, kHavokPerUnit))); d < nearest) { nearest = d; nearestId = id; nearestPoint = p; }
                }
                // bLog, with bTouch on or off: the body nearest a hand, where it is against its actor and against the hand.
                if (scanSay && nearest <= 3 * reach && nearestId != kNoBody) {
                    g_scanSaid = a_now;
                    const auto* const body = BodyOf(world, nearestId);
                    RE::hknpBodyId bid;
                    bid.m_value = nearestId;
                    auto* const bone = RE::bhkUtilFunctions::GetAVObjectFromBodyID(world, bid);
                    const m::Vec3 at = m::Scale(PlaceOf(*body), 1.0f / kHavokPerUnit);
                    const m::Vec3 from{ actor->data.location.x, actor->data.location.y, actor->data.location.z };
                    const m::Vec3 off = m::Sub(at, from);
                    REX::INFO("soft body: touch scan: {:X}'s body {} '{}' at ({:.1f} {:.1f} {:.1f}) from its feet, {:.1f} units from a hand at ({:.1f} {:.1f} {:.1f}), layer {}, {}; "
                        "the actor at ({:.1f} {:.1f} {:.1f})", actor->GetFormID(), nearestId, bone ? bone->name.c_str() : "?", off.x, off.y, off.z, nearest / kHavokPerUnit,
                        nearestPoint.x, nearestPoint.y, nearestPoint.z, body->m_collisionFilterInfo & 0x7F, Moving(world, *body) ? "moving" : "keyframed", from.x, from.y, from.z);
                }
                if (!s.touch || !g_installed || nearest > reach) continue;
                const auto form = actor->GetFormID();
                if (const char* why = WhyNot(actor)) { LogOnce(form, why); continue; }
                if (SetAside(form, a_now)) continue;
                Pending touch;
                touch.form = form;
                if (!Start(touch, a_now, true)) continue;
                if (s.meleeLog) {
                    auto said = std::find_if(g_touchSaid.begin(), g_touchSaid.end(), [&](const TouchSaid& a_t) { return a_t.form == form; });
                    if (said == g_touchSaid.end() || a_now - said->at > 1.0f) {
                        REX::INFO("soft body: a hand is {:.1f} units from {:X}'s nearest body ([Melee] bTouch)", nearest / kHavokPerUnit, form);
                        if (said == g_touchSaid.end()) g_touchSaid.push_back({ form, a_now });
                        else said->at = a_now;
                    }
                }
            }
        }
    }

    namespace
    {
        // PLANCK's Actor_SetPosition_Hook (docs/PLANCK.md row 15): an actor the game moves through Actor's slot 0xCA (CommonLib) while its
        // ragdoll is in the world has the reaction ended first, so its bodies don't stay behind, and is left alone for kAsideSeconds
        // (PLANCK's disableActorOnSetPositionTime); a hand holding it lets go (Solid). Seen: the game's own move of an NPC with no navmesh
        // under it onto the nearest navmesh, a queued move (2229712 called from 2230320), which in the test cell's yard put a raider at the
        // arena's corner (3291 -948) about 12 s after the load whether touched or not (tou3, touch off); held then, its head was dragged
        // 2,800 units before this (std0). The console's setpos doesn't come this way (arn2). Slot 0xCA on Actor's own table: NPCs are Actors.
        constexpr float kAsideSeconds = 2.5f;
        using SetPosition_t = void(RE::Actor*, const RE::NiPoint3&, bool);
        REL::THookVFT<SetPosition_t>* g_setPosHook = nullptr;

        void HookedSetPosition(RE::Actor* a_actor, const RE::NiPoint3& a_pos, bool a_controller)
        {
            if (a_actor && g_count.load(std::memory_order_relaxed) > 0) {
                const auto form = a_actor->GetFormID();
                std::optional<Reaction> mine;
                {
                    std::scoped_lock lock(g_mutex);
                    for (const auto& r : g_reactions)
                        if (r.form == form) { mine = r; break; }
                }
                if (mine) {
                    std::string by;
                    if (GetSettings().meleeLog) {   // the game's own: a move queued to the nearest navmesh comes from 0x140c9e18c (2230320)
                        void* frames[6]{};
                        const auto count = RtlCaptureStackBackTrace(1, 6, frames, nullptr);
                        const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
                        for (USHORT i = 0; i < count; ++i) {
                            const auto at = reinterpret_cast<std::uintptr_t>(frames[i]);
                            by += at >= base && at < base + 0x4000000 ? std::format(" {:#x}", at - base + 0x140000000) : std::string(" -");
                        }
                        by = ", called from" + by;
                    }
                    const float now = Now();
                    const bool ended = End(*mine);
                    {
                        std::scoped_lock lock(g_mutex);
                        if (ended) std::erase_if(g_reactions, [&](const Reaction& a_r) { return a_r.form == form; });
                        else
                            for (auto& r : g_reactions)
                                if (r.form == form) r.end = now;   // the world's lock was busy: ended next frame
                        g_count = static_cast<int>(g_reactions.size());
                        g_aside.push_back({ form, now + kAsideSeconds });
                    }
                    REX::INFO("soft body: {:X} is put at ({:.0f} {:.0f} {:.0f}) from ({:.0f} {:.0f} {:.0f}), so its reaction {}, and it's left alone {:.1f} s{}", form, a_pos.x,
                        a_pos.y, a_pos.z, a_actor->data.location.x, a_actor->data.location.y, a_actor->data.location.z, ended ? "ended first" : "ends next frame", kAsideSeconds, by);
                }
            }
            (*g_setPosHook)(a_actor, a_pos, a_controller);
        }
    }

    void Struck(RE::Actor* a_actor, std::uint32_t a_body, const math::Vec3& a_point, const math::Vec3& a_along, float a_damage, float a_scale)
    {
        if (!a_actor) return;
        const auto& s = GetSettings();
        if (s.meleeLog) {
            // The ragdoll's body nearest where it landed, which a reaction moves; the ray's can be another.
            std::uint32_t watched = kNoBody;
            Ragdoll ragdoll;
            auto* const world = WorldOf(a_actor);
            if (const auto driver = DriverOf(a_actor); world && driver && RagdollOf(driver, ragdoll)) {
                float nearest = 1e9f;
                for (const auto id : ragdoll.body)
                    if (const auto* const body = id != kNoBody ? BodyOf(world, id) : nullptr) {
                        if (const float d = m::Length(m::Sub(PlaceOf(*body), m::Scale(a_point, kHavokPerUnit))); d < nearest) { nearest = d; watched = id; }
                    }
                if (watched != kNoBody) {
                    RE::hknpBodyId id;
                    id.m_value = watched;
                    auto* const bone = RE::bhkUtilFunctions::GetAVObjectFromBodyID(world, id);
                    REX::INFO("soft body: {:X}'s ragdoll body nearest the blow is {} '{}', {:.1f} units off; the ray's is {}", a_actor->GetFormID(), watched, bone ? bone->name.c_str() : "?",
                        nearest / kHavokPerUnit, a_body);
                }
            }
            g_watches.push_back({ a_actor->GetFormID(), watched, Now(), 0 });
            if (std::none_of(g_after.begin(), g_after.end(), [&](const After& a_a) { return a_a.form == a_actor->GetFormID(); })) g_after.push_back({ a_actor->GetFormID(), Now(), 15 });
        }
        if (!s.softBody || !g_installed || m::Length(a_along) < 0.5f) return;
        g_pending.push_back({ a_actor->GetFormID(), a_body, a_point, a_along, a_damage, a_scale, 0 });
    }

    namespace
    {
        int GiveYank(RE::Actor* a_actor, std::uint32_t a_held, const m::Vec3& a_hand, bool a_log);
    }

    void Update()
    {
        const float now = Now();
        if (g_gameLoading) return;
        Watching(now);
        if (GetSettings().touch || GetSettings().meleeLog) Touching(now);
        if (!g_installed) return;

        for (auto& y : g_yanks) {
            auto* const actor = RE::TESForm::GetFormByID<RE::Actor>(y.form);
            if (!actor) { y.until = 0; continue; }
            const bool engine = EnginesRagdoll(actor);
            if (!engine && now < y.until) continue;
            if (GetSettings().grabLog || GetSettings().meleeLog)
                REX::INFO("soft body: {:X}'s yank given {}, knock state {} ([Grab] bYank)", y.form, engine ? "as the engine's ragdoll took it" : "with the engine's ragdoll not taken it in 0.3 s",
                    static_cast<std::uint32_t>(actor->knockState));
            if (GiveYank(actor, y.held, y.hand, GetSettings().meleeLog || GetSettings().grabLog) >= 0 || now >= y.until + 0.5f) y.until = 0;
        }
        std::erase_if(g_yanks, [](const YankLeft& a_y) { return a_y.until == 0; });

        auto pending = std::move(g_pending);
        g_pending.clear();
        for (auto& blow : pending)
            if (!Start(blow, now) && ++blow.tries < 10) g_pending.push_back(blow);

        std::vector<Reaction> mine;
        {
            std::scoped_lock lock(g_mutex);
            mine = g_reactions;
        }
        for (const auto& r : mine) {
            auto* const actor = RE::TESForm::GetFormByID<RE::Actor>(r.form);
            const bool over = !actor || r.refused || now >= r.end || actor->IsDead(false) || actor->knockState != 0;
            if (over) {
                if (!End(r)) continue;
                std::scoped_lock lock(g_mutex);
                std::erase_if(g_reactions, [&](const Reaction& a_r) { return a_r.form == r.form; });
                g_count = static_cast<int>(g_reactions.size());
                continue;
            }
            if (const bool held = now < r.heldUntil; held != r.heldLayer) {
                auto* const root = actor->Get3D();
                auto* const world = WorldOf(actor);
                if (root && world && !EnginesRagdoll(actor)) {
                    WriteLock lock(world);
                    if (lock.held) {
                        SetLayer(root, held ? kDeadBip : kBipedNoCC);
                        std::scoped_lock l(g_mutex);
                        for (auto& live : g_reactions)
                            if (live.form == r.form) live.heldLayer = held;
                        if (GetSettings().meleeLog) REX::INFO("soft body: {:X} {} ([Grab] bStanding)", r.form, held ? "is held: its ragdoll on layer 32, which no controller meets" : "isn't held: its ragdoll back on layer 33");
                    }
                }
            }
            if (!r.pushed && now > r.start && Push(actor, r.blow)) {   // a frame after the bodies were made dynamic
                std::scoped_lock lock(g_mutex);
                for (auto& live : g_reactions)
                    if (live.form == r.form) live.pushed = true;
            }
            if (!r.spansLogged && !r.spans.empty() && now - r.start >= kSpansAt && LogSpans(actor, r, now)) {
                std::scoped_lock lock(g_mutex);
                for (auto& live : g_reactions)
                    if (live.form == r.form) live.spansLogged = true;
            }
        }
    }

    namespace
    {
        // [Grab] bYank: each moving body of a_actor's ragdoll given PLANCK's speed change for its joints from the part held (PlanckLogic.h
        // YankSpeedChange), a_hand the hand's velocity at the let-go in Havok's metres a second. The count of bodies changed, or -1 with
        // the world's lock busy.
        int GiveYank(RE::Actor* a_actor, std::uint32_t a_held, const m::Vec3& a_hand, bool a_log)
        {
            const auto& s = GetSettings();
            auto* const world = WorldOf(a_actor);
            const auto driver = DriverOf(a_actor);
            Ragdoll ragdoll;
            if (!world || !driver || !RagdollOf(driver, ragdoll)) return 0;
            WriteLock lock(world);
            if (!lock.held) return -1;
            std::vector<std::pair<std::uint32_t, std::uint32_t>> tree;
            for (std::size_t bone = 0; bone < ragdoll.body.size(); ++bone)
                if (ragdoll.body[bone] != kNoBody) tree.emplace_back(ragdoll.body[bone], ragdoll.up[bone] >= 0 ? ragdoll.body[static_cast<std::size_t>(ragdoll.up[bone])] : kNoBody);
            int given = 0;
            float heldWas = 0, heldNow = 0;
            for (const auto& [id, parent] : tree) {
                const auto* const body = BodyOf(world, id);
                if (!body || !Moving(world, *body)) continue;
                const int joints = drs::JointsBetween(tree, a_held, id, s.grabYankJoints);
                const auto dv = planck::YankSpeedChange({ a_hand.x, a_hand.y, a_hand.z }, joints, s.grabYankAcross, s.grabYankUp, s.grabYankDown, s.grabYankJointFade, s.grabYankJoints);
                if (dv.x == 0 && dv.y == 0 && dv.z == 0) continue;
                const auto* const motion = reinterpret_cast<const float*>(world->AccessMotion(body->m_motionId));
                if (!motion) continue;
                if (id == a_held) heldWas = m::Length(m::Vec3{ motion[16], motion[17], motion[18] }) / kHavokPerUnit;
                RE::hknpBodyId bodyId;
                bodyId.m_value = id;
                world->SetBodyVelocity(bodyId, RE::hkVector4f{ motion[16] + dv.x, motion[17] + dv.y, motion[18] + dv.z, 0 }, RE::hkVector4f{ motion[20], motion[21], motion[22], 0 });
                if (id == a_held) heldNow = m::Length(m::Vec3{ motion[16], motion[17], motion[18] }) / kHavokPerUnit;
                ++given;
            }
            if (a_log) REX::INFO("soft body: {:X} yanked: {} of {} bodies given the hand's ({:.0f} {:.0f} {:.0f}) units a second, scaled by joints from body {}; it went {:.0f}, now {:.0f} units a second ([Grab] bYank)",
                a_actor->GetFormID(), given, tree.size(), a_hand.x / kHavokPerUnit, a_hand.y / kHavokPerUnit, a_hand.z / kHavokPerUnit, a_held, heldWas, heldNow);
            return given;
        }
    }

    void Yank(RE::Actor* a_actor, std::uint32_t a_held, const m::Vec3& a_handUnits, float a_roomSpeed, std::string_view a_past)
    {
        const auto& s = GetSettings();
        auto* const player = RE::PlayerCharacter::GetSingleton();
        if (!a_actor || !player || !a_actor->currentProcess || g_gameLoading) return;
        const m::Vec3 hand = m::Scale(a_handUnits, kHavokPerUnit);
        REX::INFO("soft body: {:X} let go with the hand at {:.1f} m/s in the room, past {}: knocked down along the pull", a_actor->GetFormID(), a_roomSpeed, a_past);
        // PLANCK's RagdollActor: PushActorAway from the player with no force, the push being the yank's. Fallout 4's is the process's KnockExplosion.
        a_actor->currentProcess->KnockExplosion(a_actor, player->data.location, s.grabYankKnock);
        aggression::KnockedDown(a_actor);
        std::erase_if(g_yanks, [&](const YankLeft& a_y) { return a_y.form == a_actor->GetFormID(); });
        g_yanks.push_back({ a_actor->GetFormID(), a_held, hand, Now() + 0.3f });
    }

    void Trip(RE::Actor* a_actor, std::uint32_t a_held, const m::Vec3& a_handUnits, float a_pulled)
    {
        const auto& s = GetSettings();
        auto* const player = RE::PlayerCharacter::GetSingleton();
        if (!a_actor || !player || !a_actor->currentProcess || g_gameLoading) return;
        REX::INFO("soft body: {:X}'s foot pulled {:.1f} units from where its animation has it, past fFootTripUnits {:.0f}, the hand at {:.0f} units a second: knocked down ([Grab] bFootTrip)",
            a_actor->GetFormID(), a_pulled, s.grabFootTripUnits, m::Length(a_handUnits));
        a_actor->currentProcess->KnockExplosion(a_actor, player->data.location, 0);
        aggression::KnockedDown(a_actor);
        std::erase_if(g_yanks, [&](const YankLeft& a_y) { return a_y.form == a_actor->GetFormID(); });
        g_yanks.push_back({ a_actor->GetFormID(), a_held, m::Scale(a_handUnits, kHavokPerUnit), Now() + 0.3f });
    }

    bool HeldByFurniture(RE::Actor* a_actor)
    {
        if (!a_actor || RE::PowerArmor::ActorInPowerArmor(*a_actor) || !WhyNotLiving(a_actor)) return false;
        auto* const middle = a_actor->currentProcess ? a_actor->currentProcess->middleHigh : nullptr;
        const bool furniture = middle && (middle->occupiedFurniture.get() || a_actor->DoGetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal);
        return furniture && !WhyNotLiving(a_actor, false);
    }

    const char* WhyNotShoved(RE::Actor* a_actor)
    {
        if (!a_actor) return "nobody";
        if (RE::PowerArmor::ActorInPowerArmor(*a_actor)) return "it's in power armor";
        return WhyNotLiving(a_actor);
    }

    bool AnimatedBone(RE::Actor* a_actor, std::string_view a_bone, m::Vec3& a_at, m::Mat3& a_turn, float a_newerThan)
    {
        if (!a_actor || !g_installed || a_bone.empty()) return false;
        auto* const root = a_actor->Get3D();
        if (!root) return false;
        Qs q;
        {
            std::scoped_lock lock(g_mutex);
            const auto r = std::find_if(g_reactions.begin(), g_reactions.end(), [&](const Reaction& a_r) { return a_r.form == a_actor->GetFormID(); });
            if (r == g_reactions.end() || r->animatedAt < 0 || Now() - r->animatedAt > a_newerThan) return false;
            const auto k = std::find_if(g_animSkeletons.begin(), g_animSkeletons.end(), [&](const AnimSkeleton& a_k) { return a_k.skeleton == r->animSkeleton; });
            if (k == g_animSkeletons.end()) return false;
            const auto it = std::find(k->names.begin(), k->names.end(), a_bone);
            const auto n = static_cast<std::size_t>(it - k->names.begin());
            if (it == k->names.end() || n >= r->animated.size()) return false;
            q = r->animated[n];
        }
        // The actor's own frame is its 3D's: the pose is in game units, without the skeleton's size (PoseScale).
        const auto frame = hands::ToXform(root->world);
        a_turn = m::Mul(frame.r, m::MatOf(m::Quat{ q.r[3], q.r[0], q.r[1], q.r[2] }));
        a_at = m::Add(frame.t, m::Mul(frame.r, m::Scale({ q.t[0], q.t[1], q.t[2] }, frame.s)));
        return true;
    }

    bool InPairedAnimation(RE::Actor* a_actor) { return a_actor && a_actor->inSyncAnim && InRunningSync(a_actor); }

    bool AnimatedBones(RE::Actor* a_actor, std::span<const std::string> a_bones, std::vector<m::Vec3>& a_at, std::vector<std::uint8_t>& a_known, float a_newerThan)
    {
        a_at.assign(a_bones.size(), m::Vec3{});
        a_known.assign(a_bones.size(), 0);
        if (!a_actor || !g_installed || a_bones.empty()) return false;
        auto* const root = a_actor->Get3D();
        if (!root) return false;
        const auto frame = hands::ToXform(root->world);
        std::scoped_lock lock(g_mutex);
        const auto r = std::find_if(g_reactions.begin(), g_reactions.end(), [&](const Reaction& a_r) { return a_r.form == a_actor->GetFormID(); });
        if (r == g_reactions.end() || r->animatedAt < 0 || Now() - r->animatedAt > a_newerThan) return false;
        const auto k = std::find_if(g_animSkeletons.begin(), g_animSkeletons.end(), [&](const AnimSkeleton& a_k) { return a_k.skeleton == r->animSkeleton; });
        if (k == g_animSkeletons.end()) return false;
        for (std::size_t i = 0; i < a_bones.size(); ++i) {
            const auto it = std::find(k->names.begin(), k->names.end(), a_bones[i]);
            const auto n = static_cast<std::size_t>(it - k->names.begin());
            if (it == k->names.end() || n >= r->animated.size()) continue;
            const Qs& q = r->animated[n];
            a_at[i] = m::Add(frame.t, m::Mul(frame.r, m::Scale({ q.t[0], q.t[1], q.t[2] }, frame.s)));
            a_known[i] = 1;
        }
        return true;
    }

    bool IsTripBone(std::string_view a_bone)
    {
        const auto names = TripBones();
        return !a_bone.empty() && std::find(names.begin(), names.end(), a_bone) != names.end();
    }

    bool Solid(RE::Actor* a_actor)
    {
        if (!a_actor || !g_installed) return false;
        const auto form = a_actor->GetFormID();
        if (SetAside(form, Now())) return false;
        std::scoped_lock lock(g_mutex);
        return std::any_of(g_reactions.begin(), g_reactions.end(), [&](const Reaction& a_r) { return a_r.form == form && !a_r.refused; });
    }

    void Hold(RE::Actor* a_actor)
    {
        if (!a_actor || !g_installed || g_gameLoading) return;
        const float now = Now();
        Pending hold;
        hold.form = a_actor->GetFormID();
        if (SetAside(hold.form, now) || !Start(hold, now, true)) return;
        std::scoped_lock lock(g_mutex);
        for (auto& r : g_reactions)
            if (r.form == hold.form) r.heldUntil = now + kHeldLetSeconds;
    }

    void InstallHooks()
    {
        if (GetModuleHandleW(L"DynamicRagdollSystem.dll")) {
            REX::INFO("soft body: Dynamic Ragdoll System is loaded, so it reacts to blows and bSoftBody does nothing");
            return;
        }
        if (!GetSettings().softBody && !GetSettings().touch) return;
        // Every site as DRS's map has it and text.asm reads it: the driveToPose call, and the two calls to slot 19 whose answer is changed.
        const auto driveAt = REL::ID{ 2256836 }.address() + 0x144;
        const auto graphAt = REL::ID{ 2256850 }.address() + 0x69;
        const auto moveAt = REL::ID{ 2229934 }.address() + 0x4ED;
        static constexpr std::uint8_t kSlot19[]{ 0xFF, 0x90, 0x98, 0x00, 0x00, 0x00 };
        const auto* const vtable = reinterpret_cast<const std::uintptr_t*>(RE::VTABLE::BShkbAnimationGraph[0].address());
        if (!callsite::Is(driveAt, REL::ID{ 2258034 }.address()) || std::memcmp(reinterpret_cast<const void*>(graphAt), kSlot19, sizeof(kSlot19)) != 0 ||
            std::memcmp(reinterpret_cast<const void*>(moveAt), kSlot19, sizeof(kSlot19)) != 0 || vtable[19] != REL::ID{ 2256904 }.address()) {
            REX::WARN("soft body: the game's code isn't as expected, so bSoftBody does nothing");
            return;
        }
        static REL::THook<DriveToPose_t> driveHook{ "driveToPose, for the soft body", REL::ID{ 2256836 }, 0x144, &HookedDriveToPose };
        g_driveHook = &driveHook;
        driveHook.Init();
        driveHook.Enable();
        static REL::THookVFT<bool(void*)> activeHook{ "BShkbAnimationGraph's ragdoll active, for the soft body", REL::Offset{ RE::VTABLE::BShkbAnimationGraph[0].offset() }, 19, &HookedRagdollActive };
        g_activeHook = &activeHook;
        activeHook.Init();
        activeHook.Enable();
        static REL::THookVFT<SetPosition_t> setPosHook{ "Actor::SetPosition, for the soft body", REL::Offset{ RE::VTABLE::Actor[0].offset() }, 0xCA, &HookedSetPosition };
        g_setPosHook = &setPosHook;
        setPosHook.Init();
        setPosHook.Enable();
        g_graphReturn = graphAt + 6;
        g_moveReturn = moveAt + 6;
        g_installed = true;
        REX::INFO("soft body: hooks on");
    }

    void OnLoadStarting()
    {
        g_pending.clear();
        g_watches.clear();
        g_after.clear();
        std::vector<Reaction> mine;
        {
            std::scoped_lock lock(g_mutex);
            mine.swap(g_reactions);
            g_count = 0;
        }
        for (const auto& r : mine) End(r);
    }
}
