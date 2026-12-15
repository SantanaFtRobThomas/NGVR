// Grab.cpp - grip picks up a loose thing near the hand, and letting go throws it, or puts it away behind the shoulder. See HANDOFF, "Grabbing".
//
// The thing stays the dynamic body it is, and each frame it's given the velocity that takes it to where the hand wants it. So it still stops at
// walls and still pushes what it meets, which a keyframed body wouldn't. ROCK (GPL-3.0-only, Bruno Catani) holds things with a motor constraint on a
// proxy body; nothing of that is used here. The offsets into hknpMotion are as ROCK reads them from the FO4VR binary's reflection table; this
// game's own code gives the stride of 0x80 (0x141872c40), and each is checked in a running game by what it reads.
#include "Grab.h"
#include "Aggression.h"
#include "HeldWalk.h"
#include "Forever.h"
#include "MenuRef.h"

#include "CallSite.h"
#include "Camera.h"
#include "HavokUtil.h"
#include "Config.h"
#include "Throw.h"
#include "GrabLogic.h"
#include "HandLogic.h"
#include "Input.h"
#include "Hands.h"
#include "HeldPoseLogic.h"
#include "HiggsLogic.h"
#include "Highlight.h"
#include "Holotape.h"
#include "Physics.h"
#include "Headset.h"
#include "Rays.h"
#include "PlanckLogic.h"
#include "SoftBody.h"
#include "Melee.h"
#include "MeleeLogic.h"
#include "Reload.h"
#include "ReloadLogic.h"
#include "ShapeLogic.h"
#include "ThrowLogic.h"
#include "BoneTree.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <deque>
#include <fstream>
#include <map>
#include <optional>

namespace ngvr::grab
{
    namespace
    {
        namespace m = math;

        constexpr float         kHavokPerUnit = havok::kPerUnit;
        constexpr std::uint32_t kNoBody = 0x7FFFFFFF;

        // hknpMotion
        constexpr std::ptrdiff_t kMotionCentre = 0x00;        // xyz in the world, w a mass factor
        constexpr std::ptrdiff_t kMotionInverseMass = 0x26;   // an hkHalf, the last of four after the inverse inertia at 0x20
        constexpr std::ptrdiff_t kMotionProperties = 0x38;    // a preset in its low byte
        constexpr std::ptrdiff_t kMotionLinear = 0x40;        // its velocity, Havok's metres a second
        constexpr std::ptrdiff_t kMotionAngular = 0x50;       // its spin, radians a second (ROCK's offsets, as above)

        using Preset = RE::hknpMotionPropertiesId::Preset;

        RE::hknpBSWorld* WorldOfPlayer() { return havok::PlayerWorld(); }

        using havok::IdOf;
        using havok::ToHk;
        RE::hknpBody* BodyOf(RE::hknpWorld* a_world, std::uint32_t a_id) { return havok::BodyAt(a_world, a_id); }



        Xform InHavok(Xform a_x) { a_x.t = m::Scale(a_x.t, kHavokPerUnit); return a_x; }
        Xform InUnits(Xform a_x) { a_x.t = m::Scale(a_x.t, 1.0f / kHavokPerUnit); return a_x; }

        Xform XformOf(const RE::hknpBody& a_body)
        {
            const auto& t = a_body.m_transform;
            Xform out;
            out.r = m::FromColumns(
                { t.m_rotation.m_col[0][0], t.m_rotation.m_col[0][1], t.m_rotation.m_col[0][2] },
                { t.m_rotation.m_col[1][0], t.m_rotation.m_col[1][1], t.m_rotation.m_col[1][2] },
                { t.m_rotation.m_col[2][0], t.m_rotation.m_col[2][1], t.m_rotation.m_col[2][2] });
            out.t = { t.m_translation[0], t.m_translation[1], t.m_translation[2] };
            return out;
        }

        const std::byte* MotionOf(RE::hknpBSWorld* a_world, const RE::hknpBody& a_body)
        {
            return reinterpret_cast<const std::byte*>(a_world->AccessMotion(a_body.m_motionId));
        }

        m::Vec3 CentreOf(const std::byte* a_motion)
        {
            const auto* const f = reinterpret_cast<const float*>(a_motion + kMotionCentre);
            return { f[0], f[1], f[2] };
        }

        std::uint32_t PresetOf(const std::byte* a_motion)
        {
            return *reinterpret_cast<const std::uint16_t*>(a_motion + kMotionProperties) & 0xFFu;
        }

        // There are more presets than CommonLib names: loose clutter here is 5. What isn't static and isn't one of these two is moving already.
        bool IsAsleep(std::uint32_t a_preset)
        {
            return a_preset == std::to_underlying(Preset::kKeyframed) || a_preset == std::to_underlying(Preset::kFrozen);
        }

        // In kilograms, as Havok has it: a teddy bear reads 1, a 36-unit box 45. Something with no inverse mass is reported as too heavy to lift.
        m::Vec3 VelocityOf(const std::byte* a_motion)
        {
            const auto* const f = reinterpret_cast<const float*>(a_motion + kMotionLinear);
            return { f[0], f[1], f[2] };
        }

        float MassOf(const std::byte* a_motion)
        {
            const float inverse = FromHalf(*reinterpret_cast<const std::int16_t*>(a_motion + kMotionInverseMass));
            return inverse > 1e-6f ? 1.0f / inverse : 1e9f;
        }

        // What can be carried off, so that what isn't moving yet may be woken: things that can go in a pocket. Anything else already has to be dynamic.
        bool Pocketable(RE::TESBoundObject* a_base)
        {
            switch (a_base->GetFormType()) {
            case RE::ENUM_FORM_ID::kMISC: case RE::ENUM_FORM_ID::kWEAP: case RE::ENUM_FORM_ID::kARMO: case RE::ENUM_FORM_ID::kALCH:
            case RE::ENUM_FORM_ID::kAMMO: case RE::ENUM_FORM_ID::kBOOK: case RE::ENUM_FORM_ID::kKEYM: case RE::ENUM_FORM_ID::kNOTE:
                return true;
            default:
                return false;
            }
        }

        // The collision object nearest the top of what the thing's made of.
        RE::bhkNPCollisionObject* CollisionOf(RE::NiAVObject* a_object, int a_depth)
        {
            if (!a_object) return nullptr;
            if (auto* const own = a_object->collisionObject.get()) {
                if (auto* const np = netimmerse_cast<RE::bhkNPCollisionObject*>(own)) return np;
            }
            if (a_depth <= 0) return nullptr;
            if (auto* const node = a_object->IsNode()) {
                for (auto& child : node->children) {
                    if (auto* const found = CollisionOf(child.get(), a_depth - 1)) return found;
                }
            }
            return nullptr;
        }

        // What a reference's body is in this world, or none.
        std::uint32_t BodyIdOf(RE::hknpWorld* a_world, RE::TESObjectREFR* a_ref, RE::bhkNPCollisionObject** a_collision = nullptr)
        {
            auto* const collision = CollisionOf(a_ref->Get3D(), 4);
            if (!collision) return kNoBody;
            // A body id is only a slot of its own world, and another cell's reference can be in another: bhkPhysicsSystem +0x18 is its hknpPhysicsSystem, whose +0x18 is the world (0x141883ec0).
            const auto* const system = reinterpret_cast<const std::byte*>(collision->system.get());
            if (!system) return kNoBody;
            const auto* const instance = *reinterpret_cast<const std::byte* const*>(system + 0x18);
            if (!instance || *reinterpret_cast<RE::hknpWorld* const*>(instance + 0x18) != a_world) return kNoBody;
            RE::hknpBodyId id;
            collision->GetBodyId(id);
            if (id.m_value == kNoBody || BodyOf(a_world, id.m_value)->m_id.m_value != id.m_value) return kNoBody;
            if (a_collision) *a_collision = collision;
            return id.m_value;
        }

        // Its reference is held while the candidate lives, a frame at most: the list it came from is gone by then (LooseAbout).
        struct Candidate
        {
            RE::NiPointer<RE::TESObjectREFR> ref;
            std::uint32_t      body = kNoBody;
            float              gap = 1e9f;   // units
            bool               pulled = false;
            m::Vec3            point{};      // [Grab] bBodies: the point on the part to hold, in Havok's metres
            const char*        part = "";    // and its bone's name
        };

        // What's about, from the scene alone. This runs under each cell's lock and the world has a lock of its own, which a cell being attached may hold while it wants the
        // cell's: so nothing in the callback touches the world. A coc into Vault 81 hung once before this was split.
        struct Found
        {
            RE::NiPointer<RE::TESObjectREFR> ref;
            std::uint32_t                    body = kNoBody;
        };

        // The list is the caller's, gone when its loop ends. It was a static, cleared at the next call, so it kept its references
        // between frames, and the last ones until NGVR.dll unloaded: after the game's own exit had torn the world down, where letting
        // them go raised the runtime's error box and the exit hung (batch-652 to 654, Diamond City, loose things in reach).
        std::vector<Found> LooseAbout(RE::hknpBSWorld* a_world, const m::Vec3& a_at, float a_radius, const m::Vec3* a_from = nullptr, const m::Vec3* a_along = nullptr, float a_roughly = -1,
            float a_offLine = 0)
        {
            std::vector<Found> found;
            found.reserve(16);
            auto* const tes = RE::TES::GetSingleton();
            if (!tes) return found;
            tes->ForEachReferenceInRange(RE::NiPoint3{ a_at.x, a_at.y, a_at.z }, a_radius, [&](RE::TESObjectREFR* a_ref) {
                const auto next = RE::BSContainer::ForEachResult::kContinue;
                if (!a_ref || a_ref->IsActor() || a_ref->IsDeleted() || a_ref->IsDisabled() || !a_ref->GetObjectReference()) return next;
                if (throwing::JustThrown(a_ref)) return next;
                if (a_from) {
                    const m::Vec3 at{ a_ref->data.location.x, a_ref->data.location.y, a_ref->data.location.z };
                    const bool near = a_offLine > 0 && PullOffLine(*a_from, *a_along, at, a_radius * 1.2f, 2.0f, a_offLine) >= 0;
                    if (!near && Pointing(*a_from, *a_along, at, a_radius * 1.2f) < a_roughly) return next;
                }
                const std::uint32_t id = BodyIdOf(a_world, a_ref);
                if (id != kNoBody) found.push_back({ RE::NiPointer<RE::TESObjectREFR>{ a_ref }, id });
                return next;
            });
            return found;
        }

        // Whether a loose thing can be taken. Actors have already stayed out of it, dead or alive.
        bool Takeable(RE::hknpBSWorld* a_world, const Found& a_found)
        {
            const auto* const motion = MotionOf(a_world, *BodyOf(a_world, a_found.body));
            const std::uint32_t preset = PresetOf(motion);
            if (preset == std::to_underlying(Preset::kStatic) || (IsAsleep(preset) && !Pocketable(a_found.ref->GetObjectReference()))) return false;
            return MassOf(motion) <= GetSettings().grabMostKg;
        }

        // What the hand points at: nearest the line, with nothing solid in the way. Nearest its way (the angle), or with [Grab]
        // fPullRadiusUnits, nearest the line itself.
        Candidate Pointed(RE::hknpBSWorld* a_world, const m::Vec3& a_from, const m::Vec3& a_along, bool a_say)
        {
            const auto& s = GetSettings();
            Candidate best;
            const float least = std::cos(s.grabPullDegrees * 0.017453292f);
            const float roughly = std::cos(std::min(s.grabPullDegrees * 2.5f + 4.0f, 80.0f) * 0.017453292f);   // an object's origin isn't quite its centre
            const bool byLine = s.grabPullRadius > 0;
            float nearest = byLine ? -1e30f : least;
            m::Vec3 centre{};
            float radius = 0;
            for (const auto& found : LooseAbout(a_world, a_from, s.grabPullReach, &a_from, &a_along, roughly, byLine ? s.grabPullRadius * 1.5f + 20.0f : 0.0f)) {
                if (!Takeable(a_world, found)) continue;
                const auto& body = *BodyOf(a_world, found.body);
                const m::Vec3 at = m::Scale(CentreOf(MotionOf(a_world, body)), 1.0f / kHavokPerUnit);
                const float off = PullOffLine(a_from, a_along, at, s.grabPullReach, least, s.grabPullRadius);
                if (off < 0) continue;
                const float how = byLine ? -off : Pointing(a_from, a_along, at, s.grabPullReach);
                if (how <= nearest) continue;
                nearest = how;
                best = { found.ref.get(), found.body, m::Length(m::Sub(at, a_from)), true };
                centre = at;
                radius = FromHalf(body.m_radiusOfComCenteredBoundingSphere.m_value) / kHavokPerUnit;
            }
            if (best.ref) {
                // It's in the way of itself, if a ray can see it: what counts is something stopping the ray well short of the thing.
                const auto hit = rays::Cast(a_from, centre, rays::kSight);
                const bool blocked = hit.hit && m::Length(m::Sub(hit.point, centre)) > radius + 4.0f;
                const float cosine = std::clamp(Pointing(a_from, a_along, centre, s.grabPullReach * 2.0f), -1.0f, 1.0f);
                if (a_say) REX::INFO("grab: pointing from ({:.0f} {:.0f} {:.0f}) along ({:.2f} {:.2f} {:.2f}): {:08X} is {:.1f} degrees off, {:.1f} units off the line{}", a_from.x, a_from.y, a_from.z, a_along.x, a_along.y,
                    a_along.z, best.ref->GetFormID(), std::acos(cosine) * 57.29578f, std::sqrt(std::max(0.0f, 1.0f - cosine * cosine)) * best.gap, blocked ? ", with something in the way" : "");
                if (blocked) best = {};
            }
            else if (a_say) REX::INFO("grab: pointing from ({:.0f} {:.0f} {:.0f}) along ({:.2f} {:.2f} {:.2f}): nothing there", a_from.x, a_from.y, a_from.z, a_along.x, a_along.y, a_along.z);
            return best;
        }

        Candidate Nearest(RE::hknpBSWorld* a_world, const m::Vec3& a_palm, bool a_say = false)
        {
            const auto& s = GetSettings();
            Candidate best;
            int seen = 0, near = 0;
            const m::Vec3 palm = m::Scale(a_palm, kHavokPerUnit);
            for (const auto& found : LooseAbout(a_world, a_palm, s.grabReach + s.grabSearchMargin)) {
                const auto& body = *BodyOf(a_world, found.body);
                const auto* const motion = MotionOf(a_world, body);
                if (a_say && s.grabLog) {
                    auto* const base = found.ref->GetObjectReference();
                    REX::INFO("grab: {:08X} base {:08X} type {}: body {} preset {} {:.3f} kg, radius {:.1f} units", found.ref->GetFormID(), base->GetFormID(), static_cast<int>(base->GetFormType()), found.body, PresetOf(motion), MassOf(motion), FromHalf(body.m_radiusOfComCenteredBoundingSphere.m_value) / kHavokPerUnit);
                }
                if (!Takeable(a_world, found)) continue;
                ++seen;
                const float gap = Gap(palm, CentreOf(motion), FromHalf(body.m_radiusOfComCenteredBoundingSphere.m_value)) / kHavokPerUnit;
                if (gap > s.grabReach) continue;
                ++near;
                if (gap < best.gap) best = { found.ref.get(), found.body, gap };
            }
            if (a_say) REX::INFO("grab: a press at ({:.0f} {:.0f} {:.0f}): {} loose things about, {} in reach", a_palm.x, a_palm.y, a_palm.z, seen, near);
            return best;
        }

        // [Grab] bGroupWholeModel: another body of a held or flicked thing's model, given the player's group with it, and what it had.
        struct Sibling
        {
            std::uint32_t        body = kNoBody;
            const RE::hknpShape* shape = nullptr;
            std::uint32_t        filter = 0, ourFilter = 0;
        };

        struct Held
        {
            RE::ObjectRefHandle ref;
            std::uint32_t       body = kNoBody;
            const RE::hknpShape* shape = nullptr;
            std::uint32_t       filter = 0;      // what it had before it was ours
            std::uint32_t       ourFilter = 0;
            std::vector<Sibling> siblings;       // [Grab] bGroupWholeModel: its model's other bodies, ours with it
            Xform               inHand;          // in Havok's metres
            Recent              recent;
            m::Vec3             spin;
            m::Vec3             palm;            // the palm last frame, Havok's metres, for the throw's spin
            float               tooFarFor = 0;
            bool                pulling = false;
            bool                catching = false;   // the pull is iPullMode 3's catch, the last stretch in fPullCatchSeconds
            float               arrivedAt = -1;     // when a pull reached the hand ([Grab] bPullForgetsSpeed)
            float               pullLeft = 0;
            bool                arc = false;     // pulled by a flick (iPullMode 2): along an arc from where it was, in Havok's metres
            m::Vec3             arcFrom;
            float               arcFor = 0, arcSeconds = 0, arcHeight = 0;
            // A pulled thing's long side, in its own axes, when it has one; and with bPullPresents, its turn in the hand from as it was to
            // presented, over pullSeconds of the pull.
            bool                hasLong = false, presenting = false;
            m::Vec3             longSide, inside;
            m::Mat3             presentFrom, presentTo;
            m::Vec3             palmAt;          // where its centre of mass is brought, in the hand, in Havok's metres; bPullSeats moves it off the palm
            float               pullFor = 0, pullSeconds = 0;
            float               pullSpeed = 0;   // the pull's top speed, Havok's metres a second (bPullTimeByDistance sets it from the time)
            // [Grab] bSavedHolds: its base form's key and name, and the way over to its saved hold, from easeFrom to easeTo in the hand.
            std::string         key, name;
            bool                easing = false;
            const char*         easeTo_ = "its saved hold";   // what it's going over to, for the log
            Xform               easeFrom, easeTo;
            float               easeFor = 0, easeSeconds = 0;
            // After its hold is adjusted, it stays in the hand with the grip let go, till the grip is pressed again; then it's held as ever.
            bool                sticky = false;
            // bMouthUse: how long it's been at the mouth, and its middle against the mouth last frame, for how fast it moves against it.
            float               mouthFor = 0;
            bool                mouthHad = false, atMouth = false;
            m::Vec3             mouthLast;
            // bAidInjects: how long an injector's been against the body, the part it's against, and whether the parts were logged.
            float               aidFor = 0;
            const char*         aidPart = nullptr;
            bool                aidSaid = false;
            bool                drawTold = false;   // told to draw a weapon to use it (NeedsDrawn)
            // bFingersClose: its model's bounds and their frame on the body, in units, as it was taken.
            bool                modelKnown = false;
            Xform               modelInBody;
            m::Vec3             modelLo, modelHi;
            std::vector<m::Vec3> modelPoints;   // [Grab] bSeatByMesh, bTakeDrawsIn: its shapes' points on the model's frame, as many as kMostPoints
            // bCarryContents: the linear velocity Drive gave it last frame, in Havok's metres a second, and its change this frame, in units a second.
            bool                driven = false;
            m::Vec3             drivenLinear, drivenChange;
            float               drivenAt = -1;   // when drivenChange was had: it's passed on only that frame
            bool Any() const { return body != kNoBody; }
        };

        // [Grab] bSavedHolds: the saved holds, by base form, as NGVR-Holds.ini has them, and what each is called.
        std::map<std::string, hands::HoldSet>  g_objectHolds;
        std::map<std::string, std::string>     g_objectNames;
        bool                                   g_objectHoldsRead = false;

        // The adjust mode's hold, while it's adjusted: the hand, the body, its hold before, the grip it's shown in now.
        struct Adjust
        {
            bool          active = false;
            int           side = -1;
            std::uint32_t body = kNoBody;
            Xform         before;
            hands::Grip   grip;
        };
        Adjust                 g_adjust;
        std::atomic<int>       g_holdingSide{ -1 };

        // bTwoHands: both hands on one thing. The first hand to hold it drives it, to where the two holds together put it; the second only says
        // where it is, and lets go if it's pulled off its place.
        struct TwoHeld
        {
            bool  on = false;
            int   first = -1;
            bool  known = false;
            Xform target;   // where the first hand last sent it, in Havok's metres
        };
        TwoHeld                g_two;
        constexpr float        kTwoPlacesLeast = 2;   // units: grab places nearer than this make no line, and the first hand's hold is all

        // bFingersClose: each held thing's bounds in its hand, for the fingers on the render thread.
        struct FingerBoxNow { bool on = false; Xform inHand; m::Vec3 lo, hi; };
        std::mutex             g_fingerBoxMutex;
        FingerBoxNow           g_fingerBox[2];

        std::filesystem::path HoldsFile() { return PluginFile(L"NGVR-Holds.ini"); }

        // A line on the HUD, as Hands.cpp's TellPlayer puts one, and in the log.
        void Tell(std::string a_text)
        {
            REX::INFO("grab: {}", a_text);
            if (auto* task = F4SE::GetTaskInterface()) task->AddUITask([text = std::move(a_text)] { RE::SendHUDMessage::ShowHUDMessage(text.c_str(), nullptr, false, false); });
        }

        void ReadObjectHolds()
        {
            if (g_objectHoldsRead) return;
            g_objectHoldsRead = true;
            std::ifstream in(HoldsFile(), std::ios::binary);
            if (!in) return;
            const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            g_objectHolds = hands::ObjectHoldsFromText(text, g_objectNames);
            REX::INFO("grab: {} saved holds in NGVR-Holds.ini", g_objectHolds.size());
        }

        bool WriteObjectHolds()
        {
            const auto path = HoldsFile();
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            if (!out) { REX::WARN("grab: can't write {}", path.string()); return false; }
            out << hands::ObjectHoldsText(g_objectHolds, g_objectNames);
            return static_cast<bool>(out);
        }

        // A base form's key in NGVR-Holds.ini, plugin|id as a weapon's is in NGVR-Weapons.ini, and what it's called.
        std::string KeyOf(RE::TESForm* a_base, std::string& a_name)
        {
            auto key = hands::FormKey(a_base);
            if (!key.empty()) a_name = std::string(RE::TESFullName::GetFullName(*a_base));
            return key;
        }

        // A hold kept as a grip in the hand's controller's axes, as the hand's hold of the body's origin in Havok's metres, and back.
        Xform InHandOf(int a_side, const hands::Grip& a_grip)
        {
            const hands::GripHold h = hands::HoldFromGrip(hands::ControllerAxesInHand(a_side), a_grip);
            Xform x;
            x.r = h.r;
            x.t = m::Scale(h.t, kHavokPerUnit);
            return x;
        }
        hands::Grip GripOf(int a_side, const Xform& a_inHand)
        {
            return hands::GripFromHold(hands::ControllerAxesInHand(a_side), { a_inHand.r, m::Scale(a_inHand.t, 1.0f / kHavokPerUnit) });
        }

        // iPullMode 2: what a press locked onto, waiting for the flick. The hand's places are in tracking space, in metres.
        struct Locked
        {
            RE::ObjectRefHandle ref;
            std::uint32_t       body = kNoBody;
            std::uint32_t       form = 0;
            float               gap = 0;
            float               fastest = -1e9f;   // the fastest toward the head while locked, for the log
            float               fastestUp = -1e9f; // and up
            float               fastestAway = -1e9f;   // and away from the thing
            Recent              hand;
            bool Any() const { return body != kNoBody; }
        };

        // iPullMode 3: what a flick sent flying at a hand, on its own, as Alyx's gravity gloves do. HIGGS's pull is the idea (its
        // State::Pulled, widePullGrabRadius and triggerPressedLeewayTime in src/hand.cpp, GPL-3.0): given the velocity that brings it to the
        // palm, then flying under gravity, the grip or no, and a press with a hand near it catches it.
        struct Launched
        {
            RE::ObjectRefHandle ref;
            std::uint32_t       body = kNoBody;
            std::uint32_t       form = 0;
            float               at = 0;           // when it was flicked
            float               seconds = 0;      // its flight to the palm
            m::Vec3             target{};         // where it's aimed, in Havok's metres
            float               closest = 1e9f;   // the nearest it's come to the flicking hand's palm, units, and when after the flick
            float               closestAt = 0;
            bool Any() const { return body != kNoBody; }
        };

        // A thing just let go keeps out of the player's way for a moment, so that it doesn't start inside the hand and get batted away.
        struct Leaving
        {
            std::uint32_t        body = kNoBody;
            const RE::hknpShape* shape = nullptr;
            std::uint32_t        filter = 0, ourFilter = 0;
            float                until = 0;
            bool                 letGo = false;   // let go from the hand, not flicked or pulled (those fly at the player: fLeaveClearUnits isn't theirs)
        };

        std::mutex             g_mutex;   // Update can run on the load thread, as can the messages below
        bool                   g_loading = false;
        RE::hkRefPtr<RE::hknpBSWorld>& g_world = Forever<RE::hkRefPtr<RE::hknpBSWorld>>();   // held by reference, so its bodies can still be seen to after the player's left it
        Held                   g_held[2];
        Locked                 g_locked[2];
        // [Grab] bOutOfFurniture: someone a press found held by its furniture, freed by the game's quick stop, and taken while the grip
        // stays held, up to fOutOfFurnitureSeconds.
        struct OutOf
        {
            RE::ObjectRefHandle ref;
            std::uint32_t       form = 0;
            float               at = 0;
        };
        OutOf                  g_outOf[2];
        Launched               g_launched[2];   // by the hand that flicked
        float                  g_pressAt[2]{ -1e9f, -1e9f };   // when each grip was last pressed, for fPullCatchLeewaySeconds
        std::vector<Leaving>   g_leaving;
        // [Grab] bKeepUpWithPlayer: the player's own movement, in units (bCarryContents logs it). More than this in a frame is a jump (a door, setpos).
        PlayerMotion           g_player;
        constexpr float        kPlayerJumpUnits = 150;
        constexpr std::size_t  kMostCarried = 8;

        // [Grab] bThrownNoise: a thing let go, watched for its landing. Its velocity and centre are last frame's, in Havok's metres.
        struct Landing
        {
            RE::ObjectRefHandle  ref;
            std::uint32_t        body = kNoBody;
            const RE::hknpShape* shape = nullptr;
            std::uint32_t        layer = 0;      // its own, for the ray to what it lands on
            float                kg = 0;
            float                size = 0;       // units, half its model's bounds across
            m::Vec3              v, at;
            float                from = 0, until = 0, quietUntil = 0;   // from: the let-go
            bool                 hurt = false;   // [Grab] bThrownHurts: it's hit someone, by this or by the game's own
            bool                 pushed = false; // [Grab] bThrownPushes: it's pushed someone's body part
            bool                 byWeight = false;   // [Grab] bThrownByWeight: it hurts by its weight, the player's Strength and the share paid
            float                weight = 0, strength = grab::kThrowStrength, paid = 1;
        };
        std::vector<Landing>   g_landing;

        // [Grab] bThrownByWeight: the game's own physics damage (the character controller's collision handler, 2230727, its damage by mass and
        // speed, 2208698) leaves a weighed throw to this. The handler's mass of the thing (2277946, from its collision object) is 0 for one in
        // flight, under fPhysicsDamage1Mass, so the game's damage is 0 and it makes no hit. Without it the typewriter (70 kg to Havok, 5
        // pounds) hit the raider eight times in 20 ms for 5.5 each beside the weight's 12.5 (twt3). The handler runs on Havok's threads.
        std::array<std::atomic<const void*>, 8> g_weighed{};
        std::atomic<int>       g_weighedHeld{ 0 };   // its hits held off, for the log
        using PhysicsMass_t = float(const void*);
        REL::THook<PhysicsMass_t>* g_massHook = nullptr;
        bool                   g_massHookOn = false;

        float HookedPhysicsMass(const void* a_collision)
        {
            const float mass = (*g_massHook)(a_collision);
            if (a_collision)
                for (const auto& weighed : g_weighed)
                    if (weighed.load(std::memory_order_relaxed) == a_collision) {
                        g_weighedHeld.fetch_add(1, std::memory_order_relaxed);
                        return 0.0f;
                    }
            return mass;
        }

        void PublishWeighed()
        {
            std::size_t n = 0;
            for (const auto& l : g_landing) {
                if (!l.byWeight || n == g_weighed.size()) continue;
                const auto ref = l.ref.get();
                if (auto* const collision = ref ? CollisionOf(ref->Get3D(), 4) : nullptr) g_weighed[n++] = collision;
            }
            for (; n < g_weighed.size(); ++n) g_weighed[n] = nullptr;
        }

        // [Grab] bThrownBreaks, for the log: what was damaged, looked at again a second later.
        struct Damaged { RE::ObjectRefHandle ref; float at = 0; const void* model = nullptr; float damage = 0; };
        std::vector<Damaged>   g_damaged;
        std::atomic<bool>      g_owns[2]{ false, false };
        std::atomic<bool>      g_ownsTrigger[2]{ false, false };   // bTriggerEquips
        bool                   g_triggerWas[2]{ false, false };
        bool                   g_triggerKept[2]{ false, false };     // the press that equipped, kept from the game till it's let go
        struct EquipCheck { RE::TESBoundObject* base = nullptr; float at = 0; int side = -1; bool use = false; std::uint32_t carried = 0; float health = -1; };

        // The player's health now and at most, for the log of a use: a Stimpak's is what it's for. -1 when it can't be read.
        float HealthOf(RE::PlayerCharacter* a_me, bool a_most = false)
        {
            auto* const avs = RE::ActorValue::GetSingleton();
            if (!a_me || !avs || !avs->health) return -1;
            return a_most ? a_me->GetPermanentActorValue(*avs->health) : a_me->GetActorValue(*avs->health);
        }
        EquipCheck             g_equipCheck;                        // read back a moment after an equip, for the log
        bool                   g_wasDown[2]{ false, false };
        bool                   g_inReach[2]{ false, false };
        bool                   g_atStash[2]{ false, false };   // held behind the shoulder, where letting go puts it away
        std::mutex             g_markMutex;   // the marker's, read on the render thread
        bool                   g_marked[2]{ false, false };
        bool                   g_markPulled[2]{ false, false };   // what's marked would be pulled, not taken from reach
        float                  g_hint[2]{ 0, 0 };                 // [Grab] bFingerHint: the curl the fingers are given, read on the render thread
        m::Vec3                g_markAt[2];
        RE::ObjectRefHandle    g_markRef[2];  // what's marked, for [Grab] bHighlight; on the update thread only

        // What a press would take, for the marker; nothing when a_what has no reference.
        void Mark(RE::hknpBSWorld* a_world, int a_side, const Candidate& a_what)
        {
            m::Vec3 at;
            if (a_what.ref) at = m::Scale(CentreOf(MotionOf(a_world, *BodyOf(a_world, a_what.body))), 1.0f / kHavokPerUnit);
            g_markRef[a_side] = a_what.ref ? a_what.ref->GetHandle() : RE::ObjectRefHandle{};
            std::scoped_lock l(g_markMutex);
            g_marked[a_side] = a_what.ref != nullptr;
            g_markPulled[a_side] = a_what.pulled;
            g_markAt[a_side] = at;
        }
        void Unmark(int a_side)
        {
            g_markRef[a_side] = {};
            std::scoped_lock l(g_markMutex);
            g_marked[a_side] = false;
        }
        int                    g_scan[2]{ 0, 0 };
        Recent                 g_handTrack[2];               // [Grab] bFingerHint: the hand's places in tracking space, for its speed
        float                  g_letAt[2]{ -1, -1 };         // when the hand last let go of what it held; -1 for not since the load
        bool                   g_hinted[2]{ false, false };  // for the log

        // [Grab] fPullLeewaySeconds: what each hand last pointed at, and when.
        struct Seen
        {
            RE::ObjectRefHandle ref;
            std::uint32_t       body = kNoBody;
            float               at = -1e9f;
        };
        Seen g_seen[2];

        float Clock()
        {
            static const auto s_start = std::chrono::steady_clock::now();
            return std::chrono::duration<float>(std::chrono::steady_clock::now() - s_start).count();
        }

        // What a press would take: what's in reach, or else what the hand points at: along the controller, or with [Grab] sPullFrom=palm,
        // out of the palm. With fPullLeewaySeconds, what it pointed at a moment ago, if it points at nothing now.
        Candidate LookFor(RE::hknpBSWorld* a_world, int a_side, const m::Vec3& a_palm, const Xform& a_hand, bool a_say)
        {
            const auto& s = GetSettings();
            Candidate what = Nearest(a_world, a_palm, a_say);
            if (what.ref || !s.grabPull) return what;
            m::Vec3 from, along;
            if (s.grabPullFromPalm) {
                from = a_palm;
                // [Grab] fPullPalmTiltDegrees: turned toward the fingertips, the hand bone's x (the user, 2026-11-17: "I have to tilt my
                // wrist further back than I want to").
                const float tilt = s.grabPullPalmTilt * 0.017453292f;
                along = m::Normalized(m::Mul(a_hand.r, m::Add(m::Scale(PalmNormal(a_side), std::cos(tilt)), m::Vec3{ std::sin(tilt), 0, 0 })));
                if (a_say && s.grabLog) {
                    const auto fingers = m::Normalized(m::Mul(a_hand.r, m::Vec3{ 1, 0, 0 }));
                    const auto facing = m::Normalized(m::Mul(a_hand.r, PalmNormal(a_side)));
                    REX::INFO("grab: the palm faces ({:.2f} {:.2f} {:.2f}), the fingers ({:.2f} {:.2f} {:.2f}); its line {:.0f} degrees toward them ([Grab] fPullPalmTiltDegrees)",
                        facing.x, facing.y, facing.z, fingers.x, fingers.y, fingers.z, s.grabPullPalmTilt);
                }
            } else if (!hands::WorldPointing(a_side, from, along)) {
                return what;
            }
            const Candidate pointed = Pointed(a_world, from, along, a_say);
            const float now = Clock();
            auto& seen = g_seen[a_side];
            if (pointed.ref) {
                seen = { pointed.ref->GetHandle(), pointed.body, now };
                return pointed;
            }
            if (s.grabPullLeeway <= 0 || now - seen.at > s.grabPullLeeway || seen.body == kNoBody) return pointed;
            const auto ref = seen.ref.get();
            if (!ref || BodyIdOf(a_world, ref.get()) != seen.body || !Takeable(a_world, Found{ ref, seen.body })) return pointed;
            const auto& body = *BodyOf(a_world, seen.body);
            const m::Vec3 at = m::Scale(CentreOf(MotionOf(a_world, body)), 1.0f / kHavokPerUnit);
            const auto hit = rays::Cast(from, at, rays::kSight);
            const float radius = FromHalf(body.m_radiusOfComCenteredBoundingSphere.m_value) / kHavokPerUnit;
            if (hit.hit && m::Length(m::Sub(hit.point, at)) > radius + 4.0f) return pointed;
            if (a_say) REX::INFO("grab: hand {} still has {:08X}, pointed at {:.2f} s ago (fPullLeewaySeconds)", a_side, ref->GetFormID(), now - seen.at);
            return { ref.get(), seen.body, m::Length(m::Sub(at, from)), true };
        }

        // The body is still in its slot, as it was when taken: a slot can be given to something else.
        bool StillThere(RE::hknpWorld* a_world, std::uint32_t a_body, const RE::hknpShape* a_shape, std::uint32_t a_filter)
        {
            const auto* const body = BodyOf(a_world, a_body);
            return body->m_id.m_value == a_body && body->m_shape == a_shape && body->m_collisionFilterInfo == a_filter;
        }

        // ---- [Grab] bBodies: a dead body held by a limb, HIGGS's way (docs/HIGGS.md, row 1) ----
        //
        // HIGGS holds a loose thing by moving it, as the hold above does, and an actor or anything with constraints of its own by a constraint
        // from its hand body to the part taken (ShouldUsePhysicsBasedGrab, TransitionHeld): a ragdoll's parts are joined to each other, and
        // moving one by velocity fights the joints. Here: a ball-and-socket from an anchor body of NGVR's own (physics::MakeAnchor, driven to
        // the palm) to the point on the limb nearest the palm; the rest follows by its own joints. HIGGS's design (GPL-3.0), none of its code.
        struct Drag
        {
            RE::ObjectRefHandle  ref;
            std::uint32_t        body = kNoBody;     // the limb's
            const RE::hknpShape* shape = nullptr;    // the slot's still the limb while it has this shape
            physics::Anchor      anchor;
            physics::BallSocket  data;               // the constraint's data, which lives as long as it does
            std::uint32_t        constraint = 0x7FFFFFFF;
            m::Vec3              pivot;              // the held point, in the limb's own frame, Havok's metres
            float                tooFarFor = 0;
            int                  said = 0;
            float                kg = 0;             // the whole body's, every part that can move, for bHeavySlows
            // [Grab] fKnockedPullUnitsPerSecond: a live ragdoll's anchor starts at the part and goes to the palm at that speed.
            bool                 easing = false;
            m::Vec3              easeAt;             // the anchor's place while it eases, game units
            bool                 standing = false;   // [Grab] bStanding: a live one on its feet, its body held solid by SoftBody
            Recent               palm;               // [Grab] bYank: the palm's places while it holds, game units
            Recent               hand;               // and the controller's in tracking space, its own: bYankUndamped's aren't the damped hand's
            std::string          bone;               // [Grab] bStretchLetGo: the bone held, of a live one
            std::string          tripBone;           // [Grab] bFootTrip: the bone held, if it's one of sFootTripBones
            float                stretchSaidAt = -1, stretchMost = 0;   // and bLog's line, and the furthest it's been pulled
            bool                 stretchHasBase = false;                 // and its displacement at the take, as if at the palm
            float                stretchSettleUntil = -1;                // [Grab] fOutOfFurnitureSettleSeconds: till then the take's displacement follows it
            m::Vec3              stretchBase{};
            // [Grab] fYankLookBackSeconds: each frame's speed of the hand in the room and the palm's velocity, the last few tenths of a
            // second, so a pull that's over as the grip opens still counts; and the fastest of the hold, for the log.
            struct Moment { float at = 0, speed = 0; m::Vec3 pull{}; };
            std::deque<Moment>   moments;
            float                fastest = 0;
            bool Any() const { return constraint != 0x7FFFFFFF || anchor.Valid(); }
        };
        Drag g_drag[2];
        melee::Cooldowns g_footTrips;   // [Grab] bFootTrip: by fFootTripCooldownSeconds

        // [Grab] bHeavySlows: the player's speed cut by what's held. HIGGS (UpdateSpeedReduction, ModSpeedMult) and ROCK
        // (applyPlayerSpeedReduction, for FO4) do it the same way: a temporary modifier on SpeedMult, then the carry weight nudged up and back
        // so the game takes the new speed. `applied` is what's on the player now, so each change is the difference and is undone exactly.
        // Neither takes it off for a save; here PreSaveGame and PreLoadGame do. Under g_mutex.
        struct Slow
        {
            float applied = 0;      // percent on the player now
            float start = 0;        // the cut when the last thing was let go, fading from there
            float since = 0;        // seconds since then
            float kg = 0;           // held last frame
            float saidAt = -1;      // when the log last said it
            bool  saving = false;   // PreSaveGame to PostSaveGame: none on the player
        };
        Slow g_slow;

        // The pulse when a_kg is picked up: [Grab] fHapticStrength, or with bHapticByMass HIGGS's from the mass.
        float PickUpStrength(float a_kg)
        {
            const auto& s = GetSettings();
            return s.grabHapticByMass ? higgs::GrabHapticStrength(a_kg, s.grabHapticBase, s.grabHapticPerKg, s.grabHapticExponent) : s.grabHapticStrength;
        }

        float SpeedMultOf(RE::PlayerCharacter* a_me)
        {
            auto* const avs = RE::ActorValue::GetSingleton();
            return a_me && avs && avs->speedMult ? a_me->GetActorValue(*avs->speedMult) : -1;
        }

        // a_why for the log, or empty for none.
        void SetSlow(float a_percent, const std::string& a_why)
        {
            if (std::fabs(a_percent - g_slow.applied) <= 0.001f && (a_percent > 0 || g_slow.applied <= 0)) return;
            auto* const me = RE::PlayerCharacter::GetSingleton();
            auto* const avs = RE::ActorValue::GetSingleton();
            if (!me || !avs || !avs->speedMult || !avs->carryWeight) return;
            const float before = SpeedMultOf(me);
            me->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, *avs->speedMult, g_slow.applied - a_percent);
            me->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, *avs->carryWeight, 0.1f);
            me->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, *avs->carryWeight, -0.1f);
            if (!a_why.empty())
                REX::INFO("grab: speed cut {:.1f} % to {:.1f} % ({}): SpeedMult {:.1f} to {:.1f}", g_slow.applied, a_percent, a_why, before, SpeedMultOf(me));
            g_slow.applied = a_percent;
        }

        // Each frame: what both hands hold, a thing in both hands or a body dragged by both counted once, and the cut from it.
        void UpdateSlow(RE::hknpBSWorld* a_world, float a_now, float a_dt)
        {
            const auto& s = GetSettings();
            float kg = 0;
            if (s.grabHeavySlows) {
                RE::TESObjectREFR* dragged[2]{};
                std::uint32_t      held[2]{ kNoBody, kNoBody };
                for (int side = 0; side < 2; ++side) {
                    if (const auto& drag = g_drag[side]; drag.Any()) {
                        const auto ref = drag.ref.get();
                        dragged[side] = ref.get();
                        if (ref && !(side == 1 && dragged[0] == dragged[1])) kg += drag.kg;
                        continue;
                    }
                    const auto& h = g_held[side];
                    if (!h.Any() || h.pulling || h.body == kNoBody) continue;
                    held[side] = h.body;
                    if (side == 1 && held[0] == held[1]) continue;
                    const float mass = MassOf(MotionOf(a_world, *BodyOf(a_world, h.body)));
                    if (mass < 1e8f) kg += mass;
                }
            }
            const float holding = higgs::HeavySlowPercent(kg, s.grabSlowPerKg, s.grabSlowExponent, s.grabSlowMost);
            float target = holding;
            if (holding > 0) {
                g_slow.start = holding;
                g_slow.since = 0;
            } else if (g_slow.start > 0) {
                g_slow.since += a_dt;
                target = higgs::FadedSlow(g_slow.start, g_slow.since, s.grabSlowFade);
                if (target <= 0) g_slow.start = 0;
            }
            const bool newKg = std::fabs(kg - g_slow.kg) > 0.05f;
            g_slow.kg = kg;
            if (g_slow.saving) return;
            // Every quarter of a percent, so a fade isn't a change each frame; all the way to none, and back on after a save.
            if (!newKg && (target > 0) == (g_slow.applied > 0) && std::fabs(target - g_slow.applied) < 0.25f) return;
            std::string why;
            if (newKg) why = std::format("holding {:.1f} kg", kg);
            else if (target <= 0) why = "faded";
            else if (g_slow.applied <= 0) why = "back after the save";
            else if (s.grabLog && a_now - g_slow.saidAt >= 1) why = std::format("fading, {:.1f} s since let go", g_slow.since);
            if (!why.empty()) g_slow.saidAt = a_now;
            SetSlow(target, why);
        }

        // The constraint goes before its data or the anchor does. a_world is the one they're in, which g_world keeps alive.
        // [Grab] bKnockedStaysDown: a knocked-down NPC a hand holds doesn't get up. PLANCK's preventGetUpWhenRagdollIsGrabbed,
        // resetKnockedDownTimerWhenRagdollIsGrabbed and resetFallStateWhenRagdollIsGrabbed (docs/PLANCK.md row 6), their design; the
        // places are this game's. The knock-state update (2232385) gets an NPC lying in knock state 1 or 3 up when 2230116 says its
        // torso is slow enough (squared speed under 0.025 Havok units), or when its down timer runs out: the middle-high process's float
        // at +0x430 (CommonLib's bleedoutTimer), set from fExplosionKnockStateExplodeDownTime (15 s) as it goes down and counted down
        // each update. Its call at +0x295 answers "not slow enough" for an NPC a hand holds, the timer starts again, and so does its
        // fall, as the update does going down (the controller's fall start, from 2226260, and its fall time): carried down a slope
        // and let go, it isn't hurt as if it had fallen.
        std::atomic<std::uint32_t> g_heldDown[2]{};   // the live form each hand holds a part of; 0 none. The hook runs on AI threads
        using SlowEnough_t = bool(RE::Actor*);
        REL::THook<SlowEnough_t>* g_slowHook = nullptr;
        std::atomic<std::uint32_t> g_keptDownSaid{ 0 };

        bool HookedSlowEnough(RE::Actor* a_actor)
        {
            const std::uint32_t id = a_actor ? a_actor->GetFormID() : 0;
            if (id && (g_heldDown[0].load() == id || g_heldDown[1].load() == id) && GetSettings().grabKnockedStaysDown) {
                auto* const process = a_actor->currentProcess;
                auto* const high = process ? process->middleHigh : nullptr;
                if (high) {
                    static REL::Relocation<const float*> downTime{ REL::ID{ 620845 }, 0x8 };   // fExplosionKnockStateExplodeDownTime's value
                    *reinterpret_cast<float*>(reinterpret_cast<std::byte*>(high) + 0x430) = *downTime.get();
                    if (auto* const controller = high->charController.get()) {
                        alignas(16) float at[4]{};
                        static REL::Relocation<void (*)(RE::bhkCharacterController*, float*)> position{ REL::ID{ 2226260 } };   // in game units
                        position(controller, at);
                        controller->fallStartHeight = at[2];
                        controller->fallTime = 0;
                    }
                }
                if (g_keptDownSaid.exchange(id) != id)
                    REX::INFO("grab: {:08X} is held, so it stays down: its down timer {}, its fall forgotten ([Grab] bKnockedStaysDown)", id,
                        high ? "started again" : "not found");
                return false;
            }
            return (*g_slowHook)(a_actor);
        }

        void LetLimb(RE::hknpWorld* a_world, int a_side, const std::string& a_why)
        {
            auto& drag = g_drag[a_side];
            g_heldDown[a_side] = 0;
            if (!drag.Any()) return;
            if (a_world) {
                physics::Unjoin(a_world, drag.constraint, drag.data, drag.anchor.id, drag.body);
                physics::DropAnchor(a_world, drag.anchor);
            }
            REX::INFO("grab: hand {} let go of body {}: {}", a_side, drag.body, a_why);
            if (const auto ref = drag.ref.get(); ref && ref->IsActor() && !ref->IsDead(false)) melee::LetGoOf(static_cast<RE::Actor*>(ref.get()));
            if (const auto ref = drag.ref.get(); ref && ref->IsActor()) heldwalk::LetGo(static_cast<RE::Actor*>(ref.get()), a_side);
            drag = {};
        }

        // Each body under a 3D in this world: an actor's ragdoll has one for each part.
        template <class F>
        void ForEachBodyOf(RE::hknpWorld* a_world, RE::NiAVObject* a_object, int a_depth, F&& a_each)
        {
            if (!a_object) return;
            if (auto* const own = a_object->collisionObject.get()) {
                if (auto* const np = netimmerse_cast<RE::bhkNPCollisionObject*>(own)) {
                    const auto* const system = reinterpret_cast<const std::byte*>(np->system.get());
                    const auto* const instance = system ? *reinterpret_cast<const std::byte* const*>(system + 0x18) : nullptr;
                    if (instance && *reinterpret_cast<RE::hknpWorld* const*>(instance + 0x18) == a_world) {   // as BodyIdOf checks it
                        RE::hknpBodyId id;
                        np->GetBodyId(id);
                        if (id.m_value != kNoBody && BodyOf(a_world, id.m_value)->m_id.m_value == id.m_value) a_each(id.m_value, a_object);
                    }
                }
            }
            if (a_depth <= 0) return;
            if (auto* const node = a_object->IsNode())
                for (auto& child : node->children) ForEachBodyOf(a_world, child.get(), a_depth - 1, a_each);
        }

        // The part of a dead actor nearest the palm, in reach. Under the cell's lock only the actors are gathered (LooseAbout's reason);
        // their 3D and bodies are read after. Parts with no mass to move (fixed, or keyframed) don't count. A part's bounding sphere can be
        // far bigger than it (55 units on a 6.5 kg part, drg2), so it's taken as a line: from its bone's joint through its centre of mass to
        // as far again. Its point nearest the palm is what's held, and the palm's distance from it, less kLimbUnits, is its gap.
        // [Grab] bKnockedDown: a live actor the engine has as a ragdoll now, knocked down: its bodies move by physics as a dead one's do
        // (PLANCK's and HIGGS's grab of a live NPC lying down; the user's answer to 27c question 2). Not knock state 7, a feral ghoul's
        // legless crawl, which is animated (SoftBody.cpp's EnginesRagdoll), nor a downed essential NPC. Nor 5 and 6, queued to get up and
        // getting up: there the engine brings the body back to its feet, and a raider held in 5 rose 49 units and pulled 90 off the palm
        // (knd9).
        bool KnockedDown(RE::Actor* a_actor)
        {
            constexpr std::uint32_t kQueued = 5, kGetUp = 6, kLeglessCrawl = 7;
            const auto knock = a_actor->knockState;
            const auto life = a_actor->lifeState;
            return knock != 0 && knock != kQueued && knock != kGetUp && knock != kLeglessCrawl && life != static_cast<std::uint32_t>(RE::ACTOR_LIFE_STATE::kEssentialDown) &&
                   life != static_cast<std::uint32_t>(RE::ACTOR_LIFE_STATE::kBleedout);
        }

        // [Grab] bOutOfFurniture: the nearest within fReachUnits of the palm of those only their furniture keeps from being held (sitting,
        // leaning, reading at a marker; softbody::HeldByFurniture), by its bodies, whatever their mass: in furniture they're keyframed.
        RE::Actor* HeldByFurnitureNear(RE::hknpBSWorld* a_world, const m::Vec3& a_palm, float& a_gap)
        {
            const auto& s = GetSettings();
            auto* const tes = RE::TES::GetSingleton();
            if (!tes) return nullptr;
            std::vector<RE::NiPointer<RE::TESObjectREFR>> near;
            tes->ForEachReferenceInRange(RE::NiPoint3{ a_palm.x, a_palm.y, a_palm.z }, s.grabReach + s.grabSearchMargin, [&](RE::TESObjectREFR* a_ref) {
                if (a_ref && a_ref->IsActor() && !a_ref->IsDeleted() && !a_ref->IsDisabled() && !a_ref->IsDead(false)) near.emplace_back(a_ref);
                return RE::BSContainer::ForEachResult::kContinue;
            });
            const m::Vec3 palm = m::Scale(a_palm, kHavokPerUnit);
            constexpr float kLimbUnits = 3;   // as NearestLimb
            RE::Actor* best = nullptr;
            a_gap = 1e9f;
            for (const auto& ref : near) {
                auto* const actor = static_cast<RE::Actor*>(ref.get());
                if (!softbody::HeldByFurniture(actor)) continue;
                ForEachBodyOf(a_world, ref->Get3D(), 64, [&](std::uint32_t a_id, RE::NiAVObject* a_bone) {
                    const m::Vec3 centre = CentreOf(MotionOf(a_world, *BodyOf(a_world, a_id)));
                    const auto& j = a_bone->world.translate;
                    const m::Vec3 joint = m::Scale({ j.x, j.y, j.z }, kHavokPerUnit);
                    const m::Vec3 point = NearestOnSegment(palm, joint, m::Add(centre, m::Sub(centre, joint)));
                    const float gap = std::max(m::Length(m::Sub(point, palm)) / kHavokPerUnit - kLimbUnits, 0.0f);
                    if (gap <= s.grabReach && gap < a_gap) { a_gap = gap; best = actor; }
                });
            }
            return best;
        }

        Candidate NearestLimb(RE::hknpBSWorld* a_world, const m::Vec3& a_palm, bool a_say)
        {
            const auto& s = GetSettings();
            Candidate best;
            auto* const tes = RE::TES::GetSingleton();
            if (!tes) return best;
            std::vector<RE::NiPointer<RE::TESObjectREFR>> dead, standing;
            int knocked = 0;
            std::uint32_t knockState = 0;
            tes->ForEachReferenceInRange(RE::NiPoint3{ a_palm.x, a_palm.y, a_palm.z }, s.grabReach + s.grabSearchMargin, [&](RE::TESObjectREFR* a_ref) {
                if (a_ref && a_ref->IsActor() && !a_ref->IsDeleted() && !a_ref->IsDisabled()) {
                    if (a_ref->IsDead(false)) dead.emplace_back(a_ref);
                    else if (s.grabKnockedDown && KnockedDown(static_cast<RE::Actor*>(a_ref))) { dead.emplace_back(a_ref); ++knocked; knockState = static_cast<RE::Actor*>(a_ref)->knockState; }
                    else if (s.grabStanding && static_cast<RE::Actor*>(a_ref)->knockState == 0) { standing.emplace_back(a_ref); }
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            // [Grab] bStanding: a living one on its feet counts once its body's solid ([Melee] bTouch makes it so with a hand near). Read
            // out of the cell's lock, as the rest are.
            int solid = 0;
            for (auto& ref : standing)
                if (softbody::Solid(static_cast<RE::Actor*>(ref.get()))) { dead.emplace_back(ref); ++solid; }
            const m::Vec3 palm = m::Scale(a_palm, kHavokPerUnit);
            int parts = 0, still = 0;
            constexpr float kLimbUnits = 3;   // about a limb's half thickness
            for (const auto& ref : dead) {
                ForEachBodyOf(a_world, ref->Get3D(), 64, [&](std::uint32_t a_id, RE::NiAVObject* a_bone) {
                    const auto& body = *BodyOf(a_world, a_id);
                    const auto* const motion = MotionOf(a_world, body);
                    ++parts;
                    if (MassOf(motion) >= 1e8f) { ++still; return; }
                    const m::Vec3 centre = CentreOf(motion);
                    const auto& j = a_bone->world.translate;
                    const m::Vec3 joint = m::Scale({ j.x, j.y, j.z }, kHavokPerUnit);
                    const m::Vec3 point = NearestOnSegment(palm, joint, m::Add(centre, m::Sub(centre, joint)));
                    const float gap = std::max(m::Length(m::Sub(point, palm)) / kHavokPerUnit - kLimbUnits, 0.0f);
                    if (gap <= s.grabReach && gap < best.gap) best = { ref.get(), a_id, gap, false, point, a_bone->name.c_str() };
                });
            }
            if (a_say && s.grabLog) REX::INFO("grab: {} dead about{}{}, {} parts, {} of them with no mass to move; nearest in reach {}", dead.size() - knocked - solid,
                knocked ? std::format(" and {} alive and knocked down (knock state {}; [Grab] bKnockedDown)", knocked, knockState) : std::string(),
                s.grabStanding ? std::format(" and {} standing, {} of them solid ([Grab] bStanding)", standing.size(), solid) : std::string(), parts, still,
                best.ref ? std::format("body {} ({}) of {:08X}, {:.1f} units off", best.body, best.part, best.ref->GetFormID(), best.gap) : std::string("none"));
            return best;
        }

        bool TakeLimb(RE::hknpBSWorld* a_world, int a_side, const Candidate& a_what, const Xform& a_hand)
        {
            const auto& s = GetSettings();
            auto& drag = g_drag[a_side];
            LetLimb(a_world, a_side, "taken again");
            Xform at = a_hand;
            at.t = hands::Apply(a_hand, { s.grabPalm, 0, 0 });
            const auto& body = *BodyOf(a_world, a_what.body);
            const Xform limb = XformOf(body);
            const m::Vec3 centre = CentreOf(MotionOf(a_world, body));
            const m::Vec3 palm = m::Scale(at.t, kHavokPerUnit);
            const m::Vec3 point = a_what.point;   // on the part's line, nearest the palm (NearestLimb)
            // [Grab] fKnockedPullUnitsPerSecond: a knocked-down live one is taken where its part is, and the anchor brought to the palm at
            // that speed: joined at the palm from the start, the constraint snapped the head of a raider 119 units off to the hand in 0.13 s
            // and it flew off as it was let go (knd6, with fReachUnits 300).
            drag.easing = false;
            if (s.grabKnockedPullUnitsPerSecond > 0 && a_what.ref->IsActor() && !a_what.ref->IsDead(false)) {
                at.t = m::Scale(point, 1.0f / kHavokPerUnit);
                drag.easing = true;
                drag.easeAt = at.t;
            }
            drag.anchor = physics::MakeAnchor(a_world, at);
            if (!drag.anchor.Valid()) { REX::WARN("grab: hand {} made no anchor for body {}", a_side, a_what.body); return false; }
            drag.pivot = m::Mul(m::Transpose(limb.r), m::Sub(point, limb.t));
            drag.constraint = physics::Join(a_world, drag.data, drag.anchor.id, { 0, 0, 0 }, a_what.body, drag.pivot);
            if (drag.constraint == 0x7FFFFFFF) { LetLimb(a_world, a_side, "no constraint"); return false; }
            drag.ref = a_what.ref->GetHandle();
            drag.body = a_what.body;
            drag.shape = body.m_shape;
            drag.kg = 0;
            ForEachBodyOf(a_world, a_what.ref->Get3D(), 64, [&](std::uint32_t a_id, RE::NiAVObject*) {
                const float mass = MassOf(MotionOf(a_world, *BodyOf(a_world, a_id)));
                if (mass < 1e8f) drag.kg += mass;
            });
            a_world->ActivateBody(IdOf(a_what.body));
            if (a_what.ref->IsActor() && !a_what.ref->IsDead(false)) {
                g_heldDown[a_side] = a_what.ref->GetFormID();
                g_keptDownSaid = 0;
                drag.standing = static_cast<RE::Actor*>(a_what.ref.get())->knockState == 0;
                if (a_what.part) drag.bone = a_what.part;   // [Grab] bStretchLetGo
                if (a_what.part && softbody::IsTripBone(a_what.part)) drag.tripBone = a_what.part;   // [Grab] bFootTrip
                // [Melee] bPainGrunts: taken hold of, they grunt.
                melee::PainGrunt(static_cast<RE::Actor*>(a_what.ref.get()), "taken hold of");
            }
            REX::INFO("grab: hand {} holds body {} ({}) of the {} {:08X} by constraint {} from anchor {}: {:.1f} kg of {:.1f}, held {:.1f} units from its centre, {:.1f} from the palm", a_side, a_what.body,
                a_what.part, !a_what.ref->IsActor() || a_what.ref->IsDead(false) ? "dead" : drag.standing ? "standing" : "knocked-down", a_what.ref->GetFormID(), drag.constraint, drag.anchor.id, MassOf(MotionOf(a_world, body)), drag.kg, m::Length(m::Sub(point, centre)) / kHavokPerUnit, m::Length(m::Sub(point, palm)) / kHavokPerUnit);
            const float pulse = PickUpStrength(MassOf(MotionOf(a_world, body)));
            if (s.grabHaptics) if (auto* const headset = GetHeadset()) headset->Haptic(a_side, s.grabHapticSeconds, pulse);
            if (s.grabLog) REX::INFO("grab: hand {} pulse {:.2f} for {:.2f} s", a_side, pulse, s.grabHapticSeconds);
            return true;
        }

        // Each frame a limb's held: the anchor to the palm; let go if the limb's gone, or kept off the palm.
        void KeepLimb(RE::hknpBSWorld* a_world, int a_side, const Xform& a_hand, float a_dt)
        {
            const auto& s = GetSettings();
            auto& drag = g_drag[a_side];
            const auto ref = drag.ref.get();
            const auto* const body = BodyOf(a_world, drag.body);
            if (!ref || ref->IsDeleted() || ref->IsDisabled() || !ref->Get3D() || body->m_id.m_value != drag.body || body->m_shape != drag.shape) { LetLimb(a_world, a_side, "it's gone"); return; }
            if (!physics::AnchorStillOurs(a_world, drag.anchor)) { LetLimb(a_world, a_side, "the anchor's gone"); return; }
            if (!physics::StillJoined(a_world, drag.constraint, drag.data, drag.anchor.id, drag.body)) { LetLimb(a_world, a_side, "the constraint's gone"); return; }
            // bStanding: a live one on its feet stays solid while it's held; let go if it can't be (it went into furniture, a paired
            // animation, ...). Knocked down, it's the engine's ragdoll now, held as bKnockedDown holds one.
            if (drag.standing && ref->IsActor() && !ref->IsDead(false) && static_cast<RE::Actor*>(ref.get())->knockState == 0) {
                softbody::Hold(static_cast<RE::Actor*>(ref.get()));
                if (!softbody::Solid(static_cast<RE::Actor*>(ref.get()))) { LetLimb(a_world, a_side, "its body isn't solid any more ([Grab] bStanding)"); return; }
            }
            // bKnockedDown: a live one getting up is the animation's again, its bodies keyframed: let go before the engine takes them back.
            else if (ref->IsActor() && !ref->IsDead(false) && !KnockedDown(static_cast<RE::Actor*>(ref.get()))) {
                LetLimb(a_world, a_side, std::format("it's getting up, knock state {} ([Grab] bKnockedDown)", static_cast<std::uint32_t>(static_cast<RE::Actor*>(ref.get())->knockState)));
                return;
            }
            // [Grab] bFootTrip: PLANCK's foot yank. A foot (sFootTripBones) of a standing one pulled further than fFootTripUnits from
            // where its animation has it (PLANCK's GetBoneDisplacement: the held point on the body against the same point on the bone's
            // animated place) trips them: let go, knocked down, the foot given the hand's velocity as a yank's part is. Once each
            // fFootTripCooldownSeconds a one, started before the cost is asked, as PLANCK's is; with fewer than fFootTripActionPoints,
            // nothing. HIGGS holds a part where the hand met it; here it's brought to the palm first (fKnockedPullUnitsPerSecond), up to
            // fReachUnits and a limb's thickness, which isn't a pull: ftr6's take read 7.7 before any, from a palm 8.7 off. So the pull is
            // the change from the take's displacement moved to the palm (the palm against the held point's animated place). On its way
            // there, the palm's is read for the body's, so a pull that starts with the grip counts from the grip (a hand faster than the
            // ease would otherwise keep it on its way to the end).
            //
            // [Grab] bStretchLetGo: any other part (a foot or calf too without bFootTrip) is measured the same way, against fStretchUnits: past
            // it the hold lets go, and with the hand at fStretchYankMetresPerSecond or faster in the room (the fastest of fYankLookBackSeconds,
            // as bYank's) it's a yank along the pull. A settler held by an arm walked off and the arm stayed at the hand, 1.4 m (the user's
            // play test of 28 November, Q7; of 29 November, Q2).
            const bool trips = s.grabFootTrip && !drag.tripBone.empty();
            const bool stretches = !trips && s.grabStretchLetGo && !drag.bone.empty();
            if ((trips || stretches) && drag.standing && ref->IsActor() && !ref->IsDead(false) && static_cast<RE::Actor*>(ref.get())->knockState == 0) {
                auto* const actor = static_cast<RE::Actor*>(ref.get());
                const std::string& held = trips ? drag.tripBone : drag.bone;
                // [Grab] fStretchWalkingUnits: while the held walk walks them, the hand leads them, by the walk's speed over
                // fHeldWalkInfluence once they walk and by up to 250 units in the two seconds they take to start (hws2), so fStretchUnits
                // let go as the walk started (the user's play test of 29 November, 9 and 11; hws0 at 60 units let go too).
                // A fast pull past fStretchUnits still knocks them over (StretchActionWalked).
                const bool walked = stretches && heldwalk::Walking(static_cast<RE::Actor*>(ref.get()));
                const float stretchUnits = walked ? std::max(s.grabStretchUnits, s.grabStretchWalkingUnits) : s.grabStretchUnits;
                const float least = trips ? s.grabFootTripUnits : stretchUnits;
                const char* const key = trips ? "fFootTripUnits ([Grab] bFootTrip)" : walked ? "fStretchWalkingUnits ([Grab] bStretchLetGo, the held walk)" : "fStretchUnits ([Grab] bStretchLetGo)";
                m::Vec3 at;
                m::Mat3 turn;
                if (softbody::AnimatedBone(actor, held, at, turn)) {
                    const auto pv = [](const m::Vec3& a_v) { return planck::Vec{ a_v.x, a_v.y, a_v.z }; };
                    const Xform limb = XformOf(*body);
                    const m::Vec3 pivot = m::Scale(drag.pivot, 1.0f / kHavokPerUnit);
                    const m::Vec3 origin = m::Scale(limb.t, 1.0f / kHavokPerUnit);
                    const m::Vec3 point = m::Add(origin, m::Mul(limb.r, pivot));
                    const planck::Vec axes[3]{ pv(m::Column(turn, 0)), pv(m::Column(turn, 1)), pv(m::Column(turn, 2)) };
                    const planck::Vec d = planck::BoneDisplacement(pv(point), pv(pivot), pv(at), axes);
                    const float apart = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
                    const float now = Clock();
                    const m::Vec3 shown{ d.x, d.y, d.z };
                    const m::Vec3 atPalm = m::Add(shown, m::Sub(hands::Apply(a_hand, { s.grabPalm, 0, 0 }), point));
                    // [Grab] fOutOfFurnitureSettleSeconds: someone just let out of their seat by the game's quick stop stands up in their
                    // animation over the next frames, so how far the held part is from it at the take keeps moving: the chair sitter was let
                    // go 0.03 s after the take, 23.6 units "pulled" by nobody (the user's play test of 6 December, 27).
                    if (!drag.stretchHasBase || now < drag.stretchSettleUntil) {
                        drag.stretchHasBase = true;
                        drag.stretchBase = drag.easing ? atPalm : shown;
                    }
                    const m::Vec3 change = m::Sub(drag.easing ? atPalm : shown, drag.stretchBase);
                    const float pulled = m::Length(change);
                    drag.stretchMost = std::max(drag.stretchMost, pulled);
                    if (s.grabLog && drag.stretchSaidAt < 0) {
                        // The body's frame is taken for its bone's, as PLANCK's are: how far apart they are at the take.
                        const m::Mat3 diff = m::Mul(m::Transpose(turn), limb.r);
                        const float cosine = std::clamp((diff.m[0][0] + diff.m[1][1] + diff.m[2][2] - 1) / 2, -1.0f, 1.0f);
                        REX::INFO("grab: hand {} holds {:08X}'s {}: its body {:.1f} units and {:.0f} deg from where the animation has the bone, the held point {:.1f} from its origin ({})",
                            a_side, actor->GetFormID(), held, m::Length(m::Sub(origin, at)), m::Deg(std::acos(cosine)), m::Length(pivot), key);
                    }
                    if (s.grabLog && (drag.stretchSaidAt < 0 || now - drag.stretchSaidAt >= 0.25f)) {
                        REX::INFO("grab: hand {} pulls {:08X}'s {} {:.1f} units ({:.1f} {:.1f} {:.1f}) since the take{}, the most {:.1f}; {:.1f} from where its animation has it, {:.1f} at the take moved to the palm; {:.0f} is {}",
                            a_side, actor->GetFormID(), held, pulled, change.x, change.y, change.z, drag.easing ? " (the palm's: the part's on its way there)" : "", drag.stretchMost, apart, m::Length(drag.stretchBase), least, key);
                        drag.stretchSaidAt = now;
                    }
                    if (stretches) {
                        float speed = m::Length(drag.hand.Velocity(s.grabYankSpeedSeconds));
                        m::Vec3 pull = drag.palm.Velocity(s.grabYankSpeedSeconds);
                        for (const auto& mo : drag.moments)
                            if (s.grabYankLookBackSeconds > 0 && now - mo.at <= s.grabYankLookBackSeconds && mo.speed > speed) { speed = mo.speed; pull = mo.pull; }
                        const auto what = StretchActionWalked(pulled, s.grabStretchUnits, stretchUnits, walked, speed, s.grabStretchYankMetresPerSecond);
                        if (what != Stretch::Hold) {
                            const std::uint32_t heldBody = drag.body;
                            const bool knock = what == Stretch::Knock;
                            LetLimb(a_world, a_side, std::format("its {} pulled {:.1f} units from where its animation has it, past {} {:.0f}, the hand at {:.1f} m/s in the room{} ([Grab] bStretchLetGo)",
                                held, pulled, walked && !knock ? "fStretchWalkingUnits" : "fStretchUnits", knock ? s.grabStretchUnits : stretchUnits, speed,
                                knock ? std::format(", fStretchYankMetresPerSecond {:.1f} or more: a yank", s.grabStretchYankMetresPerSecond) : std::string(": let go")));
                            if (knock) softbody::Yank(actor, heldBody, pull, speed, std::format("fStretchYankMetresPerSecond {:.1f} ([Grab] bStretchLetGo)", s.grabStretchYankMetresPerSecond));
                            return;
                        }
                    }
                    else if (planck::IsFootYank(pulled, s.grabFootTripUnits) && g_footTrips.Take(actor->GetFormID(), now, s.grabFootTripCooldownSeconds)) {
                        auto* const me = RE::PlayerCharacter::GetSingleton();
                        auto* const avs = RE::ActorValue::GetSingleton();
                        const float points = me && avs && avs->actionPoints ? me->GetActorValue(*avs->actionPoints) : 0;
                        if (s.grabFootTripActionPoints > 0 && points < s.grabFootTripActionPoints) {
                            REX::INFO("grab: no foot trip on {:08X}: {:.1f} action points of the {:.0f} it takes ([Grab] fFootTripActionPoints)", actor->GetFormID(), points, s.grabFootTripActionPoints);
                        } else {
                            if (s.grabFootTripActionPoints > 0 && me && avs && avs->actionPoints) {
                                me->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, *avs->actionPoints, -s.grabFootTripActionPoints);
                                if (s.grabLog) REX::INFO("grab: a foot trip on {:08X} took action points from {:.1f} to {:.1f} ([Grab] fFootTripActionPoints {:.0f})", actor->GetFormID(), points, me->GetActorValue(*avs->actionPoints), s.grabFootTripActionPoints);
                            }
                            const m::Vec3 hand = drag.palm.Velocity(s.grabYankSpeedSeconds);
                            const std::uint32_t heldBody = drag.body;
                            const std::string bone = drag.tripBone;
                            LetLimb(a_world, a_side, std::format("its {} pulled {:.1f} units from where its animation has it: a foot trip ([Grab] bFootTrip)", bone, pulled));
                            softbody::Trip(actor, heldBody, hand, pulled);
                            return;
                        }
                    }
                }
            }
            // [Grab] bAggression: a living one held, this frame.
            if (ref->IsActor() && !ref->IsDead(false)) aggression::Held(static_cast<RE::Actor*>(ref.get()));
            // [Grab] fLivingActionPoints: PLANCK's grabbedActorStaminaCost. Holding a living one costs action points a second (a hostile one
            // fLivingHostileActionPoints), 0.2 of it whatever its health and 0.8 by its share of its health (PLANCK's health influence);
            // with none left it's let go. Counted once for a body both hands hold.
            if (ref->IsActor() && !ref->IsDead(false) && !(a_side == 1 && g_drag[0].Any() && g_drag[0].ref.get() == ref)) {
                auto* const actor = static_cast<RE::Actor*>(ref.get());
                auto* const me = RE::PlayerCharacter::GetSingleton();
                auto* const avs = RE::ActorValue::GetSingleton();
                const float rate = me && actor->GetHostileToActor(me) ? s.grabLivingHostileActionPoints : s.grabLivingActionPoints;
                if (rate > 0 && me && avs && avs->actionPoints && avs->health) {
                    const float most = actor->GetPermanentActorValue(*avs->health);
                    const float share = most > 0 ? std::clamp(actor->GetActorValue(*avs->health) / most, 0.0f, 1.0f) : 1.0f;
                    me->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, *avs->actionPoints, -rate * (0.2f + 0.8f * share) * a_dt);
                    if (const float left = me->GetActorValue(*avs->actionPoints); left <= 0) {
                        LetLimb(a_world, a_side, std::format("no action points left ([Grab] fLivingActionPoints {:.1f} a second)", rate));
                        if (g_drag[1 - a_side].Any() && g_drag[1 - a_side].ref.get() == ref) LetLimb(a_world, 1 - a_side, "no action points left");
                        return;
                    }
                }
            }
            Xform at = a_hand;
            at.t = hands::Apply(a_hand, { s.grabPalm, 0, 0 });
            const m::Vec3 palmAt = at.t;
            // [Grab] bHeldWalks: a standing one walks to where the hand pulls it.
            if (drag.standing && ref->IsActor() && !ref->IsDead(false) && static_cast<RE::Actor*>(ref.get())->knockState == 0) heldwalk::Held(static_cast<RE::Actor*>(ref.get()), a_side, palmAt);
            if (drag.easing) {
                const m::Vec3 to = m::Sub(at.t, drag.easeAt);
                const float left = m::Length(to), step = s.grabKnockedPullUnitsPerSecond * a_dt;
                if (left <= step) {
                    drag.easing = false;
                    REX::INFO("grab: hand {} has body {} at the palm ([Grab] fKnockedPullUnitsPerSecond)", a_side, drag.body);
                } else {
                    drag.easeAt = m::Add(drag.easeAt, m::Scale(to, step / left));
                    at.t = drag.easeAt;
                }
            }
            physics::DriveAnchor(a_world, drag.anchor, at, a_dt);
            const Xform limb = XformOf(*body);
            const m::Vec3 point = m::Add(limb.t, m::Mul(limb.r, drag.pivot));
            const float off = m::Length(m::Sub(m::Scale(point, 1.0f / kHavokPerUnit), at.t));
            if (LostHold(off, s.grabBodyBreak, a_dt, s.grabBreakSeconds, drag.tooFarFor)) { LetLimb(a_world, a_side, std::format("kept {:.0f} units from the {} for {:.2f} s", off, drag.easing ? "anchor" : "palm", drag.tooFarFor)); return; }
            if (s.grabLog && ++drag.said % 30 == 1)
                REX::INFO("grab: hand {} drags body {}: its point at ({:.1f} {:.1f} {:.1f}), {:.1f} units from the palm{}; {:08X} at ({:.1f} {:.1f} {:.1f})", a_side, drag.body, point.x / kHavokPerUnit,
                    point.y / kHavokPerUnit, point.z / kHavokPerUnit, m::Length(m::Sub(m::Scale(point, 1.0f / kHavokPerUnit), palmAt)),
                    drag.easing ? std::format(", {:.1f} from the anchor brought to it ([Grab] fKnockedPullUnitsPerSecond)", off) : std::string(), ref->GetFormID(), ref->data.location.x,
                    ref->data.location.y, ref->data.location.z);
        }

        // With the world still there, things get back the filter they came with: one let go just before a door would otherwise keep the player's group until it's rebuilt.
        void ForgetAll()
        {
            for (int side = 0; side < 2; ++side) LetLimb(g_world.get(), side, "everything's let go");
            if (auto* const world = g_world.get()) {
                for (auto& held : g_held) if (held.Any() && StillThere(world, held.body, held.shape, held.ourFilter)) world->SetBodyCollisionFilterInfo(IdOf(held.body), held.filter);
                for (auto& held : g_held)
                    for (const auto& sib : held.siblings) if (StillThere(world, sib.body, sib.shape, sib.ourFilter)) world->SetBodyCollisionFilterInfo(IdOf(sib.body), sib.filter);
                for (auto& leaving : g_leaving) if (StillThere(world, leaving.body, leaving.shape, leaving.ourFilter)) world->SetBodyCollisionFilterInfo(IdOf(leaving.body), leaving.filter);
            }
            for (auto& held : g_held) held = {};
            for (auto& lock : g_locked) lock = {};
            for (auto& launched : g_launched) launched = {};
            g_leaving.clear();
            g_player = {};
            g_landing.clear();
            PublishWeighed();
            g_damaged.clear();
            for (auto& owns : g_owns) owns = false;
            for (auto& owns : g_ownsTrigger) owns = false;
            for (auto& kept : g_triggerKept) kept = false;
            g_equipCheck = {};
            for (auto& was : g_wasDown) was = false;
            for (auto& at : g_atStash) at = false;
            g_adjust.active = false;
            g_two = {};
            g_holdingSide = -1;
            { std::scoped_lock box(g_fingerBoxMutex); for (auto& b : g_fingerBox) b = {}; }
            Unmark(0);
            Unmark(1);
            for (int side = 0; side < 2; ++side) {
                g_handTrack[side].Clear();
                g_letAt[side] = -1;
                g_hinted[side] = false;
                std::scoped_lock l(g_markMutex);
                g_hint[side] = 0;
            }
            highlight::DropAll();
        }

        // With a_adjustOk, the adjust mode doesn't make it busy: the hand whose thing's hold is adjusted, or was till a moment ago.
        bool HandBusy(int a_side, bool a_adjustOk = false)
        {
            if (hands::Adjusting() && !a_adjustOk) return true;
            return a_side == GetSettings().gunHand ? (hands::GunOut() || hands::SwungOut()) : hands::LeftGripOnGun() || reload::OwnsOffHand();
        }

        // Why it can't go into the inventory, or nullptr if it can. What can't drops as before: things that move but can't be carried, a book that can't be taken.
        const char* Unstashable(RE::TESObjectREFR* a_ref)
        {
            if (!a_ref || a_ref->IsDeleted() || a_ref->IsDisabled()) return "gone";
            auto* const base = a_ref->GetObjectReference();
            if (!base) return "without a base";
            using T = RE::ENUM_FORM_ID;
            switch (base->GetFormType()) {
            case T::kMISC: case T::kWEAP: case T::kARMO: case T::kAMMO: case T::kALCH: case T::kBOOK: case T::kKEYM: case T::kNOTE: case T::kINGR: break;
            default: return "not a thing to carry";
            }
            if (!base->GetPlayable(base->GetBaseInstanceData())) return "not playable";
            constexpr std::int8_t kCantBeTaken = 1 << 1;   // the BOOK record's DATA flags
            if (base->GetFormType() == T::kBOOK && (static_cast<RE::TESObjectBOOK*>(base)->data.flags & kCantBeTaken)) return "a book that can't be taken";
            return nullptr;
        }

        // Is the hand behind the shoulder? Measured from the headset, so it moves with the head.
        bool AtStash(const Frame& a_frame, int a_side)
        {
            const auto& s = GetSettings();
            if (!a_frame.hand[a_side].tracked) return false;
            m::Mat3 axes;
            std::memcpy(axes.m, a_frame.head.rot, sizeof axes.m);
            const auto& p = a_frame.hand[a_side].pose.pos;
            const hands::FromHead from = hands::FromHeadCm({ a_frame.head.pos[0], a_frame.head.pos[1], a_frame.head.pos[2] }, axes, { p[0], p[1], p[2] });
            return reload::AtShoulder(from.right, from.forward, from.up, { s.grabStashForwardCm, s.grabStashBelowCm, s.grabStashSideCm });
        }

        // How many the reference stands for: one, or a stack's count. The game's own reader (0x1402800f0) is what its activation passes on (0x140e00974):
        // extra data 0x24, a 16-bit count at +0x18, as ROCK also reads it, and 1 without one.
        std::int32_t CountOf(RE::TESObjectREFR* a_ref)
        {
            using func_t = std::int16_t (*)(RE::ExtraDataList*);
            static REL::Relocation<func_t> s_count{ REL::ID{ 2190227 } };
            auto* const list = a_ref->extraList.get();
            return list ? std::max<std::int32_t>(s_count(list), 1) : 1;
        }

        // Into the inventory through the game's own activation, as a press on it would: the message, the sound, scripts and stealing are the game's.
        // Its filter goes back first, since once it's taken its body goes with its 3D. True if it was taken; if not, it's still held, with our filter.
        bool Stash(RE::hknpBSWorld* a_world, int a_side, const char* a_why = "at the shoulder")
        {
            auto& held = g_held[a_side];
            const RE::NiPointer<RE::TESObjectREFR> ref = held.ref.get();
            auto* const me = RE::PlayerCharacter::GetSingleton();
            if (!ref || !me || Unstashable(ref.get()) || !StillThere(a_world, held.body, held.shape, held.ourFilter)) return false;
            auto* const base = ref->GetObjectReference();
            const std::uint32_t had = me->GetInventoryObjectCount(base);
            a_world->SetBodyCollisionFilterInfo(IdOf(held.body), held.filter);
            for (const auto& sib : held.siblings) if (StillThere(a_world, sib.body, sib.shape, sib.ourFilter)) a_world->SetBodyCollisionFilterInfo(IdOf(sib.body), sib.filter);
            const std::int32_t count = CountOf(ref.get());
            const bool took = ref->ActivateRef(me, nullptr, count, false, false, false);
            const std::uint32_t has = me->GetInventoryObjectCount(base);
            REX::INFO("grab: hand {} {} {:08X}, base {:08X}, {} {}: {} carried, now {}; the reference is {}{}", a_side, took ? "put away" : "couldn't put away", ref->GetFormID(), base->GetFormID(), count, a_why, had, has,
                ref->IsDeleted() ? "deleted" : ref->IsDisabled() ? "disabled" : "still there", ref->Get3D() ? ", with its 3D" : ", without 3D");
            if (!took) {
                if (StillThere(a_world, held.body, held.shape, held.filter)) a_world->SetBodyCollisionFilterInfo(IdOf(held.body), held.ourFilter);
                for (const auto& sib : held.siblings) if (StillThere(a_world, sib.body, sib.shape, sib.filter)) a_world->SetBodyCollisionFilterInfo(IdOf(sib.body), sib.ourFilter);
                return false;
            }
            held = {};
            const auto& s = GetSettings();
            if (s.grabHaptics) if (auto* const headset = GetHeadset()) headset->Haptic(a_side, s.grabHapticSeconds * 2, s.grabHapticStrength);
            return true;
        }

        // [Grab] bTriggerEquips: a weapon or armour the stash would take. ROCK's trigger equip of a held loose weapon (GPL-3.0-only) is the
        // idea; none of its code.
        bool Equippable(RE::TESObjectREFR* a_ref)
        {
            if (!a_ref || Unstashable(a_ref)) return false;
            const auto type = a_ref->GetObjectReference()->GetFormType();
            return type == RE::ENUM_FORM_ID::kWEAP || type == RE::ENUM_FORM_ID::kARMO;
        }

        // The player's stacks of a_base, as they are: which stack, how many in it, whether it's on. Under the inventory's lock; the equip
        // manager mustn't be called under it.
        struct StackSeen { const void* stack = nullptr; std::uint32_t count = 0; bool equipped = false; RE::BSTSmartPointer<RE::TBO_InstanceData> instance; };
        std::vector<StackSeen> StacksOf(RE::PlayerCharacter* a_me, RE::TESBoundObject* a_base)
        {
            constexpr std::size_t kMaxStacks = 4096;   // as Quick.cpp reads them
            std::vector<StackSeen> out;
            if (!a_me->inventoryList) return out;
            const RE::BSAutoReadLock lock{ a_me->inventoryList->rwLock };
            for (auto& entry : a_me->inventoryList->data) {
                if (entry.object != a_base) continue;
                for (auto* stack = entry.stackData.get(); stack && out.size() < kMaxStacks; stack = stack->nextStack.get()) {
                    StackSeen seen{ stack, stack->GetCount(), stack->IsEquipped(), {} };
                    if (stack->extra)
                        if (const auto* extra = stack->extra->GetByType<RE::ExtraInstanceData>()) seen.instance = extra->data;
                    out.push_back(std::move(seen));
                }
                break;
            }
            return out;
        }

        // Into the inventory as the stash puts it, then equipped as the quick menu equips (Quick.cpp's Toggle): the stack it went to, one
        // that wasn't there before or else one that grew. What the equip answers isn't whether it happened (Quick.cpp), so it's read back
        // a moment later. True if it was taken.
        bool EquipHeld(RE::hknpBSWorld* a_world, int a_side, float a_now)
        {
            const RE::NiPointer<RE::TESObjectREFR> ref = g_held[a_side].ref.get();
            auto* const me = RE::PlayerCharacter::GetSingleton();
            auto* const manager = RE::ActorEquipManager::GetSingleton();
            if (!ref || !me || !manager || !Equippable(ref.get())) return false;
            auto* const base = ref->GetObjectReference();
            const auto before = StacksOf(me, base);
            if (!Stash(a_world, a_side, "to equip it")) return false;
            const auto after = StacksOf(me, base);
            std::optional<std::uint32_t> index;
            for (std::uint32_t i = 0; i < after.size() && !index; ++i) {
                const auto was = std::find_if(before.begin(), before.end(), [&](const StackSeen& b) { return b.stack == after[i].stack; });
                if (was == before.end() || was->count < after[i].count) index = i;
            }
            if (!index) { REX::INFO("grab: hand {} put away base {:08X} to equip it, but no stack of it is new or grew: not equipped", a_side, base->GetFormID()); return true; }
            const RE::BGSObjectInstance instance(base, after[*index].instance.get());
            const bool answered = manager->EquipObject(me, instance, *index, 1, nullptr, false, false, true, true, false);
            REX::INFO("grab: hand {} equips base {:08X} '{}', stack {} of {}{} (answered {})", a_side, base->GetFormID(), RE::TESFullName::GetFullName(*base), *index, after.size(),
                after[*index].instance ? ", with its own instance" : "", answered);
            g_equipCheck = { base, a_now + 0.5f, a_side };
            return true;
        }

        // Food, drink or a chem, the stash would take.
        bool Usable(RE::TESObjectREFR* a_ref)
        {
            return a_ref && !Unstashable(a_ref) && a_ref->GetObjectReference()->GetFormType() == RE::ENUM_FORM_ID::kALCH;
        }
        // bAidInjects: one of the injectors, which is injected and not drunk.
        bool Injectable(RE::TESObjectREFR* a_ref, const std::string& a_key) { return GetSettings().grabAidInjects && Usable(a_ref) && IsInjector(a_key); }
        // bMouthUse: the rest.
        bool Edible(RE::TESObjectREFR* a_ref, const std::string& a_key) { return Usable(a_ref) && !Injectable(a_ref, a_key); }

        // A held thing's model bounds on its 3D's world transform, as BoxGap takes them, its bounds' middle and its long side in the world.
        struct ModelBox
        {
            m::Mat3 r;
            m::Vec3 t, lo, hi, middle, along;
            float   s = 1;
        };
        // [Grab] bSeatByMesh, bTakeDrawsIn: the points of every shape under a_object whose points are on the CPU (not skinned), on a_top's frame,
        // a_top's own place left out, every so many for a big mesh so there are about kMostPoints. Culled shapes are left out.
        constexpr std::size_t kMostPoints = 4096;
        hands::Xform ChainTo(const RE::NiAVObject* a_node, const RE::NiAVObject* a_stop)
        {
            hands::Xform chain;
            for (const RE::NiAVObject* n = a_node; n && n != a_stop; n = n->parent) chain = hands::Compose(hands::ToXform(n->local), chain);
            return chain;
        }
        void ModelPoints(RE::NiAVObject* a_object, const RE::NiAVObject* a_top, std::vector<m::Vec3>& a_out, int a_depth = 0)
        {
            if (!a_object || a_depth > 8 || a_object->GetAppCulled() || a_out.size() >= kMostPoints) return;
            if (auto* const tri = a_object->IsTriShape()) {
                auto* const rd = tri->skinInstance ? nullptr : static_cast<RE::BSGraphics::TriShape*>(tri->rendererData);
                auto* const vb = rd ? rd->vertexBuffer : nullptr;
                if (!vb || !vb->data || vb->invalidCpuData || tri->numVertices == 0) return;
                const hands::Xform to = ChainTo(tri, a_top);
                const std::uint32_t every = std::max<std::uint32_t>(1, tri->numVertices / static_cast<std::uint32_t>(kMostPoints / 4));
                std::uint32_t n = 0;
                shape::EachPosition(static_cast<const std::uint8_t*>(vb->data), vb->dataSize, tri->numVertices, shape::LayoutOf(tri->vertexDesc.desc),
                    [&](const m::Vec3& a_p) { if (n++ % every == 0 && a_out.size() < kMostPoints) a_out.push_back(hands::Apply(to, a_p)); });
                return;
            }
            if (auto* const node = a_object->IsNode())
                for (auto& child : node->children) ModelPoints(child.get(), a_top, a_out, a_depth + 1);
        }

        bool BoxOf(RE::TESObjectREFR* a_ref, ModelBox& a_box)
        {
            auto* const base = a_ref ? a_ref->GetObjectReference() : nullptr;
            auto* const model = a_ref ? a_ref->Get3D() : nullptr;
            if (!base || !model) return false;
            const auto& w = model->world;
            const auto& e = w.rotate.entry;   // row i is the model's axis i in the world (HANDOFF, "The skeleton")
            a_box.r = m::FromColumns({ e[0].x, e[0].y, e[0].z }, { e[1].x, e[1].y, e[1].z }, { e[2].x, e[2].y, e[2].z });
            a_box.t = { w.translate.x, w.translate.y, w.translate.z };
            a_box.s = w.scale;
            const auto& b = base->boundData;
            a_box.lo = { b.boundMin.x * 1.0f, b.boundMin.y * 1.0f, b.boundMin.z * 1.0f };
            a_box.hi = { b.boundMax.x * 1.0f, b.boundMax.y * 1.0f, b.boundMax.z * 1.0f };
            a_box.middle = m::Add(a_box.t, m::Mul(a_box.r, m::Scale(m::Add(a_box.lo, a_box.hi), 0.5f * w.scale)));
            float ratio = 0;
            a_box.along = m::Column(a_box.r, LongSide(a_box.lo, a_box.hi, ratio));
            return true;
        }

        // How far the held thing's model bounds are from the mouth, in units, and its bounds' middle in the world. False without its 3D.
        bool MouthGap(RE::TESObjectREFR* a_ref, const m::Vec3& a_mouth, float& a_gap, m::Vec3& a_middle)
        {
            ModelBox box;
            if (!BoxOf(a_ref, box)) return false;
            a_gap = BoxGap(a_mouth, box.r, box.t, box.s, box.lo, box.hi);
            a_middle = box.middle;
            return true;
        }

        // A Stimpak's use answered false and did nothing with no weapon or fists out (aid4 to aid6), and worked with the 10mm or the fists drawn
        // (aid7, aid8, aid14); Med-X and RadAway were used with neither (aid15, aid16). So a Stimpak then stays in the hand, and the player's told once.
        bool ReadyToUse(RE::PlayerCharacter* a_me, Held& a_held)
        {
            if (!NeedsDrawn(a_held.key) || a_me->GetWeaponMagicDrawn()) return true;
            if (!a_held.drawTold) {
                a_held.drawTold = true;
                Tell(std::format("Draw a weapon or your fists to use the {}", a_held.name.empty() ? std::string("Stimpak") : a_held.name));
            }
            return false;
        }

        // Into the inventory as the stash puts it, then used as the quick menu uses it (Quick.cpp's Use: not applied at once, and what it
        // answers isn't whether it was used), on the stack it went to. The count's read back 1.5 s later. True if it was taken.
        bool UseHeld(RE::hknpBSWorld* a_world, int a_side, float a_now, const char* a_where)
        {
            const RE::NiPointer<RE::TESObjectREFR> ref = g_held[a_side].ref.get();
            auto* const me = RE::PlayerCharacter::GetSingleton();
            if (!ref || !me || !RE::ActorEquipManager::GetSingleton() || !Usable(ref.get())) return false;
            auto* const base = ref->GetObjectReference();
            const auto before = StacksOf(me, base);
            if (!Stash(a_world, a_side, "to use it")) return false;
            const auto after = StacksOf(me, base);
            std::optional<std::uint32_t> index;
            for (std::uint32_t i = 0; i < after.size() && !index; ++i) {
                const auto was = std::find_if(before.begin(), before.end(), [&](const StackSeen& b) { return b.stack == after[i].stack; });
                if (was == before.end() || was->count < after[i].count) index = i;
            }
            const std::uint32_t carried = me->GetInventoryObjectCount(base);
            if (!index) { REX::INFO("grab: hand {} put away base {:08X} to use it, but no stack of it is new or grew: not used", a_side, base->GetFormID()); return true; }
            // From a task on the main thread, as the quick menu's is (Quick.cpp's Choose). A Stimpak's use answered false and wasn't used from
            // here or from the task (aid4 to aid6); what it wanted was a weapon or the fists out (aid7), which ReadyToUse checks for.
            const float health = HealthOf(me);
            const auto use = [base, stack = *index, instance = after[*index].instance, side = a_side, where = std::string(a_where), carried, count = after.size()] {
                auto* const player = RE::PlayerCharacter::GetSingleton();
                auto* const equip = RE::ActorEquipManager::GetSingleton();
                if (!player || !equip) return;
                const bool answered = equip->EquipObject(player, RE::BGSObjectInstance(base, instance.get()), stack, 1, nullptr, false, false, true, false, false);
                REX::INFO("grab: hand {} uses base {:08X} '{}' {}, stack {} of {}, {} carried, health {:.0f} of {:.0f} (answered {})", side, base->GetFormID(), RE::TESFullName::GetFullName(*base), where, stack, count,
                    carried, HealthOf(player), HealthOf(player, true), answered);
            };
            if (auto* const task = F4SE::GetTaskInterface()) task->AddTask(use);
            else use();
            g_equipCheck = { base, a_now + 1.5f, a_side, true, carried, health };   // a Stimpak counted a second after its use in Quick.cpp's qk2
            return true;
        }

        // bTwoHands: one of two hands let go, or lost it; the other keeps it alone, its hold read again from where the thing is now, so it doesn't jump.
        void KeepAlone(RE::hknpBSWorld* a_world, int a_keeper, const char* a_why)
        {
            g_two = {};
            auto& keeper = g_held[a_keeper];
            if (!keeper.Any()) return;
            Xform hand;
            if (StillThere(a_world, keeper.body, keeper.shape, keeper.ourFilter) && hands::WorldHand(a_keeper, hand))
                keeper.inHand = HeldIn(InHavok(hand), XformOf(*BodyOf(a_world, keeper.body)));
            keeper.easing = false;
            keeper.presenting = false;
            keeper.tooFarFor = 0;
            REX::INFO("grab: hand {} holds body {} alone: {}", a_keeper, keeper.body, a_why);
        }

        // bTwoHands: a press in reach of what the other hand holds puts this hand on it too. Each hand's hold is read from where the thing is
        // now, so the two together put it where it is.
        void Join(RE::hknpBSWorld* a_world, int a_side, const Xform& a_hand)
        {
            auto& held = g_held[a_side];
            auto& other = g_held[1 - a_side];
            const Xform thing = XformOf(*BodyOf(a_world, other.body));
            Xform first;
            if (!hands::WorldHand(1 - a_side, first)) return;
            other.easing = false;   // a saved hold it was turning to is given up: it's held as it is
            other.presenting = false;
            other.inHand = HeldIn(InHavok(first), thing);
            other.tooFarFor = 0;
            held = {};
            held.ref = other.ref;
            held.body = other.body;
            held.shape = other.shape;
            held.filter = other.filter;
            held.ourFilter = other.ourFilter;
            held.inHand = HeldIn(InHavok(a_hand), thing);
            held.key = other.key;
            held.name = other.name;
            held.hasLong = other.hasLong;
            held.longSide = other.longSide;
            held.inside = other.inside;
            held.modelKnown = other.modelKnown;
            held.modelInBody = other.modelInBody;
            held.modelLo = other.modelLo;
            held.modelHi = other.modelHi;
            held.modelPoints = other.modelPoints;
            g_two = { true, 1 - a_side, false, {} };
            const float apart = m::Length(m::Sub(hands::Inverse(held.inHand).t, hands::Inverse(other.inHand).t)) / kHavokPerUnit;
            REX::INFO("grab: hand {} takes hold of body {} too, which hand {} holds: their places on it {:.1f} units apart", a_side, held.body, 1 - a_side, apart);
            const auto& s = GetSettings();
            if (s.grabHaptics) if (auto* const headset = GetHeadset()) headset->Haptic(a_side, s.grabHapticSeconds, PickUpStrength(MassOf(MotionOf(a_world, *BodyOf(a_world, held.body)))));
        }

        // [Grab] bGroupWholeModel: the other bodies of a_ref's model (a weapon's mod parts: the 28 Nov pipe pistol's magazine, receiver, grip
        // and scope, five bodies on one motion) take a_group with a_body. With a_body alone in the player's group it met its own parts: caught,
        // it hung 17 to 19 units off the palm for 2 s and was given up (pps3), and the user's 17:46 one juddered and landed on its own
        // receiver. Each one's own filter comes back from g_leaving first, as a_body's does. Not an actor's: its limbs are dragged, not taken.
        std::vector<Sibling> GroupWholeModel(RE::hknpBSWorld* a_world, RE::TESObjectREFR* a_ref, std::uint32_t a_body, std::uint32_t a_group)
        {
            std::vector<Sibling> out;
            if (!GetSettings().grabGroupWholeModel || !a_ref || a_ref->IsActor()) return out;
            const auto* const motion = MotionOf(a_world, *BodyOf(a_world, a_body));
            int shared = 0;
            ForEachBodyOf(a_world, a_ref->Get3D(), 8, [&](std::uint32_t a_id, RE::NiAVObject*) {
                if (a_id == a_body || out.size() >= 16) return;
                for (const auto& had : out) if (had.body == a_id) return;
                const auto& b = *BodyOf(a_world, a_id);
                std::uint32_t filter = b.m_collisionFilterInfo;
                for (auto it = g_leaving.begin(); it != g_leaving.end(); ++it) {
                    if (it->body == a_id) { filter = it->filter; g_leaving.erase(it); break; }
                }
                const std::uint32_t ours = InGroup(filter, a_group);
                a_world->SetBodyCollisionFilterInfo(IdOf(a_id), ours);
                out.push_back({ a_id, b.m_shape, filter, ours });
                if (MotionOf(a_world, b) == motion) ++shared;
            });
            if (!out.empty() && GetSettings().grabLog)
                REX::INFO("grab: body {}'s model has {} more bodies ({} on its motion), kept out of the player's way with it ([Grab] bGroupWholeModel)", a_body, out.size(), shared);
            return out;
        }

        // Each of a_siblings' filters back after a_until, by g_leaving.
        void LeaveSiblings(const std::vector<Sibling>& a_siblings, float a_until, bool a_letGo)
        {
            for (const auto& sib : a_siblings) g_leaving.push_back({ sib.body, sib.shape, sib.filter, sib.ourFilter, a_until, a_letGo });
        }

        void Take(RE::hknpBSWorld* a_world, int a_side, const Candidate& a_what, const Xform& a_hand, std::uint32_t a_group, bool a_arc = false, float a_inSeconds = 0)
        {
            const auto& s = GetSettings();
            auto& held = g_held[a_side];
            std::uint32_t filter = BodyOf(a_world, a_what.body)->m_collisionFilterInfo;

            // In the other hand already: with bTwoHands, and in reach, both hold it; otherwise it changes hands. Just let go: what it had
            // before stays what it goes back to.
            auto& other = g_held[1 - a_side];
            if (other.body == a_what.body && s.grabTwoHands && !a_what.pulled && !other.pulling && !g_adjust.active && !g_two.on) { Join(a_world, a_side, a_hand); return; }
            if (other.body == a_what.body) { filter = other.filter; LeaveSiblings(other.siblings, 0, false); other = {}; g_owns[1 - a_side] = false; }
            for (auto it = g_leaving.begin(); it != g_leaving.end(); ++it) {
                if (it->body == a_what.body) { filter = it->filter; g_leaving.erase(it); break; }
            }

            RE::bhkNPCollisionObject* collision = nullptr;
            if (BodyIdOf(a_world, a_what.ref.get(), &collision) != a_what.body || !collision) return;
            const std::uint32_t preset = PresetOf(MotionOf(a_world, *BodyOf(a_world, a_what.body)));
            if (IsAsleep(preset)) collision->SetMotionType(Preset::kDynamic);

            const std::uint32_t ours = InGroup(filter, a_group);
            a_world->SetBodyCollisionFilterInfo(IdOf(a_what.body), ours);
            a_world->ActivateBody(IdOf(a_what.body));

            auto& body = *BodyOf(a_world, a_what.body);
            const Xform thing = XformOf(body);
            held = {};
            held.ref = a_what.ref->GetHandle();
            held.body = a_what.body;
            held.shape = body.m_shape;
            held.filter = filter;
            held.ourFilter = ours;
            held.siblings = GroupWholeModel(a_world, a_what.ref.get(), a_what.body, a_group);
            held.inHand = HeldIn(InHavok(a_hand), thing);
            if (ModelBox box; BoxOf(a_what.ref.get(), box)) {   // bFingersClose: the model's bounds, kept on the body
                Xform model;
                model.r = box.r;
                model.t = box.t;
                model.s = box.s;
                held.modelInBody = Compose(Inverse(InUnits(thing)), model);
                held.modelLo = box.lo;
                held.modelHi = box.hi;
                held.modelKnown = true;
                if (s.grabSeatByMesh || s.grabTakeDrawsIn) ModelPoints(a_what.ref->Get3D(), a_what.ref->Get3D(), held.modelPoints);
            }
            const auto* const motion = MotionOf(a_world, body);
            if (a_what.pulled) {
                held.pulling = true;
                held.catching = a_inSeconds > 0;
                held.pullLeft = s.grabPullSeconds;
                const m::Vec3 inside = m::Mul(m::Transpose(thing.r), m::Sub(CentreOf(motion), thing.t));
                held.palmAt = { s.grabPalm * kHavokPerUnit, 0, 0 };
                held.inHand = ArrivingAt(held.inHand, inside, held.palmAt);
                // How far it comes, in Havok's metres; with [Grab] bPullTimeByDistance, HIGGS's time for that, and the top speed that flies it
                // in that time (along the arc, its length over the time). A caught thing (iPullMode 3) comes in a_inSeconds.
                const float span = m::Length(m::Sub(HeldAt(InHavok(a_hand), held.inHand).t, thing.t));
                const float timed = a_inSeconds > 0              ? a_inSeconds
                                  : s.grabPullTimeByDistance ? std::max(higgs::PullSeconds(span, s.grabPullTimeA, s.grabPullTimeB, s.grabPullTimeC), 0.05f)
                                                             : 0.0f;
                held.pullSpeed = s.grabPullMostSpeed * kHavokPerUnit;
                if (a_arc) {
                    held.arc = true;
                    held.arcFrom = thing.t;
                    held.arcHeight = s.grabPullArc * span;
                    held.arcSeconds = timed > 0 ? timed : ArcSeconds(span, held.arcHeight, held.pullSpeed);
                    if (timed > 0) held.pullSpeed = ArcSeconds(span, held.arcHeight, 1.0f) / timed;
                    held.pullLeft += held.arcSeconds;   // the timeout counts from when the arc is flown
                } else if (timed > 0) {
                    held.pullSpeed = span / timed;
                }
                held.pullSeconds = held.arc ? held.arcSeconds : span / std::max(held.pullSpeed, 1e-3f);
                if (s.grabLog) REX::INFO("grab: hand {} pulls body {} from {:.0f} units, to take {:.2f} s at up to {:.0f} a second{}", a_side, held.body, span / kHavokPerUnit, held.pullSeconds,
                    held.pullSpeed / kHavokPerUnit, a_inSeconds > 0 ? " (caught, fPullCatchSeconds)" : timed > 0 ? " (bPullTimeByDistance)" : "");
                // Its long side, from its base form's bounds turned as its model is in the world, then into the body's own axes.
                held.inside = inside;
                auto* const base = a_what.ref->GetObjectReference();
                auto* const model = a_what.ref->Get3D();
                if (base && model) {
                    const auto& b = base->boundData;
                    float ratio = 0;
                    const int side = LongSide({ b.boundMin.x * 1.0f, b.boundMin.y * 1.0f, b.boundMin.z * 1.0f }, { b.boundMax.x * 1.0f, b.boundMax.y * 1.0f, b.boundMax.z * 1.0f }, ratio);
                    if (ratio >= s.grabPresentRatio) {
                        const auto& axis = model->world.rotate.entry[side];   // the model's axis in the world (HANDOFF, "The skeleton")
                        held.hasLong = true;
                        held.longSide = m::Normalized(m::Mul(m::Transpose(thing.r), m::Vec3{ axis.x, axis.y, axis.z }));
                        const m::Vec3 line = GripLine(a_side, s.grabPresentTilt);
                        const float off = OffLine(m::Mul(held.inHand.r, held.longSide), line);
                        held.presentFrom = held.inHand.r;
                        held.presentTo = s.grabPullPresents ? Presented(held.inHand.r, held.longSide, line) : held.inHand.r;
                        held.presenting = s.grabPullPresents;
                        REX::INFO("grab: hand {} pulls a long thing, {:.1f} times its width along its {}: {:.1f} degrees off the grip line as it comes{}", a_side, ratio, "xyz"[side], off,
                            s.grabPullPresents ? ", to be turned onto it" : "");
                    }
                }
            }
            // bSavedHolds: over to the hold saved for its base form, in fHoldEaseSeconds, or on the way when it's pulled, instead of being presented.
            held.key = KeyOf(a_what.ref->GetObjectReference(), held.name);
            bool saved = false;
            if (s.grabSavedHolds && !held.key.empty()) {
                ReadObjectHolds();
                if (const auto it = g_objectHolds.find(held.key); it != g_objectHolds.end()) {
                    const hands::ShownHold shown = hands::HoldFor(it->second, a_side);
                    if (shown.from != hands::HoldFrom::kNone) {
                        saved = true;
                        held.presenting = false;
                        held.easeFrom = held.inHand;
                        held.easeTo = InHandOf(a_side, shown.grip);
                        held.easeSeconds = a_what.pulled ? held.pullSeconds : s.grabHoldEaseSeconds;
                        held.easing = held.easeSeconds > 0;
                        if (!held.easing) held.inHand = held.easeTo;
                        REX::INFO("grab: hand {} takes {} ({}) to its saved hold {}, the {} hand's{}, over {:.2f} s", a_side, held.key, held.name, hands::GripText(shown.grip),
                            shown.from == hands::HoldFrom::kRight ? "right" : "left", shown.from == hands::HoldFrom::kLeftMirrored ? " mirrored" : "", held.easeSeconds);
                    }
                }
            }
            // bAidInjects: an injector with no saved hold, and not presented by the pull, turns its long side along the grip line, its centre of
            // mass kept where it is: a syringe's grip, whichever end down it comes. A saved hold chooses the end.
            if (s.grabAidInjects && !held.easing && !held.presenting && IsInjector(held.key)) {
                auto* const base = a_what.ref->GetObjectReference();
                auto* const model = a_what.ref->Get3D();
                if (base && model) {
                    const auto& b = base->boundData;
                    float ratio = 0;
                    const int longest = LongSide({ b.boundMin.x * 1.0f, b.boundMin.y * 1.0f, b.boundMin.z * 1.0f }, { b.boundMax.x * 1.0f, b.boundMax.y * 1.0f, b.boundMax.z * 1.0f }, ratio);
                    const auto& axis = model->world.rotate.entry[longest];
                    const m::Vec3 longIn = m::Normalized(m::Mul(m::Transpose(thing.r), m::Vec3{ axis.x, axis.y, axis.z }));
                    const m::Vec3 inside = m::Mul(m::Transpose(thing.r), m::Sub(CentreOf(motion), thing.t));
                    const m::Vec3 line = GripLine(a_side, s.grabPresentTilt);
                    held.easeFrom = held.inHand;
                    held.easeTo = held.inHand;
                    held.easeTo.r = Presented(held.inHand.r, longIn, line);
                    held.easeTo.t = m::Add(held.inHand.t, m::Sub(m::Mul(held.inHand.r, inside), m::Mul(held.easeTo.r, inside)));
                    held.easeTo_ = "the syringe grip";
                    held.easeSeconds = a_what.pulled ? held.pullSeconds : s.grabHoldEaseSeconds;
                    held.easing = held.easeSeconds > 0;
                    if (!held.easing) held.inHand = held.easeTo;
                    REX::INFO("grab: hand {} turns the injector {} ({}) to lie along the grip line, {:.1f} degrees off it as taken, over {:.2f} s", a_side, held.key, held.name,
                        OffLine(m::Mul(held.inHand.r, longIn), line), held.easeSeconds);
                }
            }
            // bPullSeats: a thing pulled, with no saved hold, is brought in front of the palm instead of through it, so the fingers can close round
            // it: its bounds, as they'll end up in the hand, moved along the way the palm faces till all of them are fSeatUnits off the hand's bone.
            if (s.grabPullSeats && a_what.pulled && !saved && held.modelKnown) {
                Xform end = held.easing ? held.easeTo : held.inHand;
                if (held.presenting) {
                    end.r = held.presentTo;
                    end.t = m::Sub(held.palmAt, m::Mul(end.r, held.inside));
                }
                const m::Vec3 normal = PalmNormal(a_side);
                const Xform box = Compose(InUnits(end), held.modelInBody);
                const bool byMesh = s.grabSeatByMesh && !held.modelPoints.empty();   // [Grab] bSeatByMesh
                const float byBox = SeatDepth(box, held.modelLo, held.modelHi, normal, s.grabSeatUnits);
                // [Grab] fSeatSlabUnits: the points where the hand closes, not a wider part past it.
                int slabPoints = 0;
                const float depth = byMesh ? SeatDepthNearPalm(box, held.modelPoints, normal, s.grabSeatUnits, m::Vec3{ s.grabPalm, 0, 0 },
                                                 GripLine(a_side, s.grabPresentTilt), s.grabSeatSlabUnits, 4, &slabPoints)
                                           : byBox;
                const float byAll = byMesh && s.grabSeatSlabUnits > 0 ? SeatDepthOfPoints(box, held.modelPoints, normal, s.grabSeatUnits) : depth;
                const m::Vec3 seat = m::Scale(normal, depth * kHavokPerUnit);
                if (held.presenting) held.palmAt = m::Add(held.palmAt, seat);
                else if (held.easing) held.easeTo.t = m::Add(held.easeTo.t, seat);
                else held.inHand.t = m::Add(held.inHand.t, seat);
                REX::INFO("grab: hand {} seats it {:.1f} units off the palm, along ({:.2f} {:.2f} {:.2f}) in the hand{}", a_side, depth, normal.x, normal.y, normal.z,
                    byMesh ? std::format(", by its {} points (its bounds' corners: {:.1f}; all its points: {:.1f}, the hand's slab {:.1f} each way, by {} of them, [Grab] fSeatSlabUnits) ([Grab] bSeatByMesh)",
                                 held.modelPoints.size(), byBox, byAll, s.grabSeatSlabUnits, slabPoints)
                           : std::string());
            }
            // [Grab] bTakeDrawsIn: a thing taken in reach, with no saved hold, comes over fHoldEaseSeconds till the point of its model nearest the
            // palm is fSeatUnits in front of it, as HIGGS brings what's grabbed to the palm, instead of being held where it was met, which could
            // be a hand's width off, the fingers closing on nothing (the user's play test of 2026-11-27, F10 18:44:03: "stops at the second stage
            // of the grab, rather than being gripped by the player's hand").
            if (s.grabTakeDrawsIn && !a_what.pulled && !saved && !held.easing && !held.modelPoints.empty()) {
                const m::Vec3 normal = PalmNormal(a_side);
                const m::Vec3 palm{ s.grabPalm, 0, 0 };
                const m::Vec3 move = DrawIn(Compose(InUnits(held.inHand), held.modelInBody), held.modelPoints, palm, normal, s.grabSeatUnits);
                const float far = m::Length(move);
                if (far > s.grabTakeDrawInLeast && far <= s.grabTakeDrawInMost) {
                    held.easeFrom = held.inHand;
                    held.easeTo = held.inHand;
                    held.easeTo.t = m::Add(held.inHand.t, m::Scale(move, kHavokPerUnit));
                    held.easeTo_ = "the palm";
                    held.easeSeconds = s.grabHoldEaseSeconds;
                    held.easing = held.easeSeconds > 0;
                    if (!held.easing) held.inHand = held.easeTo;
                }
                REX::INFO("grab: hand {} {} the point of its {} nearest the palm {:.1f} units ({:.1f} {:.1f} {:.1f} in the hand) ([Grab] bTakeDrawsIn)", a_side,
                    far > s.grabTakeDrawInLeast && far <= s.grabTakeDrawInMost ? "draws in" : "leaves where it is", held.modelPoints.size(), far, move.x, move.y, move.z);
            }
            REX::INFO("grab: hand {} {} {:08X}, base {:08X}, body {}, {:.1f} units from the hand, preset {} now {}, {:.2f} kg, filter {:#x} now {:#x}, form flags {:08X}", a_side,
                a_what.pulled ? "pulls" : "took", a_what.ref->GetFormID(), a_what.ref->GetObjectReference()->GetFormID(), a_what.body, a_what.gap, preset, PresetOf(motion),
                MassOf(motion), filter, ours, a_what.ref->GetFormFlags());
            if (s.grabLog) {
                // Every body of what's taken: its collision objects' under its model, and the physics system's own list (hknpPhysicsSystem
                // +0x20 the body ids, +0x30 the constraints, after the world at +0x18 that BodyIdOf reads). The 28 Nov play: a pipe pistol
                // held by one body juddered, and the body it landed on later was another of its own.
                std::string bodies;
                int count = 0;
                ForEachBodyOf(a_world, a_what.ref->Get3D(), 8, [&](std::uint32_t a_id, RE::NiAVObject* a_node) {
                    ++count;
                    bodies += std::format(" {} ('{}', {:.2f} kg, preset {})", a_id, a_node->name.c_str(), MassOf(MotionOf(a_world, *BodyOf(a_world, a_id))), PresetOf(MotionOf(a_world, *BodyOf(a_world, a_id))));
                });
                std::string system;
                if (auto* const first = CollisionOf(a_what.ref->Get3D(), 4)) {
                    if (const auto* const sys = reinterpret_cast<const std::byte*>(first->system.get())) {
                        if (const auto* const instance = *reinterpret_cast<const std::byte* const*>(sys + 0x18)) {
                            const auto* const ids = *reinterpret_cast<const std::uint32_t* const*>(instance + 0x20);
                            const int n = *reinterpret_cast<const int*>(instance + 0x28), constraints = *reinterpret_cast<const int*>(instance + 0x38);
                            system = std::format("; its physics system {} bodies", n);
                            for (int i = 0; ids && i < std::min(n, 8); ++i) system += std::format(" {}", ids[i]);
                            system += std::format(", {} constraints", constraints);
                        }
                    }
                }
                REX::INFO("grab: {:08X} has {} bodies under its model:{}{}", a_what.ref->GetFormID(), count, bodies, system);
            }
            const float pulse = PickUpStrength(MassOf(motion));
            if (s.grabHaptics) if (auto* const headset = GetHeadset()) headset->Haptic(a_side, s.grabHapticSeconds, pulse);
            if (s.grabLog) REX::INFO("grab: hand {} pulse {:.2f} for {:.2f} s", a_side, pulse, s.grabHapticSeconds);
        }

        // [Grab] bThrownNoise: a thing let go is watched till it lands. Its velocity to start with is what Let has just set, so the jump from
        // the hold's to the throw's isn't taken for a landing.
        // [Grab] bThrownByWeight: a thing's weight, the game's (TESWeightForm::GetFormWeight, what the Pip-Boy shows) for an item a
        // base of which can be carried, else its physics mass, fThrownWeightPerKg a kilogram (a movable static's). a_what says which.
        float ThrownWeight(RE::TESObjectREFR* a_ref, float a_kg, const char*& a_what)
        {
            auto* const base = a_ref ? a_ref->GetObjectReference() : nullptr;
            using enum RE::ENUM_FORM_ID;
            const auto type = base ? base->GetFormType() : kNONE;
            const bool carried = type == kMISC || type == kWEAP || type == kARMO || type == kALCH || type == kAMMO || type == kBOOK || type == kKEYM ||
                                 type == kNOTE || type == kINGR || type == kCMPO;
            if (carried) {
                a_what = "the game's";
                return RE::TESWeightForm::GetFormWeight(base, nullptr);
            }
            a_what = "its physics mass, fThrownWeightPerKg";   // a movable static's weight function says -1 (twt4)
            return a_kg * GetSettings().grabThrownWeightPerKg;
        }

        void WatchLanding(RE::hknpBSWorld* a_world, const Held& a_held, const m::Vec3& a_v, float a_now)
        {
            const auto& s = GetSettings();
            std::erase_if(g_landing, [&](const Landing& a_l) { return a_l.body == a_held.body; });
            const auto* const body = BodyOf(a_world, a_held.body);
            const auto* const motion = MotionOf(a_world, *body);
            Landing l;
            l.ref = a_held.ref;
            l.body = a_held.body;
            l.shape = a_held.shape;
            l.layer = a_held.filter & 0x7F;
            l.kg = MassOf(motion);
            ModelBox box;
            if (const auto ref = a_held.ref.get(); ref && BoxOf(ref.get(), box)) l.size = 0.5f * box.s * m::Length(m::Sub(box.hi, box.lo));
            l.v = a_v;
            l.at = CentreOf(motion);
            l.from = a_now;
            l.until = a_now + s.grabLandWatchSeconds;
            g_landing.push_back(l);
        }

        // [Grab] bThrownByWeight: a throw of the hand's, fast enough to hurt (fHurtLeastSpeed), hurts by the thing's weight and the player's
        // Strength, and costs action points by them (fThrownActionPointsPerWeight). Short of them, it takes what's left and hurts by their
        // share of the cost. A slower let-go (a put-down) costs nothing and hurts as bThrownHurts does alone, as does a body or part of
        // someone (no weight of the game's; its parts' masses are Havok's).
        void ChargeThrow(Landing& a_l, float a_speed)
        {
            const auto& s = GetSettings();
            if (!s.grabThrownHurts || !s.grabThrownByWeight || a_speed < s.grabHurtLeastSpeed) return;
            auto* const me = RE::PlayerCharacter::GetSingleton();
            auto* const avs = RE::ActorValue::GetSingleton();
            const auto ref = a_l.ref.get();
            if (!me || !avs || !avs->actionPoints || !ref) return;
            if (ref->IsActor()) {
                if (s.grabLog) REX::INFO("grab: body {} of {:08X} thrown at {:.2f} m/s: someone, not weighed ([Grab] bThrownByWeight)", a_l.body, ref->GetFormID(), a_speed);
                return;
            }
            const char* what = "";
            a_l.byWeight = true;
            a_l.weight = ThrownWeight(ref.get(), a_l.kg, what);
            a_l.strength = avs->strength ? me->GetActorValue(*avs->strength) : grab::kThrowStrength;
            const float cost = grab::ThrowCost(a_l.weight, a_l.strength, s.grabThrownPointsPerWeight);
            const float have = me->GetActorValue(*avs->actionPoints);
            a_l.paid = grab::CostPaid(cost, have);
            const float take = std::min(cost, std::max(have, 0.0f));
            if (take > 0) me->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, *avs->actionPoints, -take);
            PublishWeighed();
            REX::INFO("grab: body {} thrown at {:.2f} m/s, weight {:.2f} ({}), Strength {:.0f}: {:.1f} action points of {:.1f}, from {:.1f} to {:.1f}, so it hurts {:.1f} "
                      "({:.0f} % paid) ([Grab] bThrownByWeight)", a_l.body, a_speed, a_l.weight, what, a_l.strength, take, cost, have, me->GetActorValue(*avs->actionPoints),
                grab::ThrownDamage(a_l.weight, a_l.strength, s.grabThrownDamagePerWeight) * a_l.paid, a_l.paid * 100);
        }

        // What it landed on: a ray from its centre last frame along the way it was going, as far as it went in the frame twice over and
        // its own size. The ray may start inside the thing itself; then it goes again from past that.
        rays::Hit LandedOn(const Landing& a_l, float a_dt)
        {
            const float speed = m::Length(a_l.v);
            if (speed < 1e-3f) return {};
            const m::Vec3 along = m::Scale(a_l.v, 1.0f / speed);
            const m::Vec3 from = m::Scale(a_l.at, 1.0f / kHavokPerUnit);
            const m::Vec3 to = m::Add(from, m::Scale(along, 2.0f * speed / kHavokPerUnit * std::max(a_dt, 1.0f / 90.0f) + a_l.size + 5.0f));
            auto hit = rays::Cast(from, to, a_l.layer);
            for (int i = 0; i < 2 && hit.hit && hit.body == a_l.body; ++i) hit = rays::Cast(m::Add(hit.point, along), to, a_l.layer);
            return hit;
        }

        // [Grab] bThrownBreaks: damage to a reference's destruction, queued for the game's main thread to apply. The game's own function
        // (2229197, 0x140c461e0) on the TaskQueueInterface (2698331, CommonLibF4's singleton): (queue, ref, damage, attacker, bool). Its two
        // callers in the exe, the Papyrus DamageObject functor (0x1411503b0) and 0x1406a66b3, pass no attacker; the functor's bool is
        // true, as here. HIGGS passes the player as the attacker, which may matter for ownership and crime: not done.
        void Damage(RE::TESObjectREFR* a_ref, float a_damage, float a_now)
        {
            using func_t = void(RE::TaskQueueInterface*, RE::TESObjectREFR*, float, RE::Actor*, bool);
            static REL::Relocation<func_t*> s_queueDamage{ REL::ID{ 2229197 } };
            auto* const queue = RE::TaskQueueInterface::GetSingleton();
            if (!a_ref || !queue) return;
            s_queueDamage(queue, a_ref, a_damage, nullptr, true);
            if (GetSettings().grabLog) {
                REX::INFO("grab: {:08X} (base {:08X}) damaged by {:.1f}", a_ref->GetFormID(), a_ref->GetObjectReference() ? a_ref->GetObjectReference()->GetFormID() : 0u, a_damage);
                g_damaged.push_back({ a_ref->GetHandle(), a_now + 1.0f, a_ref->Get3D(), a_damage });
            }
        }

        // [Grab] bSmashGlass: a form from "plugin|id" (hex), or none.
        RE::TESForm* FormFrom(const std::string& a_text)
        {
            const auto bar = a_text.find('|');
            if (bar == std::string::npos) return nullptr;
            auto* const handler = RE::TESDataHandler::GetSingleton();
            const auto id = static_cast<std::uint32_t>(std::strtoul(a_text.c_str() + bar + 1, nullptr, 16));
            return handler ? handler->LookupForm(id & 0xFFFFFF, a_text.substr(0, bar)) : nullptr;
        }

        // [Grab] bSmashGlass: Papyrus's ObjectReference.PlaceAtMe (2253499): (vm, stack, self, form, count, persist, disabled, delete when
        // able), self as GameScript's RefrOrInventoryObj (the reference first). The VM is for its errors; it makes the reference by
        // 2254270, called 0x229 in, and gives it back. An explosion's base placed so goes off there, as a script's does.
        struct SelfRef
        {
            RE::TESObjectREFR* ref = nullptr;
            RE::TESObjectREFR* container = nullptr;
            std::uint16_t      uniqueID = 0;
        };
        RE::TESObjectREFR* PlaceAtMe(RE::TESObjectREFR* a_at, RE::TESForm* a_form)
        {
            using Native_t = RE::TESObjectREFR*(RE::BSScript::IVirtualMachine*, std::uint32_t, SelfRef*, RE::TESForm*, std::int32_t, bool, bool, bool);
            static Native_t* const fn = [] {
                const bool ok = callsite::CallsTo(2253499, 0x229, 2254270);
                if (!ok) REX::WARN("grab: ObjectReference.PlaceAtMe isn't as expected, so a smashed bottle leaves no pieces ([Grab] bSmashGlass)");
                return ok ? reinterpret_cast<Native_t*>(REL::ID{ 2253499 }.address()) : nullptr;
            }();
            auto* const game = RE::GameVM::GetSingleton();
            auto* const vm = game ? game->GetVM().get() : nullptr;
            if (!fn || !vm || !a_at || !a_form) return nullptr;
            SelfRef self{ a_at };
            return fn(vm, 0, &self, a_form, 1, false, false, true);
        }

        // [Grab] bLog: the last smash's pieces, their 3D's scale logged once it's there (fSmashPiecesScale), within 3 s.
        struct PiecesWatch
        {
            RE::ObjectRefHandle ref;
            std::chrono::steady_clock::time_point until{};
        };
        PiecesWatch g_piecesWatch;
        void WatchPieces()
        {
            if (!g_piecesWatch.ref) return;
            const auto ref = g_piecesWatch.ref.get();
            auto* const root = ref ? ref->Get3D() : nullptr;
            if (root) {
                const auto* const blast = RE::fallout_cast<RE::Explosion*>(ref.get());
                REX::INFO("grab: the smash's pieces {:08X} drawn: the reference's scale {:.2f} (refScale/100), its 3D's {:.2f} here and {:.2f} in the world, its bound {:.1f} units; the explosion's own scale {}",
                    ref->GetFormID(), ref->refScale / 100.0f, root->local.scale, root->world.scale, root->worldBound.fRadius, blast ? std::format("{:.2f}", blast->scale) : std::string("not an explosion"));
                g_piecesWatch = {};
            } else if (!ref || std::chrono::steady_clock::now() > g_piecesWatch.until) {
                REX::INFO("grab: the smash's pieces {}", ref ? "never drew within 3 s" : "went before they drew");
                g_piecesWatch = {};
            }
        }

        // [Grab] bSmashGlass: whether a reference smashes, by its base's model (sSmashModels, sSmashNotModels). Not a persistent one
        // a master made, nor one in a quest's alias, which a quest or a script may still want, nor gear: clothes and armour (the eyeglasses' models are
        // GlassesGO.nif), weapons, ammo (the Thirst Zapper's Nuka-Cola bottles), books (the bottled messages) and keys.
        // Why not, or empty if it smashes: [Grab] bLog says it when one lands fast enough and stays whole.
        std::string WhyNoSmash(RE::TESObjectREFR* a_ref)
        {
            const auto& s = GetSettings();
            if (!a_ref) return "no reference";
            // The game makes every reference a plugin without the master flag made persistent, whatever its record says: NGVR's test
            // cell's (rfl2: 95 of 95, its plugin's records not persistent) and Weaponsmith Extended 2's in Sanctuary (rfl3: 6 of 6), while
            // Fallout4.esm's there are 35 of 216 and its loose things 0 of 7. So the flag says something only for a master's reference;
            // one in a quest's alias never smashes, whoever made it.
            const auto* const made = a_ref->GetFile(0);
            const bool masterMade = made && made->flags.any(RE::TESFile::RecordFlag::kMaster);
            if (!s.grabSmashPersistent && masterMade && (a_ref->GetFormFlags() & 0x400) != 0)
                return std::format("persistent, from {} (form flags {:08X}; [Grab] bSmashPersistent)", made->GetFilename(), a_ref->GetFormFlags());
            if (a_ref->extraList && a_ref->extraList->HasType(RE::EXTRA_DATA_TYPE::kAliasInstanceArray)) return "in a quest's alias";
            auto* const base = a_ref->GetObjectReference();
            using F = RE::ENUM_FORM_ID;
            if (const auto type = base ? base->GetFormType() : F::kNONE; type == F::kARMO || type == F::kWEAP || type == F::kAMMO || type == F::kBOOK || type == F::kKEYM)
                return std::format("worn, a weapon, ammo, a book or a key (form type {})", static_cast<int>(type));
            auto* const model = base ? base->As<RE::TESModel>() : nullptr;
            const char* const path = model ? model->GetModel() : nullptr;
            if (!path) return std::format("its base {:08X} has no model", base ? base->GetFormID() : 0);
            if (!SmashesByModel(path, s.grabSmashModels, s.grabSmashNotModels)) return std::format("its model '{}' isn't glass by sSmashModels and sSmashNotModels", path);
            return {};
        }

        bool Smashes(RE::TESObjectREFR* a_ref) { return WhyNoSmash(a_ref).empty(); }

        // [Grab] bSmashGlass: the glass sound at a_at (sSmashSound), the pieces there (sSmashPieces, an explosion), and the thing gone:
        // disabled, and one the game made (an FF form, dropped or placed) deleted once it can be, as a script's Delete. On the game's
        // main thread, from the landing watch.
        void Smash(RE::TESObjectREFR* a_ref, const m::Vec3& a_at, float a_speed)
        {
            const auto& s = GetSettings();
            bool played = false;
            auto* const sound = FormFrom(s.grabSmashSound);
            auto* const descriptor = sound ? sound->As<RE::BGSSoundDescriptorForm>() : nullptr;
            if (auto* const audio = RE::BSAudioManager::GetSingleton(); descriptor && audio) {
                RE::BSSoundHandle handle;
                if (audio->GetSoundHandle(handle, descriptor, 0.0f, 0x10, nullptr)) {
                    handle.SetPosition(RE::NiPoint3{ a_at.x, a_at.y, a_at.z });
                    played = handle.Play();
                }
            }
            auto* const pieces = FormFrom(s.grabSmashPieces);
            auto* const placed = pieces ? PlaceAtMe(a_ref, pieces) : nullptr;
            // [Grab] fSmashPiecesScale: VertibirdGlassExplosion's pieces are a vertibird's windows, about five times a bottle's (the user's
            // play test of 30 November, 14). Its reference made smaller before its 3D comes, the explosion's own scale with it.
            float scaled = 1.0f;
            if (placed && std::fabs(s.grabSmashPiecesScale - 1.0f) > 1e-3f) {
                placed->SetScale(s.grabSmashPiecesScale);
                if (auto* const blast = RE::fallout_cast<RE::Explosion*>(placed)) blast->scale = s.grabSmashPiecesScale;
                scaled = s.grabSmashPiecesScale;
            }
            if (placed && s.grabLog) g_piecesWatch = { placed->GetHandle(), std::chrono::steady_clock::now() + std::chrono::seconds(3) };
            if (s.grabLog) {
                auto* const base = a_ref->GetObjectReference();
                auto* const model = base ? base->As<RE::TESModel>() : nullptr;
                REX::INFO("grab: {:08X} ('{}') smashed landing at {:.2f} m/s at ({:.0f} {:.0f} {:.0f}): the sound {} {}, the pieces {} {} at {:.2f} of their size ([Grab] bSmashGlass)",
                    a_ref->GetFormID(), model && model->GetModel() ? model->GetModel() : "", a_speed, a_at.x, a_at.y, a_at.z, s.grabSmashSound,
                    played ? "playing" : descriptor ? "failed" : "not found", s.grabSmashPieces, placed ? std::format("made {:08X}", placed->GetFormID()) : pieces ? std::string{ "not made" } : std::string{ "not found" },
                    scaled);
            }
            a_ref->Disable();
            if ((a_ref->GetFormID() >> 24) == 0xFF) a_ref->SetWantsDelete(true);
        }

        // For the log: a second after the damage, whether the reference is still there and has the same 3D.
        void LookAtDamaged(float a_now)
        {
            for (auto it = g_damaged.begin(); it != g_damaged.end();) {
                if (a_now < it->at) { ++it; continue; }
                const auto ref = it->ref.get();
                if (!ref) REX::INFO("grab: a second after the damage, the reference is gone");
                else REX::INFO("grab: a second after the damage, {:08X} {}{}, its 3D {}", ref->GetFormID(), ref->IsDisabled() ? "disabled" : "enabled", ref->IsDeleted() ? ", deleted" : "",
                    ref->Get3D() == it->model ? "the same" : ref->Get3D() ? "replaced" : "gone");
                it = g_damaged.erase(it);
            }
        }

        // [Grab] bThrownHurts with bLog: the game's own hit event for the hit made, so the log shows whom the game takes as the hitter
        // (its cause, the HitData's aggressor) at the consumer, not only what was written.
        struct HurtLog final : RE::BSTEventSink<RE::TESHitEvent>
        {
            std::atomic<std::uint32_t> target{ 0 };
            std::atomic<std::int64_t>  until{ 0 };   // steady clock ticks: the event comes later than the hit
            RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent& a_event, RE::BSTEventSource<RE::TESHitEvent>*) override
            {
                const std::uint32_t wanted = target.load();
                if (!wanted || !a_event.target || a_event.target->GetFormID() != wanted || std::chrono::steady_clock::now().time_since_epoch().count() > until.load())
                    return RE::BSEventNotifyControl::kContinue;
                const auto cause = a_event.cause.get();
                REX::INFO("grab: the game's hit event on {:08X}: its cause {}, hit data {}, {:.3f} to health", wanted,
                    cause ? std::format("{:08X}{}", cause->GetFormID(), cause == RE::PlayerCharacter::GetSingleton() ? " (the player)" : "") : std::string{ "none" },
                    a_event.usesHitData ? "yes" : "no", a_event.usesHitData ? a_event.hitData.healthDamage : 0.0f);
                return RE::BSEventNotifyControl::kContinue;
            }
        };
        HurtLog g_hurtLog;

        // [Grab] bThrownHurts and bThrownPushes: whom a landing the ray didn't name struck. The ray goes from the thing's centre, and a typewriter strikes a
        // capsule with a corner its centre passes by (trs2: the raider pushed 57 units back, no landing on him), or meets the head
        // (lpt5: at z 122, its way changed 0.93 across and 0.92 up). Someone living whose upright body the thing's centre is within its
        // size of, and whom its change of way across the ground points away from. Low by their feet, at least as much across as up: the
        // floor turns a thing more up than across (trf2: 1.33 across, 1.10 up, the thing against the raider's legs). And touching them:
        // a ray from its centre to their middle at its height meets them first, within its size, so a wall or a counter beside someone
        // that the thing hit doesn't name them.
        // a_over (a throwable's, [Throw] bThrownAsObjects): one that isn't touching them level is looked for toward their chest too, so one that
        // glances off the top of a head counts: a ray level from there passes over them (objd). a_point: where toward them it was found.
        RE::NiPointer<RE::Actor> Struck(RE::PlayerCharacter* a_me, const Landing& a_l, const m::Vec3& a_v, const m::Vec3& a_at, bool a_over = false, m::Vec3* a_point = nullptr)
        {
            constexpr float kRadius = 35, kHeight = 180;   // units: a capsule a little wider than a person's, a super mutant's height
            constexpr float kLow = 15, kLeastAcross = 0.3f;  // units over its size above their feet; m/s across, for a way to point
            constexpr float kTouch = 10;                      // units past its size to their body
            auto* const lists = RE::ProcessLists::GetSingleton();
            const m::Vec3 change = m::Sub(a_v, a_l.v);
            const float across = std::hypot(change.x, change.y);
            if (!lists || across < kLeastAcross) return {};
            RE::NiPointer<RE::Actor> best;
            float nearest = 1e9f;
            for (const auto& h : lists->highActorHandles) {
                auto a = h.get();
                if (!a || a.get() == a_me || a->IsDead(false)) continue;
                const auto& p = a->data.location;
                const float dx = a_at.x - p.x, dy = a_at.y - p.y, flat = std::hypot(dx, dy);
                if (flat > a_l.size + kRadius || a_at.z < p.z - 10 || a_at.z > p.z + kHeight) continue;
                if (a_at.z < p.z + a_l.size + kLow && across < change.z) continue;
                if (flat > 1 && (change.x * dx + change.y * dy) < 0.3f * across * flat) continue;
                m::Vec3 middle{ p.x, p.y, std::clamp(a_at.z, p.z + 10, p.z + kHeight - 10) };
                if (m::Length(m::Sub(middle, a_at)) > 1) {
                    rays::Hit touch;
                    bool them = false;
                    const auto toward = [&] {
                        const m::Vec3 to = m::Sub(middle, a_at), along = m::Scale(to, 1.0f / m::Length(to));
                        touch = rays::Cast(a_at, middle, a_l.layer);
                        for (int i = 0; i < 2 && touch.hit && touch.body == a_l.body; ++i) touch = rays::Cast(m::Add(touch.point, along), middle, a_l.layer);
                        them = touch.hit && touch.object && RE::TESObjectREFR::FindReferenceFor3D(touch.object) == a.get();
                        return them && m::Length(m::Sub(touch.point, a_at)) <= a_l.size + kTouch;
                    };
                    bool touching = toward();
                    constexpr float kChest = 90;   // units over their feet
                    if (!touching && a_over && a_at.z > p.z + kChest + 1) {
                        middle.z = p.z + kChest;
                        touching = toward();
                    }
                    if (!touching) {
                        if (GetSettings().grabLog)
                            REX::INFO("grab: body {} by {:08X} but not touching them: the ray to their middle {}", a_l.body, a->GetFormID(),
                                !touch.hit ? std::string{ "met nothing" } : !them ? std::format("met layer {} first", touch.layer)
                                                                               : std::format("met them {:.0f} units off, past its size {:.0f}", m::Length(m::Sub(touch.point, a_at)), a_l.size));
                        continue;
                    }
                }
                if (flat < nearest) {
                    nearest = flat;
                    best = a;
                    if (a_point) *a_point = middle;
                }
            }
            return best;
        }

        // [Grab] bThrownHurts: PLANCK's ApplyPhysicsDamage in the game's own steps, as the character controller's collision handler (2230727)
        // takes them for a thing that hits someone: HitData's constructor (2236839), its fill from a physical hit (2236850: the hit's place,
        // the thing's normal and velocity in units, its collision object, as DamageImpactData lays them out), the target's hit (2231111,
        // when there's health damage) and the destructor (2236841). The handler's damage (2208698) is a step by mass, 0 under
        // fPhysicsDamage1Mass (20 in Fallout4.esm), times 1 + fPhysicsDamageSpeedMult a unit a second past fPhysicsDamageSpeedMin (500), else
        // 0. It leaves the aggressor unset (bar Skyrim's telekinesis property, 0xcb2f): PLANCK makes it the player, so does this. Where the
        // handler hits on its own this adds nothing: whether it's this or the game's, the throw's hurt someone. True once it's done.
        bool Hurt(RE::PlayerCharacter* a_me, RE::Actor* a_target, RE::TESObjectREFR* a_thing, const Landing& a_l, const rays::Hit& a_hit, float a_speed, const m::Vec3& a_at)
        {
            const auto& s = GetSettings();
            if (!a_target || !a_thing) return false;
            if (a_target->IsDead(false)) {
                if (s.grabLog) REX::INFO("grab: body {} on {:08X}: dead already, no hurt", a_l.body, a_target->GetFormID());
                return false;
            }
            if ((a_l.byWeight ? !(a_l.weight > 0) : a_l.kg < s.grabHurtLeastKg) || a_speed < s.grabHurtLeastSpeed) {
                if (s.grabLog) REX::INFO("grab: body {} on {:08X} at {:.2f} m/s, {:.2f} kg: under [Grab] fHurtLeastSpeed {:.2f} or fHurtLeastKg {:.2f}, no hurt", a_l.body,
                    a_target->GetFormID(), a_speed, a_l.kg, s.grabHurtLeastSpeed, s.grabHurtLeastKg);
                return false;
            }
            auto* const gmst = RE::GameSettingCollection::GetSingleton();
            const auto setting = [&](const char* a_name, float a_or) {
                auto* const found = gmst ? gmst->GetSetting(a_name) : nullptr;
                return found && found->GetType() == RE::Setting::SETTING_TYPE::kFloat ? found->GetFloat() : a_or;
            };
            const float mass1 = setting("fPhysicsDamage1Mass", 20), mass2 = setting("fPhysicsDamage2Mass", 50), mass3 = setting("fPhysicsDamage3Mass", 100);
            const float damage1 = setting("fPhysicsDamage1Damage", 1), damage2 = setting("fPhysicsDamage2Damage", 5), damage3 = setting("fPhysicsDamage3Damage", 100);
            const float least = setting("fPhysicsDamageSpeedMin", 500);
            const float units = a_speed / kHavokPerUnit;
            // The game's own goes by its own reading of the hit: its speed against them or its own, whichever is more, so as never to
            // hurt twice (trf1: 448 against the falling raider, 585 its own, and the game's own had hit).
            const float ownUnits = std::max(units, m::Length(a_l.v) / kHavokPerUnit);
            const float heavy = a_l.kg >= mass3 ? damage3 : a_l.kg >= mass2 ? damage2 : damage1;
            const float speedBase = setting("fPhysicsDamageSpeedBase", 1), speedMult = setting("fPhysicsDamageSpeedMult", 0.0001f);
            const bool gameOwn = a_l.kg >= mass1 && ownUnits > least;
            if (gameOwn && !a_l.byWeight) {
                if (s.grabLog) REX::INFO("grab: body {} on {:08X} at {:.0f} units a second, {:.1f} kg: the game's own hurts with it ([Grab] bThrownHurts adds nothing)", a_l.body, a_target->GetFormID(), ownUnits, a_l.kg);
                return true;
            }
            // [Grab] bThrownByWeight: by its weight and the thrower's Strength, times the share of the throw's cost paid, less what the game's
            // own physics damage does where it hurts too (by the physics mass, so the two add up to the weight's).
            float damage = 0;
            if (a_l.byWeight) {
                const float byWeight = grab::ThrownDamage(a_l.weight, a_l.strength, s.grabThrownDamagePerWeight) * a_l.paid;
                // Without the hook on the game's own (above), it hurts too, a hit at least this much each frame they touch.
                const float own = gameOwn && !g_massHookOn ? planck::ThrownDamage(a_l.kg, ownUnits, mass1, damage1, heavy, speedBase, speedMult, least) : 0.0f;
                damage = byWeight - own;
                if (own > 0 && s.grabLog)
                    REX::INFO("grab: body {} on {:08X} at {:.0f} units a second, {:.1f} kg: the game's own hurts {:.2f} of the weight's {:.2f} ([Grab] bThrownByWeight)", a_l.body,
                        a_target->GetFormID(), ownUnits, a_l.kg, own, byWeight);
                if (!(damage > 0)) return own > 0;
            } else {
                damage = planck::ThrownDamage(a_l.kg, units, mass1, damage1, heavy, speedBase, speedMult, least);
            }
            auto* const collision = CollisionOf(a_thing->Get3D(), 4);
            if (!collision || !(damage > 0)) return false;

            struct alignas(16) Impact
            {
                RE::NiPoint3A location, normal, velocity;
                RE::bhkNPCollisionObject* collision;
            };
            const float v = m::Length(a_l.v);
            const m::Vec3 back = v > 1e-3f ? m::Scale(a_l.v, -1.0f / v) : m::Vec3{ 0, 0, 1 };   // the ray's normal on a body isn't to be had (Rays.h)
            const m::Vec3 where = a_hit.hit ? a_hit.point : a_at;
            const m::Vec3 velocity = m::Scale(a_l.v, 1.0f / kHavokPerUnit);
            Impact impact{};
            impact.location = RE::NiPoint3A{ where.x, where.y, where.z };
            impact.normal = RE::NiPoint3A{ back.x, back.y, back.z };
            impact.velocity = RE::NiPoint3A{ velocity.x, velocity.y, velocity.z };
            impact.collision = collision;

            using Make_t = void (*)(RE::HitData*);
            using Fill_t = void (*)(RE::HitData*, RE::TESObjectREFR*, RE::Actor*, float, const Impact*);
            using Take_t = void (*)(RE::Actor*, RE::HitData*);
            static REL::Relocation<Make_t> make{ REL::ID{ 2236839 } };
            static REL::Relocation<Fill_t> fill{ REL::ID{ 2236850 } };
            static REL::Relocation<Take_t> take{ REL::ID{ 2231111 } };
            static REL::Relocation<Make_t> unmake{ REL::ID{ 2236841 } };
            alignas(16) std::byte storage[sizeof(RE::HitData)];   // the game's constructor and destructor, not the library's members'
            auto* const hit = reinterpret_cast<RE::HitData*>(storage);
            make(hit);
            fill(hit, a_thing, a_target, damage, &impact);
            // The aggressor's handle is the player's reference handle: one handle space, and the library's ActorHandle from a pointer
            // doesn't build. HitData's +40 is the handle's 32 bits alone.
            static_assert(offsetof(RE::HitData, aggressor) == 0x40);
            const std::uint32_t mine = a_me->GetHandle().get_handle();
            std::memcpy(reinterpret_cast<std::byte*>(hit) + 0x40, &mine, sizeof(mine));
            const float health = hit->healthDamage;
            const auto* const healthInfo = RE::ActorValue::GetSingleton()->health;
            const float before = healthInfo ? a_target->GetActorValue(*healthInfo) : 0;
            if (s.grabLog) {
                static const bool s_sunk = [] { auto* const source = RE::TESHitEvent::GetEventSource(); if (source) source->RegisterSink(&g_hurtLog); return source != nullptr; }();
                if (s_sunk) {
                    g_hurtLog.target = a_target->GetFormID();
                    g_hurtLog.until = (std::chrono::steady_clock::now() + std::chrono::seconds(1)).time_since_epoch().count();
                }
            }
            if (health > 0) take(a_target, hit);
            unmake(hit);
            if (s.grabLog) REX::INFO("grab: body {} ({:.2f} kg) hurts {:08X} at {:.0f} units a second: {:.3f} of {}, {:.3f} of health in the hit; it had {:.2f} ([Grab] bThrownHurts)",
                a_l.body, a_l.kg, a_target->GetFormID(), units, damage, a_l.byWeight ? std::format("damage by its weight {:.2f}, Strength {:.0f}, {:.0f} % paid", a_l.weight, a_l.strength, a_l.paid * 100) : std::string{ "the game's physics damage" },
                health, before);
            return true;
        }

        // Each frame: a frame's change in velocity of fLandChange or more is a landing. The speed it's taken at is last frame's against
        // what the ray finds it landed on (nothing found is the ground, still). On someone, nothing: HIGGS leaves actors out too.
        // SetActorsDetectionEvent (2231738) is what Papyrus's CreateDetectionEvent calls, from a VM thread; this is the game's main thread.
        void WatchLandings(RE::hknpBSWorld* a_world, RE::PlayerCharacter* a_me, float a_now, float a_dt)
        {
            const auto& s = GetSettings();
            constexpr float kLeastPush = 0.05f;   // bThrownPushes: a blow's push times this, or nothing
            for (auto it = g_landing.begin(); it != g_landing.end();) {
                auto& l = *it;
                // Still its reference's own body. A freed slot can keep its id and shape: a lunch box's destruction swapped its body out
                // and the watcher read a freed motion (brk1, a crash 1.5 s after the damage).
                const auto self = l.ref.get();
                const bool held = g_held[0].body == l.body || g_held[1].body == l.body;
                if (!(s.grabThrownNoise || s.grabThrownBreaks || s.grabThrownHurts || s.grabThrownPushes || s.grabSmashGlass) || a_now > l.until || held || !self || self->IsDeleted() || BodyIdOf(a_world, self.get()) != l.body) {
                    if (s.grabLog && a_now <= l.until)
                        REX::INFO("grab: body {} no longer watched for landings: {}", l.body, held ? "held again" : !self || self->IsDeleted() ? "its reference gone" : "its reference's body changed");
                    it = g_landing.erase(it);
                    continue;
                }
                const auto* const body = BodyOf(a_world, l.body);
                if (body->m_shape != l.shape) {
                    if (s.grabLog) REX::INFO("grab: body {} no longer watched for landings: its shape changed", l.body);
                    it = g_landing.erase(it);
                    continue;
                }
                const auto* const motion = MotionOf(a_world, *body);
                const m::Vec3 v = VelocityOf(motion);
                // bThrownHurts and bThrownPushes look at every landing till the throw's met someone: let go, the palm kicks a thing as it
                // parts, a landing that would keep the one on someone 0.05 to 0.19 s later quiet (trl3, trf1).
                const bool quiet = a_now < l.quietUntil;
                const bool forSomeone = (s.grabThrownHurts && !l.hurt) || (s.grabThrownPushes && !l.pushed);
                const bool changed = (!quiet || forSomeone) && Landed(l.v, v, s.grabLandChange);
                const auto hit = changed ? LandedOn(l, a_dt) : rays::Hit{};
                // [Grab] fLandPartingSeconds: the palm kicks a thing as it parts, 3 to 28 ms after the let-go in mid-air with nothing under
                // the ray. Taken as a landing, bThrownBreaks damaged the thing as it left the hand and ended the watch, so its real landing
                // made no noise and broke nothing (trs9, the user's INI).
                const bool parting = changed && !hit.hit && a_now - l.from < s.grabLandPartingSeconds;
                if (parting && s.grabLog)
                    REX::INFO("grab: body {}'s way changed by {:.2f} m/s {:.3f} s after the let-go with nothing under it: the hand parting, not a landing ([Grab] fLandPartingSeconds)",
                        l.body, m::Length(m::Sub(v, l.v)), a_now - l.from);
                if (changed && !parting) {
                    if (!quiet) l.quietUntil = a_now + s.grabLandEverySeconds;
                    auto* const onRef = hit.hit && hit.object ? RE::TESObjectREFR::FindReferenceFor3D(hit.object) : nullptr;
                    const bool onSomeone = onRef && onRef->As<RE::Actor>();
                    const bool onHand = hit.hit && (hit.layer == static_cast<std::uint32_t>(s.physicsLayer) || hit.layer == static_cast<std::uint32_t>(s.physicsWeaponLayer));
                    m::Vec3 other{};
                    if (hit.hit && hit.body != kNoBody) other = VelocityOf(MotionOf(a_world, *BodyOf(a_world, hit.body)));
                    const float speed = m::Length(m::Sub(l.v, other));
                    const m::Vec3 at = m::Scale(CentreOf(motion), 1.0f / kHavokPerUnit);
                    // bThrownHurts: whom the ray missed but the thing struck, as someone for the noise and the breaking too (lpt3 made both).
                    const auto struck = forSomeone && !onHand && !onSomeone ? Struck(a_me, l, v, at) : RE::NiPointer<RE::Actor>{};
                    const bool bySomeone = onSomeone || struck;
                    const int level = higgs::SoundLevelByMass(l.kg, s.grabNoiseSilentKg, s.grabNoiseNormalKg, s.grabNoiseLoudKg);
                    const bool noise = !quiet && s.grabThrownNoise && !bySomeone && !onHand && speed >= s.grabNoiseLeastSpeed && a_me->currentProcess;
                    if (s.grabLog) {
                        REX::INFO("grab: body {} ({:.1f} kg) landed at {:.2f} m/s, from ({:.2f} {:.2f} {:.2f}) to ({:.2f} {:.2f} {:.2f}) m/s, at ({:.0f} {:.0f} {:.0f}); on {}{}{}{}",
                            l.body, l.kg, speed, l.v.x, l.v.y, l.v.z, v.x, v.y, v.z, at.x, at.y, at.z,
                            hit.hit ? std::format("layer {} body {}", hit.layer, hit.body) : std::string{ "nothing the ray found" },
                            onRef ? std::format(", {:08X}", onRef->GetFormID()) : std::string{}, onSomeone ? ", someone: no noise" : onHand ? ", a hand: no noise" : "",
                            quiet ? " (inside the quiet time: for bThrownHurts and bThrownPushes only)" : "");
                    }
                    if (noise) {
                        const auto ref = l.ref.get();
                        a_me->currentProcess->SetActorsDetectionEvent(a_me, RE::NiPoint3{ at.x, at.y, at.z }, level, ref.get());
                        if (s.grabLog) {
                            const auto* const high = a_me->currentProcess->high;
                            const auto* const e = high ? high->actorsGeneratedDetectionEvent : nullptr;
                            REX::INFO("grab: a noise of level {} at ({:.0f} {:.0f} {:.0f}); the player's detection event now {}", level, at.x, at.y, at.z,
                                e ? std::format("level {} at ({:.0f} {:.0f} {:.0f})", e->actionValue, e->location.x, e->location.y, e->location.z) : std::string{ "none" });
                        }
                    }
                    if (s.grabThrownHurts && !l.hurt && !onHand) {
                        if (onSomeone) l.hurt = Hurt(a_me, onRef->As<RE::Actor>(), self.get(), l, hit, speed, at);
                        else if (struck) {
                            if (s.grabLog) REX::INFO("grab: body {} struck {:08X}, whom the ray from its centre missed: its way changed by ({:.2f} {:.2f} {:.2f}) m/s",
                                l.body, struck->GetFormID(), v.x - l.v.x, v.y - l.v.y, v.z - l.v.z);
                            l.hurt = Hurt(a_me, struck.get(), self.get(), l, {}, m::Length(l.v), at);
                        }
                    }
                    // [Grab] bThrownPushes: the body part it met is pushed along its way, as a blow's is with [Melee] bSoftBody, by its momentum:
                    // fPushMomentum kilograms metres a second pushes as a blow of fSoftBodyDamageRef. Once a throw.
                    if (s.grabThrownPushes && !l.pushed && !onHand && (onSomeone || struck)) {
                        auto* const them = onSomeone ? onRef->As<RE::Actor>() : struck.get();
                        const float way = m::Length(l.v);
                        const float momentum = l.kg * way;
                        const float scale = s.grabPushMomentum > 0 ? std::min(momentum / s.grabPushMomentum, s.softBodyMostScale) : 0.0f;
                        l.pushed = true;
                        if (s.grabLog)
                            REX::INFO("grab: body {} ({:.2f} kg at {:.2f} m/s) pushes {:08X}{}: x{:.2f} of a blow's push ([Grab] bThrownPushes){}", l.body, l.kg, way, them->GetFormID(),
                                onSomeone ? "" : ", struck", scale, !s.softBody ? ", but [Melee] bSoftBody is off" : scale < kLeastPush ? ", too little to give" : "");
                        if (scale >= kLeastPush && way > 1e-4f)
                            softbody::Struck(them, onSomeone ? hit.body : kNoBody, at, m::Scale(l.v, 1.0f / way), 0, scale);
                    }
                    // [Grab] bSmashGlass: glass by its model's name that lands this fast smashes, on someone too (after the hurt), not on a
                    // hand (the user's play test of 29 November, Q1: a glass sound, pieces, and the bottle gone). Not damaged by bThrownBreaks
                    // first, which ends the watch.
                    const bool fastGlass = !quiet && s.grabSmashGlass && !onHand && speed >= s.grabSmashLeastSpeed;
                    const std::string noSmash = fastGlass ? WhyNoSmash(self.get()) : std::string{};
                    const bool smash = fastGlass && noSmash.empty();
                    if (fastGlass && !smash && s.grabLog)
                        REX::INFO("grab: {:08X} landed at {:.2f} m/s and doesn't smash: {} ([Grab] bSmashGlass)", self->GetFormID(), speed, noSmash);
                    // bThrownBreaks: HIGGS's rule. What it lands on is damaged if this is at least as heavy (a static reads as too heavy to
                    // lift), and this always is. What it lands on isn't this: the ray started past it.
                    if (!quiet && s.grabThrownBreaks && !bySomeone && !onHand && speed >= s.grabBreakLeastSpeed) {
                        const float hitKg = hit.hit && hit.body != kNoBody ? MassOf(MotionOf(a_world, *BodyOf(a_world, hit.body))) : 1e9f;
                        if (onRef && onRef != self.get() && s.grabBreakDamage > 0 && higgs::DamagesWhatItHits(l.kg, hitKg)) Damage(onRef, s.grabBreakDamage, a_now);
                        if (s.grabBreakSelfDamage > 0 && !smash) {
                            Damage(self.get(), s.grabBreakSelfDamage, a_now);
                            l.until = 0;   // its destruction may swap its body out: no more watching
                        }
                    }
                    if (smash) {
                        Smash(self.get(), at, speed);
                        l.until = 0;
                    }
                }
                l.v = v;
                l.at = CentreOf(motion);
                ++it;
            }
        }

        // iPullMode 3. Havok's gravity, its metres a second squared (Throw.cpp's thr4 flight fits 9.3 to 10).
        constexpr float kHavokGravity = 9.81f * m::kUnitsPerMetre * kHavokPerUnit;

        bool IsLaunched(std::uint32_t a_body)
        {
            return a_body != kNoBody && (g_launched[0].body == a_body || g_launched[1].body == a_body);
        }

        // Within fPullAimSeconds of the flick it's given the velocity that brings it to its target in what's left of its flight
        // (HiggsLogic.h PullVelocity), with no spin. After that it flies on its own.
        void Aim(RE::hknpBSWorld* a_world, const Launched& a_l, float a_now)
        {
            const auto& s = GetSettings();
            const float flown = a_now - a_l.at;
            if (flown > s.grabPullAimSeconds) return;
            const m::Vec3 centre = CentreOf(MotionOf(a_world, *BodyOf(a_world, a_l.body)));
            const float from[3]{ centre.x, centre.y, centre.z }, to[3]{ a_l.target.x, a_l.target.y, a_l.target.z };
            float v[3];
            higgs::PullVelocity(from, to, std::max(a_l.seconds - flown, 0.05f), kHavokGravity, v);
            a_world->ActivateBody(IdOf(a_l.body));
            a_world->SetBodyVelocity(IdOf(a_l.body), ToHk(m::Vec3{ v[0], v[1], v[2] }), ToHk(m::Vec3{}));
        }

        // The flick sends it: woken, kept out of the player's way for its flight and the catch after (g_leaving gives its filter back, or a
        // catch takes it from there), and aimed at a_palm (units). Its flight takes HIGGS's time for the distance.
        void Launch(RE::hknpBSWorld* a_world, int a_side, RE::TESObjectREFR* a_ref, std::uint32_t a_body, const m::Vec3& a_palm, std::uint32_t a_group, float a_now)
        {
            const auto& s = GetSettings();
            RE::bhkNPCollisionObject* collision = nullptr;
            if (!a_ref || BodyIdOf(a_world, a_ref, &collision) != a_body || !collision) return;
            if (IsAsleep(PresetOf(MotionOf(a_world, *BodyOf(a_world, a_body))))) collision->SetMotionType(Preset::kDynamic);
            std::uint32_t filter = BodyOf(a_world, a_body)->m_collisionFilterInfo;
            for (auto it = g_leaving.begin(); it != g_leaving.end(); ++it) {
                if (it->body == a_body) { filter = it->filter; g_leaving.erase(it); break; }
            }
            for (auto& other : g_launched) if (other.body == a_body) other = {};
            const auto& body = *BodyOf(a_world, a_body);
            const m::Vec3 centre = CentreOf(MotionOf(a_world, body));
            auto& l = g_launched[a_side];
            l = {};
            l.ref = a_ref->GetHandle();
            l.body = a_body;
            l.form = a_ref->GetFormID();
            l.at = a_now;
            l.target = m::Scale(m::Add(a_palm, m::Vec3{ 0, 0, s.grabPullAimAbove }), kHavokPerUnit);
            const float span = m::Length(m::Sub(l.target, centre));
            l.seconds = std::max(higgs::PullSeconds(span, s.grabPullTimeA, s.grabPullTimeB, s.grabPullTimeC), 0.1f);
            const std::uint32_t ours = InGroup(filter, a_group);
            a_world->SetBodyCollisionFilterInfo(IdOf(a_body), ours);
            g_leaving.push_back({ a_body, body.m_shape, filter, ours, a_now + l.seconds + s.grabPullCatchAfter });
            LeaveSiblings(GroupWholeModel(a_world, a_ref, a_body, a_group), a_now + l.seconds + s.grabPullCatchAfter, false);
            Aim(a_world, l, a_now);
            REX::INFO("grab: hand {} sent {:08X} flying from {:.0f} units, to reach the palm in {:.2f} s (iPullMode 3)", a_side, l.form, span / kHavokPerUnit, l.seconds);
            if (s.grabHaptics) if (auto* const headset = GetHeadset()) headset->Haptic(a_side, s.grabHapticSeconds * 0.5f, s.grabHapticStrength * 0.5f);
        }

        // Each frame: the flicked things aimed, followed, and left alone once they're gone or fPullCatchAfterSeconds past their flight.
        void StepLaunched(RE::hknpBSWorld* a_world, float a_now)
        {
            const auto& s = GetSettings();
            for (int side = 0; side < 2; ++side) {
                auto& l = g_launched[side];
                if (!l.Any()) continue;
                const auto ref = l.ref.get();
                if (!ref || ref->IsDeleted() || ref->IsDisabled() || BodyIdOf(a_world, ref.get()) != l.body) {
                    REX::INFO("grab: hand {}'s flicked {:08X} is gone", side, l.form);
                    l = {};
                    continue;
                }
                Xform hand;
                const bool tracked = hands::WorldHand(side, hand);
                const m::Vec3 palm = tracked ? hands::Apply(hand, { s.grabPalm, 0, 0 }) : m::Vec3{};
                if (tracked && a_now - l.at <= s.grabPullAimTrack) l.target = m::Scale(m::Add(palm, m::Vec3{ 0, 0, s.grabPullAimAbove }), kHavokPerUnit);
                Aim(a_world, l, a_now);
                const auto& body = *BodyOf(a_world, l.body);
                const auto* const motion = MotionOf(a_world, body);
                if (tracked) {
                    const float gap = Gap(m::Scale(palm, kHavokPerUnit), CentreOf(motion), FromHalf(body.m_radiusOfComCenteredBoundingSphere.m_value)) / kHavokPerUnit;
                    if (gap < l.closest) { l.closest = gap; l.closestAt = a_now - l.at; }
                    if (s.grabLog) {
                        const m::Vec3 c = m::Scale(CentreOf(motion), 1.0f / kHavokPerUnit);
                        REX::INFO("grab: hand {}'s flicked body {} {:.2f} s out: at ({:.1f} {:.1f} {:.1f}), {:.1f} units from the palm at ({:.1f} {:.1f} {:.1f}), going {:.0f} a second", side, l.body,
                            a_now - l.at, c.x, c.y, c.z, gap, palm.x, palm.y, palm.z, m::Length(VelocityOf(motion)) / kHavokPerUnit);
                    }
                }
                if (a_now - l.at > l.seconds + s.grabPullCatchAfter) {
                    REX::INFO("grab: hand {}'s flicked {:08X} wasn't caught: it came within {:.1f} units of the palm {:.2f} s after the flick, of a {:.2f} s flight", side, l.form, l.closest,
                        l.closestAt, l.seconds);
                    l = {};
                }
            }
        }

        // A flicked thing within fPullCatchUnits of a_palm (units), the nearest; a_from says which hand flicked it.
        Candidate Catchable(RE::hknpBSWorld* a_world, const m::Vec3& a_palm, int& a_from)
        {
            const auto& s = GetSettings();
            Candidate best;
            a_from = -1;
            const m::Vec3 palm = m::Scale(a_palm, kHavokPerUnit);
            for (int i = 0; i < 2; ++i) {
                const auto& l = g_launched[i];
                if (!l.Any()) continue;
                const auto ref = l.ref.get();
                if (!ref) continue;
                const auto& body = *BodyOf(a_world, l.body);
                const float gap = Gap(palm, CentreOf(MotionOf(a_world, body)), FromHalf(body.m_radiusOfComCenteredBoundingSphere.m_value)) / kHavokPerUnit;
                if (gap > s.grabPullCatch || gap >= best.gap) continue;
                best = { ref.get(), l.body, gap, true };
                a_from = i;
            }
            return best;
        }

        void Let(RE::hknpBSWorld* a_world, int a_side, bool a_throw, float a_now)
        {
            const auto& s = GetSettings();
            auto& held = g_held[a_side];
            if (!held.Any()) return;
            // bTwoHands: the other hand still has it. It isn't thrown or given its filter back; the other keeps it, with how it's been moving.
            if (auto& other = g_held[1 - a_side]; g_two.on && other.Any() && other.body == held.body) {
                if (a_side == g_two.first) { other.recent = held.recent; other.spin = held.spin; }
                if (other.siblings.empty()) other.siblings = std::move(held.siblings);
                REX::INFO("grab: hand {} let go of body {}, which hand {} still holds", a_side, held.body, 1 - a_side);
                held = {};
                KeepAlone(a_world, 1 - a_side, "the other hand let go");
                return;
            }
            if (StillThere(a_world, held.body, held.shape, held.ourFilter)) {
                m::Vec3 v;
                bool handThrow = false;   // [Grab] bThrownByWeight: the hand's own throw, which may cost action points
                // Either way it's set: what it's been told last may be the top speed, pressing it into the floor, and that would go with it.
                m::Vec3 spin{};
                // [Grab] bPullForgetsSpeed: let go within fThrowSeconds of a pull reaching the hand, it drops beside the player. A throw reads
                // the body's last fThrowSeconds (0.1), and a pull "arrives" a few units short and closes them fast, so a grip opened just
                // after a catch threw it at the pull's speed from a still hand: 848 a second 0.03 s after (ppl2), 814 with that reading
                // started over at the arrival (ppl4); the user's pipe pistol flew off past them.
                const bool justArrived = a_throw && !held.pulling && s.grabPullForgetsSpeed && held.arrivedAt >= 0 && a_now - held.arrivedAt < s.grabThrowSeconds;
                if (justArrived) {
                    if (g_player.Known()) v = m::Scale(g_player.velocity, kHavokPerUnit);
                    if (s.grabLog) REX::INFO("grab: hand {} let go {:.2f} s after body {} reached it: it drops ([Grab] bPullForgetsSpeed)", a_side, a_now - held.arrivedAt, held.body);
                } else if (a_throw && !held.pulling) {
                    handThrow = true;
                    // [Grab] bThrowLikeGrenades: [Throw] fStrength, the grenades' multiplier, in place of fThrowScale. bThrowEased: less of it
                    // below [Throw] fFullSpeed, as a grenade's (0.1 of it at rest), so a gentle let-go isn't three times the hand's speed.
                    // bThrowFromPlayer: the multiplier on the hand's speed beside the player's, the player's own added back as it is, so a
                    // thing let go running isn't thrown at three times the run.
                    const m::Vec3 moving = held.recent.Velocity(s.grabThrowSeconds);
                    const m::Vec3 base = s.grabThrowLikeGrenades && s.grabThrowFromPlayer && g_player.Known() ? m::Scale(g_player.velocity, kHavokPerUnit) : m::Vec3{};
                    const m::Vec3 own = m::Sub(moving, base);
                    float scale = s.grabThrowScale;
                    if (s.grabThrowLikeGrenades) {
                        scale = s.throwStrength;
                        if (s.grabThrowEased) scale *= throwing::Ease(m::Length(own), s.throwFullSpeed);
                        if (s.grabLog)
                            REX::INFO("grab: hand {} lets body {} go at {:.2f} m/s, {:.2f} of it beside the player's {:.2f}, that times {:.2f} ([Grab] bThrowLikeGrenades, "
                                      "bThrowEased {}, bThrowFromPlayer {})",
                                a_side, held.body, m::Length(moving), m::Length(own), m::Length(base), scale, s.grabThrowEased, s.grabThrowFromPlayer);
                    }
                    v = ThrowOf(m::Add(base, m::Scale(own, scale)), 1.0f, s.grabThrowMost * kHavokPerUnit);
                    // HIGGS's spin (row 13): a share of it, cut so the centre of mass goes round the palm no faster than fThrowSpinMost.
                    const float turn = m::Length(held.spin);
                    float across = 0;
                    if (turn > 1e-4f) {
                        const m::Vec3 axis = m::Scale(held.spin, 1.0f / turn);
                        const m::Vec3 out = m::Sub(CentreOf(MotionOf(a_world, *BodyOf(a_world, held.body))), held.palm);
                        across = m::Length(m::Sub(out, m::Scale(axis, m::Dot(out, axis))));
                    }
                    const float share = higgs::ThrowSpinShare(turn, across, s.grabThrowSpinScale, s.grabThrowSpinMost);
                    spin = m::Scale(held.spin, share);
                    if (s.grabLog) REX::INFO("grab: hand {} throws body {} with {:.2f} rad/s of its {:.2f}, its centre of mass {:.2f} m off the axis", a_side, held.body, turn * share, turn, across);
                } else if (a_throw && held.catching && s.grabPullCatchLetDrops) {
                    // bPullCatchLetDrops: let go in the catch's last stretch, it goes as the player does, and drops beside them. The 28 Nov
                    // play: a pipe pistol caught 61 units off came at 715 a second, the grip opened 0.04 s later, and it flew on past.
                    if (g_player.Known()) v = m::Scale(g_player.velocity, kHavokPerUnit);
                } else if (a_throw && s.grabPullLetKeeps) {
                    // bPullLetKeepsSpeed: let go on its way to the hand, it goes on as it was going.
                    const auto* const motion = MotionOf(a_world, *BodyOf(a_world, held.body));
                    v = VelocityOf(motion);
                    const auto* const w = reinterpret_cast<const float*>(motion + kMotionAngular);
                    spin = { w[0], w[1], w[2] };
                }
                a_world->ActivateBody(IdOf(held.body));
                a_world->SetBodyVelocity(IdOf(held.body), ToHk(v), ToHk(spin));
                if (s.grabLog && a_throw) {
                    const auto* const w = reinterpret_cast<const float*>(MotionOf(a_world, *BodyOf(a_world, held.body)) + kMotionAngular);
                    REX::INFO("grab: body {}'s motion now turns at {:.2f} rad/s", held.body, m::Length(m::Vec3{ w[0], w[1], w[2] }));
                }
                g_letAt[a_side] = a_now;
                g_leaving.push_back({ held.body, held.shape, held.filter, held.ourFilter, a_now + s.grabLeaveSeconds, true });
                LeaveSiblings(held.siblings, a_now + s.grabLeaveSeconds, true);
                REX::INFO("grab: hand {} let go of body {}{}, at {:.0f} units a second", a_side, held.body, a_throw ? "" : ", no throw", m::Length(v) / kHavokPerUnit);
                if (s.grabThrownNoise || s.grabThrownBreaks || s.grabThrownHurts || s.grabThrownPushes || s.grabSmashGlass) {
                    WatchLanding(a_world, held, v, a_now);
                    if (handThrow) ChargeThrow(g_landing.back(), m::Length(v));
                }
            }
            held = {};
        }

        void Drive(RE::hknpBSWorld* a_world, int a_side, const Xform& a_hand, float a_dt, float a_now)
        {
            const auto& s = GetSettings();
            auto& held = g_held[a_side];
            auto ref = held.ref.get();
            if (!ref || ref->IsDeleted() || ref->IsDisabled() || !StillThere(a_world, held.body, held.shape, held.ourFilter)) {
                REX::INFO("grab: hand {} lost body {}: it's gone", a_side, held.body);
                held = {};
                g_two = {};
                return;
            }
            const auto& body = *BodyOf(a_world, held.body);
            const Xform now = XformOf(body);
            held.palm = m::Scale(hands::Apply(a_hand, { s.grabPalm, 0, 0 }), kHavokPerUnit);
            // bTwoHands: the second hand doesn't drive it. It lets go if it's pulled further than fTwoHandsBreakUnits off its place for fBreakSeconds.
            if (g_two.on && a_side != g_two.first && !(g_held[g_two.first].Any() && g_held[g_two.first].body == held.body))
                KeepAlone(a_world, a_side, "the other hand hasn't it");   // gone from the first hand some way that didn't say
            if (g_two.on && a_side != g_two.first) {
                if (g_two.known) {
                    const float off = OffItsPlace(InHavok(a_hand), g_two.target, held.inHand) / kHavokPerUnit;
                    if (LostHold(off, s.grabTwoHandsBreak, a_dt, s.grabBreakSeconds, held.tooFarFor)) {
                        REX::INFO("grab: hand {} came off body {}: {:.0f} units off its place for {:.2f} s", a_side, held.body, off, held.tooFarFor);
                        Let(a_world, a_side, false, a_now);
                    }
                }
                held.driven = false;
                held.drivenChange = {};
                return;
            }
            // bPullPresents: turned on the way, from as it was in the hand to presented, its centre of mass kept at the palm.
            if (held.pulling) held.pullFor += a_dt;
            const auto present = [&](float a_share) {
                const float e = a_share * a_share * (3 - 2 * a_share);
                held.inHand.r = m::MatOf(m::Slerp(m::QuatOf(held.presentFrom), m::QuatOf(held.presentTo), e));
                held.inHand.t = m::Sub(held.palmAt, m::Mul(held.inHand.r, held.inside));
            };
            if (held.pulling && held.presenting) present(held.pullSeconds > 0 ? std::clamp(held.pullFor / held.pullSeconds, 0.0f, 1.0f) : 1.0f);
            // bSavedHolds: over to its saved hold.
            const auto ease = [&](float a_share) {
                const float e = a_share * a_share * (3 - 2 * a_share);
                held.inHand.r = m::MatOf(m::Slerp(m::QuatOf(held.easeFrom.r), m::QuatOf(held.easeTo.r), e));
                held.inHand.t = m::Add(held.easeFrom.t, m::Scale(m::Sub(held.easeTo.t, held.easeFrom.t), e));
                if (a_share < 1) return;
                held.easing = false;
                REX::INFO("grab: hand {} has body {} in {} after {:.2f} s", a_side, held.body, held.easeTo_, held.easeFor);
            };
            if (held.easing) {
                held.easeFor += a_dt;
                ease(std::clamp(held.easeFor / std::max(held.easeSeconds, 1e-3f), 0.0f, 1.0f));
            }
            Xform wanted = HeldAt(InHavok(a_hand), held.inHand);
            // bTwoHands: where the two holds together put it.
            if (auto& second = g_held[1 - a_side]; g_two.on && a_side == g_two.first && second.Any() && second.body == held.body) {
                Xform otherHand;
                if (hands::WorldHand(1 - a_side, otherHand)) {
                    wanted = TwoHandTarget(InHavok(a_hand), held.inHand, InHavok(otherHand), second.inHand, kTwoPlacesLeast * kHavokPerUnit);
                    g_two.target = wanted;
                    g_two.known = true;
                    if (s.grabLog) {
                        static int s_said = 0;
                        if (++s_said % 30 == 0) {
                            // The thing's line between the two places against the line between the hands, and how far each hand is from its place.
                            const m::Vec3 pA = hands::Inverse(held.inHand).t, pB = hands::Inverse(second.inHand).t;
                            const m::Vec3 line = m::Mul(now.r, m::Sub(pB, pA)), handLine = m::Sub(InHavok(otherHand).t, InHavok(a_hand).t);
                            const float c = m::Length(line) > 1e-6f && m::Length(handLine) > 1e-6f ? m::Dot(m::Normalized(line), m::Normalized(handLine)) : 1.0f;
                            const m::Vec3 middle = hands::Apply(now, m::Scale(m::Add(pA, pB), 0.5f)), between = m::Scale(m::Add(InHavok(a_hand).t, InHavok(otherHand).t), 0.5f);
                            REX::INFO("grab: hands {} and {} hold body {}: its line {:.1f} degrees off the hands', its middle {:.2f} units from theirs; hand {} {:.2f} units off its place, hand {} {:.2f}",
                                a_side, 1 - a_side, held.body, std::acos(std::clamp(c, -1.0f, 1.0f)) * 57.29578f, m::Length(m::Sub(middle, between)) / kHavokPerUnit,
                                a_side, OffItsPlace(InHavok(a_hand), now, held.inHand) / kHavokPerUnit, 1 - a_side, OffItsPlace(InHavok(otherHand), now, second.inHand) / kHavokPerUnit);
                        }
                    }
                }
            }
            const float distance = m::Length(m::Sub(wanted.t, now.t)) / kHavokPerUnit;
            if (held.pulling) {
                held.pullLeft -= a_dt;
                if (distance <= s.grabPullArrive) {
                    held.pulling = false;
                    held.arrivedAt = a_now;   // [Grab] bPullForgetsSpeed
                    if (held.presenting) { present(1.0f); held.presenting = false; }   // there before the turn was done: the rest at once
                    if (held.easing) ease(1.0f);
                    std::string off;
                    if (held.hasLong) off = std::format(", its long side {:.1f} degrees off the grip line", OffLine(m::Mul(now.r, held.longSide), m::Mul(InHavok(a_hand).r, GripLine(a_side, s.grabPresentTilt))));
                    REX::INFO("grab: hand {} has body {} after {:.2f} s{}", a_side, held.body, s.grabPullSeconds + held.arcSeconds - held.pullLeft, off);
                }
                else if (held.pullLeft <= 0) {
                    REX::INFO("grab: hand {} gave up on body {}, still {:.0f} units away", a_side, held.body, distance);
                    Let(a_world, a_side, false, a_now);
                    return;
                }
            }
            else if (LostHold(distance, s.grabBreak, a_dt, s.grabBreakSeconds, held.tooFarFor)) {
                REX::INFO("grab: hand {} dropped body {}: {:.0f} units away for {:.2f} s", a_side, held.body, distance, held.tooFarFor);
                Let(a_world, a_side, false, a_now);
                return;
            }
            // A flick's pull goes by way of the arc: the place on it for now, where the hand wants it at the end. The servo can go twice the
            // arc's own speed, so it keeps up with a hand that moves.
            Xform target = wanted;
            const bool arcing = held.pulling && held.arc;
            if (arcing) {
                held.arcFor += a_dt;
                target.t = ArcPoint(held.arcFrom, wanted.t, held.arcFor / std::max(held.arcSeconds, 1e-3f), held.arcHeight);
                if (s.grabLog) {
                    // How far above the straight line from where it set off to the hand it is, where it is along that line.
                    const m::Vec3 span = m::Sub(wanted.t, held.arcFrom), off = m::Sub(now.t, held.arcFrom);
                    const float flat = span.x * span.x + span.y * span.y;
                    const float along = flat > 1e-8f ? (off.x * span.x + off.y * span.y) / flat : 0.0f;
                    REX::INFO("grab: hand {} arc at {:.2f} of {:.2f} s: wanted at ({:.1f} {:.1f} {:.1f}), body at ({:.1f} {:.1f} {:.1f}), {:.2f} along, {:.1f} units above the line", a_side, held.arcFor,
                        held.arcSeconds, target.t.x / kHavokPerUnit, target.t.y / kHavokPerUnit, target.t.z / kHavokPerUnit, now.t.x / kHavokPerUnit, now.t.y / kHavokPerUnit, now.t.z / kHavokPerUnit, along,
                        (off.z - along * span.z) / kHavokPerUnit);
                }
            }
            const m::Vec3 centre = CentreOf(MotionOf(a_world, body));
            held.recent.Push(a_now, centre);
            // Heavy things lag: less of the top speed, and less of the turn each frame. A pull keeps its own speed, or a heavy one would run out of time.
            const float share = held.pulling ? 1.0f : HeavyShare(MassOf(MotionOf(a_world, body)), s.grabLightKg, s.grabHeavyLeast);
            // bKeepUpWithPlayer: the top speed is how fast it goes beside the player, not over the ground. Not for a pull.
            // bPullKeepsUp: a pull that isn't an arc, too: its speed is beside the player, so it arrives while they run.
            const bool keepUp = ((s.grabKeepUp && !held.pulling) || (s.grabPullKeepsUp && held.pulling && !arcing)) && g_player.Known();
            // bLeadWithPlayer: the player's own velocity on top, so it moves with the player in the step that moves the player, not a step
            // behind; toward the hand at no more than the top speed beside the player, as bKeepUpWithPlayer has it.
            const bool lead = s.grabLead && !held.pulling && g_player.Known();
            const float most = held.pulling ? held.pullSpeed * (arcing ? 2.0f : 1.0f) : s.grabMostSpeed * share * kHavokPerUnit;
            auto v = Servo(centre, now, target, std::max(a_dt, 1e-3f), keepUp || lead ? 1e9f : most);
            if (lead) v.linear = LeadWith(v.linear, m::Scale(g_player.track.Velocity(std::max(s.grabLeadSpeedSeconds, g_player.frame + 1e-5f)), kHavokPerUnit), most);
            else if (keepUp) v.linear = CapBeside(v.linear, m::Scale(g_player.velocity, kHavokPerUnit), most);
            v.angular = m::Scale(v.angular, share);
            held.spin = v.angular;
            a_world->ActivateBody(IdOf(held.body));
            a_world->SetBodyVelocity(IdOf(held.body), ToHk(v.linear), ToHk(v.angular));
            // bCarryContents passes this frame's change on to what rests on it: the same change, in the same physics step.
            held.drivenChange = held.driven && !held.pulling ? m::Scale(m::Sub(v.linear, held.drivenLinear), 1.0f / kHavokPerUnit) : m::Vec3{};
            held.drivenLinear = v.linear;
            held.driven = !held.pulling;
            held.drivenAt = a_now;
            if (s.grabLog) {
                static int s_said = 0;
                if (++s_said % s.grabLogEvery == 0) {
                    ModelBox model;
                    const bool modelSeen = BoxOf(ref.get(), model);
                    REX::INFO("grab: hand {} wants ({:.1f} {:.1f} {:.1f}), body at ({:.1f} {:.1f} {:.1f}), {:.2f} units off at up to {:.0f} a second, the player at {:.0f} a second, given {:.0f}, "
                        "frame {:.1f} ms, ref at ({:.1f} {:.1f} {:.1f}){}{}", a_side,
                        wanted.t.x / kHavokPerUnit, wanted.t.y / kHavokPerUnit, wanted.t.z / kHavokPerUnit, now.t.x / kHavokPerUnit, now.t.y / kHavokPerUnit, now.t.z / kHavokPerUnit, distance,
                        held.pulling ? held.pullSpeed / kHavokPerUnit : s.grabMostSpeed * share, m::Length(g_player.velocity), m::Length(v.linear) / kHavokPerUnit, a_dt * 1000.0f,
                        ref->data.location.x, ref->data.location.y, ref->data.location.z,
                        held.hasLong ? std::format(", its long side {:.1f} degrees off the grip line", OffLine(m::Mul(now.r, held.longSide), m::Mul(InHavok(a_hand).r, GripLine(a_side, s.grabPresentTilt)))) : std::string{},
                        modelSeen ? std::format(", its bounds' middle at ({:.1f} {:.1f} {:.1f})", model.middle.x, model.middle.y, model.middle.z) : std::string{});
                    // Where the body is in the hand, as the adjust mode and NGVR-Holds.ini have a hold: what its saved hold is checked against.
                    if (s.grabSavedHolds) REX::INFO("grab: hand {} holds {} as {}, wanted as {}", a_side, held.key, hands::GripText(GripOf(a_side, HeldIn(InHavok(a_hand), now))), hands::GripText(GripOf(a_side, held.inHand)));
                }
            }
        }

        // [Grab] bCarryContents: loose things resting on or in a held thing (RestsIn, against its model's bounds as it is now) are given the
        // held thing's own change of speed this frame, as Drive sets it for the same physics step, so they go along with it as the player
        // moves. HIGGS's container physics (GetContainedRigidBodies and its player-space bodies, GPL-3.0) is the idea; none of its code. Its
        // test casts each body's shape down onto the container; the bounds here need no new game function. Only the linear velocity is
        // changed: SetBodyLinearVelocity (2277671, 0x141872860) calls 0x14125f060, which compares the new one against the motion's +0x40, the
        // linear velocity NGVR reads (kMotionLinear), and leaves the spin alone.
        void CarryContents(RE::hknpBSWorld* a_world, const m::Vec3& a_room, const m::Vec3& a_playerAt, float a_now)
        {
            const auto& s = GetSettings();
            // The hand that drives a held side's body: with both hands on one thing, the first.
            const auto driver = [](int a_side) {
                const int first = g_two.first;
                return g_two.on && first >= 0 && first < 2 && g_held[first].Any() && g_held[first].body == g_held[a_side].body ? first : a_side;
            };
            // Its change this frame, in units a second; fCarryMostChange: a frame whose change is a spike passes on no more than this.
            const auto kickOf = [&](int a_side, m::Vec3& a_change) {
                const auto& held = g_held[driver(a_side)];
                a_change = held.Any() && held.drivenAt == a_now ? held.drivenChange : m::Vec3{};
                return s.grabCarryMostChange > 0 ? CapBeside(a_change, {}, s.grabCarryMostChange) : a_change;
            };
            // A thing stays carried kCarryLinger after it was last seen resting, so a change and the one that takes it back both reach it
            // even if the first moves it out of the bounds: as HIGGS's player-space bodies get last frame's added velocity taken off.
            struct Carried { std::uint32_t body; int side; float seen; };
            static std::vector<Carried> s_linger;
            constexpr float kCarryLinger = 0.15f;
            static std::vector<Carried> s_found;
            static std::size_t s_saidCount = 0;
            s_found.clear();
            for (int side = 0; side < 2; ++side) {
                const auto& held = g_held[side];
                if (!held.Any() || held.pulling || !held.modelKnown) continue;
                if (side == 1 && g_held[0].Any() && g_held[0].body == held.body) continue;   // both hands on one thing: once
                if (!StillThere(a_world, held.body, held.shape, held.ourFilter)) continue;
                const Xform box = Compose(InUnits(XformOf(*BodyOf(a_world, held.body))), held.modelInBody);
                const m::Vec3 middle = m::Add(box.t, m::Mul(box.r, m::Scale(m::Add(held.modelLo, held.modelHi), 0.5f * box.s)));
                const float reach = 0.5f * box.s * m::Length(m::Sub(held.modelHi, held.modelLo)) + s.grabCarryAbove;
                for (const auto& found : LooseAbout(a_world, middle, reach + s.grabSearchMargin)) {
                    if (s_found.size() >= kMostCarried) break;
                    if (found.body == g_held[0].body || found.body == g_held[1].body) continue;
                    if (std::ranges::any_of(s_found, [&](const Carried& a_c) { return a_c.body == found.body; })) continue;
                    const auto* const motion = MotionOf(a_world, *BodyOf(a_world, found.body));
                    const std::uint32_t preset = PresetOf(motion);
                    if (preset == std::to_underlying(Preset::kStatic) || IsAsleep(preset)) continue;
                    const m::Vec3 at = m::Scale(CentreOf(motion), 1.0f / kHavokPerUnit);
                    if (m::Length(m::Sub(at, middle)) > reach) continue;
                    if (!RestsIn(at, box.r, box.t, box.s, held.modelLo, held.modelHi, s.grabCarryAbove)) continue;
                    s_found.push_back({ found.body, side, a_now });
                }
            }
            for (const auto& f : s_found) {
                auto it = std::ranges::find_if(s_linger, [&](const Carried& a_c) { return a_c.body == f.body; });
                if (it != s_linger.end()) *it = f;
                else if (s_linger.size() < kMostCarried) s_linger.push_back(f);
            }
            std::erase_if(s_linger, [&](const Carried& a_c) {
                const auto& held = g_held[a_c.side];
                if (!held.Any() || held.pulling || a_now - a_c.seen > kCarryLinger || a_c.body == g_held[0].body || a_c.body == g_held[1].body) return true;
                const std::uint32_t preset = PresetOf(MotionOf(a_world, *BodyOf(a_world, a_c.body)));
                return preset == std::to_underlying(Preset::kStatic) || IsAsleep(preset);
            });
            // The log's proof: each frame with a change of speed to pass on, where each carried thing is on the held thing's own axes and
            // how fast it's going beside it, up to 400 lines a time things are carried.
            static int s_lines = 0;
            if (s_linger.empty()) s_lines = 0;
            for (const auto& c : s_linger) {
                m::Vec3 change;
                const m::Vec3 kick = kickOf(c.side, change);
                if (s.grabLog && m::Length(kick) > 1.0f && s_lines < 400) {
                    const auto& held = g_held[c.side];
                    const auto* const heldMotion = MotionOf(a_world, *BodyOf(a_world, held.body));
                    const auto* const motion = MotionOf(a_world, *BodyOf(a_world, c.body));
                    const Xform box = Compose(InUnits(XformOf(*BodyOf(a_world, held.body))), held.modelInBody);
                    const m::Vec3 local = m::Scale(m::Mul(m::Transpose(box.r), m::Sub(m::Scale(CentreOf(motion), 1.0f / kHavokPerUnit), box.t)), 1.0f / box.s);
                    const m::Vec3 beside = m::Scale(m::Sub(VelocityOf(motion), VelocityOf(heldMotion)), 1.0f / kHavokPerUnit);
                    const m::Vec3 heldV = m::Scale(VelocityOf(heldMotion), 1.0f / kHavokPerUnit);
                    const m::Vec3 thingAt = m::Scale(CentreOf(motion), 1.0f / kHavokPerUnit);
                    REX::INFO("grab: carry: the camera root ({:.1f} {:.1f}) off the player; body {} {:.1f} units from the player across, {:.1f} up", a_room.x - a_playerAt.x, a_room.y - a_playerAt.y, c.body,
                        std::hypot(thingAt.x - a_playerAt.x, thingAt.y - a_playerAt.y), thingAt.z - a_playerAt.z);
                    REX::INFO("grab: carry: kick ({:.1f} {:.1f} {:.1f}), the held thing's change this frame; player ({:.0f} {:.0f} {:.0f}), held ({:.0f} {:.0f} {:.0f}); body {} at ({:.1f} {:.1f} {:.1f}) on the held thing's axes (bounds {:.1f} {:.1f} {:.1f} to {:.1f} {:.1f} {:.1f}), going ({:.0f} {:.0f} {:.0f}) beside it as it's driven now, ({:.0f} {:.0f} {:.0f}) with the kick",
                        kick.x, kick.y, kick.z, g_player.velocity.x, g_player.velocity.y, g_player.velocity.z, heldV.x, heldV.y, heldV.z, c.body, local.x, local.y, local.z, held.modelLo.x, held.modelLo.y, held.modelLo.z,
                        held.modelHi.x, held.modelHi.y, held.modelHi.z, beside.x, beside.y, beside.z, beside.x + kick.x, beside.y + kick.y, beside.z + kick.z);
                    ++s_lines;
                }
                if (s.grabLog && m::Length(change) > m::Length(kick) + 0.01f)
                    REX::INFO("grab: carry: a change of ({:.0f} {:.0f} {:.0f}) a second in one frame, cut to {:.0f}", change.x, change.y, change.z, m::Length(kick));
                if (m::Length(kick) < 1e-3f) continue;
                const m::Vec3 v = m::Add(VelocityOf(MotionOf(a_world, *BodyOf(a_world, c.body))), m::Scale(kick, kHavokPerUnit));
                a_world->ActivateBody(IdOf(c.body));
                a_world->SetBodyLinearVelocity(IdOf(c.body), ToHk(v));
            }
            if (s.grabLog && s_linger.size() != s_saidCount) {
                std::string ids;
                for (const auto& c : s_linger) ids += std::format(" {}", c.body);
                REX::INFO("grab: carrying {} thing{} on what's held:{}", s_linger.size(), s_linger.size() == 1 ? "" : "s", ids.empty() ? " none" : ids);
            }
            s_saidCount = s_linger.size();
        }
    }

    bool Holding(int a_side) { return g_held[a_side].Any(); }
    bool Dragging(int a_side) { return a_side >= 0 && a_side <= 1 && g_drag[a_side].Any(); }

    bool HeldLine(int a_side, m::Vec3& a_from, m::Vec3& a_to, std::uint32_t& a_formId)
    {
        if (a_side < 0 || a_side > 1) return false;
        const auto& held = g_held[a_side];
        if (!held.Any() || held.pulling) return false;
        const RE::NiPointer<RE::TESObjectREFR> ref = held.ref.get();
        auto* const model = ref ? ref->Get3D() : nullptr;
        if (!model || model->worldBound.fRadius <= 0) return false;
        const m::Vec3 middle{ model->worldBound.center.x, model->worldBound.center.y, model->worldBound.center.z };
        const m::Vec3 palm = m::Scale(held.palm, 1.0f / kHavokPerUnit);
        m::Vec3 out = m::Sub(middle, palm);
        const float length = m::Length(out);
        if (length < 1.0f) {   // held by its middle: along the hand
            hands::Xform hand;
            if (!hands::WorldHand(a_side, hand)) return false;
            out = m::Column(hand.r, 0);
        } else {
            out = m::Scale(out, 1.0f / length);
        }
        a_from = middle;
        a_to = m::Add(middle, m::Scale(out, model->worldBound.fRadius));
        a_formId = ref->GetFormID();
        return true;
    }

    bool BodyVelocity(RE::TESObjectREFR* a_ref, m::Vec3& a_out)
    {
        auto* const world = a_ref ? WorldOfPlayer() : nullptr;
        const std::uint32_t id = world ? BodyIdOf(world, a_ref) : kNoBody;
        if (id == kNoBody) return false;
        a_out = m::Scale(VelocityOf(MotionOf(world, *BodyOf(world, id))), 1.0f / kHavokPerUnit);
        return true;
    }

    bool SetBodyVelocity(RE::TESObjectREFR* a_ref, const m::Vec3& a_velocity)
    {
        auto* const world = a_ref ? WorldOfPlayer() : nullptr;
        const std::uint32_t id = world ? BodyIdOf(world, a_ref) : kNoBody;
        if (id == kNoBody) return false;
        world->ActivateBody(IdOf(id));
        world->SetBodyLinearVelocity(IdOf(id), ToHk(m::Scale(a_velocity, kHavokPerUnit)));
        return true;
    }

    float WentThrough(const m::Vec3& a_at, const m::Vec3& a_nowAt, m::Vec3& a_point, m::Vec3& a_normal)
    {
        const m::Vec3 way = m::Sub(a_nowAt, a_at);
        const float   length = m::Length(way);
        if (length < 0.01f) return 0;
        const m::Vec3 along = m::Scale(way, 1.0f / length);
        // As the pathing's rays go: they meet the world and nothing that moves, the thing itself among them (as its own layer goes, the ray
        // began inside it, and starting again past it skipped the floor just under it: objs).
        // Water and boxes only the pathing minds are gone through.
        m::Vec3 from = a_at;
        for (int i = 0; i < 4; ++i) {
            const auto hit = rays::Cast(from, a_nowAt, rays::kPath);
            if (!hit.hit) return 0;
            using L = RE::COL_LAYER;
            const auto on = static_cast<L>(hit.layer);
            if (on == L::kStatic || on == L::kAnimStatic || on == L::kTransparent || on == L::kTransparentSmall || on == L::kTransparentSmallAnim || on == L::kTrees ||
                on == L::kTerrain || on == L::kGround || on == L::kInvisibleWall) {
                if (m::Length(hit.normal) < 0.9f) return 0;
                a_normal = m::Dot(hit.normal, along) > 0 ? m::Scale(hit.normal, -1) : hit.normal;
                a_point = hit.point;
                return std::max(0.0f, -m::Dot(m::Sub(a_nowAt, hit.point), a_normal));
            }
            from = m::Add(hit.point, m::Scale(along, 0.05f));
            if (m::Dot(m::Sub(a_nowAt, from), along) <= 0) return 0;
        }
        return 0;
    }

    RE::NiPointer<RE::Actor> WhomItMet(RE::TESObjectREFR* a_thing, const m::Vec3& a_was, const m::Vec3& a_now, const m::Vec3& a_at,
        const m::Vec3& a_nowAt, float a_dt, m::Vec3& a_point, bool& a_onWay)
    {
        auto* const me = RE::PlayerCharacter::GetSingleton();
        auto* const world = a_thing ? WorldOfPlayer() : nullptr;
        const std::uint32_t id = world && me ? BodyIdOf(world, a_thing) : kNoBody;
        if (id == kNoBody) return {};
        Landing l;
        l.ref = a_thing->GetHandle();
        l.body = id;
        l.layer = BodyOf(world, id)->m_collisionFilterInfo & 0x7F;
        l.size = std::clamp(a_thing->Get3D()->worldBound.fRadius, 1.0f, 60.0f);
        l.v = m::Scale(a_was, kHavokPerUnit);
        l.at = m::Scale(a_at, kHavokPerUnit);
        const m::Vec3 now = m::Scale(a_now, kHavokPerUnit);
        // A fast one can be through them between two physics steps, its way unchanged: then whom its middle passed.
        const bool landed = Landed(l.v, now, GetSettings().grabLandChange);
        rays::Hit hit;
        if (landed) hit = LandedOn(l, a_dt);
        else if (const m::Vec3 way = m::Sub(a_nowAt, a_at); m::Length(way) > 1) {
            hit = rays::Cast(a_at, a_nowAt, l.layer);
            for (int i = 0; i < 2 && hit.hit && hit.body == id; ++i) hit = rays::Cast(m::Add(hit.point, m::Scale(way, 1.0f / m::Length(way))), a_nowAt, l.layer);
        }
        auto* const on = hit.hit && hit.object ? RE::TESObjectREFR::FindReferenceFor3D(hit.object) : nullptr;
        if (auto* const who = on && on != me ? on->As<RE::Actor>() : nullptr) {
            a_point = hit.point;
            a_onWay = true;
            return RE::NiPointer<RE::Actor>{ who };
        }
        if (!landed) return {};
        a_onWay = false;
        return Struck(me, l, now, a_nowAt, true, &a_point);
    }

    bool PlaceBody(RE::TESObjectREFR* a_ref, const hands::Xform& a_root, const m::Vec3& a_velocity, const m::Vec3& a_spin, std::uint32_t a_layer)
    {
        auto* const world = a_ref ? WorldOfPlayer() : nullptr;
        RE::bhkNPCollisionObject* collision = nullptr;
        const std::uint32_t id = world ? BodyIdOf(world, a_ref, &collision) : kNoBody;
        if (id == kNoBody || !collision) return false;
        // The body needn't be its root's: it's moved by what the root has to be.
        auto at = BodyOf(world, id)->m_transform;
        const hands::Xform now = hands::ToXform(a_ref->Get3D()->world);
        const Xform body = hands::Compose(hands::Compose(InHavok(a_root), hands::Inverse(InHavok(now))), XformOf(*BodyOf(world, id)));
        for (int c = 0; c < 3; ++c) {
            const m::Vec3 column = m::Column(body.r, c);
            at.m_rotation.m_col[c][0] = column.x;
            at.m_rotation.m_col[c][1] = column.y;
            at.m_rotation.m_col[c][2] = column.z;
        }
        at.m_translation[0] = body.t.x;
        at.m_translation[1] = body.t.y;
        at.m_translation[2] = body.t.z;
        if (a_layer > 0) {
            const std::uint32_t filter = BodyOf(world, id)->m_collisionFilterInfo, ours = (filter & ~0x7Fu) | (a_layer & 0x7F);
            if (ours != filter) world->SetBodyCollisionFilterInfo(IdOf(id), ours);
            if (GetSettings().throwLog) REX::INFO("throw: its body {}'s collision layer {}, now {} (filter {:#x} to {:#x})", id, filter & 0x7F, a_layer & 0x7F, filter, ours);
        }
        collision->SetTransform(at);
        world->ActivateBody(IdOf(id));
        world->SetBodyVelocity(IdOf(id), ToHk(m::Scale(a_velocity, kHavokPerUnit)), ToHk(a_spin));
        return true;
    }

    int HoldingSide() { return g_holdingSide; }

    bool FingerBox(int a_side, hands::Xform& a_box, math::Vec3& a_min, math::Vec3& a_max)
    {
        const auto& s = GetSettings();
        if (a_side < 0 || a_side > 1 || !s.grabEnabled || !s.grabFingersClose) return false;
        std::scoped_lock box(g_fingerBoxMutex);
        const auto& b = g_fingerBox[a_side];
        if (!b.on) return false;
        a_box = b.inHand;
        a_min = b.lo;
        a_max = b.hi;
        return true;
    }

    bool BeginAdjust(int a_side, hands::Grip& a_grip, std::string& a_name)
    {
        std::scoped_lock lock(g_mutex);
        if (a_side < 0 || a_side > 1) return false;
        auto& held = g_held[a_side];
        if (!held.Any() || held.pulling || held.key.empty() || g_two.on) return false;
        if (held.easing) { held.inHand = held.easeTo; held.easing = false; }
        g_adjust = { true, a_side, held.body, held.inHand, GripOf(a_side, held.inHand) };
        a_grip = g_adjust.grip;
        a_name = held.name.empty() ? held.key : held.name;
        REX::INFO("grab: hand {} adjusts the hold of {} ({}), now {}", a_side, held.key, held.name, hands::GripText(a_grip));
        return true;
    }

    void SetAdjust(const hands::Grip& a_grip)
    {
        std::scoped_lock lock(g_mutex);
        if (!g_adjust.active) return;
        auto& held = g_held[g_adjust.side];
        if (held.body != g_adjust.body) return;
        g_adjust.grip = a_grip;
        held.inHand = InHandOf(g_adjust.side, a_grip);
    }

    bool AdjustStillHeld()
    {
        std::scoped_lock lock(g_mutex);
        return g_adjust.active && g_held[g_adjust.side].body == g_adjust.body;
    }

    std::string SaveAdjust()
    {
        std::scoped_lock lock(g_mutex);
        if (!g_adjust.active) return {};
        g_adjust.active = false;
        auto& held = g_held[g_adjust.side];
        if (held.body != g_adjust.body) return {};
        held.sticky = true;
        ReadObjectHolds();
        auto& set = g_objectHolds[held.key];
        const bool rightOwn = g_adjust.side == 1 && set.side[1].hasHold;
        hands::PutShownHold(set, g_adjust.side, g_adjust.grip);
        if (!held.name.empty()) g_objectNames[held.key] = held.name;
        const bool wrote = WriteObjectHolds();
        REX::INFO("grab: hand {} saved {} ({}) {}={}{}", g_adjust.side, held.key, held.name, rightOwn ? "sHoldRight" : "sHold", hands::GripText(rightOwn ? set.side[1].hold : set.side[0].hold),
            wrote ? "" : ", but the file couldn't be written");
        return held.key;
    }

    void CancelAdjust()
    {
        std::scoped_lock lock(g_mutex);
        if (!g_adjust.active) return;
        g_adjust.active = false;
        auto& held = g_held[g_adjust.side];
        if (held.body != g_adjust.body) return;
        held.inHand = g_adjust.before;
        held.sticky = true;
        REX::INFO("grab: hand {} left the hold of {} as it was", g_adjust.side, held.key);
    }

    bool OwnsGrip(int a_side) { return g_owns[a_side]; }

    void InstallHooks()
    {
        const auto& s = GetSettings();
        if (s.grabThrownHurts && s.grabThrownByWeight) {
            // bThrownByWeight: the collision handler's mass of the thing it's met, before its physics damage (above HookedPhysicsMass).
            if (!callsite::CallsTo(2230727, 0x155, 2277946)) {
                REX::WARN("grab: the collision handler's mass call isn't as expected, so the game's own physics damage adds to [Grab] bThrownByWeight's");
            } else {
                static REL::THook<PhysicsMass_t> mass{ "the collision handler's mass of a thing, for bThrownByWeight", REL::ID{ 2230727 }, 0x155, &HookedPhysicsMass };
                g_massHook = &mass;
                g_massHookOn = mass.Init() && mass.Enable();
                REX::INFO("grab: the game's own physics damage {} weighed throws ([Grab] bThrownByWeight)", g_massHookOn ? "leaves out" : "couldn't be kept off");
            }
        }
        if (!s.grabKnockedDown || !s.grabKnockedStaysDown) return;
        // bKnockedStaysDown: the knock-state update's call to its "slow enough to get up?", and the down time's setting, by its name.
        static REL::Relocation<const char* const*> downTimeName{ REL::ID{ 620845 }, 0x10 };
        if (!callsite::CallsTo(2232385, 0x295, 2230116) || std::strcmp(*downTimeName.get(), "fExplosionKnockStateExplodeDownTime") != 0) {
            REX::WARN("grab: the knock-state update isn't as expected, so bKnockedStaysDown does nothing");
            return;
        }
        static REL::THook<SlowEnough_t> hook{ "the knock state's get-up check, for bKnockedStaysDown", REL::ID{ 2232385 }, 0x295, &HookedSlowEnough };
        g_slowHook = &hook;
        hook.Init();
        hook.Enable();
        REX::INFO("grab: a knocked-down NPC held stays down ([Grab] bKnockedStaysDown)");
    }

    bool OwnsTrigger(int a_side) { return a_side >= 0 && a_side < 2 && g_ownsTrigger[a_side]; }

    void OnLoadStarting()
    {
        std::scoped_lock lock(g_mutex);
        g_loading = true;
        ForgetAll();
        g_world = nullptr;
        SetSlow(0, g_slow.applied > 0 ? "a game's loading" : "");   // off the player as it is, whatever the load does with it
        g_slow = {};
    }

    void OnSaving(bool a_starting)
    {
        std::scoped_lock lock(g_mutex);
        if (a_starting) SetSlow(0, g_slow.applied > 0 ? "the game's saving" : "");
        g_slow.saving = a_starting;   // after, the next frame puts it back
    }

    void OnNewGame()
    {
        std::scoped_lock lock(g_mutex);
        g_slow = {};   // a new player, with none on it
    }

    void OnLoadDone()
    {
        std::scoped_lock lock(g_mutex);
        g_loading = false;
    }

    void Update()
    {
        const auto& s = GetSettings();
        WatchPieces();
        if (!s.grabEnabled || !s.physicsEnabled) {
            highlight::DropAll();
            std::scoped_lock lock(g_mutex);
            if (!g_loading && !g_slow.saving) SetSlow(0, g_slow.applied > 0 ? "grabbing's off" : "");
            return;
        }
        std::scoped_lock lock(g_mutex);
        if (g_loading) return;
        auto* const me = RE::PlayerCharacter::GetSingleton();
        auto* const world = WorldOfPlayer();
        if (!me || !world) { highlight::DropAll(); return; }

        // Through a door or a coc there's no PreLoadGame, and references are being made and freed all the while, so their 3D isn't to be read.
        static const RE::BSFixedString& s_loading = Forever<RE::BSFixedString>("LoadingMenu");
        if (auto* const ui = RE::UI::GetSingleton(); !ui || menus::IsOpen(ui, s_loading)) { ForgetAll(); return; }

        static const auto s_start = std::chrono::steady_clock::now();
        const float now = std::chrono::duration<float>(std::chrono::steady_clock::now() - s_start).count();
        static float s_last = now;
        const float dt = now - s_last;
        s_last = now;

        if (world != g_world.get()) {
            if (g_world) REX::INFO("grab: a new world, so nothing's held");
            ForgetAll();
            g_world = world;
        }

        for (auto it = g_leaving.begin(); it != g_leaving.end();) {
            const bool there = StillThere(world, it->body, it->shape, it->ourFilter);
            // [Grab] fLeaveClearUnits: clear of the player, it's solid at once. Held things are in the player's group too (Take), so one
            // let go over another still in hand fell through it (item 31).
            bool clear = false, over = false;
            float off = 0;
            if (now < it->until && there && it->letGo && (s.grabLeaveClearUnits > 0 || s.grabLeaveOverHeld)) {
                const auto& body = *BodyOf(world, it->body);
                const m::Vec3 at = m::Scale(CentreOf(MotionOf(world, body)), 1.0f / kHavokPerUnit);
                const float radius = FromHalf(body.m_radiusOfComCenteredBoundingSphere.m_value) / kHavokPerUnit;
                off = std::hypot(at.x - me->data.location.x, at.y - me->data.location.y) - radius;
                clear = s.grabLeaveClearUnits > 0 && off > s.grabLeaveClearUnits;
                // [Grab] bLeaveOverHeld: or over what a hand still holds, within the two's sizes across the floor and above its middle. A
                // plate is held close, inside fLeaveClearUnits, and a can let go onto it still fell through (the user's play test,
                // 2026-11-19, item 13).
                for (const auto& h : g_held) {
                    if (clear || !s.grabLeaveOverHeld || h.body == kNoBody || h.body == it->body || !StillThere(world, h.body, h.shape, h.ourFilter)) continue;
                    const auto& under = *BodyOf(world, h.body);
                    const m::Vec3 c = m::Scale(CentreOf(MotionOf(world, under)), 1.0f / kHavokPerUnit);
                    const float r = FromHalf(under.m_radiusOfComCenteredBoundingSphere.m_value) / kHavokPerUnit;
                    over = clear = std::hypot(at.x - c.x, at.y - c.y) < r + radius && at.z > c.z;
                }
            }
            if (now < it->until && !clear) { ++it; continue; }
            if (there) {
                world->SetBodyCollisionFilterInfo(IdOf(it->body), it->filter);
                if (s.grabLog) {
                    if (over) REX::INFO("grab: body {} has its filter {:#x} back, over what's held ([Grab] bLeaveOverHeld)", it->body, it->filter);
                    else if (clear) REX::INFO("grab: body {} has its filter {:#x} back, {:.0f} units clear of the player ([Grab] fLeaveClearUnits)", it->body, it->filter, off);
                    else REX::INFO("grab: body {} has its filter {:#x} back", it->body, it->filter);
                }
            }
            it = g_leaving.erase(it);
        }
        WatchLandings(world, me, now, dt);
        PublishWeighed();
        if (const int held = g_weighedHeld.exchange(0); held && s.grabLog) REX::INFO("grab: the game's own physics damage held off {} times ([Grab] bThrownByWeight)", held);
        LookAtDamaged(now);
        // bKeepUpWithPlayer: the player's movement this frame, as the camera root's place, which the hands are placed from
        // (hands::WorldHand), as HIGGS takes the room node's. This early in the frame it isn't the player's place: the game has the root
        // behind the player at a run, swaying, till Camera.cpp's ApplyHeadset sets it after. Stepped whether they're on or not.
        m::Vec3 roomAt{ me->data.location.x, me->data.location.y, me->data.location.z };
        if (auto* const cam = RE::PlayerCamera::GetSingleton(); cam && cam->cameraRoot) roomAt = m::Add({ cam->cameraRoot->world.translate.x, cam->cameraRoot->world.translate.y, cam->cameraRoot->world.translate.z }, hands::ViewShift());
        g_player.Step(now, roomAt, s.grabPlayerSpeedSeconds, kPlayerJumpUnits);

        const std::uint32_t group = me->GetCollisionFilter().GetSystemGroup() << 16;
        const Frame frame = GetLatestFrame();
        StepLaunched(world, now);
        for (int side = 0; side < 2; ++side) {
            auto& held = g_held[side];
            const std::uint32_t buttons = input::PlayButtons(side, frame.hand[side].buttons);   // [Input] bMenuLayout: not a menu's press
            const bool pressedDown = (buttons & kGrip) != 0 && !throwing::OwnsGrip(side);   // [Throw]'s grip isn't a grab
            const bool was = g_wasDown[side];
            g_wasDown[side] = pressedDown;
            // bSavedHolds' adjust mode: the thing whose hold is adjusted stays in the hand with the grip let go, and after, till the grip's
            // pressed again. The adjust mode doesn't make that hand busy, as it does the hands otherwise.
            const bool adjusting = g_adjust.active && g_adjust.side == side && held.Any() && held.body == g_adjust.body;
            if (held.sticky && pressedDown) held.sticky = false;
            const bool down = pressedDown || adjusting || (held.Any() && held.sticky);

            Xform hand;
            const bool tracked = hands::WorldHand(side, hand);
            const bool busy = HandBusy(side, adjusting || (held.Any() && held.sticky));

            // Held behind the shoulder, a tap says letting go would put it away; and letting go there does.
            // bTwoHands: with both hands on it, it isn't put away, equipped or used.
            const bool alone = held.Any() && !g_two.on;
            const bool atStash = s.grabStash && alone && !held.pulling && tracked && AtStash(frame, side);
            const char* const unstashable = atStash ? Unstashable(held.ref.get().get()) : nullptr;
            const bool stashable = atStash && !unstashable;
            if (unstashable && !down && !busy) REX::INFO("grab: hand {} let go behind the shoulder of something that can't be put away: {}", side, unstashable);
            if (stashable && !g_atStash[side] && s.grabHaptics) if (auto* const headset = GetHeadset()) headset->Haptic(side, s.grabHapticSeconds, s.grabHapticStrength * 0.5f);
            g_atStash[side] = stashable;
            if (stashable && !down && !busy && Stash(world, side)) { g_owns[side] = false; g_atStash[side] = false; }

            // bTriggerEquips: the trigger takes a weapon or armour held and equips it. The press stays from the game till it's let go.
            const bool trigger = (buttons & kTrigger) != 0;
            const bool triggerWas = g_triggerWas[side];
            g_triggerWas[side] = trigger;
            const bool equippable = s.grabTriggerEquips && alone && !held.pulling && tracked && !busy && Equippable(held.ref.get().get());
            if (equippable && trigger && !triggerWas && EquipHeld(world, side, now)) { g_owns[side] = false; g_triggerKept[side] = true; }
            if (!trigger) g_triggerKept[side] = false;
            g_ownsTrigger[side] = (equippable && held.Any()) || g_triggerKept[side];

            // bMouthUse: food, drink or a chem held at the mouth, steadily, a moment, is used.
            if (s.grabMouthUse && alone && !held.pulling && tracked && !busy && Edible(held.ref.get().get(), held.key)) {
                Xform head;
                float gap = 0;
                m::Vec3 middle;
                if (hands::WorldHead(head) && MouthGap(held.ref.get().get(), MouthAt(head.t, m::Scale(m::Column(head.r, 2), -1), m::Column(head.r, 1), s.grabMouthForward, s.grabMouthBelow), gap, middle)) {
                    const m::Vec3 rel = m::Sub(middle, head.t);
                    const float speed = held.mouthHad && dt > 1e-4f ? m::Length(m::Sub(rel, held.mouthLast)) / dt : 0.0f;
                    held.mouthLast = rel;
                    held.mouthHad = true;
                    const bool near = gap <= s.grabMouthRadius;
                    if (near != held.atMouth) {
                        REX::INFO("grab: hand {} {} the mouth: {:.1f} units off, {:.0f} units a second", side, near ? "is at" : "left", gap, speed);
                        if (near && s.grabHaptics) if (auto* const headset = GetHeadset()) headset->Haptic(side, s.grabHapticSeconds * 0.5f, s.grabHapticStrength * 0.5f);
                        held.atMouth = near;
                    }
                    if (s.grabLog) {
                        static int s_said = 0;
                        if (++s_said % 30 == 0) REX::INFO("grab: hand {} holds it {:.1f} units from the mouth, {:.0f} units a second against it", side, gap, speed);
                    }
                    if (AtMouth(gap, s.grabMouthRadius, speed, s.grabMouthMostSpeed, dt, s.grabMouthSeconds, held.mouthFor) && ReadyToUse(me, held) && UseHeld(world, side, now, "at the mouth"))
                        g_owns[side] = false;
                }
            }

            // bAidInjects: an injector held against the torso or the other forearm, pointing into it, a moment, is used.
            if (alone && !held.pulling && tracked && !busy && Injectable(held.ref.get().get(), held.key)) {
                Xform head;
                ModelBox box;
                if (hands::WorldHead(head) && BoxOf(held.ref.get().get(), box)) {
                    const float cm = m::kUnitsPerMetre * s.worldScale / 100.0f;   // as ControllerNow places the hands from the head
                    // The torso hangs straight down from behind the eyes. Looking straight down there's no telling behind, so it hangs from them.
                    m::Vec3 back = m::Column(head.r, 2);
                    back.z = 0;
                    const float flat = m::Length(back);
                    const m::Vec3 hang = flat > 0.2f ? m::Add(head.t, m::Scale(back, s.grabAidTorsoBackCm * cm / flat)) : head.t;
                    struct Part { const char* name; m::Vec3 a, b; float radius; };
                    std::array<Part, 2> parts{ Part{ "the torso", m::Sub(hang, m::Vec3{ 0, 0, s.grabAidTorsoTopCm * cm }), m::Sub(hang, m::Vec3{ 0, 0, s.grabAidTorsoBottomCm * cm }), s.grabAidTorsoRadiusCm * cm } };
                    int count = 1;
                    Xform other;
                    if (hands::WorldHand(1 - side, other)) {   // the forearm runs back from the hand along its bone's -x: x is toward the fingers
                        parts[1] = { side == 1 ? "the left forearm" : "the right forearm", other.t, m::Sub(other.t, m::Scale(m::Normalized(m::Column(other.r, 0)), s.grabAidArmCm * cm)), s.grabAidArmRadiusCm * cm };
                        count = 2;
                    }
                    if (!held.aidSaid && s.grabLog) {
                        held.aidSaid = true;
                        for (int i = 0; i < count; ++i)
                            REX::INFO("grab: hand {} holds an injector; {} runs ({:.1f} {:.1f} {:.1f}) to ({:.1f} {:.1f} {:.1f}), {:.1f} units round", side, parts[i].name, parts[i].a.x, parts[i].a.y, parts[i].a.z,
                                parts[i].b.x, parts[i].b.y, parts[i].b.z, parts[i].radius);
                    }
                    const char* against = nullptr;
                    float gapSaid = 1e9f, angleSaid = 0;
                    for (int i = 0; i < count; ++i) {
                        const float gap = SegmentBoxGap(parts[i].a, parts[i].b, box.r, box.t, box.s, box.lo, box.hi) - parts[i].radius;
                        const float angle = IntoAngle(box.along, box.middle, parts[i].a, parts[i].b);
                        if (gap < gapSaid) { gapSaid = gap; angleSaid = angle; }
                        if (gap <= 0 && angle <= s.grabAidPointDegrees && !against) against = parts[i].name;
                    }
                    if (against != held.aidPart) {
                        if (against) REX::INFO("grab: hand {} holds the injector against {}: {:.1f} units in, its long side {:.0f} degrees off pointing in", side, against, -gapSaid, angleSaid);
                        else REX::INFO("grab: hand {} took the injector off {}", side, held.aidPart);
                        if (against && s.grabHaptics) if (auto* const headset = GetHeadset()) headset->Haptic(side, s.grabHapticSeconds * 0.5f, s.grabHapticStrength * 0.5f);
                        held.aidPart = against;
                    }
                    if (s.grabLog) {
                        static int s_said = 0;
                        if (++s_said % 30 == 0) REX::INFO("grab: hand {} holds the injector {:.1f} units from the body, its long side {:.0f} degrees off pointing in", side, gapSaid, angleSaid);
                    }
                    if (HeldFor(against != nullptr, dt, s.grabAidSeconds, held.aidFor) && ReadyToUse(me, held) && UseHeld(world, side, now, std::format("into {}", against).c_str()))
                        g_owns[side] = false;
                }
            }

            if (g_drag[side].Any()) {
                if (tracked) {   // [Grab] bYank: the hand's speed in the room, and the palm's velocity in the world for the pull's way
                    // bYankUndamped: the controller as it is, as the flick reads it, not as [Hands] bHandDamping steadies it, which lags a
                    // quick pull and takes off its peak. A frame SteadyHands hasn't seen has none.
                    const auto& raw = frame.hand[side].rawPos;
                    const auto& pose = s.grabYankUndamped && (raw[0] != 0 || raw[1] != 0 || raw[2] != 0) ? raw : frame.hand[side].pose.pos;
                    auto& d = g_drag[side];
                    const auto& damped = frame.hand[side].pose.pos;   // the finger hint's, after the let-go
                    g_handTrack[side].Push(now, m::Vec3{ damped[0], damped[1], damped[2] });
                    d.hand.Push(now, m::Vec3{ pose[0], pose[1], pose[2] });
                    d.palm.Push(now, hands::Apply(hand, { s.grabPalm, 0, 0 }));
                    const float speed = m::Length(d.hand.Velocity(s.grabYankSpeedSeconds));
                    d.moments.push_back({ now, speed, d.palm.Velocity(s.grabYankSpeedSeconds) });
                    while (d.moments.size() > 1 && now - d.moments.front().at > s.grabYankLookBackSeconds) d.moments.pop_front();
                    d.fastest = std::max(d.fastest, speed);
                }
                if (down && tracked && !busy) { KeepLimb(world, side, hand, dt); g_owns[side] = g_drag[side].Any(); Unmark(side); continue; }
                // PLANCK's GetDesiredGrabbedActorAction, the let-go case: a standing one let go by a hand moving faster than
                // fYankMetresPerSecond in the room is yanked, after the grip's constraint is gone.
                RE::NiPointer<RE::TESObjectREFR> yanked;
                std::uint32_t yankedBody = kNoBody;
                m::Vec3 pull{};
                float roomSpeed = 0;
                if (s.grabYank && !down && tracked && !busy && g_drag[side].standing) {
                    const auto& d = g_drag[side];
                    const float atLetGo = m::Length(d.hand.Velocity(s.grabYankSpeedSeconds));
                    roomSpeed = atLetGo;
                    pull = d.palm.Velocity(s.grabYankSpeedSeconds);
                    // fYankLookBackSeconds: the fastest of the last moments counts, with the palm's way then. 0: the let-go's alone, PLANCK's.
                    for (const auto& mo : d.moments)
                        if (s.grabYankLookBackSeconds > 0 && now - mo.at <= s.grabYankLookBackSeconds && mo.speed > roomSpeed) { roomSpeed = mo.speed; pull = mo.pull; }
                    if (planck::IsYank(roomSpeed, s.grabYankMetresPerSecond)) {
                        yanked = d.ref.get();
                        yankedBody = d.body;
                        if (s.grabLog) REX::INFO("grab: hand {} let go at {:.1f} m/s in the room, the fastest in the last {:.2f} s {:.1f}, past fYankMetresPerSecond {:.1f}: a yank",
                            side, atLetGo, s.grabYankLookBackSeconds, roomSpeed, s.grabYankMetresPerSecond);
                    }
                    else if (s.grabLog) REX::INFO("grab: hand {} let go at {:.1f} m/s in the room, the fastest in the last {:.2f} s {:.1f}, of the hold {:.1f}, not past fYankMetresPerSecond {:.1f}: no yank",
                        side, atLetGo, s.grabYankLookBackSeconds, roomSpeed, d.fastest, s.grabYankMetresPerSecond);
                }
                LetLimb(world, side, !down ? (yanked ? "a yank" : "the grip's let go") : "the hand's lost or busy");
                if (yanked && yanked->IsActor() && !yanked->IsDead(false))
                    softbody::Yank(static_cast<RE::Actor*>(yanked.get()), yankedBody, pull, roomSpeed, std::format("fYankMetresPerSecond {:.1f} ([Grab] bYank)", s.grabYankMetresPerSecond));
                g_owns[side] = false;
            }
            if (held.Any() && (!down || !tracked || busy)) {
                Let(world, side, !down, now);
                g_owns[side] = false;
            }
            if (!tracked || busy) { g_owns[side] = false; g_inReach[side] = false; g_locked[side] = {}; g_handTrack[side].Clear(); Unmark(side); continue; }
            if (held.Any()) { Drive(world, side, hand, dt, now); g_owns[side] = held.Any(); Unmark(side); continue; }

            const m::Vec3 palm = hands::Apply(hand, { s.grabPalm, 0, 0 });
            const auto& handPose = frame.hand[side].pose.pos;
            const m::Vec3 handAt{ handPose[0], handPose[1], handPose[2] };   // in tracking space, for the flick: the stick's movement isn't in it
            // [Grab] bFlickUndamped: the flick reads the controller as it is, not as [Hands] bHandDamping steadies it, which lags a quick
            // move and takes off its peak. A frame SteadyHands hasn't seen has none.
            const auto& raw = frame.hand[side].rawPos;
            const auto& rawPose = s.grabFlickUndamped && (raw[0] != 0 || raw[1] != 0 || raw[2] != 0) ? raw : handPose;
            const m::Vec3 flickAt{ rawPose[0], rawPose[1], rawPose[2] };
            g_handTrack[side].Push(now, handAt);
            if (down && !was) g_pressAt[side] = now;
            // iPullMode 3: a press, or one up to fPullCatchLeewaySeconds before, with a flicked thing within fPullCatchUnits of the palm
            // catches it, pulled the rest of the way into the hand; with bPullCatchHeld, so does the flicking hand's grip held from the flick.
            if (s.grabPullMode == 3 && down) {
                int from = -1;
                const Candidate caught = Catchable(world, palm, from);
                if (caught.ref) {
                    const bool fresh = now - g_pressAt[side] <= s.grabPullCatchLeeway;
                    const bool fromFlick = s.grabPullCatchHeld && from == side && g_pressAt[side] <= g_launched[from].at;
                    if (fresh || fromFlick) {
                        REX::INFO("grab: hand {} caught {:08X}, {:.1f} units from the palm, {:.2f} s after hand {}'s flick, {:.2f} s after the press{}", side, g_launched[from].form, caught.gap,
                            now - g_launched[from].at, from, now - g_pressAt[side], fresh ? "" : " (bPullCatchHeld)");
                        g_launched[from] = {};
                        g_locked[side] = {};
                        Take(world, side, caught, hand, group, false, s.grabPullCatchSeconds);
                        g_owns[side] = held.Any();
                        Unmark(side);
                        continue;
                    }
                }
            }
            if (auto& pending = g_locked[side]; pending.Any()) {
                const auto ref = pending.ref.get();
                const bool there = ref && !ref->IsDeleted() && !ref->IsDisabled() && BodyIdOf(world, ref.get()) == pending.body;
                pending.hand.Push(now, flickAt);
                // bFlickUp: up is the tracking space's y. bFlickAway: the hand's velocity turned into the game's axes, along the line from the
                // thing's centre to the palm.
                const m::Vec3 velocity = pending.hand.Velocity(s.grabFlickSeconds);
                const float toward = TowardHead(velocity, flickAt, { frame.head.pos[0], frame.head.pos[1], frame.head.pos[2] });
                float away = 0;
                if (there) {
                    const m::Vec3 centre = m::Scale(CentreOf(MotionOf(world, *BodyOf(world, pending.body))), 1.0f / kHavokPerUnit);
                    const m::Vec3 line = m::Sub(palm, centre);
                    if (m::Length(line) > 1.0f) away = m::Dot(hands::TrackToGame(velocity, PlayYaw(), PlayHeading()), m::Normalized(line));
                }
                pending.fastest = std::max(pending.fastest, toward);
                pending.fastestUp = std::max(pending.fastestUp, velocity.y);
                pending.fastestAway = std::max(pending.fastestAway, away);
                switch (StepFlick(down, there, FlickSpeed(toward, velocity.y, s.grabFlickUp, away, s.grabFlickAway), s.grabFlickSpeed)) {
                case FlickStep::kCancel:
                    REX::INFO("grab: hand {} {} {:08X} unpulled; the fastest toward the head was {:.2f} m/s, up {:.2f}, away from it {:.2f}", side, there ? "let go of" : "lost", pending.form,
                        pending.fastest, pending.fastestUp, pending.fastestAway);
                    pending = {};
                    g_owns[side] = down;   // a grip still held stays ours till it's let go
                    Unmark(side);
                    break;
                case FlickStep::kPull: {
                    REX::INFO("grab: hand {} flicked toward the head at {:.2f} m/s, up at {:.2f}, away from it at {:.2f}", side, toward, velocity.y, away);
                    if (s.grabPullMode == 3) {
                        Launch(world, side, ref.get(), pending.body, palm, group, now);
                        pending = {};
                        g_owns[side] = true;
                        Unmark(side);
                        break;
                    }
                    const Candidate what{ ref.get(), pending.body, pending.gap, true };
                    pending = {};
                    Take(world, side, what, hand, group, true);
                    g_owns[side] = true;
                    Unmark(side);
                    break;
                }
                case FlickStep::kWait:
                    Mark(world, side, Candidate{ ref.get(), pending.body, pending.gap, true });
                    g_owns[side] = true;
                    break;
                }
                continue;
            }
            if (down && !was) {
                // Looked at afresh on the press, whatever the last look said, since that may be a few frames old.
                const Candidate what = LookFor(world, side, palm, hand, true);
                // iPullMode 3: a press while this hand's flicked thing is still on its way, or on any flicked thing on its way, isn't a new
                // lock: it catches the thing if it comes within fPullCatchUnits in fPullCatchLeewaySeconds. Once its flight's time is up,
                // a press locks as ever.
                if (s.grabPullMode == 3) {
                    const auto flying = [&](const Launched& a_l) { return a_l.Any() && now - a_l.at <= a_l.seconds; };
                    const Launched* const on = flying(g_launched[side])                                                 ? &g_launched[side]
                                             : what.ref && flying(g_launched[0]) && g_launched[0].body == what.body ? &g_launched[0]
                                             : what.ref && flying(g_launched[1]) && g_launched[1].body == what.body ? &g_launched[1]
                                                                                                                   : nullptr;
                    if (on) {
                        REX::INFO("grab: hand {} pressed while the flicked {:08X} is on its way, {:.2f} s of {:.2f}: it's caught if it comes within fPullCatchUnits in fPullCatchLeewaySeconds", side,
                            on->form, now - on->at, on->seconds);
                        g_owns[side] = true;
                        Unmark(side);
                        continue;
                    }
                }
                // [Grab] bBodies: a dead body's part in reach, unless something loose is nearer.
                if (s.grabBodies) {
                    const Candidate limb = NearestLimb(world, palm, true);
                    if (limb.ref && (!what.ref || what.pulled || limb.gap < what.gap) && TakeLimb(world, side, limb, hand)) {
                        g_owns[side] = true;
                        Unmark(side);
                        continue;
                    }
                }
                // [Grab] bOutOfFurniture: someone in reach that only its furniture keeps from being held is let out of it at once, by the
                // game's own quick stop (Actor::StopInteractingQuick, as for an actor whose chair unloads), on the game's thread; the grip
                // held takes them as they come free.
                if (s.grabStanding && s.grabOutOfFurniture && (!what.ref || what.pulled)) {
                    float gap = 0;
                    if (auto* const sitter = HeldByFurnitureNear(world, palm, gap)) {
                        auto& out = g_outOf[side];
                        out.ref = sitter->GetHandle();
                        out.form = sitter->GetFormID();
                        out.at = now;
                        const int sit = static_cast<int>(sitter->DoGetSitSleepState());
                        REX::INFO("grab: hand {} pressed {:.1f} units from {:08X}, kept in its furniture (sit state {}): stopped at once, and taken as it comes free "
                                  "within {:.1f} s ([Grab] bOutOfFurniture)", side, gap, out.form, sit, s.grabOutOfFurnitureSeconds);
                        if (auto* const task = F4SE::GetTaskInterface()) {
                            task->AddTask([handle = out.ref, form = out.form] {
                                const auto ref = handle.get();
                                auto* const actor = ref && ref->IsActor() ? static_cast<RE::Actor*>(ref.get()) : nullptr;
                                if (!actor || !softbody::HeldByFurniture(actor)) return;
                                const int was = static_cast<int>(actor->DoGetSitSleepState());
                                actor->StopInteractingQuick(true, false, true);
                                REX::INFO("grab: {:08X} out of its furniture (the game's quick stop): sit state {} to {}", form, was, static_cast<int>(actor->DoGetSitSleepState()));
                            });
                        }
                        g_owns[side] = true;
                        Unmark(side);
                        continue;
                    }
                }
                if (what.ref && what.pulled && s.grabPullMode >= 2) {
                    // Locked: the dot stays on it, and a flick pulls it.
                    auto& pending = g_locked[side];
                    pending = {};
                    pending.ref = what.ref->GetHandle();
                    pending.body = what.body;
                    pending.form = what.ref->GetFormID();
                    pending.gap = what.gap;
                    pending.hand.Push(now, flickAt);
                    g_owns[side] = true;
                    Mark(world, side, what);
                    REX::INFO("grab: hand {} locked on {:08X}, {:.1f} units from the hand: a flick toward you pulls it", side, pending.form, what.gap);
                    if (s.grabHaptics) if (auto* const headset = GetHeadset()) headset->Haptic(side, s.grabHapticSeconds * 0.5f, s.grabHapticStrength * 0.5f);
                    continue;
                }
                if (what.ref) { Take(world, side, what, hand, group); g_owns[side] = held.Any(); }
                else g_owns[side] = false;
                Unmark(side);
                continue;
            }
            if (down) {
                // [Grab] bOutOfFurniture: the one this press let out of its furniture, taken once its body's solid.
                if (auto& out = g_outOf[side]; out.form) {
                    const auto ref = out.ref.get();
                    auto* const actor = ref && ref->IsActor() ? static_cast<RE::Actor*>(ref.get()) : nullptr;
                    if (!actor || now - out.at > s.grabOutOfFurnitureSeconds) {
                        REX::INFO("grab: hand {}: {:08X} not free to hold {:.1f} s after its furniture's stop ([Grab] fOutOfFurnitureSeconds){}", side, out.form, now - out.at,
                            actor && softbody::HeldByFurniture(actor) ? ": still in it" : "");
                        out = {};
                    } else {
                        softbody::Hold(actor);
                        if (const Candidate limb = NearestLimb(world, palm, false); limb.ref && TakeLimb(world, side, limb, hand)) {
                            g_drag[side].stretchSettleUntil = Clock() + s.grabOutOfFurnitureSettleSeconds;
                            REX::INFO("grab: hand {} took {:08X}'s {} {:.2f} s after its furniture's stop ([Grab] bOutOfFurniture); its stretch measured from where it is "
                                      "{:.2f} s on ([Grab] fOutOfFurnitureSettleSeconds)", side, out.form, limb.part, now - out.at, s.grabOutOfFurnitureSettleSeconds);
                            out = {};
                            g_owns[side] = true;
                        }
                    }
                }
                Unmark(side);
                continue;   // held since before there was anything here: it stays the game's, and doesn't change hands halfway
            }
            g_outOf[side] = {};

            // While it's up, whether a press would pick something up, so that the game doesn't see that press at all.
            if (++g_scan[side] >= s.grabScanFrames) {
                g_scan[side] = 0;
                Candidate what = LookFor(world, side, palm, hand, false);
                // iPullMode 3: a flicked thing near enough to catch has the dot.
                if (s.grabPullMode == 3) {
                    int from = -1;
                    if (const Candidate near = Catchable(world, palm, from); near.ref) what = near;
                }
                const bool reach = what.ref != nullptr || (s.grabBodies && NearestLimb(world, palm, false).ref);
                Mark(world, side, what);
                if (reach && !g_inReach[side] && s.grabHaptics) if (auto* const headset = GetHeadset()) headset->Haptic(side, s.grabHapticSeconds * 0.5f, s.grabHapticStrength * 0.5f);
                g_inReach[side] = reach;
                g_owns[side] = reach;
            }
        }
        // [Grab] bFingerHint: the curl each hand's fingers are given before the grip, and just after a let-go.
        for (int side = 0; side < 2; ++side) {
            const float speed = m::Length(g_handTrack[side].Velocity(s.grabFingerHintSpeedSeconds));
            bool near, on;
            {
                std::scoped_lock l(g_markMutex);
                near = g_marked[side] && !g_markPulled[side];
                on = s.grabFingerHint && FingerHintOn(near, speed, s.grabFingerHintMostSpeed, g_letAt[side] < 0 ? -1.0f : now - g_letAt[side], s.grabFingerHintAfterLet);
                g_hint[side] = on ? s.grabFingerHintCurl : 0.0f;
            }
            if (on != g_hinted[side] && s.grabLog)
                REX::INFO("grab: hand {} finger hint {}: {} in reach, the hand at {:.2f} m/s, {:.2f} s since it let go", side, on ? "on" : "off", near ? "something" : "nothing", speed,
                    g_letAt[side] < 0 ? -1.0f : now - g_letAt[side]);
            g_hinted[side] = on;
        }
        {
            // [Grab] bHighlight: what each hand's dot is on, lit by the game's own highlight; a hand with nothing of the grab's lights the
            // holotape its grip would take ([Pipboy] bTapeLit), which the grab doesn't hold, having no physics.
            const RE::NiPointer<RE::TESObjectREFR> left = g_markRef[0].get(), right = g_markRef[1].get();
            RE::TESObjectREFR* const want[2]{ left ? left.get() : holotape::Lit(0), right ? right.get() : holotape::Lit(1) };
            highlight::Update(want);
        }
        if (g_equipCheck.base && now >= g_equipCheck.at) {
            const auto stacks = StacksOf(me, g_equipCheck.base);
            const auto on = std::count_if(stacks.begin(), stacks.end(), [](const StackSeen& a_s) { return a_s.equipped; });
            if (g_equipCheck.use)
                REX::INFO("grab: hand {}'s use, read back: base {:08X}, {} carried, {} before the use; health {:.0f}, {:.0f} before", g_equipCheck.side, g_equipCheck.base->GetFormID(),
                    me->GetInventoryObjectCount(g_equipCheck.base), g_equipCheck.carried, HealthOf(me), g_equipCheck.health);
            else
                REX::INFO("grab: hand {}'s equip, read back: base {:08X} has {} stacks, {} equipped", g_equipCheck.side, g_equipCheck.base->GetFormID(), stacks.size(), on);
            g_equipCheck = {};
        }
        const int off = 1 - s.gunHand;
        const auto ready = [&](int a_side) { return g_held[a_side].Any() && !g_held[a_side].pulling && !g_held[a_side].key.empty() && !g_two.on; };
        g_holdingSide = ready(off) ? off : ready(1 - off) ? 1 - off : -1;
        // bFingersClose: where each held thing's bounds are in its hand, from the hold it's meant to be in, which doesn't lag as the thing
        // does and is already where a pull will bring it.
        {
            std::scoped_lock box(g_fingerBoxMutex);
            for (int side = 0; side < 2; ++side) {
                const auto& held = g_held[side];
                auto& out = g_fingerBox[side];
                out.on = s.grabFingersClose && held.Any() && held.modelKnown;
                if (!out.on) continue;
                out.inHand = Compose(InUnits(held.inHand), held.modelInBody);
                // bTwoHands: where the two holds together put it, which is neither hand's own hold.
                if (Xform hand; g_two.on && g_two.known && hands::WorldHand(side, hand)) out.inHand = Compose(HeldIn(hand, InUnits(g_two.target)), held.modelInBody);
                out.lo = held.modelLo;
                out.hi = held.modelHi;
            }
        }
        if (g_adjust.active && g_held[g_adjust.side].body != g_adjust.body) {
            REX::INFO("grab: hand {} lost the thing whose hold was being adjusted", g_adjust.side);
            g_adjust.active = false;
        }
        if (s.grabCarry) CarryContents(world, roomAt, { me->data.location.x, me->data.location.y, me->data.location.z }, now);
        UpdateSlow(world, now, dt);
    }
}

namespace ngvr::grab
{
    float FingerHint(int a_side)
    {
        const auto& s = GetSettings();
        if (!s.grabEnabled || !s.physicsEnabled || !s.grabFingerHint || a_side < 0 || a_side > 1) return 0;
        std::scoped_lock l(g_markMutex);
        return g_hint[a_side];
    }

    bool Marked(int a_side, math::Vec3& a_world)
    {
        const auto& s = GetSettings();
        if (!s.grabEnabled || !s.physicsEnabled || !s.grabMarker || a_side < 0 || a_side > 1) return false;
        std::scoped_lock l(g_markMutex);
        a_world = g_markAt[a_side];
        return g_marked[a_side];
    }
}
