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
