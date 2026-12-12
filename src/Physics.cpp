// Physics.cpp - a keyframed capsule on each hand, in the player's physics world. They push loose things and stop at nothing, since a
// keyframed body has no mass to be pushed back with. See HANDOFF, "Hands in the physics world".
//
// What ROCK (GPL-3.0-only, Bruno Catani) does on FO4VR is the design: a layer of its own in the game's collision matrix, driven by velocity. The
// addresses and code here are this game's: 1.11.240 through the Address Library. Body creation goes straight to hknpWorld, without ROCK's
// wrapper of game objects, until something shows that's needed.
#include "Physics.h"
#include "Forever.h"

#include "SlowWork.h"
#include "CallSite.h"
#include "HavokUtil.h"
#include "Config.h"
#include "GrabLogic.h"
#include "EquippedWeapon.h"
#include "Hands.h"
#include "PhysicsLogic.h"
#include "ReloadLogic.h"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstring>
#include <string_view>

namespace ngvr::physics
{
    namespace
    {
        namespace m = math;

        constexpr float kHavokPerUnit = havok::kPerUnit;

        // bhkCollisionFilter: 0x1430f83c0 (4797438) points at it, set by its constructor at 0x141887c10. Its layer rows are 64 masks at +0x1A0:
        // the object's names follow at +0x3B0, and ROCK has the same offset on FO4VR.
        std::uint64_t* LayerRows()
        {
            static REL::Relocation<std::byte**> filter{ REL::ID{ 4797438 } };
            auto* const object = *filter.get();
            return object ? reinterpret_cast<std::uint64_t*>(object + 0x1A0) : nullptr;
        }

        RE::hknpBSWorld* WorldOfPlayer() { return havok::PlayerWorld(); }

        using havok::IdOf;
        using havok::ToHk;
        RE::hknpBody* BodyOf(RE::hknpWorld* a_world, std::uint32_t a_id) { return havok::BodyAt(a_world, a_id); }

        hands::Xform InHavok(const hands::Xform& a_x)
        {
            hands::Xform out = a_x;
            out.t = m::Scale(a_x.t, kHavokPerUnit);
            return out;
        }



        struct Body
        {
            std::uint32_t   id = 0x7FFFFFFF;
            RE::hknpShape*  shape = nullptr;   // our own reference, so its address can't come back as another shape's
            std::uint32_t   filter = 0;
            bool Valid() const { return id != 0x7FFFFFFF; }
        };

        // Whether that slot of the world's body array still holds what we made. A body id is only a slot: anything that emptied the world behind
        // our back would leave ours empty or someone else's, and driving it would throw a teddy bear about, or worse.
        bool StillOurs(RE::hknpWorld* a_world, const Body& a_body)
        {
            const auto* const body = BodyOf(a_world, a_body.id);
            return body->m_id.m_value == a_body.id && body->m_shape == a_body.shape && body->m_collisionFilterInfo == a_body.filter;
        }

        // hknpWorld::destroyBodies has no Address Library ID. hknpPhysicsSystem::RemoveFromWorld (2255985) calls it, with the same arguments, at +0xBD.
        bool DestroyBody(RE::hknpWorld* a_world, std::uint32_t a_id)
        {
            static const std::uintptr_t s_at = [] {
                const auto call = REL::Relocation<std::uintptr_t>{ REL::ID{ 2255985 } }.address() + 0xBD;
                if (*reinterpret_cast<const std::uint8_t*>(call) != 0xE8) { REX::WARN("physics: no call where destroyBodies should be called"); return std::uintptr_t{}; }
                return call + 5 + static_cast<std::intptr_t>(*reinterpret_cast<const std::int32_t*>(call + 1));
            }();
            if (!s_at) return false;
            using Destroy_t = void (*)(RE::hknpWorld*, const std::uint32_t*, std::int32_t, std::int32_t);
            reinterpret_cast<Destroy_t>(s_at)(a_world, &a_id, 1, 1);
            return true;
        }

        // Moves a body at once: for a teleport, which a speed limit would otherwise leave it behind on. 2277668, which Havok's step can also call.
        void TeleportBody(RE::hknpBSWorld* a_world, std::uint32_t a_id, const hands::Xform& a_to)
        {
            RE::hkTransformf to;
            to.m_rotation.m_col[0] = ToHk(m::Column(a_to.r, 0));
            to.m_rotation.m_col[1] = ToHk(m::Column(a_to.r, 1));
            to.m_rotation.m_col[2] = ToHk(m::Column(a_to.r, 2));
            to.m_translation = ToHk(a_to.t);
            using Set_t = void (*)(RE::hknpBSWorld*, std::uint32_t, const RE::hkTransformf*, std::int32_t);
            static REL::Relocation<Set_t> set{ REL::ID{ 2277668 } };
            set(a_world, a_id, &to, 1);
        }

        // A keyframed body of a shape we hold a reference to, which the body keeps.
        Body CreateKeyframed(RE::hknpBSWorld* a_world, const hands::Xform& a_at, RE::hknpShape* a_shape, std::uint32_t a_filter)
        {
            auto* const shape = a_shape;
            const hands::Xform at = InHavok(a_at);
            const m::Quat q = m::QuatOf(at.r);

            RE::hknpBodyCinfo body;
            body.m_shape = shape;
            body.m_collisionFilterInfo = a_filter;
            body.m_position = ToHk(at.t);
            body.m_orientation.m_vec = RE::hkVector4f{ q.x, q.y, q.z, q.w };

            RE::hknpMotionCinfo motion;
            motion.InitializeAsKeyFramed(&body, 1);

            // The ones in CommonLib return a reference to their own local.
            using CreateMotion_t = RE::hknpMotionId& (*)(RE::hknpWorld*, RE::hknpMotionId&, const RE::hknpMotionCinfo&);
            static REL::Relocation<CreateMotion_t> createMotion{ RE::ID::hknpWorld::CreateMotion };
            RE::hknpMotionId motionId;
            createMotion(a_world, motionId, motion);
            body.m_motionId = motionId;

            using CreateBody_t = RE::hknpBodyId& (*)(RE::hknpWorld*, RE::hknpBodyId&, const RE::hknpBodyCinfo&, RE::hknpWorld::AdditionMode, RE::hkFlags<RE::hknpWorld::AdditionFlagsEnum, std::uint8_t>);
            static REL::Relocation<CreateBody_t> createBody{ RE::ID::hknpWorld::CreateBody };
            RE::hknpBodyId id;
            createBody(a_world, id, body, RE::hknpWorld::AdditionMode::kAddBodyNow, RE::hknpWorld::AdditionFlagsEnum::kNoFlags);
            Body out;
            out.id = id.m_value;
            out.shape = shape;
            out.filter = a_filter;
            return out;
        }

        // A capsule along the hand from the wrist, keyframed.
        Body CreateCapsule(RE::hknpBSWorld* a_world, const hands::Xform& a_at, const m::Vec3& a_from, const m::Vec3& a_to, float a_radius, std::uint32_t a_filter)
        {
            auto* const shape = RE::hknpCapsuleShape::CreateCapsuleShape(ToHk(m::Scale(a_from, kHavokPerUnit)), ToHk(m::Scale(a_to, kHavokPerUnit)), a_radius * kHavokPerUnit);
            if (!shape) { REX::WARN("physics: no capsule shape"); return {}; }
            return CreateKeyframed(a_world, a_at, shape, a_filter);
        }

        // [Physics] bWeaponShape: a convex hull round some points (units, on the body's frame), by the game's own Havok builder: 2257122
        // (0x141335f20) takes a strided array of points, the hull's rounding and a build config, which 2257121 (0x141335e90) fills. ROCK found
        // the pair on FO4VR (its HavokConvexShapeBuilder); here they're found by the config's bytes, the same on both (a tolerance of 0.01,
        // shrinking on, at most 0xFC vertices), and InstallHooks checks them. The hull's vtable is checked on the first: hknpConvexPolytopeShape
        // (657806, whose RTTI is that name).
        bool g_hullCode = false;
        RE::hknpShape* BuildHull(const std::vector<m::Vec3>& a_points, float a_radius)
        {
            struct alignas(16) Point { float x, y, z, w; };
            struct Strided { const void* data; std::int32_t count, stride; };
            using Init_t = void*(void*);
            using Build_t = RE::hknpShape*(const Strided*, float, void*);
            static REL::Relocation<Init_t*> s_init{ REL::ID{ 2257121 } };
            static REL::Relocation<Build_t*> s_build{ REL::ID{ 2257122 } };
            static REL::Relocation<std::uintptr_t> s_polytope{ REL::ID{ 657806 } };
            static int s_checked = 0;   // 1 the vtable's as expected, -1 not
            if (!g_hullCode || s_checked < 0 || a_points.size() < 4) return nullptr;
            std::vector<Point> points;
            const std::size_t step = a_points.size() / 20000 + 1;   // a mesh of more than 20000 points is read every so many
            for (std::size_t i = 0; i < a_points.size(); i += step)
                points.push_back({ a_points[i].x * kHavokPerUnit, a_points[i].y * kHavokPerUnit, a_points[i].z * kHavokPerUnit, 0 });
            alignas(16) std::byte config[0x80]{};
            s_init(config);
            const Strided array{ points.data(), static_cast<std::int32_t>(points.size()), static_cast<std::int32_t>(sizeof(Point)) };
            auto* const shape = s_build(&array, a_radius * kHavokPerUnit, config);
            if (!shape) return nullptr;
            if (s_checked == 0) {
                const auto vtable = *reinterpret_cast<const std::uintptr_t*>(shape);
                const std::uint32_t count = *reinterpret_cast<const std::uint32_t*>(reinterpret_cast<const std::byte*>(shape) + 0x8);
                s_checked = vtable == s_polytope.address() ? 1 : -1;
                REX::INFO("physics: the first hull's vtable is {:#x}, {} ({:#x}); its size and count {:#x}", vtable, s_checked > 0 ? "hknpConvexPolytopeShape's" : "not the polytope's",
                    s_polytope.address(), count);
                if (s_checked < 0) {
                    REX::WARN("physics: the hull builder made something else, so bWeaponShape does nothing");
                    return nullptr;   // left, not freed: what it is isn't known
                }
            }
            return shape;
        }
    }

    namespace
    {
        std::mutex g_mutex;     // Update can run on the load thread, as can the messages below
        bool       g_loading = false;

        // A world held by reference, so its bodies can be taken out of it after the player's left it. Interiors have their own.
        RE::hkRefPtr<RE::hknpBSWorld>& g_world = Forever<RE::hkRefPtr<RE::hknpBSWorld>>();
        enum { kLeftHand, kRightHand, kWeapon, kBodies };
        Body                          g_body[kBodies];
        std::uint32_t                 g_weaponSerial = 0;   // the measuring of what's in the hand that its body was made from
        std::vector<Body>             g_weaponParts;        // [Physics] bWeaponShape: a hull's body for each of its parts, instead of g_body[kWeapon]
        // [Physics] iWeaponPartsPerFrame: the parts still to build for the measuring g_weaponSerial, a few a frame, and the points they're from.
        std::vector<std::size_t>      g_buildQueue;
        std::size_t                   g_buildNext = 0;
        std::shared_ptr<const std::vector<std::vector<m::Vec3>>> g_buildParts;

        void ForgetBody(RE::hknpWorld* a_world, Body& a_body)
        {
            if (!a_body.Valid()) return;
            if (a_world && StillOurs(a_world, a_body)) DestroyBody(a_world, a_body.id);
            else REX::INFO("physics: body {} wasn't ours any more, so it's left alone", a_body.id);
            if (a_body.shape) a_body.shape->RemoveReference();
            a_body = {};
        }

        // [Throw] fPastHandsSeconds: while a thrown thing leaves, the hands' and the weapon's bodies touch nothing (bit 14, as Anchor's).
        // A throwable with a small model is launched from inside them: a grenade that goes off as it hits went off 0.01 to 0.04 s out (the
        // user's weapon test of 12 December: the Baseball Grenade, launched 3 to 7 units from the hand bone, 4 tries of 4; Acidic Vapor's
        // milk bottle, launched 14 off it, flew).
        constexpr std::uint32_t kTouchesNothing = 1u << 14;
        float g_pastLeft = 0;   // seconds of it left; above 0 the bodies are aside
        int SetAside(RE::hknpWorld* a_world, bool a_aside)
        {
            int count = 0;
            const auto set = [&](Body& a_body) {
                if (!a_body.Valid() || !StillOurs(a_world, a_body)) return;
                const std::uint32_t filter = a_aside ? a_body.filter | kTouchesNothing : a_body.filter & ~kTouchesNothing;
                if (filter == a_body.filter) return;
                a_world->SetBodyCollisionFilterInfo(IdOf(a_body.id), filter);
                a_body.filter = filter;
                ++count;
            };
            for (auto& body : g_body) set(body);
            for (auto& body : g_weaponParts) set(body);
            return count;
        }

        void DropBodies()
        {
            for (auto& body : g_body) ForgetBody(g_world.get(), body);
            for (auto& body : g_weaponParts) ForgetBody(g_world.get(), body);
            g_weaponParts.clear();
            g_buildQueue.clear();   // a half-built set isn't finished in the next world: it's all made again there
            g_buildNext = 0;
            g_buildParts.reset();
            g_world = nullptr;
        }

        // A body goes where it's wanted by velocity, or at once if that's too far to go. a_aboutCentre: Havok's velocity is its centre of mass's,
        // so for a body whose centre is well off its origin (a hull round a rifle's stock) the linear one is the origin's plus the turn's at the centre.
        void Drive(RE::hknpBSWorld* a_world, const Body& a_body, const hands::Xform& a_wanted, float a_dt, bool a_aboutCentre = false)
        {
            const auto& s = GetSettings();
            const auto* const body = BodyOf(a_world, a_body.id);
            const auto& t = body->m_transform;
            const m::Vec3 at{ t.m_translation[0], t.m_translation[1], t.m_translation[2] };
            const m::Mat3 rot = m::FromColumns(
                { t.m_rotation.m_col[0][0], t.m_rotation.m_col[0][1], t.m_rotation.m_col[0][2] },
                { t.m_rotation.m_col[1][0], t.m_rotation.m_col[1][1], t.m_rotation.m_col[1][2] },
                { t.m_rotation.m_col[2][0], t.m_rotation.m_col[2][1], t.m_rotation.m_col[2][2] });
            const hands::Xform target = InHavok(a_wanted);
            if (m::Length(m::Sub(target.t, at)) > s.physicsSnap * kHavokPerUnit) {
                a_world->SetBodyVelocity(IdOf(a_body.id), ToHk({}), ToHk({}));
                TeleportBody(a_world, a_body.id, target);
                return;
            }
            Velocities v = DriveTo(at, rot, target.t, target.r, std::max(a_dt, 1e-3f), s.physicsMostSpeed * kHavokPerUnit);
            if (a_aboutCentre) {
                if (const auto* const motion = reinterpret_cast<const float*>(a_world->AccessMotion(body->m_motionId))) {   // its centre at +0x00
                    const m::Vec3 centre{ motion[0], motion[1], motion[2] };
                    v.linear = m::Add(v.linear, m::Cross(v.angular, m::Sub(centre, at)));
                }
            }
            a_world->ActivateBody(IdOf(a_body.id));
            a_world->SetBodyVelocity(IdOf(a_body.id), ToHk(v.linear), ToHk(v.angular));
            if (s.physicsLog) {
                static int s_said = 0;
                if (++s_said % 480 == 0) REX::INFO("physics: body {}: wanted ({:.1f} {:.1f} {:.1f}) is at ({:.1f} {:.1f} {:.1f})", a_body.id, a_wanted.t.x, a_wanted.t.y, a_wanted.t.z, at.x / kHavokPerUnit, at.y / kHavokPerUnit, at.z / kHavokPerUnit);
            }
        }

        // [Physics] bHandsSetOffTraps: a hand in a trap's trigger sets it off, as the player walking into it would (HIGGS row 9). Havok raises no
        // trigger event for a hand's keyframed body (HANDOFF, plate3), so NGVR looks for itself and calls the game's own trigger paths, enter
        // 2208756 (0x1406b22c0) and leave 2208757 (0x1406b28a0), as the trigger event handler 2208739 does at +0xF8 and +0x132: the other body,
        // then a pointer to the trigger's reference. Of the body they read three things (text.asm): its user data, +0x88 (2277918), whose +0x10
        // is the scene object its reference is found by (FindReferenceFor3D, 2201082); its layer, +0x44 & 0x7F; and its id, +0x60, which
        // ActiveTriggers (0x1431f19e0) lists for each trigger and reference, the leave event going out when the last is taken off. So a hand goes
        // in as a body of NGVR's making: the hand body's own id, the character controller's layer (30: CommonLibF4's kCharController, and the
        // compares at 0x1406b2352 and 0x1406b2a3a; an actor's body on any other layer counts only dead or knocked down), and user data whose scene
        // object is the player's. hknpBody.h has the three offsets too. Only on the change: entering again re-sends the event after a while.
        using TriggerPath_t = void(const void*, RE::NiPointer<RE::TESObjectREFR>*);
        constexpr std::uint64_t kTriggerEnter = 2208756;
        constexpr std::uint64_t kTriggerLeave = 2208757;
        constexpr std::uint32_t kControllerLayer = 30;
        constexpr float         kTrapScanUnits = 600;   // traps are looked for this far round the player, every kTrapScanFrames
        constexpr int           kTrapScanFrames = 10;
        constexpr float         kTrapOutUnits = 1;      // and a hand is out a unit past fTrapReachUnits, so it doesn't flicker
        bool                    g_trapsCode = false;    // the trigger code is as expected (InstallHooks)
        struct StandIn { std::byte pad[0x10]{}; RE::NiAVObject* scene = nullptr; std::byte rest[0x8]{}; };
        StandIn                 g_standIn;
        struct TrapIn { RE::ObjectRefHandle trap; std::uint32_t form = 0; std::uint32_t body = 0x7FFFFFFF; };
        std::vector<TrapIn>     g_trapsIn[2];           // what each hand is in, and the body id it went in as
        std::vector<RE::ObjectRefHandle> g_trapsNear;

        // The scene object FindReferenceFor3D turns into the player: the first-person 3D, which it has a case of its own for, or the third's.
        RE::NiAVObject* PlayersScene(RE::PlayerCharacter* a_me)
        {
            if (!a_me) return nullptr;
            for (const bool first : { true, false })
                if (auto* const scene = a_me->Get3D(first); scene && RE::TESObjectREFR::FindReferenceFor3D(scene) == a_me) {
                    static bool s_said = false;
                    if (!s_said) {
                        s_said = true;
                        static REL::Relocation<RE::PlayerCharacter**> theirs{ REL::ID{ 2698073 } };   // what FindReferenceFor3D's player case returns
                        REX::INFO("physics: a hand in a trap is the player by their {}-person 3D; the trigger code's player is {}", first ? "first" : "third",
                            *theirs.get() == a_me ? "CommonLibF4's" : "another");
                    }
                    return scene;
                }
            return nullptr;
        }

        bool CallTrigger(std::uint64_t a_path, std::uint32_t a_body, RE::TESObjectREFR* a_trap, RE::PlayerCharacter* a_me)
        {
            g_standIn.scene = PlayersScene(a_me);
            if (!g_standIn.scene || !a_trap) return false;
            alignas(16) std::byte body[0x90]{};   // sizeof(hknpBody)
            const std::uint32_t filter = kControllerLayer;
            const auto* const user = &g_standIn;
            std::memcpy(body + 0x44, &filter, sizeof(filter));
            std::memcpy(body + 0x60, &a_body, sizeof(a_body));
            std::memcpy(body + 0x88, &user, sizeof(user));
            RE::NiPointer<RE::TESObjectREFR> trap{ a_trap };
            REL::Relocation<TriggerPath_t*> path{ REL::ID{ a_path } };
            path(body, &trap);
            return true;
        }

        // How far a hand's capsule is from a trap's model bounds, in units.
        float TrapGap(const hands::Xform& a_hand, RE::TESObjectREFR* a_trap)
        {
            const auto& s = GetSettings();
            auto* const base = a_trap ? a_trap->GetObjectReference() : nullptr;
            auto* const model = a_trap ? a_trap->Get3D() : nullptr;
            if (!base || !model) return 1e9f;
            const auto& w = model->world;
            const auto& e = w.rotate.entry;   // row i is the model's axis i in the world (HANDOFF, "The skeleton")
            const m::Mat3 r = m::FromColumns({ e[0].x, e[0].y, e[0].z }, { e[1].x, e[1].y, e[1].z }, { e[2].x, e[2].y, e[2].z });
            const auto& b = base->boundData;
            const m::Vec3 lo{ b.boundMin.x * 1.0f, b.boundMin.y * 1.0f, b.boundMin.z * 1.0f }, hi{ b.boundMax.x * 1.0f, b.boundMax.y * 1.0f, b.boundMax.z * 1.0f };
            return grab::SegmentBoxGap(a_hand.t, hands::Apply(a_hand, { s.physicsHandLength, 0, 0 }), r, { w.translate.x, w.translate.y, w.translate.z }, w.scale, lo, hi) -
                s.physicsHandRadius;
        }

        void LeaveTraps(int a_hand, RE::PlayerCharacter* a_me, const char* a_why)
        {
            for (const auto& in : g_trapsIn[a_hand]) {
                const auto trap = in.trap.get();
                const bool told = trap && !trap->IsDeleted() && CallTrigger(kTriggerLeave, in.body, trap.get(), a_me);
                REX::INFO("physics: hand {} out of trap {:08X} ({}): {}", a_hand, trap ? trap->GetFormID() : 0, a_why, told ? "the trigger code's told that body of the player's left" : "forgotten");
            }
            g_trapsIn[a_hand].clear();
        }

        void LeaveAllTraps(const char* a_why)
        {
            auto* const me = RE::PlayerCharacter::GetSingleton();
            for (int i = 0; i < 2; ++i) LeaveTraps(i, me, a_why);
            g_trapsNear.clear();
        }

        void Traps(RE::PlayerCharacter* a_me)
        {
            const auto& s = GetSettings();
            if (!s.physicsHandsTraps || !s.physicsHands || !g_trapsCode || s.physicsTrapTriggers.empty()) {
                if (!g_trapsIn[0].empty() || !g_trapsIn[1].empty()) LeaveAllTraps("the setting's off");
                g_trapsNear.clear();
                return;
            }
            static int s_frame = 0;
            const bool say = s.physicsLog && s_frame % 45 == 0;
            if (s_frame++ % kTrapScanFrames == 0) {
                // Under the cells' locks: nothing in here touches the world or the handles.
                std::vector<RE::NiPointer<RE::TESObjectREFR>> found;
                if (auto* const tes = RE::TES::GetSingleton())
                    tes->ForEachReferenceInRange(a_me->data.location, kTrapScanUnits, [&](RE::TESObjectREFR* a_ref) {
                        auto* const base = a_ref ? a_ref->GetObjectReference() : nullptr;
                        if (base && !a_ref->IsDeleted() && !a_ref->IsDisabled() &&
                            std::find(s.physicsTrapTriggers.begin(), s.physicsTrapTriggers.end(), base->GetFormID()) != s.physicsTrapTriggers.end())
                            found.emplace_back(a_ref);
                        return RE::BSContainer::ForEachResult::kContinue;
                    });
                g_trapsNear.clear();
                for (const auto& ref : found) g_trapsNear.push_back(ref->GetHandle());
            }
            for (int i = 0; i < 2; ++i) {
                hands::Xform hand;
                const bool tracked = hands::WorldHand(i, hand) && g_body[i].Valid();
                auto& in = g_trapsIn[i];
                for (auto it = in.begin(); it != in.end();) {
                    const auto trap = it->trap.get();
                    const char* why = !tracked ? "the hand's gone" : it->body != g_body[i].id ? "another hand body" : !trap || trap->IsDeleted() || trap->IsDisabled() ? "the trap's gone" : nullptr;
                    float gap = 0;
                    if (!why && (gap = TrapGap(hand, trap.get())) > s.physicsTrapReach + kTrapOutUnits) why = "the hand left it";
                    if (!why) { ++it; continue; }
                    const bool told = trap && !trap->IsDeleted() && CallTrigger(kTriggerLeave, it->body, trap.get(), a_me);
                    REX::INFO("physics: hand {} out of trap {:08X} (base {:08X}), {:.1f} units off ({}): {}", i, trap ? trap->GetFormID() : 0, it->form, gap, why,
                        told ? "the trigger code's told that body of the player's left" : "forgotten");
                    it = in.erase(it);
                }
                if (!tracked) continue;
                float nearest = 1e9f;
                RE::TESObjectREFR* nearestTrap = nullptr;
                for (const auto& handle : g_trapsNear) {
                    const auto trap = handle.get();
                    if (!trap || trap->IsDeleted() || trap->IsDisabled()) continue;
                    if (std::any_of(in.begin(), in.end(), [&](const TrapIn& a_in) { return a_in.trap == handle; })) continue;
                    const float gap = TrapGap(hand, trap.get());
                    if (gap < nearest) { nearest = gap; nearestTrap = trap.get(); }
                    if (gap > s.physicsTrapReach) continue;
                    auto* const base = trap->GetObjectReference();
                    const std::uint32_t form = base ? base->GetFormID() : 0;
                    const bool told = CallTrigger(kTriggerEnter, g_body[i].id, trap.get(), a_me);
                    REX::INFO("physics: hand {} in trap {:08X} (base {:08X}), {:.1f} units off, as body {}: {}", i, trap->GetFormID(), form, gap, g_body[i].id,
                        told ? "the trigger code's told a body of the player's entered" : "the player's 3D isn't theirs, so nothing");
                    if (told) in.push_back({ handle, form, g_body[i].id });
                }
                if (say && nearestTrap) REX::INFO("physics: hand {} is {:.1f} units from trap {:08X}, the nearest of {} about", i, nearest, nearestTrap->GetFormID(), g_trapsNear.size());
            }
        }
    }

    void OnLoadStarting()
    {
        std::scoped_lock lock(g_mutex);
        g_loading = true;
        LeaveAllTraps("a load");
        DropBodies();
    }

    void OnLoadDone()
    {
        std::scoped_lock lock(g_mutex);
        g_loading = false;
    }

    void LogHandsAgainstDrawn()
    {
        const auto& s = GetSettings();
        if (!s.physicsEnabled || !s.physicsHands || !s.physicsLog) return;
        static int s_frame = 0;
        if (s_frame++ % 30 != 0) return;
        std::scoped_lock lock(g_mutex);
        auto* const world = g_world.get();
        auto* const me = RE::PlayerCharacter::GetSingleton();
        if (g_loading || !world || !me || world != WorldOfPlayer()) return;
        static m::Vec3 s_playerWas{};
        static auto s_was = std::chrono::steady_clock::now();
        const auto now = std::chrono::steady_clock::now();
        const m::Vec3 player{ me->data.location.x, me->data.location.y, me->data.location.z };
        const float seconds = std::chrono::duration<float>(now - s_was).count();
        const float speed = seconds > 0 ? std::hypot(player.x - s_playerWas.x, player.y - s_playerWas.y) / seconds : 0;
        s_playerWas = player;
        s_was = now;
        for (int i = kLeftHand; i <= kRightHand; ++i) {
            hands::Xform drawn;
            if (!g_body[i].Valid() || !StillOurs(world, g_body[i]) || !hands::WorldHand(i, drawn)) continue;
            const auto& t = BodyOf(world, g_body[i].id)->m_transform;
            const m::Vec3 off = m::Sub(m::Scale({ t.m_translation[0], t.m_translation[1], t.m_translation[2] }, 1.0f / kHavokPerUnit), drawn.t);
            REX::INFO("physics: hand {}'s body {:.1f} units across and {:.1f} up from where the hand's drawn; the player at {:.0f} units a second", i,
                std::hypot(off.x, off.y), off.z, speed);
        }
    }

    const char* NameOfOurs(std::uint32_t a_body)
    {
        std::unique_lock lock(g_mutex, std::try_to_lock);
        if (!lock || a_body == 0x7FFFFFFF) return nullptr;
        if (g_body[kLeftHand].id == a_body) return "the left hand's body";
        if (g_body[kRightHand].id == a_body) return "the right hand's body";
        if (g_body[kWeapon].id == a_body) return "the body of the weapon in hand";
        for (const auto& part : g_weaponParts) if (part.id == a_body) return "a part of the weapon in hand";
        return nullptr;
    }

    void LetThrowPast(float a_seconds)
    {
        const auto& s = GetSettings();
        if (!s.physicsEnabled || !(a_seconds > 0)) return;
        std::scoped_lock lock(g_mutex);
        auto* const world = g_world.get();
        if (g_loading || !world || world != WorldOfPlayer()) return;
        g_pastLeft = a_seconds;
        const int count = SetAside(world, true);
        if (s.throwLog) REX::INFO("physics: {} bodies of the hands and the weapon touch nothing for {:.2f} s, for the throw ([Throw] fPastHandsSeconds)", count, a_seconds);
    }

    void Update()
    {
        const auto& s = GetSettings();
        if (!s.physicsEnabled) return;
        std::scoped_lock lock(g_mutex);
        if (g_loading) return;
        auto* const me = RE::PlayerCharacter::GetSingleton();
        auto* const world = WorldOfPlayer();
        if (!me || !world) return;

        static auto s_last = std::chrono::steady_clock::now();
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - s_last).count();
        s_last = now;

        static bool s_rowSet = false;
        if (!s_rowSet) {
            s_rowSet = true;
            auto* const rows = LayerRows();
            if (rows) {
                REX::INFO("physics: rows: static {:#018x} clutter {:#018x} weapon {:#018x} char {:#018x} layer {} was {:#018x}", rows[1], rows[4], rows[5], rows[30], s.physicsLayer, rows[s.physicsLayer]);
                // [Melee] bTouch: the hands and the weapon touch layer 33 too, BipedNoCC, where a body near them is put (SoftBody.cpp).
                constexpr int kBipedNoCC = 33;
                const std::uint64_t touch = s.touch ? std::uint64_t{ 1 } << kBipedNoCC : 0;
                SetLayerRow(rows, s.physicsLayer, LayerMask(s.physicsCollidesWith) | touch);
                SetLayerRow(rows, s.physicsWeaponLayer, LayerMask(s.physicsWeaponCollidesWith) | touch);
                REX::INFO("physics: layer {} now collides with {:#018x}, layer {} with {:#018x}", s.physicsLayer, rows[s.physicsLayer], s.physicsWeaponLayer, rows[s.physicsWeaponLayer]);
            }
        }

        if (world != g_world.get()) {
            REX::INFO("physics: a new world {:p}", static_cast<void*>(world));
            LeaveAllTraps("a new world");
            DropBodies();
            g_world = world;
        }

        // A test's proof: where things of a form are in the player's cell, every two seconds.
        if (s.physicsLogForm != 0) {
            static auto s_next = now;
            if (now >= s_next) {
                s_next = now + std::chrono::seconds(2);
                if (auto* const cell = me->GetParentCell()) {
                    std::string line;
                    RE::BSAutoLock cellLock{ cell->spinLock };
                    for (const auto& ref : cell->references) {
                        if (!ref) continue;
                        auto* const base = ref->GetObjectReference();
                        if (!base || base->GetFormID() != s.physicsLogForm) continue;
                        line += std::format(" ({:.1f} {:.1f} {:.1f})", ref->data.location.x, ref->data.location.y, ref->data.location.z);
                    }
                    REX::INFO("physics: form {:X} at{}; player ({:.1f} {:.1f} {:.1f})", s.physicsLogForm, line, me->data.location.x, me->data.location.y, me->data.location.z);
                }
            }
        }

        if (g_pastLeft > 0) {
            g_pastLeft -= std::min(dt, 0.1f);   // a pause's gap isn't flight
            if (g_pastLeft <= 0) {
                const int back = SetAside(world, false);
                if (s.throwLog) REX::INFO("physics: {} bodies of the hands and the weapon touch things again ([Throw] fPastHandsSeconds)", back);
            }
        }
        // A body made meanwhile is made aside, and put back with the rest.
        const std::uint32_t group = (me->GetCollisionFilter().GetSystemGroup() << 16) | (g_pastLeft > 0 ? kTouchesNothing : 0u);
        const auto gone = [&](Body& a_body, const char* a_what) {
            if (!a_body.Valid() || StillOurs(world, a_body)) return;
            REX::WARN("physics: {}'s body {} isn't ours any more; making another", a_what, a_body.id);
            if (a_body.shape) a_body.shape->RemoveReference();
            a_body = {};
        };

        if (s.physicsHands) {
            for (int i = kLeftHand; i <= kRightHand; ++i) {
                hands::Xform hand;
                if (!hands::WorldHand(i, hand)) continue;
                auto& mine = g_body[i];
                gone(mine, "a hand");
                if (mine.Valid()) { Drive(world, mine, hand, dt); continue; }
                mine = CreateCapsule(world, hand, { 0, 0, 0 }, { s.physicsHandLength, 0, 0 }, s.physicsHandRadius, group | static_cast<std::uint32_t>(s.physicsLayer));
                REX::INFO("physics: hand {}: body {} at ({:.1f} {:.1f} {:.1f}), filter {:#x}", i, mine.id, hand.t.x, hand.t.y, hand.t.z, mine.filter);
            }
        }

        // What's in the hand. Another weapon is another shape, so another body.
        auto& weapon = g_body[kWeapon];
        hands::Xform frame;
        hands::WeaponLine line;
        const bool out = s.physicsWeapon && hands::WorldWeapon(frame, line);
        gone(weapon, "the weapon");
        const auto forgetParts = [&] {
            for (auto& part : g_weaponParts) ForgetBody(world, part);
            g_weaponParts.clear();
            g_buildQueue.clear();
            g_buildNext = 0;
            g_buildParts.reset();
        };
        if (std::any_of(g_weaponParts.begin(), g_weaponParts.end(), [&](const Body& a_part) { return !StillOurs(world, a_part); })) {
            REX::WARN("physics: a weapon part's body isn't ours any more; making them all again");
            forgetParts();
        }
        if ((weapon.Valid() || !g_weaponParts.empty() || !g_buildQueue.empty()) && (!out || line.serial != g_weaponSerial)) {
            ForgetBody(world, weapon);
            forgetParts();
        }
        const bool building = !g_buildQueue.empty();
        if (out) {
            if ((weapon.Valid() || !g_weaponParts.empty()) && s.physicsLog) {   // where the body or parts are wanted: their frame, every 90th
                static int s_said = 0;
                if (++s_said % 90 == 0) {
                    const m::Vec3 x = m::Column(frame.r, 0), y = m::Column(frame.r, 1), z = m::Column(frame.r, 2);
                    m::Vec3 drawn;
                    const bool known = hands::DrawnWeaponAt(drawn);
                    REX::INFO("physics: weapon {} frame at ({:.1f} {:.1f} {:.1f}), x ({:.2f} {:.2f} {:.2f}) y ({:.2f} {:.2f} {:.2f}) z ({:.2f} {:.2f} {:.2f}); the player at ({:.1f} {:.1f} {:.1f}){}",
                        weapon.Valid() ? "body's" : "parts'", frame.t.x, frame.t.y, frame.t.z, x.x, x.y, x.z, y.x, y.y, y.z, z.x, z.y, z.z, me->data.location.x, me->data.location.y,
                        me->data.location.z, known ? std::format("; the weapon's node drawn at ({:.1f} {:.1f} {:.1f}), {:.1f} off", drawn.x, drawn.y, drawn.z, m::Length(m::Sub(drawn, frame.t))) : std::string{});
                }
            }
            if (weapon.Valid()) Drive(world, weapon, frame, dt);
            else if (!g_weaponParts.empty() && !building) {
                for (const auto& part : g_weaponParts) Drive(world, part, frame, dt, true);
            } else {
                const std::uint32_t filter = group | static_cast<std::uint32_t>(s.physicsWeaponLayer);
                for (const auto& part : g_weaponParts) Drive(world, part, frame, dt, true);   // those built on the frames before
                if (s.physicsWeaponShape && (building ? g_buildParts != nullptr : line.parts != nullptr)) {
                    // [Physics] iWeaponPartsPerFrame: a few hulls a frame. All in one, the 10mm's six took 12 ms (run drw3), a hitch as it's drawn.
                    if (!building) {
                        g_buildParts = line.parts;
                        g_buildQueue = BiggestParts(*g_buildParts, s.physicsWeaponShapeLeast, s.physicsWeaponShapeMost);
                        g_buildNext = 0;
                    }
                    const auto keep = g_buildParts;   // past the reset below
                    const auto& parts = *keep;
                    const std::size_t budget = s.physicsWeaponPartsPerFrame > 0 ? static_cast<std::size_t>(s.physicsWeaponPartsPerFrame) : g_buildQueue.size();
                    const std::size_t end = std::min(g_buildQueue.size(), g_buildNext + budget);
                    for (; g_buildNext < end; ++g_buildNext) {
                        const std::size_t i = g_buildQueue[g_buildNext];
                        slowwork::Timed timed("physics: a weapon part's hull and body");
                        // [Physics] iWeaponHullDirections: the points thinned to those on their hull's outside first (PhysicsLogic.h).
                        const auto thinned = ExtremePoints(parts[i], s.physicsWeaponHullDirections);
                        auto* const hull = BuildHull(thinned, s.physicsWeaponShapeRadius);
                        if (!hull) continue;
                        const Body made = CreateKeyframed(world, frame, hull, filter);
                        if (!made.Valid()) { hull->RemoveReference(); continue; }
                        g_weaponParts.push_back(made);
                        m::Vec3 lo = parts[i][0], hi = parts[i][0];
                        for (const auto& p : parts[i]) {
                            lo = { std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z) };
                            hi = { std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z) };
                        }
                        REX::INFO("physics: weapon part {}: body {}, a hull round {} points of its {}, ({:.1f} {:.1f} {:.1f}) to ({:.1f} {:.1f} {:.1f}) on its frame", i, made.id, thinned.size(),
                            parts[i].size(), lo.x, lo.y, lo.z, hi.x, hi.y, hi.z);
                    }
                    if (g_buildNext < g_buildQueue.size()) {
                        g_weaponSerial = line.serial;
                        Traps(me);
                        return;   // the rest on the next frames; no capsule meanwhile
                    }
                    g_buildQueue.clear();
                    g_buildParts.reset();
                    if (!g_weaponParts.empty()) {
                        const m::Vec3 x = m::Column(frame.r, 0), y = m::Column(frame.r, 1), z = m::Column(frame.r, 2);
                        REX::INFO("physics: weapon: {} part bodies of its {} meshes at ({:.1f} {:.1f} {:.1f}), its axes x ({:.2f} {:.2f} {:.2f}) y ({:.2f} {:.2f} {:.2f}) z ({:.2f} {:.2f} {:.2f}), filter {:#x}",
                            g_weaponParts.size(), parts.size(), frame.t.x, frame.t.y, frame.t.z, x.x, x.y, x.z, y.x, y.y, y.z, z.x, z.y, z.z, filter);
                    }
                }
                if (g_weaponParts.empty()) {
                    weapon = CreateCapsule(world, frame, line.a, line.b, s.physicsWeaponRadius, filter);
                    REX::INFO("physics: weapon: body {} at ({:.1f} {:.1f} {:.1f}), filter {:#x}", weapon.id, frame.t.x, frame.t.y, frame.t.z, weapon.filter);
                }
                g_weaponSerial = line.serial;
            }
        }

        Traps(me);
    }
}

namespace ngvr::physics
{
    // [Hands] bCasingsPassShots. The game's own cases are made on the shell casing layer (25), which projectiles pass; Weaponsmith Extended
    // 2's '308Casing', and others, on the projectile layer (6), which they strike. With the gun up at the eye, each shot struck the case
    // its own shot threw from the ejection port, 0.77 m behind the muzzle, and went no further (mke1, mke2; the user's weapon test of
    // 8 December: the MK14 17 of 24, the Personal 128 of 216, the Avenger 113 of 124). Launched with ignoreNearCollisions (mke2) or
    // useOrigin (mke4) they struck it all the same. A case is a loose model with no reference whose name starts as the file its ammo gives
    // for its spent case (TESAmmo::shellCasing) or has a part of sCasingNames: its body's user data's scene object (+0x10, as Physics.cpp's
    // trigger code reads it). The name's needed: the shot's own bullet, 'Projectile308cal', is a loose layer-6 body too (mke5); and the
    // file's no help for the case that started it: Weapons\HuntingRifle\Casing308.nif's node is '308Casing' (mke6 moved nothing).
    void KeepCasingsFromShots()
    {
        const auto& s = GetSettings();
        if (!s.casingsPassShots) return;
        std::scoped_lock lock(g_mutex);
        if (g_loading) return;
        constexpr int   kCasingFrames = 60;
        constexpr float kNearUnits = 400;
        constexpr std::uint32_t kProjectileLayer = 6, kCasingLayer = 25;
        static std::uint32_t s_seen = 0;
        static int s_frames = 0;
        static int s_said = 0;
        if (const std::uint32_t fired = hands::ShotsFired(); fired != s_seen) { s_seen = fired; s_frames = kCasingFrames; }
        if (s_frames <= 0) return;
        --s_frames;
        auto* const me = RE::PlayerCharacter::GetSingleton();
        auto* const world = me ? WorldOfPlayer() : nullptr;
        if (!world) return;
        // The spent case's model name: the file's name without its folder or .nif.
        const auto gun = equipped::InHand(me);
        const RE::TESAmmo* const ammo = gun.instance ? gun.instance->ammo : nullptr;
        const char* const model = ammo ? ammo->shellCasing.model.c_str() : nullptr;
        std::string_view caseName = model ? std::string_view(model) : std::string_view();
        if (const auto slash = caseName.find_last_of("\\/"); slash != std::string_view::npos) caseName.remove_prefix(slash + 1);
        if (caseName.size() > 4 && _strnicmp(caseName.data() + caseName.size() - 4, ".nif", 4) == 0) caseName.remove_suffix(4);
        const m::Vec3 at{ me->data.location.x, me->data.location.y, me->data.location.z };
        auto& bodies = world->m_bodyManager.m_bodies;
        for (std::int32_t i = 0; i < bodies.size(); ++i) {
            const RE::hknpBody& b = bodies[i];
            if (b.m_id.m_value != static_cast<std::uint32_t>(i) || (b.m_collisionFilterInfo & 0x7F) != kProjectileLayer || !b.m_userData) continue;
            const m::Vec3 p = m::Scale({ b.m_transform.m_translation[0], b.m_transform.m_translation[1], b.m_transform.m_translation[2] }, 1.0f / kHavokPerUnit);
            if (m::Length(m::Sub(p, at)) > kNearUnits) continue;
            const auto* const scene = *reinterpret_cast<RE::NiAVObject* const*>(reinterpret_cast<const std::byte*>(b.m_userData) + 0x10);
            const char* const name = scene ? scene->name.c_str() : nullptr;
            if (!name) continue;
            const bool byFile = !caseName.empty() && std::strlen(name) >= caseName.size() && _strnicmp(name, caseName.data(), caseName.size()) == 0;
            if (!byFile && !reload::NameHasAny(name, s.casingNames)) continue;
            if (RE::TESObjectREFR::FindReferenceFor3D(scene)) continue;
            const std::uint32_t was = b.m_collisionFilterInfo;
            world->SetBodyCollisionFilterInfo(IdOf(static_cast<std::uint32_t>(i)), (was & ~0x7Fu) | kCasingLayer);
            if (s_said < 20) {
                ++s_said;
                REX::INFO("physics: '{}', body {} at ({:.1f} {:.1f} {:.1f}), {} frames after a shot: from the projectile layer to the shell casing layer, filter {:#x} to {:#x} "
                    "([Hands] bCasingsPassShots){}", scene->name.c_str() ? scene->name.c_str() : "", i, p.x, p.y, p.z, kCasingFrames - 1 - s_frames, was,
                    (was & ~0x7Fu) | kCasingLayer, s_said == 20 ? " (said 20 times, no more)" : "");
            }
        }
    }

    Anchor MakeAnchor(RE::hknpBSWorld* a_world, const hands::Xform& a_at)
    {
        const auto& s = GetSettings();
        const Body made = CreateCapsule(a_world, a_at, { 0, 0, 0 }, { 0.5f, 0, 0 }, 1.0f, (1u << 14) | static_cast<std::uint32_t>(s.physicsLayer));
        Anchor out;
        out.id = made.id;
        out.shape = made.shape;
        out.filter = made.filter;
        return out;
    }

    bool AnchorStillOurs(RE::hknpWorld* a_world, const Anchor& a_anchor)
    {
        return a_anchor.Valid() && StillOurs(a_world, Body{ a_anchor.id, a_anchor.shape, a_anchor.filter });
    }

    void DriveAnchor(RE::hknpBSWorld* a_world, const Anchor& a_anchor, const hands::Xform& a_to, float a_dt)
    {
        if (AnchorStillOurs(a_world, a_anchor)) Drive(a_world, Body{ a_anchor.id, a_anchor.shape, a_anchor.filter }, a_to, a_dt);
    }

    void DropAnchor(RE::hknpWorld* a_world, Anchor& a_anchor)
    {
        Body body{ a_anchor.id, a_anchor.shape, a_anchor.filter };
        ForgetBody(a_world, body);
        a_anchor = {};
    }

    namespace
    {
        // hknpWorld::createConstraint (2255691, 0x141269ae0) and destroyConstraints (2255692, 0x141269c80). Read in re/text.asm: the first takes
        // (world, id out, const hknpConstraintCinfo&), gives the constraint a slot of 0x38 and fires the world's constraintCreated signal
        // (world +0x4B0 +0xA0, CommonLibF4's hknpWorldSignals) at +0xB6; its assert names hknpworld.cpp, "Unsupported constraint type.
        // Disabling the constraint.". The second takes (world, ids, count) and fires constraintDestroyed (+0x558) at +0x94. Each is checked
        // here by those instructions' bytes before it's called.
        // The cinfo, as the slot's set-up (0x1413ca4c0) reads it: the data at +0, body A at +8, body B at +0xC, flags at +0x10.
        struct ConstraintCinfo
        {
            void*         data = nullptr;
            std::uint32_t bodyA = 0x7FFFFFFF;
            std::uint32_t bodyB = 0x7FFFFFFF;
            std::uint8_t  flags = 0;
            std::uint8_t  pad[15]{};
        };
        static_assert(offsetof(ConstraintCinfo, bodyB) == 0xC && offsetof(ConstraintCinfo, flags) == 0x10);

        bool BytesAt(std::uintptr_t a_at, std::initializer_list<std::uint8_t> a_bytes)
        {
            std::size_t i = 0;
            for (const auto b : a_bytes)
                if (reinterpret_cast<const std::uint8_t*>(a_at)[i++] != b) return false;
            return true;
        }

        using Create_t = std::uint32_t* (*)(RE::hknpWorld*, std::uint32_t*, const ConstraintCinfo*);
        using Destroy_t = void (*)(RE::hknpWorld*, const std::uint32_t*, std::int32_t);
        // hkpBallAndSocketConstraintData's constructor (2261961, 0x1415044a0: the vtable from its RTTI, 4858075, at +0; the atoms local
        // translations (3) at +0x20, stabilisation (0x17) at +0x50 and ball-socket (5) at +0x60; 0x70 bytes, as its destructor frees) and
        // setInBodySpace (2261962, 0x141504540: the two pivots to +0x30 and +0x40).
        using Construct_t = void* (*)(void*);
        using Pivots_t = void (*)(void*, const RE::hkVector4f*, const RE::hkVector4f*);

        // The world's constraint slots: 0x38 bytes each from the pointer at world +0x128. destroyConstraints reads them there at +0x64 and writes
        // 0x7FFFFFFF over body A at +0xB4; the slot's set-up (2258787, 0x1413ca4c0) writes the data at +8, body A at +0 and body B at +4 at +0x96.
        // The id allocator (2258794) keeps the highest id it's handed out at world +0x148. destroyBodies leaves a body's constraints alone, and a
        // destroyed id is handed out again later, so a slot is ours only while it still names our data and both our bodies.
        struct ConstraintSlot
        {
            std::uint32_t bodyA;
            std::uint32_t bodyB;
            void*         data;
            std::byte     rest[0x28];
        };
        static_assert(sizeof(ConstraintSlot) == 0x38);

        struct Natives
        {
            Create_t    create = nullptr;
            Destroy_t   destroy = nullptr;
            Construct_t construct = nullptr;
            Pivots_t    pivots = nullptr;
            bool        ok = false;
        };

        const Natives& GetNatives()
        {
            static const Natives s_natives = [] {
                Natives n;
                const auto create = REL::Relocation<std::uintptr_t>{ REL::ID{ 2255691 } }.address();
                const auto destroy = REL::Relocation<std::uintptr_t>{ REL::ID{ 2255692 } }.address();
                const auto construct = REL::Relocation<std::uintptr_t>{ REL::ID{ 2261961 } }.address();
                const auto pivots = REL::Relocation<std::uintptr_t>{ REL::ID{ 2261962 } }.address();
                const bool createOk = BytesAt(create + 0xB6, { 0x48, 0x8D, 0x8F, 0x50, 0x05, 0x00, 0x00 });     // lea rcx,[rdi+0x550]
                const bool destroyOk = BytesAt(destroy + 0x94, { 0x48, 0x8D, 0x8E, 0x58, 0x05, 0x00, 0x00 });  // lea rcx,[rsi+0x558]
                const bool constructOk = BytesAt(construct + 0x1D, { 0xC7, 0x41, 0x08, 0x01, 0x00, 0xFF, 0xFF }); // mov dword [rcx+8],0xffff0001
                const bool pivotsOk = BytesAt(pivots, { 0x0F, 0x10, 0x02, 0x0F, 0x11, 0x41, 0x30, 0x41, 0x0F, 0x10, 0x08, 0x0F, 0x11, 0x49, 0x40 });
                const auto setUp = REL::Relocation<std::uintptr_t>{ REL::ID{ 2258787 } }.address();
                const auto allocate = REL::Relocation<std::uintptr_t>{ REL::ID{ 2258794 } }.address();
                const bool slotsOk = BytesAt(destroy + 0x64, { 0x48, 0x8B, 0x86, 0x28, 0x01, 0x00, 0x00, 0x4C, 0x6B, 0xF3, 0x38 })   // mov rax,[rsi+0x128]; imul r14,rbx,0x38
                    && BytesAt(destroy + 0xB4, { 0x41, 0xC7, 0x06, 0xFF, 0xFF, 0xFF, 0x7F })                                       // mov dword [r14],0x7fffffff
                    && BytesAt(setUp + 0x96, { 0x4D, 0x89, 0x77, 0x08, 0x48, 0x8D, 0x54, 0x24, 0x20, 0x41, 0x89, 0x1F, 0x49, 0x8B, 0xCE, 0x41, 0x89, 0x7F, 0x04 })
                    && BytesAt(allocate + 0x2D, { 0x8B, 0x41, 0x28 });                                                              // mov eax,[rcx+0x28]
                n.ok = createOk && destroyOk && constructOk && pivotsOk && slotsOk;
                if (!n.ok) {
                    REX::WARN("physics: the constraint functions aren't as read (create {}, destroy {}, ball and socket {}, its pivots {}, the slots {}); no constraints", createOk, destroyOk, constructOk, pivotsOk, slotsOk);
                    return n;
                }
                n.create = reinterpret_cast<Create_t>(create);
                n.destroy = reinterpret_cast<Destroy_t>(destroy);
                n.construct = reinterpret_cast<Construct_t>(construct);
                n.pivots = reinterpret_cast<Pivots_t>(pivots);
                return n;
            }();
            return s_natives;
        }
    }

    std::uint32_t Join(RE::hknpWorld* a_world, BallSocket& a_data, std::uint32_t a_bodyA, const math::Vec3& a_pivotA, std::uint32_t a_bodyB, const math::Vec3& a_pivotB)
    {
        const auto& n = GetNatives();
        if (!n.ok || !a_world) return 0x7FFFFFFF;
        std::memset(a_data.data, 0, sizeof a_data.data);
        n.construct(a_data.data);
        // The atoms the constructor laid down, as read: if they're not there, it isn't the constructor it was taken for.
        const auto u16 = [&](std::size_t a_at) { return *reinterpret_cast<const std::uint16_t*>(a_data.data + a_at); };
        if (u16(0x20) != 3 || u16(0x50) != 0x17 || u16(0x60) != 5) {
            REX::WARN("physics: the ball and socket's atoms read {} {} {}, not 3 23 5; no constraint", u16(0x20), u16(0x50), u16(0x60));
            return 0x7FFFFFFF;
        }
        *reinterpret_cast<std::uint16_t*>(a_data.data + 0xA) = 0;   // its memory size: 0 is never counted or freed
        const RE::hkVector4f a = ToHk(a_pivotA), b = ToHk(a_pivotB);
        n.pivots(a_data.data, &a, &b);
        ConstraintCinfo cinfo;
        cinfo.data = a_data.data;
        cinfo.bodyA = a_bodyA;
        cinfo.bodyB = a_bodyB;
        std::uint32_t id = 0x7FFFFFFF;
        n.create(a_world, &id, &cinfo);
        return id;
    }

    bool StillJoined(RE::hknpWorld* a_world, std::uint32_t a_constraint, const BallSocket& a_data, std::uint32_t a_bodyA, std::uint32_t a_bodyB)
    {
        const auto& n = GetNatives();
        if (!n.ok || !a_world || a_constraint == 0x7FFFFFFF) return false;
        const auto world = reinterpret_cast<const std::byte*>(a_world);
        const auto highest = *reinterpret_cast<const std::uint32_t*>(world + 0x148);
        const auto slots = *reinterpret_cast<const ConstraintSlot* const*>(world + 0x128);
        if (!slots || highest == 0x7FFFFFFF || a_constraint > highest) return false;
        const auto& slot = slots[a_constraint];
        return slot.data == a_data.data && slot.bodyA == a_bodyA && slot.bodyB == a_bodyB;
    }

    void Unjoin(RE::hknpWorld* a_world, std::uint32_t a_constraint, const BallSocket& a_data, std::uint32_t a_bodyA, std::uint32_t a_bodyB)
    {
        if (!StillJoined(a_world, a_constraint, a_data, a_bodyA, a_bodyB)) {
            if (a_constraint != 0x7FFFFFFF && a_world) {
                const auto world = reinterpret_cast<const std::byte*>(a_world);
                const auto highest = *reinterpret_cast<const std::uint32_t*>(world + 0x148);
                const auto slots = *reinterpret_cast<const ConstraintSlot* const*>(world + 0x128);
                if (slots && highest != 0x7FFFFFFF && a_constraint <= highest)
                    REX::WARN("physics: constraint {} isn't ours any more (its slot joins {} and {} with data {}, not {} and {} with {}); left alone", a_constraint,
                        slots[a_constraint].bodyA, slots[a_constraint].bodyB, slots[a_constraint].data, a_bodyA, a_bodyB, static_cast<const void*>(a_data.data));
                else
                    REX::WARN("physics: constraint {} isn't ours any more (past the highest, {}); left alone", a_constraint, highest);
            }
            return;
        }
        GetNatives().destroy(a_world, &a_constraint, 1);
    }
}

namespace ngvr::physics
{
    namespace
    {
        // [Physics] bLog: the trigger volumes' events. One goes to 2208739 (0x1406b11f0), subscribed to each trigger body's signal (0x14050e97a),
        // which at +0x18 asks 2208693 for the trigger's own reference (bhkNPCollisionObject::Getbhk, 2277919, on the body's user data at +0x88,
        // then TESObjectREFR::FindReferenceFor3D, 2201082, as CommonLibF4 names both), then calls the enter path (2208756) or the leave path
        // (2208757) with the other body. [Physics] bHandsSetOffTraps calls those two itself: see Traps.
        // With bLog, every trigger event and the trigger it's for: the call at 2208739 +0x18.
        using RefOfBody_t = RE::TESObjectREFR*(RE::hknpWorld*, std::uint32_t);
        REL::THook<RefOfBody_t>* g_refHook = nullptr;

        RE::TESObjectREFR* HookedRefOfBody(RE::hknpWorld* a_world, std::uint32_t a_body)
        {
            RE::TESObjectREFR* const ref = (*g_refHook)(a_world, a_body);
            static std::atomic<int> s_said{ 0 };
            if (s_said++ < 400) {
                const int layer = a_world && a_body != 0x7FFFFFFF ? static_cast<int>(BodyOf(a_world, a_body)->m_collisionFilterInfo & 0x7F) : -1;
                REX::INFO("physics: an event for trigger body {} on layer {}, {:08X}", a_body, layer, ref ? ref->GetFormID() : 0);
            }
            return ref;
        }

        // With bLog, what the scripts are told: the Papyrus VM's sink for TESTriggerEnterEvent, slot 1 of GameScript::BasicEventHandler's
        // vtable 51 (4826712, 0x1425da5c8; its RTTI says BasicEventHandler, and slot 1 is 0x141195ca0, which sends OnTriggerEnter). The event
        // is the trigger's reference, then the one that entered.
        using TriggerSink_t = std::int32_t(void*, const void*, void*);
        REL::THookVFT<TriggerSink_t>* g_sinkHook = nullptr;

        std::int32_t HookedTriggerEnter(void* a_sink, const void* a_event, void* a_source)
        {
            if (a_event && GetSettings().physicsLog) {
                static std::atomic<int> s_said{ 0 };
                const auto* const refs = static_cast<RE::TESObjectREFR* const*>(a_event);
                const auto* const trigger = refs[0];
                const auto* const by = refs[1];
                if (s_said++ < 200) {
                    const auto* const base = trigger ? trigger->GetObjectReference() : nullptr;
                    REX::INFO("physics: the scripts are told {:08X} (base {:08X}) was entered by {:08X}{}", trigger ? trigger->GetFormID() : 0, base ? base->GetFormID() : 0,
                        by ? by->GetFormID() : 0, by && by == RE::PlayerCharacter::GetSingleton() ? ", the player" : "");
                }
            }
            return (*g_sinkHook)(a_sink, a_event, a_source);
        }

        // And the leave: slot 1 of vtable 52 (4826713, 0x1425da5e0), whose 0x141195e20 sends OnTriggerLeave (the string at 0x1424c1d50).
        REL::THookVFT<TriggerSink_t>* g_leaveSinkHook = nullptr;

        std::int32_t HookedTriggerLeave(void* a_sink, const void* a_event, void* a_source)
        {
            if (a_event && GetSettings().physicsLog) {
                static std::atomic<int> s_said{ 0 };
                const auto* const refs = static_cast<RE::TESObjectREFR* const*>(a_event);
                const auto* const trigger = refs[0];
                const auto* const by = refs[1];
                if (s_said++ < 200) {
                    const auto* const base = trigger ? trigger->GetObjectReference() : nullptr;
                    REX::INFO("physics: the scripts are told {:08X} (base {:08X}) was left by {:08X}{}", trigger ? trigger->GetFormID() : 0, base ? base->GetFormID() : 0,
                        by ? by->GetFormID() : 0, by && by == RE::PlayerCharacter::GetSingleton() ? ", the player" : "");
                }
            }
            return (*g_leaveSinkHook)(a_sink, a_event, a_source);
        }
    }

    void InstallHooks()
    {
        const auto& s = GetSettings();
        // Each call as text.asm has it: an E8 to the function named.
        const auto calls = [](std::uint64_t a_id, std::size_t a_at, std::uint64_t a_to) { return callsite::CallsTo(a_id, static_cast<std::ptrdiff_t>(a_at), a_to); };
        // [Physics] bHandsSetOffTraps: the trigger paths as the comment at Traps reads them. Checked whatever the setting, as it can change.
        const auto bytes = [](std::uint64_t a_id, std::size_t a_at, std::initializer_list<std::uint8_t> a_want) {
            const auto* const at = reinterpret_cast<const std::uint8_t*>(REL::ID{ a_id }.address() + a_at);
            return std::equal(a_want.begin(), a_want.end(), at);
        };
        g_trapsCode = calls(2208739, 0xF8, kTriggerEnter) && calls(2208739, 0x132, kTriggerLeave) && calls(kTriggerEnter, 0x1C, 2277918) &&
                      calls(kTriggerEnter, 0x36, 2201082) && calls(kTriggerLeave, 0x25, 2277918) && calls(kTriggerLeave, 0x37, 2201082) &&
                      bytes(kTriggerEnter, 0x8B, { 0x41, 0x8B, 0x47, 0x44, 0x83, 0xE0, 0x7F, 0x3C, 0x1E }) &&   // the layer, 30 being the controller's
                      bytes(kTriggerEnter, 0x1D1, { 0x41, 0x8B, 0x47, 0x60 }) &&                               // the id
                      bytes(kTriggerLeave, 0x194, { 0x8B, 0x48, 0x44, 0x83, 0xE1, 0x7F, 0x80, 0xF9, 0x1E }) &&
                      bytes(kTriggerLeave, 0x156, { 0x48, 0x83, 0xC2, 0x60 });
        if (!g_trapsCode) REX::WARN("physics: the trigger paths aren't as expected, so bHandsSetOffTraps does nothing");
        // [Physics] bWeaponShape: the hull builder's config, as BuildHull reads it.
        g_hullCode = bytes(2257121, 0x2E, { 0xC7, 0x01, 0x0A, 0xD7, 0x23, 0x3C, 0xC6, 0x41, 0x04, 0x01 }) &&   // a tolerance of 0.01, shrinking on
                     bytes(2257121, 0x6F, { 0xC7, 0x41, 0x2C, 0xFC, 0x00, 0x00, 0x00 }) &&                     // at most 0xFC vertices
                     bytes(2257122, 0x00, { 0x4C, 0x8B, 0xDC, 0x49, 0x89, 0x5B, 0x10, 0x55 });
        if (!g_hullCode) REX::WARN("physics: the hull builder isn't as expected, so bWeaponShape does nothing");
        if (!s.physicsLog) return;
        if (!calls(2208739, 0x18, 2208693)) {
            REX::WARN("physics: the trigger event's code isn't as expected, so its log is off");
            return;
        }
        static REL::THook<RefOfBody_t> hook{ "a trigger event's trigger, for the log", REL::ID{ 2208739 }, 0x18, &HookedRefOfBody };
        g_refHook = &hook;
        hook.Init();
        hook.Enable();
        static REL::THookVFT<TriggerSink_t> sink{ "the scripts' trigger entered event, for the log", REL::ID{ 4826712 }, 1, &HookedTriggerEnter };
        g_sinkHook = &sink;
        sink.Init();
        sink.Enable();
        static REL::THookVFT<TriggerSink_t> leaveSink{ "the scripts' trigger left event, for the log", REL::ID{ 4826713 }, 1, &HookedTriggerLeave };
        g_leaveSinkHook = &leaveSink;
        leaveSink.Init();
        leaveSink.Enable();
        REX::INFO("physics: trigger events logged");
    }
}
