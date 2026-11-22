#include "Holotape.h"
#include "Forever.h"

#include "BoneTree.h"
#include "Camera.h"
#include "Config.h"
#include "GameState.h"
#include "Grab.h"
#include "GrabLogic.h"
#include "HandLogic.h"
#include "Hands.h"
#include "Headset.h"
#include "Holsters.h"
#include "HolstersLogic.h"
#include "Input.h"
#include "MathLogic.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>

// The tape is the first-person tree's 'TapREF' (its shape 'TapREF_mesh:0'), a child of the Pip-Boy's 'TapeDeck01': as a holotape on the
// test cell's desk was played, 0.5 s into the animation it was at (-21.9 -22.7 -13.3) from the deck, 34 units (hft1); the stills had it in
// the air below the view (hst1, 13.5 to 14.5 s), nowhere near either hand. Its place in the deck's axes is the whole of its flight, so
// how far that is from the deck says whether it's in.

namespace ngvr::holotape
{
    namespace
    {
        namespace m = math;

        bool  g_hidden = false;   // this hid the tape and hasn't shown it again
        float g_nearest = 0;      // while hidden, the nearest it came to the deck, units, for the log

        // [Pipboy] bTapeInHand. The tape stays where it was in the world while it's held: only its 3D is hidden and a copy of it shown in
        // the palm, so it's always either there or, once it's in the deck, the player's, taken as the activate button takes it.
        struct Held
        {
            RE::NiPointer<RE::TESObjectREFR> ref;
            RE::NiPointer<RE::NiAVObject>    world;   // the reference's own 3D, hidden while held
            RE::NiPointer<RE::NiAVObject>    copy;    // in the hand, on its first-person bone
            float                            nearest = 0;   // the held tape's nearest to the deck, units
        };
        Held&                       g_held = Forever<Held>();
        holsters::Owner             g_owner[2];
        std::atomic<bool>           g_owns[2]{};
        RE::NiPointer<RE::TESObjectREFR>& g_ready = Forever<RE::NiPointer<RE::TESObjectREFR>>();   // the tape a press would take now
        std::chrono::steady_clock::time_point g_scanAt{}, g_logAt{};

        float UnitsPerCm() { return m::kUnitsPerMetre * GetSettings().worldScale / 100.0f; }

        RE::NiNode* HandBone(int a_side)
        {
            auto* const player = RE::PlayerCharacter::GetSingleton();
            auto* const root = player ? player->firstPerson3D.get() : nullptr;
            auto* const bone = root ? root->GetObjectByName(RE::BSFixedString{ a_side == 0 ? "LArm_Hand" : "RArm_Hand" }) : nullptr;
            return bone ? bone->IsNode() : nullptr;
        }

        RE::NiAVObject* Deck()
        {
            static const RE::BSFixedString& s_deck = Forever<RE::BSFixedString>("TapeDeck01");
            auto* const player = RE::PlayerCharacter::GetSingleton();
            auto* const fp = player ? player->firstPerson3D.get() : nullptr;
            return fp ? fp->GetObjectByName(s_deck) : nullptr;
        }

        // The palm's middle, where the grab seats what it holds: [Grab] fPalm along the hand, fSeatUnits the way the palm faces.
        bool Palm(int a_side, m::Vec3& a_at)
        {
            const auto& s = GetSettings();
            hands::Xform hand;
            if (!hands::WorldHand(a_side, hand)) return false;
            a_at = hands::Apply(hand, m::Add(m::Vec3{ s.grabPalm, 0, 0 }, m::Scale(grab::PalmNormal(a_side), s.grabSeatUnits)));
            return true;
        }

        m::Vec3 Middle(const RE::NiAVObject* a_3d)
        {
            const auto& c = a_3d->worldBound.center;
            return { c.x, c.y, c.z };
        }

        // A place in the first-person tree where NGVR draws it. The tree's world is the game's animation pose in its own space, near the
        // origin (hft1's LArm_Hand at -23 32 98), not the world: the deck read from it was 28 m from the head (tih2). So the place is
        // taken in a_bone's frame and put on a_side's drawn hand. False without either.
        bool Drawn(RE::NiNode* a_bone, int a_side, const m::Vec3& a_inTree, m::Vec3& a_at)
        {
            hands::Xform hand;
            if (!a_bone || !hands::WorldHand(a_side, hand)) return false;
            a_at = hands::Apply(hand, hands::Apply(hands::Inverse(hands::ToXform(a_bone->world)), a_inTree));
            return true;
        }

        // The Pip-Boy's tape deck where NGVR draws it: it rides the left forearm ('TapeDeck01' under LArm_ForeArm3), taken from the left
        // hand bone onto the hand with the Pip-Boy.
        bool DeckAt(m::Vec3& a_at)
        {
            auto* const deck = Deck();
            if (!deck) return false;
            const auto& d = deck->world.translate;
            return Drawn(HandBone(0), std::clamp(GetSettings().pipboyHandAt, 0, 1), m::Vec3{ d.x, d.y, d.z }, a_at);
        }

        bool IsTape(RE::TESObjectREFR* a_ref)
        {
            auto* const base = a_ref ? a_ref->GetObjectReference() : nullptr;
            return base && base->GetFormType() == RE::ENUM_FORM_ID::kNOTE && !a_ref->IsDeleted() && !a_ref->IsDisabled() && a_ref->Get3D();
        }

        // The nearest holotape to a_at within a_radius units, by its 3D's middle.
        RE::TESObjectREFR* NearestTape(const m::Vec3& a_at, float a_radius, float& a_distance)
        {
            auto* const tes = RE::TES::GetSingleton();
            RE::TESObjectREFR* best = nullptr;
            a_distance = 0;
            if (!tes) return nullptr;
            tes->ForEachReferenceInRange(RE::NiPoint3{ a_at.x, a_at.y, a_at.z }, a_radius + 50.0f, [&](RE::TESObjectREFR* a_ref) {
                if (IsTape(a_ref)) {
                    const float d = m::Length(m::Sub(Middle(a_ref->Get3D()), a_at));
                    if (d <= a_radius && (!best || d < a_distance)) { best = a_ref; a_distance = d; }
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            return best;
        }

        // a_world from the head in the head's axes (right, up, back), metres, as sFakeInput's RA places a hand; false if not known.
        bool FromHead(const Frame& a_frame, const m::Vec3& a_world, m::Vec3& a_out)
        {
            m::Vec3 track{};
            if (!a_frame.head.valid || !hands::TrackFromWorld(a_world, track)) return false;
            const auto& r = a_frame.head.rot;
            const m::Vec3 d = m::Sub(track, m::Vec3{ a_frame.head.pos[0], a_frame.head.pos[1], a_frame.head.pos[2] });
            a_out = { d.x * r[0][0] + d.y * r[1][0] + d.z * r[2][0], d.x * r[0][1] + d.y * r[1][1] + d.z * r[2][1], d.x * r[0][2] + d.y * r[1][2] + d.z * r[2][2] };
            return true;
        }

        std::string Named(RE::TESObjectREFR* a_ref)
        {
            const char* name = a_ref ? RE::TESFullName::GetFullName(*a_ref->GetObjectReference()).data() : nullptr;
            return std::format("'{}' ({:08X})", name ? name : "", a_ref ? a_ref->GetFormID() : 0u);
        }

        void LetGo(const char* a_why)
        {
            if (g_held.copy) {
                if (auto* const parent = g_held.copy->parent) parent->DetachChild(g_held.copy.get());
                g_held.copy.reset();
            }
            if (g_held.world) {
                g_held.world->SetAppCulled(false);
                g_held.world.reset();
            }
            if (g_held.ref) REX::INFO("holotape: {} {} ([Pipboy] bTapeInHand)", Named(g_held.ref.get()), a_why);
            g_held.ref.reset();
        }

        bool Take(int a_side, RE::TESObjectREFR* a_ref)
        {
            auto* const world = a_ref->Get3D();
            auto* const bone = HandBone(a_side);
            if (!world || !bone) return false;
            auto* const copy = static_cast<RE::NiAVObject*>(world->Clone());
            if (!copy) return false;
            const auto strip = [](auto&& a_self, RE::NiAVObject* a_object) -> void {
                if (!a_object) return;
                if (a_object->collisionObject) a_object->collisionObject.reset();
                if (auto* const node = a_object->IsNode())
                    for (auto& child : node->children) a_self(a_self, child.get());
            };
            strip(strip, copy);
            // Turned as it lay against the hand as it is, its middle in the palm, its size kept.
            const auto& s = GetSettings();
            const hands::Xform boneWorld = hands::ToXform(bone->world), tapeWorld = hands::ToXform(world->world);
            hands::Xform local = hands::Compose(hands::Inverse(boneWorld), tapeWorld);
            const m::Vec3 middleInTape = hands::Apply(hands::Inverse(tapeWorld), Middle(world));
            const m::Vec3 palm = m::Add(m::Vec3{ s.grabPalm, 0, 0 }, m::Scale(grab::PalmNormal(a_side), s.grabSeatUnits + world->worldBound.fRadius * 0.5f / std::max(boneWorld.s, 1e-4f)));
            local.t = m::Sub(palm, m::Mul(local.r, m::Scale(middleInTape, local.s)));
            hands::FromXform(local, copy->local);
            bone->AttachChild(copy, true);
            world->SetAppCulled(true);
            g_held.ref = RE::NiPointer<RE::TESObjectREFR>(a_ref);
            g_held.world = RE::NiPointer<RE::NiAVObject>(world);
            g_held.copy = RE::NiPointer<RE::NiAVObject>(copy);
            g_held.nearest = 1e9f;
            return true;
        }

        // In the deck: the tape put back where it was and taken by the player as the activate button takes it (so a quest's script on
        // it runs), then the game's own load of it into the Pip-Boy, which plays it.
        void Insert(float a_units)
        {
            auto ref = g_held.ref;
            auto* const note = ref ? static_cast<RE::BGSNote*>(ref->GetObjectReference()) : nullptr;
            LetGo(std::format("in the deck, {:.1f} cm from it: taken and loaded", a_units / UnitsPerCm()).c_str());
            auto* const task = F4SE::GetTaskInterface();
            if (!ref || !note || !task) return;
            task->AddTask([ref, note] {
                auto* const player = RE::PlayerCharacter::GetSingleton();
                auto* const pipboy = RE::PipboyManager::GetSingleton();
                if (!player) return;
                const auto before = player->GetInventoryObjectCount(note);
                const bool took = ref->ActivateRef(player, nullptr, 1, false, false, false);
                const auto after = player->GetInventoryObjectCount(note);
                const bool load = after > before && pipboy;
                if (load) pipboy->PlayPipboyLoadHolotapeAnim(note, false);
                REX::INFO("holotape: {} activated by the player{}, the player's count {} to {}: {} ([Pipboy] bTapeInHand)", Named(ref.get()), took ? "" : " (refused)", before,
                    after, load ? "the game's load into the Pip-Boy started" : "NOT loaded, as it wasn't taken");
            });
        }

        void InHand()
        {
            const auto& s = GetSettings();
            const int side = 1 - std::clamp(s.pipboyHandAt, 0, 1);   // the hand without the Pip-Boy
            const Frame frame = GetLatestFrame();
            const bool pressed = (input::PlayButtons(side, frame.hand[side].buttons) & kGrip) != 0;
            if (!s.pipboyTapeInHand || g_gameLoading) {
                if (g_held.ref) LetGo("let go: a load, or bTapeInHand off");
                g_ready.reset();
                g_owner[side] = {};
                g_owns[0] = g_owns[1] = false;
                return;
            }
            const auto now = std::chrono::steady_clock::now();
            m::Vec3 palm{};
            const bool palmOk = frame.hand[side].tracked && Palm(side, palm);

            // Held: the copy against the deck; a let-go anywhere else puts it back.
            if (g_held.ref) {
                if (!pressed) {
                    LetGo(std::format("let go, its nearest to the deck {:.1f} cm: back where it was", g_held.nearest / UnitsPerCm()).c_str());
                } else if (!IsTape(g_held.ref.get()) || g_held.ref->Get3D() != g_held.world.get()) {
                    LetGo("gone from the world while held");
                } else {
                    g_held.world->SetAppCulled(true);
                    m::Vec3 deck{}, held{};
                    if (g_held.copy && DeckAt(deck) && Drawn(HandBone(side), side, Middle(g_held.copy.get()), held)) {
                        const float units = m::Length(m::Sub(held, deck));
                        g_held.nearest = std::min(g_held.nearest, units);
                        static std::chrono::steady_clock::time_point s_heldLogAt{};
                        if (s.pipboyTapeLog && now >= s_heldLogAt) {
                            s_heldLogAt = now + std::chrono::milliseconds(500);
                            m::Vec3 tape{}, at{};
                            const bool known = FromHead(frame, held, tape) && FromHead(frame, deck, at);
                            REX::INFO("holotape: held, {:.1f} cm from the deck{} ([Pipboy] bTapeLog)", units / UnitsPerCm(),
                                known ? std::format("; from the head, the tape {:.3f} {:.3f} {:.3f} m, the deck {:.3f} {:.3f} {:.3f}", tape.x, tape.y, tape.z, at.x, at.y, at.z) : std::string());
                        }
                        if (units <= s.pipboyTapeInsertCm * UnitsPerCm()) Insert(units);
                    }
                }
            }

            // Ready: a tape a press would take, looked for every 0.1 s round the palm. Not with a weapon out, the grab holding or about to
            // hold something, nor at a holster that acts.
            if (now >= g_scanAt) {
                g_scanAt = now + std::chrono::milliseconds(100);
                float d = 0;
                RE::TESObjectREFR* tape = palmOk && !g_held.ref ? NearestTape(palm, s.pipboyTapeReachCm * UnitsPerCm(), d) : nullptr;
                g_ready = RE::NiPointer<RE::TESObjectREFR>(tape);
            }
            const bool blocked = hands::GunOut() || grab::OwnsGrip(side) || holsters::AtSlotThatActs(side);
            const bool ready = g_ready && !blocked && !g_held.ref;
            const bool wasDown = g_owner[side].down;
            holsters::Own(g_owner[side], pressed, ready);
            if (pressed && !wasDown) {
                if (g_owner[side].owns && g_ready && !g_held.ref) {
                    const float d = palmOk ? m::Length(m::Sub(Middle(g_ready->Get3D()), palm)) : 0;
                    if (Take(side, g_ready.get()))
                        REX::INFO("holotape: {} taken in the {} hand, its middle {:.1f} cm from the palm ([Pipboy] bTapeInHand)", Named(g_ready.get()),
                            side == 0 ? "left" : "right", d / UnitsPerCm());
                } else if (g_ready && blocked) {
                    REX::INFO("holotape: {} within reach, but the grip's not its: {} ([Pipboy] bTapeInHand)", Named(g_ready.get()),
                        hands::GunOut() ? "a weapon's out" : grab::OwnsGrip(side) ? "the grab's" : "a holster's");
                }
            }
            g_owns[side] = g_owner[side].owns || (g_held.ref && pressed);
            g_owns[1 - side] = false;

            // [Pipboy] bTapeLog: the nearest tape within 2 m each second, for placing the harness's hand on it.
            if (s.pipboyTapeLog && palmOk && now >= g_logAt) {
                g_logAt = now + std::chrono::seconds(1);
                float d = 0;
                if (auto* const tape = NearestTape(palm, 2.0f * m::kUnitsPerMetre, d)) {
                    const m::Vec3 at = Middle(tape->Get3D());
                    std::string head;
                    m::Vec3 fromHead{}, palmHead{}, deckHead{};
                    if (FromHead(frame, at, fromHead) && FromHead(frame, palm, palmHead)) {
                        head = std::format("; from the head (right, up, back) the tape {:.3f} {:.3f} {:.3f} m, the palm {:.3f} {:.3f} {:.3f}", fromHead.x, fromHead.y,
                            fromHead.z, palmHead.x, palmHead.y, palmHead.z);
                        if (m::Vec3 deck{}; DeckAt(deck) && FromHead(frame, deck, deckHead))
                            head += std::format(", the deck {:.3f} {:.3f} {:.3f}", deckHead.x, deckHead.y, deckHead.z);
                    }
                    REX::INFO("holotape: the nearest tape {} {:.1f} cm from the {} palm{}; ready {} ([Pipboy] bTapeLog)", Named(tape), d / UnitsPerCm(),
                        side == 0 ? "left" : "right", head, g_ready.get() == tape);
                }
            }
        }
    }

    bool OwnsGrip(int a_side) { return a_side >= 0 && a_side < 2 && g_owns[a_side].load(); }

    void Update()
    {
        InHand();
        const auto& s = GetSettings();
        static const RE::BSFixedString& s_tape = Forever<RE::BSFixedString>("TapREF");
        auto* const player = RE::PlayerCharacter::GetSingleton();
        auto* const fp = player ? player->firstPerson3D.get() : nullptr;
        auto* const tape = fp ? fp->GetObjectByName(s_tape) : nullptr;
        if (!tape) { g_hidden = false; return; }
        const auto& t = tape->local.translate;
        const float off = std::sqrt(t.x * t.x + t.y * t.y + t.z * t.z);
        const float within = s.pipboyTapeShowCm * math::kUnitsPerMetre / 100.0f;
        const bool hide = s.pipboyHideFlyingTape && off > within;
        if (hide) {
            if (!g_hidden) {
                g_hidden = true;
                g_nearest = off;
                REX::INFO("holotape: the tape hidden, {:.1f} units from the Pip-Boy's deck ([Pipboy] bHideFlyingTape, fTapeShowCm {:.1f})", off, s.pipboyTapeShowCm);
            }
            g_nearest = std::min(g_nearest, off);
            tape->SetAppCulled(true);   // each frame: the game's own showing of it at the start isn't kept
        } else if (g_hidden) {
            g_hidden = false;
            tape->SetAppCulled(false);
            REX::INFO("holotape: the tape shown, {:.1f} units from the deck ([Pipboy] bHideFlyingTape)", off);
        }
    }
}
