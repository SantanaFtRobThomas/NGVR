// Physics.cpp - a keyframed capsule on each hand, in the player's physics world. They push loose things and stop at nothing, since a
// keyframed body has no mass to be pushed back with. See HANDOFF, "Hands in the physics world".
//
// What ROCK (GPL-3.0-only, Bruno Catani) does on FO4VR is the design: a layer of its own in the game's collision matrix, driven by velocity. The
// addresses and code here are this game's: 1.11.240 through the Address Library. Body creation goes straight to hknpWorld, without ROCK's
// wrapper of game objects, until something shows that's needed.
#include "Physics.h"

#include "Config.h"
#include "Hands.h"
#include "PhysicsLogic.h"

#include <atomic>
#include <cstddef>
#include <cstring>

namespace ngvr::physics
{
    namespace
    {
        namespace m = math;

        constexpr float kHavokPerUnit = 0.0142875f;   // 0x142468474, 2332645

        // bhkCollisionFilter: 0x1430f83c0 (4797438) points at it, set by its constructor at 0x141887c10. Its layer rows are 64 masks at +0x1A0:
        // the object's names follow at +0x3B0, and ROCK has the same offset on FO4VR.
        std::uint64_t* LayerRows()
        {
            static REL::Relocation<std::byte**> filter{ REL::ID{ 4797438 } };
            auto* const object = *filter.get();
            return object ? reinterpret_cast<std::uint64_t*>(object + 0x1A0) : nullptr;
        }

        RE::hknpBSWorld* WorldOfPlayer()
        {
            auto* const me = RE::PlayerCharacter::GetSingleton();
            auto* const cell = me ? me->GetParentCell() : nullptr;
            auto* const world = cell ? cell->GetbhkWorld() : nullptr;
            return world ? world->m_worldNP.get() : nullptr;
        }

        RE::hknpBody* BodyOf(RE::hknpWorld* a_world, std::uint32_t a_id)
        {
            auto* const bodies = *reinterpret_cast<RE::hknpBody**>(reinterpret_cast<std::byte*>(a_world) + 0x20);   // as bhkNPCollisionObject::Getbhk reads it
            return bodies + a_id;
        }

        hands::Xform InHavok(const hands::Xform& a_x)
        {
            hands::Xform out = a_x;
            out.t = m::Scale(a_x.t, kHavokPerUnit);
            return out;
        }

        RE::hkVector4f ToHk(const m::Vec3& a_v) { return RE::hkVector4f{ a_v.x, a_v.y, a_v.z, 0 }; }

        RE::hknpBodyId IdOf(std::uint32_t a_id) { RE::hknpBodyId id; id.m_value = a_id; return id; }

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

        // A capsule along the hand from the wrist, keyframed.
        Body CreateCapsule(RE::hknpBSWorld* a_world, const hands::Xform& a_at, const m::Vec3& a_from, const m::Vec3& a_to, float a_radius, std::uint32_t a_filter)
        {
            auto* const shape = RE::hknpCapsuleShape::CreateCapsuleShape(ToHk(m::Scale(a_from, kHavokPerUnit)), ToHk(m::Scale(a_to, kHavokPerUnit)), a_radius * kHavokPerUnit);
            if (!shape) { REX::WARN("physics: no capsule shape"); return {}; }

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
    }

    namespace
    {
        std::mutex g_mutex;     // Update can run on the load thread, as can the messages below
        bool       g_loading = false;

        // A world held by reference, so its bodies can be taken out of it after the player's left it. Interiors have their own.
        RE::hkRefPtr<RE::hknpBSWorld> g_world;
        enum { kLeftHand, kRightHand, kWeapon, kBodies };
        Body                          g_body[kBodies];
        std::uint32_t                 g_weaponSerial = 0;   // the measuring of what's in the hand that its body was made from

        void ForgetBody(RE::hknpWorld* a_world, Body& a_body)
        {
            if (!a_body.Valid()) return;
            if (a_world && StillOurs(a_world, a_body)) DestroyBody(a_world, a_body.id);
            else REX::INFO("physics: body {} wasn't ours any more, so it's left alone", a_body.id);
            if (a_body.shape) a_body.shape->RemoveReference();
            a_body = {};
        }

        void DropBodies()
        {
            for (auto& body : g_body) ForgetBody(g_world.get(), body);
            g_world = nullptr;
        }

        // A body goes where it's wanted by velocity, or at once if that's too far to go.
        void Drive(RE::hknpBSWorld* a_world, const Body& a_body, const hands::Xform& a_wanted, float a_dt)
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
            const Velocities v = DriveTo(at, rot, target.t, target.r, std::max(a_dt, 1e-3f), s.physicsMostSpeed * kHavokPerUnit);
            a_world->ActivateBody(IdOf(a_body.id));
            a_world->SetBodyVelocity(IdOf(a_body.id), ToHk(v.linear), ToHk(v.angular));
            if (s.physicsLog) {
                static int s_said = 0;
                if (++s_said % 480 == 0) REX::INFO("physics: body {}: wanted ({:.1f} {:.1f} {:.1f}) is at ({:.1f} {:.1f} {:.1f})", a_body.id, a_wanted.t.x, a_wanted.t.y, a_wanted.t.z, at.x / kHavokPerUnit, at.y / kHavokPerUnit, at.z / kHavokPerUnit);
            }
        }
    }

    void OnLoadStarting()
    {
        std::scoped_lock lock(g_mutex);
        g_loading = true;
        DropBodies();
    }

    void OnLoadDone()
    {
        std::scoped_lock lock(g_mutex);
        g_loading = false;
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
                SetLayerRow(rows, s.physicsLayer, LayerMask(s.physicsCollidesWith));
                SetLayerRow(rows, s.physicsWeaponLayer, LayerMask(s.physicsWeaponCollidesWith));
                REX::INFO("physics: layer {} now collides with {:#018x}, layer {} with {:#018x}", s.physicsLayer, rows[s.physicsLayer], s.physicsWeaponLayer, rows[s.physicsWeaponLayer]);
            }
        }

        if (world != g_world.get()) {
            REX::INFO("physics: a new world {:p}", static_cast<void*>(world));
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

        const std::uint32_t group = me->GetCollisionFilter().GetSystemGroup() << 16;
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
        if (weapon.Valid() && (!out || line.serial != g_weaponSerial)) ForgetBody(world, weapon);
        if (out) {
            if (weapon.Valid()) Drive(world, weapon, frame, dt);
            else {
                weapon = CreateCapsule(world, frame, line.a, line.b, s.physicsWeaponRadius, group | static_cast<std::uint32_t>(s.physicsWeaponLayer));
                g_weaponSerial = line.serial;
                REX::INFO("physics: weapon: body {} at ({:.1f} {:.1f} {:.1f}), filter {:#x}", weapon.id, frame.t.x, frame.t.y, frame.t.z, weapon.filter);
            }
        }
    }
}

namespace ngvr::physics
{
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
        // (2208757) with the other body. HIGGS row 9 (hands setting off traps) was tried on these: see HANDOFF.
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
    }

    void InstallHooks()
    {
        const auto& s = GetSettings();
        // Each call as text.asm has it: an E8 to the function named.
        const auto calls = [](std::uint64_t a_id, std::size_t a_at, std::uint64_t a_to) {
            const auto at = REL::ID{ a_id }.address() + a_at;
            const auto* const call = reinterpret_cast<const std::uint8_t*>(at);
            std::int32_t rel = 0;
            std::memcpy(&rel, call + 1, sizeof(rel));
            return call[0] == 0xE8 && at + 5 + rel == REL::ID{ a_to }.address();
        };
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
        REX::INFO("physics: trigger events logged");
    }
}
