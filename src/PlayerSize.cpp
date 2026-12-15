// PlayerSize.cpp - [Physics] fPlayerRadiusUnits: PLANCK's playerCharControllerRadius and playerCapsuleRadius (row 14), the player's
// character controller made narrower, so you can stand as close to people and walls as your body would.
//
// The controller (bhkCharacterController) keeps two hknpDynamicCompoundShapes (+0x360), one used at a time (+0x354): the "pencil" (1,
// the usual) and the capsule (0). Each holds its instances at +0x60 (count +0x68), 0x80 bytes apart, an instance's shape at +0x50.
// Instance 0 is the body: in the pencil a hknpConvexPolytopeShape (a bottom point, two rings of 8 at 0.257 m, a top point, all inside
// a 0.05 m convex radius: 0.307 m across its middle), in the capsule a hknpCapsuleShape of 0.255 m from the game's shape cache
// (0x14189ee10, ID 2278282), shared with every controller of that size. Instance 1, the same in both, is a capsule 0.36 m ahead.
// The compounds are the player's own (one reference each), so instance 0 of each is pointed at a narrower copy built by the game's
// own builders: hknpConvexShape::CreateFromVertices with the rings pulled in and the bottom ring moved as PLANCK does
// (planck::BottomRingRise), and hknpCapsuleShape::CreateCapsuleShape with the same top and bottom. The game's shape is kept, with the
// compound's reference to it, to put back when the setting goes to 0; one of ours replaced is released 2 s later, so no physics
// thread is still reading it.
//
// The game's own resize, bhkCharacterController::SetRadius (ID 2278196; the console's CSize), only arms one: it sets destRadius
// (+0x378) and the sizing state (+0x380 = 2) and switches to the capsule. Hardware watches on those fields (psw0 standing, psw1
// walking into a wall) found nothing in the game reading them afterwards, and nothing writing the radius: for the player the resize
// never finishes.
#include "PlayerSize.h"
#include "Config.h"
#include "HavokUtil.h"
#include "PlanckLogic.h"

#include <chrono>
#include <cmath>
#include <vector>

namespace ngvr::playersize
{
    namespace
    {
        constexpr float kHavokPerUnit = havok::kPerUnit;
        constexpr float kReleaseAfter = 2;            // seconds before a shape let go of is released
        constexpr float kMostRingDrop = 0.25f;        // PLANCK's playerCharControllerBottomRingMaxHeightAdjustment, metres
        constexpr float kLeastCore = 0.01f;           // the pencil's rings never closer in than this, metres

        float Now()
        {
            static const auto start = std::chrono::steady_clock::now();
            return std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
        }

        struct Vertex { float x, y, z, w; };

        // The instance-0 shape of each compound, as the game made it and as we made it.
        struct Slot
        {
            const std::uint8_t* compound = nullptr;
            RE::hknpShape*      original = nullptr;   // the game's, set aside: its compound's reference to it is ours
            RE::hknpShape*      ours = nullptr;       // the one we put in, the compound's
            RE::hknpShape*      failed = nullptr;     // a body that couldn't be narrowed, so it isn't retried every frame
        };

        RE::bhkCharacterController* g_controller = nullptr;
        Slot                        g_slots[2];
        float                       g_applied = 0;    // the reach set, metres; 0 = the game's
        float                       g_failedAt = -100;
        std::vector<std::pair<RE::hknpShape*, float>> g_release;   // references to let go of at the time

        RE::bhkCharacterController* PlayerController(RE::PlayerCharacter* a_player)
        {
            auto* const process = a_player ? a_player->currentProcess : nullptr;
            auto* const high = process ? process->middleHigh : nullptr;
            return high ? high->charController.get() : nullptr;
        }

        void RemoveReference(RE::hknpShape* a_shape)
        {
            using func_t = void(RE::hknpShape*);
            static REL::Relocation<func_t*> func{ REL::ID{ 2195747 } };
            if (a_shape) func(a_shape);
        }

        std::uintptr_t VtableOf(const void* a_p) { return *reinterpret_cast<const std::uintptr_t*>(a_p); }

        // The compound's instance-0 shape field, or null if it hasn't one.
        RE::hknpShape** BodyField(const std::uint8_t* a_compound)
        {
            if (!a_compound) return nullptr;
            if (VtableOf(a_compound) != RE::VTABLE::hknpDynamicCompoundShape[0].address()) return nullptr;
            auto* const instances = *reinterpret_cast<std::uint8_t* const*>(a_compound + 0x60);
            const auto count = *reinterpret_cast<const std::int32_t*>(a_compound + 0x68);
            if (!instances || count < 1) return nullptr;
            return reinterpret_cast<RE::hknpShape**>(instances + 0x50);
        }

        // The vertices of a convex shape (its hkRelArray at +0x30: a count, then an offset from there).
        std::vector<Vertex> VerticesOf(const RE::hknpShape* a_shape)
        {
            const auto* const field = reinterpret_cast<const std::uint8_t*>(a_shape) + 0x30;
            const auto count = *reinterpret_cast<const std::uint16_t*>(field);
            const auto offset = *reinterpret_cast<const std::uint16_t*>(field + 2);
            const auto* const first = reinterpret_cast<const Vertex*>(field + offset);
            return { first, first + count };
        }

        // A copy of the game's body shape a_reach across its middle (Havok metres), or null if it's neither a capsule nor a polytope.
        RE::hknpShape* Narrower(const RE::hknpShape* a_from, float a_reach, std::string& a_how)
        {
            const float convex = a_from->m_convexRadius;
            if (VtableOf(a_from) == RE::VTABLE::hknpCapsuleShape[0].address()) {
                const auto* const capsule = static_cast<const RE::hknpCapsuleShape*>(a_from);
                const auto& a = capsule->m_vertexA;
                const auto& b = capsule->m_vertexB;
                // Its ends where they were: the two points moved out along it by as much as the radius shrinks.
                const float length = std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
                const float k = length > 1e-4f ? (convex - a_reach) / length : 0;
                const RE::hkVector4f na{ a.x + (a.x - b.x) * k, a.y + (a.y - b.y) * k, a.z + (a.z - b.z) * k, 0 };
                const RE::hkVector4f nb{ b.x - (a.x - b.x) * k, b.y - (a.y - b.y) * k, b.z - (a.z - b.z) * k, 0 };
                a_how = std::format("capsule, radius {:.3f} to {:.3f}, its points at {:.3f} and {:.3f} up to {:.3f} and {:.3f}", convex, a_reach, a.z, b.z, na.z, nb.z);
                return RE::hknpCapsuleShape::CreateCapsuleShape(na, nb, a_reach);
            }
            if (VtableOf(a_from) != RE::VTABLE::hknpConvexPolytopeShape[0].address()) return nullptr;
            std::vector<Vertex> v = VerticesOf(a_from);
            if (v.size() < 4 || v.size() > 64) return nullptr;
            // The rings: every vertex well off the up axis. The bottom ring: those below the middle. The bottom point: the lowest.
            float ring = 0, bottom = 1e9f, top = -1e9f;
            for (const auto& p : v) {
                ring = std::fmax(ring, std::sqrt(p.x * p.x + p.y * p.y));
                bottom = std::fmin(bottom, p.z);
                top = std::fmax(top, p.z);
            }
            if (!(ring > 1e-3f)) return nullptr;
            const auto onRing = [&](const Vertex& a_p) { return std::sqrt(a_p.x * a_p.x + a_p.y * a_p.y) > 0.5f * ring; };
            const float middle = 0.5f * (bottom + top);
            float ringLow = middle;
            for (const auto& p : v)
                if (onRing(p) && p.z < middle) ringLow = std::fmin(ringLow, p.z);
            const bool hasLowRing = ringLow < middle;
            const float core = std::fmax(a_reach - convex, kLeastCore);
            const float lowNow = hasLowRing ? bottom + planck::BottomRingRise(ringLow - bottom, ring, core, kMostRingDrop) : ringLow;
            for (auto& p : v) {
                const bool low = onRing(p) && hasLowRing && p.z < middle;
                p.x *= core / ring;
                p.y *= core / ring;
                if (low) p.z = lowNow;
            }
            a_how = std::format("pencil of {} vertices, its rings {:.3f} to {:.3f} out inside {:.3f}, its bottom ring {:.3f} to {:.3f} above its point", v.size(), ring,
                core, convex, ringLow - bottom, lowNow - bottom);
            RE::hknpConvexShape::BuildConfig config;
            config.shrinkByRadius = false;   // the vertices are the core, as the game's are: the convex radius goes round them
            const RE::hkStridedVertices strided(v.data(), static_cast<std::int32_t>(v.size()));
            return RE::hknpConvexShape::CreateFromVertices(strided, convex, config);
        }

        // Puts a_shape in as slot a_i's body. The one it replaces, if it was ours, is released later.
        void Put(int a_i, RE::hknpShape* a_shape, float a_now)
        {
            Slot& slot = g_slots[a_i];
            auto** const field = BodyField(slot.compound);
            if (!field) return;
            RE::hknpShape* const was = *field;
            *field = a_shape;   // one aligned pointer store: a physics thread reads the old or the new, both alive
            if (was && was == slot.ours && was != a_shape) g_release.emplace_back(was, a_now + kReleaseAfter);
        }

        // The game's bodies back in the compounds we changed.
        void Restore(const char* a_why, float a_now)
        {
            for (int i = 0; i < 2; ++i) {
                Slot& slot = g_slots[i];
                if (slot.original) {
                    auto** const field = BodyField(slot.compound);
                    if (field && *field == slot.ours) Put(i, slot.original, a_now);
                    else g_release.emplace_back(slot.original, a_now + kReleaseAfter);   // not ours to put back: our reference goes
                }
                slot = {};
            }
            REX::INFO("physics: the player's controller has the game's bodies back: {} ([Physics] fPlayerRadiusUnits)", a_why);
            g_applied = 0;
        }

        void Apply(RE::bhkCharacterController* a_c, float a_reach, float a_units, bool a_armor, float a_now)
        {
            for (int i = 0; i < 2; ++i) {
                Slot& slot = g_slots[i];
                const auto* const compound = reinterpret_cast<const std::uint8_t*>(a_c->shapes[i].get());
                if (compound != slot.compound) {   // a new compound: its body is the game's
                    if (slot.original) g_release.emplace_back(slot.original, a_now + kReleaseAfter);
                    slot = {};
                    slot.compound = compound;
                }
                auto** const field = BodyField(compound);
                if (!field || !*field) {
                    REX::INFO("physics: the player's controller's shape {} isn't a compound with a body ([Physics] fPlayerRadiusUnits)", i);
                    continue;
                }
                if (*field != slot.ours) slot.ours = nullptr;
                RE::hknpShape* const source = slot.ours ? slot.original : *field;
                std::string how;
                RE::hknpShape* const made = Narrower(source, a_reach, how);
                if (!made) {
                    slot.failed = source;
                    REX::INFO("physics: the player's controller's body {} is a shape this can't narrow (vtable {:#x}) ([Physics] fPlayerRadiusUnits)", i, VtableOf(source));
                    continue;
                }
                slot.failed = nullptr;
                if (source != slot.original) {   // set aside only once our copy goes in: the compound's reference is ours from then, not before
                    if (slot.original) g_release.emplace_back(slot.original, a_now + kReleaseAfter);
                    slot.original = source;
                }
                Put(i, made, a_now);
                slot.ours = made;
                REX::INFO("physics: the player's controller's body {} ({}) made {:.1f} units across its middle{}: {} ([Physics] fPlayerRadiusUnits)", i,
                    i == static_cast<int>(a_c->shapeType.underlying()) ? "in use" : "not in use", a_units, a_armor ? ", in power armor" : "", how);
            }
            g_applied = a_reach;
        }
    }

    void Update()
    {
        const auto& s = GetSettings();
        const float now = Now();
        std::erase_if(g_release, [&](const auto& a_r) {
            if (now < a_r.second) return false;
            RemoveReference(a_r.first);
            return true;
        });
        auto* const player = RE::PlayerCharacter::GetSingleton();
        auto* const c = PlayerController(player);
        if (c != g_controller) {
            // The controller went (a load, the armor), its compounds with it: the game's bodies we kept are released.
            for (auto& slot : g_slots) {
                if (slot.original) g_release.emplace_back(slot.original, now + kReleaseAfter);
                slot = {};
            }
            g_applied = 0;
            g_controller = c;
            if (c && s.physicsLog)
                REX::INFO("physics: the player's controller is new: radius {:.3f} m ({:.1f} units), height {:.3f} m, shape {} ([Physics] fPlayerRadiusUnits)", c->radius,
                    c->radius / kHavokPerUnit, c->height, static_cast<int>(c->shapeType.underlying()));
        }
        if (!c) return;
        const bool armor = RE::PowerArmor::ActorInPowerArmor(*player);
        const float units = armor ? s.physicsPlayerRadiusPowerArmor : s.physicsPlayerRadius;
        const float reach = units > 0 ? units * kHavokPerUnit : 0;
        if (reach <= 0) {
            if (g_applied > 0) Restore(armor ? "fPlayerRadiusUnitsPowerArmor is 0" : "fPlayerRadiusUnits is 0", now);
            return;
        }
        // Again when the setting changes, or the game has put a body of its own back (a compound rebuilt, or its body replaced).
        bool again = std::fabs(reach - g_applied) > 1e-5f;
        for (int i = 0; i < 2 && !again; ++i) {
            const auto* const compound = reinterpret_cast<const std::uint8_t*>(c->shapes[i].get());
            auto** const field = BodyField(compound);
            if (compound != g_slots[i].compound || (field && *field != g_slots[i].ours && *field != g_slots[i].failed)) again = true;
        }
        if (!again || now - g_failedAt < 5) return;
        Apply(c, reach, units, armor, now);
        if (!g_slots[0].ours && !g_slots[1].ours) g_failedAt = now;
    }
}
