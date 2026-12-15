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
#include "Rays.h"
#include "ShapeLogic.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>
#include <mutex>
#include <vector>


namespace ngvr::holotape
{
    namespace
    {
        namespace m = math;

        bool  g_hidden = false;
        float g_heldUnits = -1;

        // the lid, flap and tape poses in DeckUpdate are the game's own load animation's, measured on its Pip-Boy
        struct DeckState
        {
            float                                 open = 0;
            bool                                  inserting = false;
            bool                                  snapping = false;
            bool                                  snapEnded = false;
            std::chrono::steady_clock::time_point insertAt{}, lastAt{};
            std::int64_t                          insertTick = 0;
            bool                                  posed = false;
            RE::NiTransform                       lidRest, flapRest;
        };
        DeckState g_deck;

        // shared by the update thread (handover, EndSnap) and the render thread (PoseDeck)
        struct Snap
        {
            RE::NiPointer<RE::NiAVObject>         copy;
            std::chrono::steady_clock::time_point at{};
            bool                                  begun = false, done = false;
            hands::Xform                          from, to;
        };
        std::mutex g_snapMutex;
        Snap&      g_snap = Forever<Snap>();
        void EndSnap()
        {
            std::scoped_lock l(g_snapMutex);
            if (g_snap.copy) {
                if (auto* const parent = g_snap.copy->parent) parent->DetachChild(g_snap.copy.get());
                g_snap.copy.reset();
            }
            g_snap.begun = g_snap.done = false;
        }
        bool OwnMiddle(RE::NiAVObject* a_object, math::Vec3& a_middle, float& a_half, math::Vec3& a_size, bool& a_points)
        {
            math::Vec3 lo{ 1e30f, 1e30f, 1e30f }, hi{ -1e30f, -1e30f, -1e30f };
            a_points = false;
            const auto walk = [&](auto&& a_self, RE::NiAVObject* a_o, const hands::Xform& a_to, int a_depth) -> void {
                if (!a_o || a_depth > 8) return;
                if (auto* const tri = a_o->IsTriShape()) {
                    auto* const rd = tri->skinInstance ? nullptr : static_cast<RE::BSGraphics::TriShape*>(tri->rendererData);
                    auto* const vb = rd ? rd->vertexBuffer : nullptr;
                    if (!vb || !vb->data || vb->invalidCpuData || tri->numVertices == 0) return;
                    shape::EachPosition(static_cast<const std::uint8_t*>(vb->data), vb->dataSize, tri->numVertices, shape::LayoutOf(tri->vertexDesc.desc),
                        [&](const math::Vec3& a_p) {
                            const math::Vec3 q = hands::Apply(a_to, a_p);
                            a_points = true;
                            lo = { std::min(lo.x, q.x), std::min(lo.y, q.y), std::min(lo.z, q.z) };
                            hi = { std::max(hi.x, q.x), std::max(hi.y, q.y), std::max(hi.z, q.z) };
                        });
                    return;
                }
                if (auto* const node = a_o->IsNode())
                    for (auto& child : node->children)
                        if (child && !child->GetAppCulled()) a_self(a_self, child.get(), hands::Compose(a_to, hands::ToXform(child->local)), a_depth + 1);
            };
            walk(walk, a_object, hands::Xform{}, 0);
            if (a_points) {
                a_middle = math::Scale(math::Add(lo, hi), 0.5f);
                a_size = math::Sub(hi, lo);
                a_half = 0.5f * math::Length(a_size);
                return a_half > 0;
            }
            const auto& w = a_object->world;
            if (a_object->worldBound.fRadius <= 0 || w.scale <= 0) return false;
            a_middle = hands::Apply(hands::Inverse(hands::ToXform(w)), { a_object->worldBound.center.x, a_object->worldBound.center.y, a_object->worldBound.center.z });
            a_half = a_object->worldBound.fRadius / w.scale;
            a_size = { 0, 0, 0 };
            return true;
        }
        // applied by PoseDeck at the world render, since the game's animation resets the deck's parts after the camera update
        struct DeckOut
        {
            bool            pose = false, restore = false, tape = false;
            RE::NiTransform lid, flap, tapeAt;
        };
        std::mutex g_deckOutMutex;
        DeckOut    g_deckOut;

        // the reference stays put while held (3D hidden, a copy in the palm), so it's always there or the player's
        struct Held
        {
            RE::NiPointer<RE::TESObjectREFR> ref;
            RE::NiPointer<RE::NiAVObject>    world;
            RE::NiPointer<RE::NiAVObject>    copy;
            float                            nearest = 0;
        };
        Held&                       g_held = Forever<Held>();
        holsters::Owner             g_owner[2];
        std::atomic<bool>           g_owns[2]{};
        RE::NiPointer<RE::TESObjectREFR>& g_ready = Forever<RE::NiPointer<RE::TESObjectREFR>>();

        // written on the update thread for [Grab]'s highlight, read on the render thread for its marker
        std::mutex                        g_litMutex;
        RE::NiPointer<RE::TESObjectREFR>& g_lit = Forever<RE::NiPointer<RE::TESObjectREFR>>();
        int                               g_litSide = -1;
        math::Vec3                        g_litAt{};

        std::mutex                            g_checkMutex;
        RE::BGSNote*                          g_checkNote = nullptr;
        std::chrono::steady_clock::time_point g_checkAt{};
        std::atomic<std::int64_t>             g_loadStarted{ 0 };

        void SetLit(RE::TESObjectREFR* a_ref, int a_side)
        {
            std::scoped_lock l(g_litMutex);
            g_lit = RE::NiPointer<RE::TESObjectREFR>(a_ref);
            g_litSide = a_ref ? a_side : -1;
            if (auto* const world = a_ref ? a_ref->Get3D() : nullptr) {
                const auto& c = world->worldBound.center;
                g_litAt = { c.x, c.y, c.z };
            }
        }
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

        // the first-person tree's world is the animation pose near the origin, not the real world, hence the bone's frame
        bool Drawn(RE::NiNode* a_bone, int a_side, const m::Vec3& a_inTree, m::Vec3& a_at)
        {
            hands::Xform hand;
            if (!a_bone || !hands::WorldHand(a_side, hand)) return false;
            a_at = hands::Apply(hand, hands::Apply(hands::Inverse(hands::ToXform(a_bone->world)), a_inTree));
            return true;
        }

        // the model's deck is always on the left arm; iHand and bHandSwaps move only the wrist mode's screen
        int DeckHand()
        {
            const auto& s = GetSettings();
            return s.pipboyTapeDeckWhereSeen ? 0 : std::clamp(s.pipboyHandAt, 0, 1);
        }

        // the model's 'TapeDeck01' is under LArm_ForeArm3, so it's read off the left hand bone onto the Pip-Boy's hand
        bool DeckAt(m::Vec3& a_at)
        {
            auto* const deck = Deck();
            if (!deck) return false;
            const auto& d = deck->world.translate;
            return Drawn(HandBone(0), DeckHand(), m::Vec3{ d.x, d.y, d.z }, a_at);
        }

        bool IsTape(RE::TESObjectREFR* a_ref)
        {
            auto* const base = a_ref ? a_ref->GetObjectReference() : nullptr;
            return base && base->GetFormType() == RE::ENUM_FORM_ID::kNOTE && !a_ref->IsDeleted() && !a_ref->IsDisabled() && a_ref->Get3D();
        }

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

        std::string Named(RE::TESObjectREFR* a_ref);

        bool PullLine(int a_side, const m::Vec3& a_palm, m::Vec3& a_from, m::Vec3& a_along)
        {
            const auto& s = GetSettings();
            if (!s.grabPullFromPalm) return hands::WorldPointing(a_side, a_from, a_along);
            hands::Xform hand;
            if (!hands::WorldHand(a_side, hand)) return false;
            const float tilt = s.grabPullPalmTilt * 0.017453292f;
            a_from = a_palm;
            a_along = m::Normalized(m::Mul(hand.r, m::Add(m::Scale(grab::PalmNormal(a_side), std::cos(tilt)), m::Vec3{ std::sin(tilt), 0, 0 })));
            return true;
        }

        struct Pointed
        {
            RE::TESObjectREFR* ref = nullptr;
            float              units = 0;
            float              off = 0;
            float              degrees = 0;
            bool               blocked = false;
        };

        Pointed PointedTape(int a_side, const m::Vec3& a_palm, bool a_any = false)
        {
            const auto& s = GetSettings();
            Pointed best;
            m::Vec3 from{}, along{};
            auto* const tes = RE::TES::GetSingleton();
            if (!tes || !PullLine(a_side, a_palm, from, along)) return best;
            const float stretch = a_any ? 2.0f : 1.0f;
            const float reach = s.grabPullReach * stretch;
            const float cosLimit = std::cos(std::min(s.grabPullDegrees * stretch, 89.0f) * 0.017453292f);
            const float radius = s.grabPullRadius * stretch;
            tes->ForEachReferenceInRange(RE::NiPoint3{ from.x, from.y, from.z }, reach + 50.0f, [&](RE::TESObjectREFR* a_ref) {
                if (IsTape(a_ref)) {
                    const m::Vec3 v = m::Sub(Middle(a_ref->Get3D()), from);
                    const float length = m::Length(v), t = m::Dot(v, along);
                    if (t > 0 && length <= reach) {
                        const float off = m::Length(m::Sub(v, m::Scale(along, t)));
                        if ((radius > 0 && off <= radius) || t / std::max(length, 1e-4f) >= cosLimit) {
                            if (!best.ref || off < best.off)
                                best = { a_ref, length, off, std::atan2(off, t) * 57.29578f, false };
                        }
                    }
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            if (best.ref) {
                const m::Vec3 at = Middle(best.ref->Get3D());
                const auto hit = rays::Cast(from, at, rays::kSight);
                best.blocked = hit.hit && m::Length(m::Sub(hit.point, at)) > best.ref->Get3D()->worldBound.fRadius + 4.0f;
            }
            return best;
        }
        Pointed g_readyPointed;

        void SayWhyNot(int a_side, const m::Vec3& a_palm, const char* a_because)
        {
            float d = 0;
            const auto& s = GetSettings();
            auto* const near = NearestTape(a_palm, 2.0f * s.pipboyTapeReachCm * UnitsPerCm(), d);
            const Pointed pointed = near ? Pointed{} : PointedTape(a_side, a_palm, true);
            if (!near && !pointed.ref) return;
            const std::string where = near ? std::format("{:.1f} cm from the palm (fTapeReachCm {:.0f})", d / UnitsPerCm(), s.pipboyTapeReachCm)
                : std::format("pointed at from {:.1f} cm, {:.1f} units ({:.1f} degrees) off the line{}{}", pointed.units / UnitsPerCm(), pointed.off,
                      pointed.degrees, pointed.blocked ? ", something in the way" : "", s.pipboyTapePull ? "" : ", and bTapePull is off");
            REX::INFO("holotape: the {} grip took no tape: {} {}; {} ([Pipboy] bTapeInHand)", a_side == 0 ? "left" : "right",
                Named(near ? near : pointed.ref), where, a_because);
        }

        // head axes right, up, back in metres, matching how sFakeInput's RA places a hand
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

        // the player activates it as the activate button would, so a quest's script on it runs
        void Insert(float a_units)
        {
            auto ref = g_held.ref;
            auto* const note = ref ? static_cast<RE::BGSNote*>(ref->GetObjectReference()) : nullptr;
            const auto now = std::chrono::steady_clock::now();
            // the copy's left on the hand for PoseDeck to take into the deck's mouth
            const bool snaps = GetSettings().pipboyTapeDeckOpens && GetSettings().pipboyTapeSnaps && g_held.copy;
            if (snaps) {
                EndSnap();
                std::scoped_lock l(g_snapMutex);
                g_snap.copy = g_held.copy;
                g_snap.at = now;
                g_held.copy.reset();
            }
            LetGo(std::format("in the deck, {:.1f} cm from it: taken and loaded", a_units / UnitsPerCm()).c_str());
            if (GetSettings().pipboyTapeDeckOpens) {
                g_deck.inserting = true;
                g_deck.snapping = snaps;
                g_deck.snapEnded = false;
                g_deck.insertAt = now;
                g_deck.insertTick = g_deck.insertAt.time_since_epoch().count();
                REX::INFO("holotape: {} the deck, the lid {:.0f}% open ([Pipboy] bTapeDeckOpens{})", snaps ? "snapping into" : "sliding into", g_deck.open * 100.0f,
                    snaps ? ", bTapeSnaps" : "");
            }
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
                const bool plays = load && GetSettings().pipboyTapePlays;
                if (plays) {
                    // as 1.11.240's Play handler 0x140de01d0 does: StopHolotape (0x140d773c0), then the player's tape at +0xA40, which holotapeLoaded plays
                    static REL::Relocation<void (*)(RE::PlayerCharacter*, RE::BGSNote*)> stop{ REL::ID{ 2233209 } };
                    stop(player, nullptr);
                    *reinterpret_cast<RE::BGSNote**>(reinterpret_cast<std::uintptr_t>(player) + 0xA40) = note;
                }
                if (load) pipboy->PlayPipboyLoadHolotapeAnim(note, false);
                REX::INFO("holotape: {} activated by the player{}, the player's count {} to {}: {}{} ([Pipboy] bTapeInHand)", Named(ref.get()), took ? "" : " (refused)", before,
                    after, load ? "the game's load into the Pip-Boy started" : "NOT loaded, as it wasn't taken",
                    load ? plays ? ", the tape set as the player's to play (bTapePlays)" : ", the player's tape left as it was (bTapePlays off)" : "");
                if (load) {
                    g_loadStarted = std::chrono::steady_clock::now().time_since_epoch().count();
                    std::scoped_lock l(g_checkMutex);
                    g_checkNote = note;
                    g_checkAt = std::chrono::steady_clock::now() + std::chrono::seconds(6);
                }
            });
        }

        void InHand()
        {
            const auto& s = GetSettings();
            const int side = 1 - DeckHand();
            const Frame frame = GetLatestFrame();
            const bool pressed = (input::PlayButtons(side, frame.hand[side].buttons) & kGrip) != 0;
            g_heldUnits = -1;
            if (!s.pipboyTapeInHand || g_gameLoading) {
                if (g_held.ref) LetGo("let go: a load, or bTapeInHand off");
                g_ready.reset();
                SetLit(nullptr, -1);
                g_owner[side] = {};
                g_owns[0] = g_owns[1] = false;
                return;
            }
            const auto now = std::chrono::steady_clock::now();
            m::Vec3 palm{};
            const bool palmOk = frame.hand[side].tracked && Palm(side, palm);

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
                        g_heldUnits = units;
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

            if (now >= g_scanAt) {
                g_scanAt = now + std::chrono::milliseconds(100);
                float d = 0;
                RE::TESObjectREFR* tape = palmOk && !g_held.ref ? NearestTape(palm, s.pipboyTapeReachCm * UnitsPerCm(), d) : nullptr;
                g_readyPointed = {};
                if (!tape && palmOk && !g_held.ref && s.pipboyTapePull) {
                    const Pointed pointed = PointedTape(side, palm);
                    if (pointed.ref && !pointed.blocked) {
                        tape = pointed.ref;
                        g_readyPointed = pointed;
                    }
                }
                g_ready = RE::NiPointer<RE::TESObjectREFR>(tape);
            }
            const bool blocked = hands::GunOut() || grab::OwnsGrip(side) || holsters::AtSlotThatActs(side);
            const bool ready = g_ready && !blocked && !g_held.ref;
            SetLit(ready && s.pipboyTapeLit ? g_ready.get() : nullptr, side);
            const bool wasDown = g_owner[side].down;
            holsters::Own(g_owner[side], pressed, ready);
            if (pressed && !wasDown) {
                const char* const why = hands::GunOut() ? "a weapon's out" : grab::OwnsGrip(side) ? "the grab's" : holsters::AtSlotThatActs(side) ? "a holster's" : nullptr;
                if (g_owner[side].owns && g_ready && !g_held.ref) {
                    const float d = palmOk ? m::Length(m::Sub(Middle(g_ready->Get3D()), palm)) : 0;
                    const bool byLine = g_readyPointed.ref == g_ready.get();
                    if (Take(side, g_ready.get()))
                        REX::INFO("holotape: {} taken in the {} hand, its middle {:.1f} cm from the palm{} ([Pipboy] bTapeInHand)", Named(g_ready.get()),
                            side == 0 ? "left" : "right", d / UnitsPerCm(),
                            byLine ? std::format(", pointed at: {:.1f} units ({:.1f} degrees) off the line (bTapePull)", g_readyPointed.off, g_readyPointed.degrees) : std::string());
                } else if (g_ready && blocked) {
                    REX::INFO("holotape: {} within reach, but the grip's not its: {} ([Pipboy] bTapeInHand)", Named(g_ready.get()), why ? why : "");
                } else if (palmOk && !g_held.ref) {
                    SayWhyNot(side, palm, why ? why : "not in reach");
                }
            }
            // the Pip-Boy's own hand can't bring a tape to its own wrist, so its presses are only logged
            {
                const int other = 1 - side;
                static bool s_otherWas = false;
                const bool otherPressed = (input::PlayButtons(other, frame.hand[other].buttons) & kGrip) != 0;
                m::Vec3 otherPalm{};
                if (otherPressed && !s_otherWas && frame.hand[other].tracked && Palm(other, otherPalm))
                    SayWhyNot(other, otherPalm, "it's the Pip-Boy's hand; tapes are taken by the other");
                s_otherWas = otherPressed;
            }
            g_owns[side] = g_owner[side].owns || (g_held.ref && pressed);
            g_owns[1 - side] = false;

            // read on the task's thread, as the game's own reads are
            {
                RE::BGSNote* note = nullptr;
                {
                    std::scoped_lock l(g_checkMutex);
                    if (g_checkNote && now >= g_checkAt) std::swap(note, g_checkNote);
                }
                if (auto* const task = note ? F4SE::GetTaskInterface() : nullptr)
                    task->AddTask([note] {
                        auto* const player = RE::PlayerCharacter::GetSingleton();
                        const auto* const at = player ? *reinterpret_cast<RE::BGSNote* const*>(reinterpret_cast<std::uintptr_t>(player) + 0xA40) : nullptr;
                        REX::INFO("holotape: {:08X} 6 s after it went in: {}; the player's tape {:08X} ([Pipboy] bTapePlays)", note->GetFormID(),
                            player && player->IsHolotapePlaying(note) ? "the game plays it" : "the game isn't playing it", at ? at->GetFormID() : 0u);
                    });
            }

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

    RE::TESObjectREFR* Lit(int a_side)
    {
        std::scoped_lock l(g_litMutex);
        return a_side == g_litSide ? g_lit.get() : nullptr;
    }

    bool Marked(int a_side, math::Vec3& a_world)
    {
        if (!GetSettings().grabMarker) return false;
        std::scoped_lock l(g_litMutex);
        if (a_side != g_litSide) return false;
        a_world = g_litAt;
        return true;
    }

    namespace
    {
        RE::NiTransform Pose(float a_tx, float a_ty, float a_tz, std::initializer_list<float> a_rows)
        {
            RE::NiTransform x{};
            x.scale = 1.0f;
            x.translate = { a_tx, a_ty, a_tz };
            const auto* r = a_rows.begin();
            for (int i = 0; i < 3; ++i) { x.rotate.entry[i].x = r[i * 3]; x.rotate.entry[i].y = r[i * 3 + 1]; x.rotate.entry[i].z = r[i * 3 + 2]; x.rotate.entry[i].w = 0; }
            return x;
        }
        // a row blend made a rotation again is enough: the deck's turns are under 20 degrees
        RE::NiTransform Blend(const RE::NiTransform& a_a, const RE::NiTransform& a_b, float a_f)
        {
            RE::NiTransform x = a_a;
            x.translate = { a_a.translate.x + (a_b.translate.x - a_a.translate.x) * a_f, a_a.translate.y + (a_b.translate.y - a_a.translate.y) * a_f,
                a_a.translate.z + (a_b.translate.z - a_a.translate.z) * a_f };
            const auto row = [&](int i) {
                const auto& p = a_a.rotate.entry[i];
                const auto& q = a_b.rotate.entry[i];
                return m::Vec3{ p.x + (q.x - p.x) * a_f, p.y + (q.y - p.y) * a_f, p.z + (q.z - p.z) * a_f };
            };
            const m::Vec3 r0 = m::Normalized(row(0));
            const m::Vec3 r1 = m::Normalized(m::Sub(row(1), m::Scale(r0, m::Dot(r0, row(1)))));
            const m::Vec3 r2 = m::Cross(r0, r1);
            const m::Vec3 rows[3]{ r0, r1, r2 };
            for (int i = 0; i < 3; ++i) { x.rotate.entry[i].x = rows[i].x; x.rotate.entry[i].y = rows[i].y; x.rotate.entry[i].z = rows[i].z; }
            return x;
        }
        float Ease(float a_f)
        {
            const float f = std::clamp(a_f, 0.0f, 1.0f);
            return f * f * (3.0f - 2.0f * f);
        }
        void Place(RE::NiAVObject* a_node, const RE::NiTransform& a_local)
        {
            a_node->local = a_local;
            RE::NiUpdateData data;
            a_node->UpdateDownwardPass(data, 0);
        }
        void Out(const DeckOut& a_out)
        {
            std::scoped_lock l(g_deckOutMutex);
            const bool restore = g_deckOut.restore;
            g_deckOut = a_out;
            g_deckOut.restore = g_deckOut.restore || restore;   // a put-back not yet done is kept
        }

        bool DeckUpdate(RE::NiAVObject* a_fp, RE::NiAVObject* a_tape)
        {
            static const RE::NiTransform kLidOpen = Pose(0.0f, -0.14f, 1.22f, { -1, 0, 0, 0, -1, -0.001f, 0, -0.001f, 1 });
            static const RE::NiTransform kFlapOpen = Pose(-2.52f, 2.36f, 0.75f, { 0.001f, -0.985f, -0.175f, 0, -0.175f, 0.985f, -1, 0, -0.001f });
            static const RE::NiTransform kTapeMouth = Pose(-0.17f, 5.1f, 0.95f, { 1, 0, 0, 0, 1, 0, 0, 0, 1 });
            static const RE::NiTransform kTapeSeat = Pose(-0.16f, 1.72f, 0.96f, { 1, 0, 0, 0, 1, 0, 0, 0, 1 });
            static const RE::NiTransform kTapeRest = Pose(-0.05f, 1.94f, 0.01f, { 1, 0, 0, 0, 1, 0, 0, 0, 1 });
            static const RE::BSFixedString& s_lid = Forever<RE::BSFixedString>("TapeDeckLid");
            static const RE::BSFixedString& s_flap = Forever<RE::BSFixedString>("TapeDeck02");
            const auto& s = GetSettings();
            auto* const lid = a_fp ? a_fp->GetObjectByName(s_lid) : nullptr;
            auto* const flap = a_fp ? a_fp->GetObjectByName(s_flap) : nullptr;
            const auto now = std::chrono::steady_clock::now();
            const float dt = g_deck.lastAt == std::chrono::steady_clock::time_point{} ? 0.0f :
                std::clamp(std::chrono::duration<float>(now - g_deck.lastAt).count(), 0.0f, 0.1f);
            g_deck.lastAt = now;
            const auto stop = [&] {
                if (g_deck.posed) Out({ false, true, false, g_deck.lidRest, g_deck.flapRest, {} });
                if (g_deck.snapping && !g_deck.snapEnded) EndSnap();
                g_deck.posed = g_deck.inserting = g_deck.snapping = false;
                g_deck.open = 0;
            };
            if (!(s.pipboyTapeDeckOpens || s.pipboyTapeDeckHeldOpen) || !lid || !flap || g_gameLoading) { stop(); return false; }
            const float moveSeconds = std::max(s.pipboyTapeDeckSeconds, 0.01f);
            bool tapeHeld = false;
            RE::NiTransform tapeAt{};
            if (g_deck.inserting) {
                const float t = std::chrono::duration<float>(now - g_deck.insertAt).count();
                const float slide = std::max(s.pipboyTapeSlideSeconds, 0.01f);
                const float snap = g_deck.snapping ? s.pipboyTapeSnapSeconds : 0.0f;
                if (g_deck.snapping && !g_deck.snapEnded && t >= snap + 0.1f) {
                    EndSnap();
                    g_deck.snapEnded = true;
                }
                if (t < snap) {
                    g_deck.open = 1;
                    tapeAt = kTapeMouth;
                } else if (t < snap + slide) {
                    g_deck.open = 1;
                    tapeAt = Blend(kTapeMouth, kTapeSeat, Ease((t - snap) / slide));
                } else {
                    const float shut = Ease((t - snap - slide) / moveSeconds);
                    g_deck.open = 1.0f - shut;
                    tapeAt = Blend(kTapeSeat, kTapeRest, shut);
                }
                tapeHeld = a_tape != nullptr;
                // held through the game's own load animation, which would open and shut the lid again and fly its tape in
                std::int64_t load = 0;
                const float since = SinceLoad(load);
                const bool loading = load >= g_deck.insertTick && since >= 0 && since < s.pipboyTapeDeckHoldSeconds;
                const bool waiting = load < g_deck.insertTick && t < 1.0f;
                if (t >= snap + slide + moveSeconds && !loading && !waiting) {
                    REX::INFO("holotape: the deck shut and left to the game {:.2f} s after the tape went in, its load {} ([Pipboy] bTapeDeckOpens)", t,
                        load >= g_deck.insertTick ? std::format("{:.2f} s on", since) : std::string("never seen"));
                    stop();
                    return false;
                }
            } else {
                const bool want = s.pipboyTapeDeckHeldOpen || (s.pipboyTapeDeckOpens && g_heldUnits >= 0 && g_heldUnits <= s.pipboyTapeDeckOpenCm * UnitsPerCm());
                const float was = g_deck.open;
                g_deck.open = std::clamp(g_deck.open + (want ? dt : -dt) / moveSeconds, 0.0f, 1.0f);
                if ((was == 0) != (g_deck.open == 0) || (was < 1) != (g_deck.open < 1))
                    REX::INFO("holotape: the deck {} {}", g_deck.open == 1 ? "open" : g_deck.open > 0 && was == 0 ? "opening" : g_deck.open == 0 ? "shut" : "shutting",
                        s.pipboyTapeDeckHeldOpen ? std::string("([Pipboy] bTapeDeckHeldOpen)") : g_heldUnits < 0 ? std::string("with no tape held ([Pipboy] bTapeDeckOpens)")
                            : std::format("with the held tape {:.1f} cm from it ([Pipboy] bTapeDeckOpens)", g_heldUnits / UnitsPerCm()));
            }
            if (g_deck.open <= 0 && !g_deck.inserting) { stop(); return false; }
            if (!g_deck.posed) {
                g_deck.lidRest = lid->local;
                g_deck.flapRest = flap->local;
                g_deck.posed = true;
            }
            const float open = Ease(g_deck.open);
            Out({ true, false, tapeHeld, Blend(g_deck.lidRest, kLidOpen, open), Blend(g_deck.flapRest, kFlapOpen, open), tapeAt });
            return tapeHeld;
        }
    }

    namespace
    {
        // with [Body] bArms the body's low Pip-Boy draws its shut lid over the open one; render thread only
        std::vector<RE::NiPointer<RE::NiAVObject>> g_lowHidden;
        // with [Body] bHideLowPipboy there's none to find, so look four times a second, not each frame
        std::chrono::steady_clock::time_point g_lowNextLook{};
        bool                                  g_lowSaidNone = false;
        void HideLowPipboy(RE::PlayerCharacter* a_player, bool a_hide)
        {
            if (!a_hide) {
                g_lowNextLook = {};
                g_lowSaidNone = false;
                if (g_lowHidden.empty()) return;
                for (auto& o : g_lowHidden) if (o) o->SetAppCulled(false);
                REX::INFO("holotape: the body's low Pip-Boy shown again: {} shapes ([Pipboy] bTapeDeckHideLowPipboy)", g_lowHidden.size());
                g_lowHidden.clear();
                return;
            }
            auto* const body = a_player ? a_player->Get3D(false) : nullptr;
            if (!body) return;
            // entering or leaving power armor gives a new model; the old one's shapes are unhidden in case it returns
            if (!g_lowHidden.empty() && GetSettings().pipboyTapeDeckLowEachBody) {
                const auto under = [body](const RE::NiAVObject* a_object) {
                    for (const RE::NiAVObject* o = a_object; o; o = o->parent) if (o == body) return true;
                    return false;
                };
                if (!std::ranges::all_of(g_lowHidden, [&](const auto& a_o) { return a_o && under(a_o.get()); })) {
                    for (auto& o : g_lowHidden) if (o) o->SetAppCulled(false);
                    REX::INFO("holotape: the body's model is a new one: its low Pip-Boy looked for again ([Pipboy] bTapeDeckLowPipboyEachBody)");
                    g_lowHidden.clear();
                }
            }
            const auto now = std::chrono::steady_clock::now();
            if (g_lowHidden.empty() && now >= g_lowNextLook) {
                g_lowNextLook = now + std::chrono::milliseconds(250);
                std::vector<RE::NiAVObject*> stack{ body };
                while (!stack.empty()) {
                    auto* o = stack.back();
                    stack.pop_back();
                    if (!o) continue;
                    if (std::strncmp(o->name.c_str(), "PipboyBodyLowPlayer", 19) == 0 && !o->GetAppCulled()) g_lowHidden.emplace_back(o);
                    if (auto* node = o->IsNode()) for (auto& ch : node->children) stack.push_back(ch.get());
                }
                if (!g_lowHidden.empty() || !g_lowSaidNone)
                    REX::INFO("holotape: the body's low Pip-Boy hidden while the deck's NGVR's: {} shapes ([Pipboy] bTapeDeckHideLowPipboy)", g_lowHidden.size());
                g_lowSaidNone = g_lowHidden.empty();
            }
            for (auto& o : g_lowHidden) if (o) o->SetAppCulled(true);
        }
    }

    void PoseDeck()
    {
        DeckOut out;
        {
            std::scoped_lock l(g_deckOutMutex);
            if (!g_deckOut.pose && !g_deckOut.restore) return;
            out = g_deckOut;
            g_deckOut.restore = false;
        }
        // scene nodes, not bones of the flattened tree (FindBone -1), so set here with a downward pass after hands::Update
        auto* const player = RE::PlayerCharacter::GetSingleton();
        auto* const fp = player ? player->firstPerson3D.get() : nullptr;
        if (!fp) return;
        static const RE::BSFixedString& s_deck = Forever<RE::BSFixedString>("TapeDeck01");
        static const RE::BSFixedString& s_lid = Forever<RE::BSFixedString>("TapeDeckLid");
        static const RE::BSFixedString& s_flap = Forever<RE::BSFixedString>("TapeDeck02");
        static const RE::BSFixedString& s_tape = Forever<RE::BSFixedString>("TapREF");
        auto* const deck = fp->GetObjectByName(s_deck);
        auto* const lid = fp->GetObjectByName(s_lid);
        auto* const flap = fp->GetObjectByName(s_flap);
        if (!deck || !lid || !flap) return;
        const auto& s = GetSettings();
        static float s_deckScale = -1;
        if (out.pose) {
            if (s_deckScale < 0) s_deckScale = deck->local.scale;
            deck->local.scale = s_deckScale * std::clamp(s.pipboyTapeDeckScale, 0.1f, 10.0f);
            lid->local = out.lid;
            flap->local = out.flap;
            if (out.tape) {
                if (auto* const tape = fp->GetObjectByName(s_tape)) {
                    tape->local = out.tapeAt;
                    if (tape->GetAppCulled()) tape->SetAppCulled(false);
                }
            }
        } else {
            if (s_deckScale >= 0) deck->local.scale = s_deckScale;
            s_deckScale = -1;
            lid->local = out.lid;
            flap->local = out.flap;
        }
        RE::NiUpdateData data;
        deck->UpdateDownwardPass(data, 0);
        HideLowPipboy(player, out.pose && s.pipboyTapeDeckHideLow);

        std::scoped_lock l(g_snapMutex);
        auto* const copy = g_snap.copy.get();
        auto* const tape = fp->GetObjectByName(s_tape);
        if (!copy || g_snap.done || !out.pose || !out.tape || !tape || !tape->parent || !copy->parent) return;
        const hands::Xform frame = hands::ToXform(tape->parent->world), holder = hands::ToXform(copy->parent->world);
        if (!g_snap.begun) {
            g_snap.begun = true;
            g_snap.from = hands::Compose(hands::Inverse(frame), hands::Compose(holder, hands::ToXform(copy->local)));
            const hands::Xform mouth = hands::ToXform(out.tapeAt);
            m::Vec3 cm{}, tm{}, cs{}, ts{};
            float ch = 0, th = 0;
            bool cp = false, tp = false;
            const bool known = OwnMiddle(copy, cm, ch, cs, cp) && OwnMiddle(tape, tm, th, ts, tp);
            g_snap.to = known ? hands::FitInto(mouth.r, cm, ch, hands::Apply(mouth, tm), th * mouth.s) : mouth;
            const float units = m::Length(m::Sub(g_snap.from.t, g_snap.to.t)) * frame.s;
            REX::INFO("holotape: the held tape snapping into the deck's mouth from {:.1f} cm: its own box {:.2f} {:.2f} {:.2f}{}, the deck's tape's "
                      "{:.2f} {:.2f} {:.2f}{}, scaled {:.3f} to it ([Pipboy] bTapeSnaps)",
                units / UnitsPerCm(), cs.x, cs.y, cs.z, cp ? "" : " (its bounds)", ts.x, ts.y, ts.z, tp ? "" : " (its bounds)", g_snap.to.s / std::max(g_snap.from.s, 1e-6f));
        }
        const float f = std::chrono::duration<float>(std::chrono::steady_clock::now() - g_snap.at).count() / std::max(s.pipboyTapeSnapSeconds, 1e-3f);
        if (f >= 1) {
            copy->SetAppCulled(true);
            tape->SetAppCulled(false);
            g_snap.done = true;
            REX::INFO("holotape: the held tape in the deck's mouth {:.2f} s on: the deck's own tape shown in its place ([Pipboy] bTapeSnaps)",
                f * std::max(s.pipboyTapeSnapSeconds, 1e-3f));
            return;
        }
        const hands::Xform world = hands::Compose(frame, hands::Blend(g_snap.from, g_snap.to, Ease(f)));
        hands::FromXform(hands::Compose(hands::Inverse(holder), world), copy->local);
        copy->UpdateDownwardPass(data, 0);
        tape->SetAppCulled(true);
    }

    float SinceLoad(std::int64_t& a_load)
    {
        a_load = g_loadStarted.load();
        if (!a_load) return -1;
        const auto now = std::chrono::steady_clock::now().time_since_epoch();
        return std::chrono::duration<float>(now - std::chrono::steady_clock::duration(a_load)).count();
    }

    void Update()
    {
        InHand();
        const auto& s = GetSettings();
        static const RE::BSFixedString& s_tape = Forever<RE::BSFixedString>("TapREF");
        auto* const player = RE::PlayerCharacter::GetSingleton();
        auto* const fp = player ? player->firstPerson3D.get() : nullptr;
        auto* const tape = fp ? fp->GetObjectByName(s_tape) : nullptr;
        if (DeckUpdate(fp, tape)) { g_hidden = false; return; }   // [Pipboy] bTapeDeckOpens has the tape
        if (!tape) { g_hidden = false; return; }
        const auto& t = tape->local.translate;
        const float off = std::sqrt(t.x * t.x + t.y * t.y + t.z * t.z);
        const float within = s.pipboyTapeShowCm * math::kUnitsPerMetre / 100.0f;
        const bool hide = s.pipboyHideFlyingTape && off > within;
        if (hide) {
            if (!g_hidden) {
                g_hidden = true;
                REX::INFO("holotape: the tape hidden, {:.1f} units from the Pip-Boy's deck ([Pipboy] bHideFlyingTape, fTapeShowCm {:.1f})", off, s.pipboyTapeShowCm);
            }
            tape->SetAppCulled(true);   // each frame: the game's own showing of it at the start isn't kept
        } else if (g_hidden) {
            g_hidden = false;
            tape->SetAppCulled(false);
            REX::INFO("holotape: the tape shown, {:.1f} units from the deck ([Pipboy] bHideFlyingTape)", off);
        }
    }

    std::string DescribePipboyModels()
    {
        auto* const player = RE::PlayerCharacter::GetSingleton();
        if (!player) return "no player";
        const auto drawn = [](const RE::NiAVObject* a_o) {
            for (const RE::NiAVObject* o = a_o; o; o = o->parent) if (o->GetAppCulled()) return false;
            return true;
        };
        const auto pipboy = [](const char* a_name) {
            std::string n = a_name ? a_name : "";
            std::ranges::transform(n, n.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return n.find("pipboy") != std::string::npos;
        };
        std::string out;
        for (const bool first : { true, false }) {
            auto* const root = player->Get3D(first);
            out += first ? "first person:" : "; body:";
            if (!root) { out += " none"; continue; }
            int n = 0;
            std::vector<RE::NiAVObject*> stack{ root };
            while (!stack.empty() && n < 24) {
                auto* const o = stack.back();
                stack.pop_back();
                if (auto* const node = o->IsNode()) {
                    for (auto& c : node->children) if (c) stack.push_back(c.get());
                    continue;
                }
                auto* const geo = o->IsGeometry();
                if (!geo || !pipboy(o->name.c_str())) continue;
                auto* const shader = static_cast<RE::BSShaderProperty*>(geo->properties[1].get());
                out += std::format(" '{}' {} fade {:.2f} alpha {:.2f} fade node {}", o->name.c_str(), drawn(o) ? "drawn" : "hidden", o->fadeAmount,
                    shader ? shader->alpha : -1.0f, shader && shader->fadeNode ? std::format("'{}' {:.2f}", shader->fadeNode->name.c_str(), shader->fadeNode->currentFade) : std::string("none"));
                ++n;
            }
            if (!n) out += " no Pip-Boy mesh";
        }
        return out + std::format("; the low Pip-Boy's hide holds {} shapes", g_lowHidden.size());
    }
}
