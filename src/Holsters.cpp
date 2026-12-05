// Holsters.cpp - [Holsters]: weapons put away on your body and drawn from it by hand. The design is VirtualHolsters' (CylonSurfer, MIT;
// docs/UPSTREAM.tsv), its code not used: that one is FO4VR's, on FRIK's body and an esp. Here a slot is a sphere on one of the body's
// bones as NGVR last drew it (Body.cpp's anchors), or on where they'd be under the headset without the body. The gun hand in a slot and
// a press of [Holsters] sButton holsters the drawn weapon into an empty slot or draws the one a full slot holds (HolstersLogic.h's
// table); the press is then the holsters', not the game's. A pulse as the hand comes into a slot that would act.
//
// What a slot holds is the weapon's form, its instance's address (a key compared, never read through) and its name, in this game only:
// a load or a new game empties them (nothing's kept in the save yet). The weapon stays in the inventory, unequipped. With bShow, a copy
// of its model is drawn on the body at its slot (ShowOnBody). See HANDOFF, "Holsters".
#include "Holsters.h"
#include "Forever.h"

#include "Body.h"
#include "BoneTree.h"
#include "Camera.h"
#include "Config.h"
#include "GameState.h"
#include "Grab.h"
#include "Hands.h"
#include "Headset.h"
#include "HolstersLogic.h"
#include "Input.h"
#include "MenuRef.h"
#include "Throw.h"

#include <cstring>
#include <mutex>
#include <vector>

namespace ngvr::holsters
{
    namespace
    {
        namespace m = math;

        struct Held
        {
            std::uint32_t  form = 0;       // 0: the slot's empty
            std::uintptr_t instance = 0;   // the instance data's address when it went in: compared only
            std::string    name;
        };
        std::array<Held, kSlots> g_held;
        // [Holsters] sLayout=Two: the side slot (0) and the chest (1); the names the logs give them.
        std::atomic<bool>        g_two{ false };
        const char* SlotName(int a_slot)
        {
            if (g_two.load()) return a_slot == 0 ? "side" : a_slot == 1 ? "chest" : "unused slot";
            return a_slot >= 0 && a_slot < kSlots ? kSlotNames[a_slot].data() : "?";
        }
        // sLayout=Two's side slot shows the equipped weapon while it's put away: the one whose model is posted for it, as its form and
        // instance's address (compared only), so a change of weapon posts the new one.
        std::uint32_t  g_sideForm = 0;
        std::uintptr_t g_sideInstance = 0;
        std::chrono::steady_clock::time_point g_sideActedAt{};   // the side's last holster or draw: the weapon's on its way for a while after
        // [Holsters] bSideShowWhenAway: the side's copy, made at the press, waiting for the game to have the weapon put away, and till when
        // [Holsters] bSideHideAtPress: the copy shown at the press already, with the first-person weapon culled there (hidGun), so it's
        // taken back, and the gun shown again, if the game never puts the weapon away.
        struct SidePending
        {
            RE::NiPointer<RE::NiAVObject>         model;
            float                                 scale = 1;
            std::chrono::steady_clock::time_point from{}, until{};
            bool                                  shown = false;
            RE::NiPointer<RE::NiAVObject>         hidGun;
        };
        SidePending& g_sidePending = Forever<SidePending>();
        // [Holsters] bSideHideAtPress: the gun in the hand shown again, if NGVR culled it and the game hasn't culled it since for itself.
        void UnhideSideGun(SidePending& a_p)
        {
            if (a_p.hidGun) a_p.hidGun->SetAppCulled(false);
            a_p.hidGun.reset();
        }
        // [Holsters] fSideRetrySeconds: till when the side's holster is asked again, the next ask, and how many there were
        std::chrono::steady_clock::time_point g_sideRetryUntil{}, g_sideRetryNext{};
        int                                   g_sideRetries = 0;
        std::array<bool, kSlots> g_inside{};
        int                      g_zoneWas = -1;       // [Holsters] bZones: the zone the hand was in, for its margin
        bool                     g_downWas = false;    // and whether the drawn gun pointed down enough, for fDownDegrees' margin
        int                      g_at = -1;            // the slot the hand's in
        Act                      g_act = Act::None;    // what a press there would do
        std::atomic<int>         g_readySide{ -1 };    // the side whose hand is at a slot that acts
        std::atomic<int>         g_ownsSide{ -1 };     // the side whose button is the holsters' now
        std::atomic<unsigned>    g_ownsBit{ 0 };
        Owner                    g_owner;
        bool                     g_wasDown = false;
        int                      g_saidAt = -2;
        // [Holsters] bSheatheAfterHolster: from when the fists are put away after a holster, and till when it's tried
        std::chrono::steady_clock::time_point g_sheatheFrom{}, g_sheatheUntil{};
        int                                   g_sheatheTries = 0;

        // [Holsters] bShow. The game's thread posts each slot's weapon as it's holstered, a copy of its model (Copy) attached to nothing,
        // with the slots as last read; the render thread (ShowOnBody) puts copies of that on the body's root and places them, so that
        // root's children have that thread alone to change them.
        struct Posted
        {
            RE::NiPointer<RE::NiAVObject> model;
            std::uint64_t                 serial = 0;
            float                         scale = 1;   // the weapon's size in the world as it was copied
        };
        std::mutex                  g_postMutex;
        std::array<Posted, kSlots>& g_posted = Forever<std::array<Posted, kSlots>>();
        std::array<Slot, kSlots>    g_postedSlots{};
        std::array<hands::Xform, kSlots> g_postedPlace{};   // sLayout=Two: each slot's place in the world, the weapon's turn in it
        std::uint64_t               g_postSerial = 0;

        std::mutex  g_shownMutex;   // [Holsters] iShowSlots
        Shown       g_shown[kShown];
        void        Unshow() { std::scoped_lock l(g_shownMutex); for (auto& s : g_shown) s = {}; }

        void Post(int a_slot, RE::NiPointer<RE::NiAVObject> a_model = {}, float a_scale = 1)
        {
            std::scoped_lock l(g_postMutex);
            if (!a_model && !g_posted[a_slot].model) return;
            g_posted[a_slot] = { std::move(a_model), ++g_postSerial, a_scale };
        }

        // The drawn weapon's third-person model, with its mods, from under the skeleton's Weapon node, copied before the unequip takes
        // it away. Its collision taken off, and any skinned shape hidden: its bones could be in the model the unequip destroys. Null if
        // there's none.
        // a_firstPersonToo (sLayout=Two's side, a weapon equipped while put away): the first-person skeleton's WEAPON node if the body's is
        // empty, as it is after a load till the weapon's first drawn (hts8). a_quiet: nothing logged if there's none.
        // a_wantForm: only a model named for that form ("Weapon  (00004822)"), not one the node still has from the weapon before.
        RE::NiPointer<RE::NiAVObject> Copy(RE::PlayerCharacter* a_player, int a_slot, float& a_scale, bool a_firstPersonToo = false, bool a_quiet = false,
            std::uint32_t a_wantForm = 0)
        {
            const std::string wantTag = a_wantForm ? std::format("({:08X})", a_wantForm) : std::string();
            int stale = 0;
            static const RE::BSFixedString& kWeaponNode = Forever<RE::BSFixedString>("Weapon");
            RE::NiAVObject* source = nullptr;
            int count = 0;
            std::string names;
            const char* from = "the third-person";
            bool anyNode = false;
            for (const bool first : { false, true }) {
                if (first && (!a_firstPersonToo || source)) break;
                auto* const root3d = a_player->Get3D(first);
                auto* const bone = root3d ? root3d->GetObjectByName(kWeaponNode) : nullptr;   // the first person's is WEAPON: names match whatever the case
                auto* const node = bone ? bone->IsNode() : nullptr;
                if (!node) continue;
                anyNode = true;
                if (first) from = "the first-person";
                for (auto& child : node->children) {
                    if (!child) continue;
                    ++count;
                    const std::string_view name = child->name.c_str();
                    names += std::format(" '{}'", name);
                    if (!wantTag.empty() && name.find('(') != std::string_view::npos && name.find(wantTag) == std::string_view::npos) { ++stale; continue; }
                    if (!source) source = child.get();
                }
            }
            if (!source) {
                if (!a_quiet)
                    REX::INFO("holsters: {}: nothing shown in the {}", stale ? std::format("the Weapon node has only another weapon's model{}", names) :
                        std::string(anyNode ? "the Weapon node is empty" : "no Weapon node"), SlotName(a_slot));
                return {};
            }
            // A model animated by its own sequences (a NiControllerManager): the Tesla Cannon's. Copied with them, the game crashed as the
            // weapon was drawn, in its own 'SimpleIdle' sequence's NiControllerSequence::Update, writing through a null target (amg2,
            // tcn1, tcn3; never with bShow 0, tcn0). Taking the copy's controllers off after the copy didn't help (tcn2): the copy itself
            // does it. Each manager's sequences, their owners and its object palette, before the copy and after it, for the log.
            struct Managed
            {
                RE::NiControllerManager*                                                   manager = nullptr;
                const void*                                                                palette = nullptr;
                std::vector<std::pair<RE::NiControllerSequence*, RE::NiControllerManager*>> sequences;
            };
            const auto managersOf = [](RE::NiAVObject* a_root) {
                std::vector<Managed> found;
                const auto visit = [&](auto&& a_self, RE::NiAVObject* a_object) -> void {
                    if (!a_object) return;
                    for (auto* c = a_object->controllers.get(); c; c = c->next.get())
                        if (auto* const manager = netimmerse_cast<RE::NiControllerManager*>(c)) {
                            Managed m{ manager, manager->objectPalette.get(), {} };
                            for (std::uint16_t i = 0; i < manager->GetSequenceCount(); ++i)
                                if (auto* const sequence = manager->GetSequenceAt(i)) m.sequences.emplace_back(sequence, sequence->owner);
                            found.push_back(std::move(m));
                        }
                    if (auto* const n = a_object->IsNode())
                        for (auto& child : n->children) a_self(a_self, child.get());
                };
                visit(visit, a_root);
                return found;
            };
            const auto sayManagers = [](const char* a_when, const std::vector<Managed>& a_managers) {
                for (const auto& m : a_managers) {
                    std::string list;
                    for (const auto& [sequence, owner] : m.sequences)
                        list += std::format(" '{}' {:X} owned by {:X}", sequence->name.c_str(), reinterpret_cast<std::uintptr_t>(sequence), reinterpret_cast<std::uintptr_t>(owner));
                    REX::INFO("holsters: {}, a controller manager {:X}, palette {:X}, with {} sequences:{}", a_when, reinterpret_cast<std::uintptr_t>(m.manager),
                        reinterpret_cast<std::uintptr_t>(m.palette), m.sequences.size(), list);
                }
            };
            const auto sourceManagers = managersOf(source);
            sayManagers("the weapon's model before it's copied", sourceManagers);
            // [Holsters] bCopyWithoutControllers: the model's controllers, on its nodes, shapes and their properties, are lent for the
            // copy, which is made without them, and put back straight after. The copy's a still model; the weapon's keep animating.
            const bool lend = GetSettings().holstersCopyWithoutControllers;
            std::vector<std::pair<RE::NiObjectNET*, RE::NiPointer<RE::NiTimeController>>> lent;
            if (lend) {
                const auto take = [&](RE::NiObjectNET* a_net) {
                    if (a_net && a_net->controllers) {
                        lent.emplace_back(a_net, a_net->controllers);
                        a_net->controllers.reset();
                    }
                };
                const auto visit = [&](auto&& a_self, RE::NiAVObject* a_object) -> void {
                    if (!a_object) return;
                    take(a_object);
                    if (auto* const geometry = a_object->IsGeometry())
                        for (auto& property : geometry->properties) take(property.get());
                    if (auto* const n = a_object->IsNode())
                        for (auto& child : n->children) a_self(a_self, child.get());
                };
                visit(visit, source);
            }
            auto* const copy = static_cast<RE::NiAVObject*>(source->Clone());
            for (auto& [net, controllers] : lent) net->controllers = controllers;
            if (!copy) {
                REX::INFO("holsters: the weapon's model didn't copy: nothing shown in the {}", SlotName(a_slot));
                return {};
            }
            RE::NiPointer<RE::NiAVObject> held{ copy };
            if (!sourceManagers.empty()) {
                REX::INFO("holsters: the weapon's model copied {} ([Holsters] bCopyWithoutControllers): {} lent and put back",
                    lend ? "without its controllers" : "with its controllers", lent.size());
                sayManagers("the weapon's model after it's copied", managersOf(source));
                sayManagers("the copy", managersOf(copy));
            }
            int shapes = 0, skinned = 0;
            const auto walk = [&](auto&& a_self, RE::NiAVObject* a_object) -> void {
                if (!a_object) return;
                if (a_object->collisionObject) a_object->collisionObject.reset();
                if (auto* const geometry = a_object->IsGeometry()) {
                    ++shapes;
                    if (geometry->skinInstance) {
                        ++skinned;
                        geometry->SetAppCulled(true);
                    }
                }
                if (auto* const n = a_object->IsNode())
                    for (auto& child : n->children) a_self(a_self, child.get());
            };
            walk(walk, copy);
            copy->SetAppCulled(false);
            a_scale = source->world.scale > 0 ? source->world.scale : 1.0f;
            // [Holsters] fCopyMostScale: just after a load the body's world transforms aren't worked out yet (the user's 28 Nov 17:51 load
            // copied the side's 10mm at 97.62, a giant pistol round the view till it was drawn). Then the size is the nodes' own, up the tree.
            std::string sized;
            if (const float most = GetSettings().holstersCopyMostScale; most > 0 && (a_scale > most || a_scale < 1.0f / most)) {
                float own = 1;
                for (const RE::NiAVObject* n = source; n; n = n->parent) own *= n->local.scale;
                sized = std::format(" (the body's {:.2f} isn't worked out yet: its nodes' own {:.2f}{}, [Holsters] fCopyMostScale)", a_scale, own,
                    own > most || own < 1.0f / most ? ", past it too: 1" : "");
                a_scale = own > most || own < 1.0f / most ? 1.0f : own;
            }
            // Each shape's place from the copy's root as the copy's transforms put it, what's shown in the slot: the user's F10 of
            // 2026-11-22c, 20:56:39, had the side's 10mm in pieces (its magazine upright beside the receiver), which no run has made.
            std::string parts;
            const auto place = [&](auto&& a_self, RE::NiAVObject* a_object, const hands::Xform& a_parent) -> void {
                if (!a_object) return;
                const hands::Xform here = hands::Compose(a_parent, hands::ToXform(a_object->local));
                if (a_object->IsGeometry()) parts += std::format(" '{}' ({:.1f} {:.1f} {:.1f})", a_object->name.c_str(), here.t.x, here.t.y, here.t.z);
                if (auto* const n = a_object->IsNode())
                    for (auto& child : n->children) a_self(a_self, child.get(), here);
            };
            if (auto* const n = copy->IsNode())
                for (auto& child : n->children) place(place, child.get(), hands::Xform{});
            REX::INFO("holsters: for the {}, the weapon's model copied from {} Weapon node's{} ({} under it): {} shapes, {} skinned and hidden, size {:.2f}{}; "
                      "the shapes from its root:{}", SlotName(a_slot), from, names, count, shapes, skinned, a_scale, sized, parts);
            return held;
        }

        // The render thread's own: each slot's copies on the body's roots (one, unless that root's changed since: power armor), the post
        // they're of, and copies let go of, kept a second and a half before they're released.
        struct OnBody
        {
            std::uint64_t                              serial = 0;
            std::vector<RE::NiPointer<RE::NiAVObject>> copies;
            int                                        checkIn = 0;   // frames till the shown copy's shapes are checked, 0 = done
        };
        std::array<OnBody, kSlots>& g_onBody = Forever<std::array<OnBody, kSlots>>();
        struct Retired
        {
            RE::NiPointer<RE::NiAVObject> copy;
            int                           frames = 0;
        };
        std::vector<Retired>& g_retired = Forever<std::vector<Retired>>();
        // Every copy above while it's kept, for IsBodyCopy on the game's thread: hands' bStrayWeaponInHand took the side's copy of the
        // Chinese Greatsword, on the body's root and named as the weapon's own model, for a stray and hung it on the empty Weapon bone (the
        // user's play test of 5 December, 15:18:30). Compared, never followed; each one's held by g_onBody or g_retired while it's here.
        std::mutex                                 g_copyMutex;
        std::vector<const RE::NiAVObject*>&        g_copyList = Forever<std::vector<const RE::NiAVObject*>>();
        void NoteCopy(const RE::NiAVObject* a_copy)
        {
            std::scoped_lock l(g_copyMutex);
            g_copyList.push_back(a_copy);
        }
        void ForgetCopy(const RE::NiAVObject* a_copy)
        {
            std::scoped_lock l(g_copyMutex);
            std::erase(g_copyList, a_copy);
        }

        // Whether a_object is one of a_root's children. The copy's own parent isn't read: a root it was on may be gone.
        bool Under(RE::NiNode* a_root, const RE::NiAVObject* a_object)
        {
            if (!a_root) return false;
            for (auto& child : a_root->children)
                if (child.get() == a_object) return true;
            return false;
        }
        void Retire(RE::NiNode* a_root, RE::NiPointer<RE::NiAVObject>& a_copy)
        {
            if (!a_copy) return;
            a_copy->SetAppCulled(true);
            if (Under(a_root, a_copy.get())) a_root->DetachChild(a_copy.get());
            g_retired.push_back({ std::move(a_copy), 90 });
        }
        void Age()
        {
            for (auto& r : g_retired) {
                if (--r.frames <= 0) ForgetCopy(r.copy.get());
            }
            std::erase_if(g_retired, [](const Retired& a_r) { return a_r.frames <= 0; });
        }

        // The equipped weapon (not fists, which aren't carried), its stack and instance. Under the inventory's lock, which the equip
        // manager mustn't be called under.
        struct Weapon
        {
            RE::TESBoundObject*                       object = nullptr;
            std::uint32_t                             stack = 0;
            RE::BSTSmartPointer<RE::TBO_InstanceData> instance;
            std::string                               name;
        };
        std::string NameOf(RE::TESBoundObject* a_object, const RE::BGSInventoryItem::Stack* a_stack)
        {
            if (a_stack && a_stack->extra)
                if (const auto* text = a_stack->extra->GetByType<RE::ExtraTextDisplayData>(); text && !text->displayName.empty()) return std::string(text->displayName.c_str());
            return std::string(RE::TESFullName::GetFullName(*a_object, false));
        }
        constexpr std::uint32_t kMaxStacks = 4096;

        std::optional<Weapon> Equipped(RE::PlayerCharacter* a_player)
        {
            if (!a_player->inventoryList) return std::nullopt;
            const RE::BSAutoReadLock lock{ a_player->inventoryList->rwLock };
            for (auto& entry : a_player->inventoryList->data) {
                if (!entry.object || !entry.object->Is(RE::ENUM_FORM_ID::kWEAP)) continue;
                // A grenade or mine is equipped beside the gun in a slot of its own, not the weapon a holster holds. The first
                // equipped weapon in the inventory's order was the frag grenade where it had been picked up before the gun
                // (batch-1188: 'Fragmentation Grenade' put away at the side, the 10mm in the hand).
                const auto type = static_cast<RE::TESObjectWEAP*>(entry.object)->weaponData.type.get();
                if (type == RE::WEAPON_TYPE::kGrenade || type == RE::WEAPON_TYPE::kMine) continue;
                std::uint32_t index = 0;
                for (auto* stack = entry.stackData.get(); stack && index < kMaxStacks; stack = stack->nextStack.get(), ++index) {
                    if (!stack->GetCount() || !stack->IsEquipped()) continue;
                    Weapon w{ entry.object, index, {}, NameOf(entry.object, stack) };
                    if (stack->extra)
                        if (const auto* extra = stack->extra->GetByType<RE::ExtraInstanceData>()) w.instance = extra->data;
                    return w;
                }
            }
            return std::nullopt;
        }

        // The slot's weapon's stack now: the one with its instance first, then one by its name, then any of its form; equipped or not.
        std::optional<Weapon> Find(RE::PlayerCharacter* a_player, const Held& a_held)
        {
            auto* const object = RE::TESForm::GetFormByID<RE::TESBoundObject>(a_held.form);
            if (!object || !a_player->inventoryList) return std::nullopt;
            const RE::BSAutoReadLock lock{ a_player->inventoryList->rwLock };
            std::optional<Weapon> byName, any;
            for (auto& entry : a_player->inventoryList->data) {
                if (entry.object != object) continue;
                std::uint32_t index = 0;
                for (auto* stack = entry.stackData.get(); stack && index < kMaxStacks; stack = stack->nextStack.get(), ++index) {
                    if (!stack->GetCount()) continue;
                    Weapon w{ object, index, {}, NameOf(object, stack) };
                    if (stack->extra)
                        if (const auto* extra = stack->extra->GetByType<RE::ExtraInstanceData>()) w.instance = extra->data;
                    if (a_held.instance && reinterpret_cast<std::uintptr_t>(w.instance.get()) == a_held.instance) return w;
                    if (!byName && w.name == a_held.name) byName = w;
                    if (!any) any = w;
                }
                break;
            }
            return byName ? byName : any;
        }

        bool Blocked()
        {
            static const RE::BSFixedString& kVats = Forever<RE::BSFixedString>("VATSMenu");
            static const RE::BSFixedString& kPipboy = Forever<RE::BSFixedString>("PipboyMenu");
            static const RE::BSFixedString& kWorkshop = Forever<RE::BSFixedString>("WorkshopMenu");
            auto* const ui = RE::UI::GetSingleton();
            return !ui || ui->GameIsPaused() || menus::IsOpen(ui, kVats) || menus::IsOpen(ui, kPipboy) || menus::IsOpen(ui, kWorkshop);
        }

        void Clear(const char* a_why)
        {
            bool any = false;
            for (auto& h : g_held) { any = any || h.form != 0; h = {}; }
            for (int i = 0; i < kSlots; ++i) Post(i);
            g_sidePending = {};
            if (any && GetSettings().holstersLog) REX::INFO("holsters: all slots emptied: {}", a_why);
        }

        void Holster(RE::PlayerCharacter* a_player, int a_slot, const Weapon& a_w)
        {
            auto* const manager = RE::ActorEquipManager::GetSingleton();
            if (!manager) return;
            const RE::BGSObjectInstance instance(a_w.object, a_w.instance.get());
            if (GetSettings().holstersShow) {
                float scale = 1;
                auto model = Copy(a_player, a_slot, scale);
                Post(a_slot, std::move(model), scale);
            }
            // As Quick.cpp's: its answer isn't whether it happened; the next frames' equipped weapon says.
            const bool answered = manager->UnequipObject(a_player, &instance, 1, nullptr, a_w.stack, false, false, true, true, nullptr);
            g_held[a_slot] = { a_w.object->GetFormID(), reinterpret_cast<std::uintptr_t>(a_w.instance.get()), a_w.name };
            // The unequip leaves the fists up, drawn (hol3: weapon state 3, no weapon). Put away 3 updates on, the call was taken and nothing
            // changed (hol4): the equip's change seems to raise them again after. So from 0.3 s on, each update till they're down, for 2 s.
            if (GetSettings().holstersSheathe) {
                const auto now = std::chrono::steady_clock::now();
                g_sheatheFrom = now + std::chrono::milliseconds(300);
                g_sheatheUntil = now + std::chrono::seconds(2);
                g_sheatheTries = 0;
            }
            REX::INFO("holsters: '{}' ({:08X}, stack {}) into the {} (answered {})", a_w.name, a_w.object->GetFormID(), a_w.stack, SlotName(a_slot), answered);
        }

        void Draw(RE::PlayerCharacter* a_player, int a_slot)
        {
            auto* const manager = RE::ActorEquipManager::GetSingleton();
            const Held held = g_held[a_slot];
            const auto found = Find(a_player, held);
            if (!found) {
                REX::INFO("holsters: the {}'s '{}' ({:08X}) isn't carried now: the slot's emptied", SlotName(a_slot), held.name, held.form);
                g_held[a_slot] = {};
                Post(a_slot);
                return;
            }
            if (!manager) return;
            const RE::BGSObjectInstance instance(found->object, found->instance.get());
            const bool answered = manager->EquipObject(a_player, instance, found->stack, 1, nullptr, false, false, true, true, false);
            g_held[a_slot] = {};
            Post(a_slot);
            if (GetSettings().holstersDrawOnEquip) a_player->DrawWeaponMagicHands(true);
            const bool same = held.instance && reinterpret_cast<std::uintptr_t>(found->instance.get()) == held.instance;
            REX::INFO("holsters: '{}' ({:08X}, stack {}, {}) drawn from the {} (answered {})", found->name, held.form, found->stack,
                same ? "the same instance" : "found by its name or form", SlotName(a_slot), answered);
        }
    }

    namespace
    {
        // sLayout=Two's side slot: the game's own holstering of what's equipped. With bShow, the weapon's model is copied as it goes
        // away, for the slot to show.
        void SideHolster(RE::PlayerCharacter* a_player, const Weapon& a_w)
        {
            if (const auto& s = GetSettings(); s.holstersShow) {
                float scale = 1;
                auto model = Copy(a_player, 0, scale);
                if (s.holstersSideShowWhenAway && model) {
                    const auto now = std::chrono::steady_clock::now();
                    UnhideSideGun(g_sidePending);
                    g_sidePending = { std::move(model), scale, now, now + std::chrono::milliseconds(static_cast<int>((s.holstersSideRetrySeconds + 1.0f) * 1000.0f)) };
                    // [Holsters] bSideHideAtPress: the gun out of the hand at once, not after the game's put-away of about a second (the
                    // user's play test of 26 November, item 3), and so the copy at the side at once too: still one gun.
                    static const RE::BSFixedString& kWeaponNode = Forever<RE::BSFixedString>("Weapon");
                    auto* const fp = s.holstersSideHideAtPress ? a_player->Get3D(true) : nullptr;
                    auto* const gun = fp ? fp->GetObjectByName(kWeaponNode) : nullptr;
                    if (gun && !gun->GetAppCulled()) {
                        gun->SetAppCulled(true);
                        g_sidePending.hidGun.reset(gun);
                        g_sidePending.shown = true;
                        Post(0, g_sidePending.model, scale);
                        REX::INFO("holsters: the gun out of the hand and at the side at the press ([Holsters] bSideHideAtPress)");
                    }
                } else {
                    Post(0, std::move(model), scale);
                }
                g_sideForm = a_w.object->GetFormID();
                g_sideInstance = reinterpret_cast<std::uintptr_t>(a_w.instance.get());
            }
            a_player->DrawWeaponMagicHands(false);
            g_sideActedAt = std::chrono::steady_clock::now();
            if (const float retry = GetSettings().holstersSideRetrySeconds; retry > 0) {
                g_sideRetryUntil = g_sideActedAt + std::chrono::milliseconds(static_cast<int>(retry * 1000.0f));
                g_sideRetryNext = g_sideActedAt + std::chrono::milliseconds(150);
                g_sideRetries = 0;
            }
            REX::INFO("holsters: '{}' ({:08X}) put away at the side, by the game's own holstering", a_w.name, a_w.object->GetFormID());
        }
        void SideDraw(RE::PlayerCharacter* a_player, const Weapon& a_w)
        {
            a_player->DrawWeaponMagicHands(true);
            g_sideActedAt = std::chrono::steady_clock::now();
            UnhideSideGun(g_sidePending);   // [Holsters] bSideHideAtPress: drawn again before the game had it put away
            g_sidePending = {};
            Post(0);
            g_sideForm = 0;
            g_sideInstance = 0;
            REX::INFO("holsters: '{}' ({:08X}) drawn from the side, by the game's own draw", a_w.name, a_w.object->GetFormID());
        }

        // Whether a weapon is a pistol, by its WeaponTypePistol keyword as its mods leave it: the instance's when it has its own.
        bool IsPistol(const Weapon& a_w)
        {
            const auto* const data = static_cast<const RE::TESObjectWEAP::InstanceData*>(a_w.instance.get());
            const RE::BGSKeywordForm* form = data && data->keywords ? data->keywords : nullptr;
            if (!form) form = static_cast<RE::TESObjectWEAP*>(a_w.object);
            bool pistol = false;
            form->ForEachKeyword([&](RE::BGSKeyword* a_keyword) {
                if (a_keyword && std::string_view(a_keyword->formEditorID.c_str()) == "WeaponTypePistol") pistol = true;
                return RE::BSContainer::ForEachResult::kContinue;
            });
            return pistol;
        }
    }

    void Update()
    {
        const auto& s = GetSettings();
        auto clearOwn = [] { g_readySide = -1; g_ownsSide = -1; g_ownsBit = 0; Unshow(); };
        if (!s.holstersEnabled) { clearOwn(); return; }
        // A load or a new game: what the slots held was this game's.
        static bool s_wasLoading = false;
        if (g_gameLoading) { s_wasLoading = true; clearOwn(); return; }
        if (s_wasLoading) { s_wasLoading = false; Clear("a game was loaded"); }

        auto* const player = RE::PlayerCharacter::GetSingleton();
        const unsigned bit = ButtonBit(s.holstersButton);
        const int side = std::clamp(s.gunHand, 0, 1);
        if (!player || !bit) { clearOwn(); return; }
        const Frame frame = GetLatestFrame();
        const bool pressed = (input::PlayButtons(side, frame.hand[side].buttons) & bit) != 0;   // [Input] bMenuLayout: not a menu's press

        // The slots, and the hand against them.
        std::array<Slot, kSlots> slots{};
        const bool two = s.holstersTwo;
        if (two != g_two.load()) {
            g_two = two;
            Clear(two ? "sLayout is now Two" : "sLayout is now Body");
        }
        if (two) {
            // [Holsters] sLayout=Two: the side slot, the chest; on the gun hand's side and across from it, mirrored left-handed.
            if (const auto parsed = ParseEyesSlot(s.holstersSideSlot, s.holstersRadiusCm, side == 0)) slots[0] = *parsed;
            if (const auto parsed = ParseEyesSlot(s.holstersChestSlot, s.holstersRadiusCm, side == 0)) slots[1] = *parsed;
        } else {
            for (int i = 0; i < kSlots; ++i)
                if (const auto parsed = ParseSlot(s.holstersSlots[i], s.holstersRadiusCm)) slots[i] = *parsed;
        }
        {
            std::scoped_lock l(g_postMutex);
            g_postedSlots = slots;
        }
        hands::Xform hand;
        const bool handOk = frame.hand[side].tracked && hands::WorldHand(side, hand);
        // bLog: updates the hand was tracked but not placed for the holsters, since the last line
        static int s_refused = 0, s_updates = 0;
        ++s_updates;
        if (frame.hand[side].tracked && !handOk) ++s_refused;
        const float unitsPerCm = m::kUnitsPerMetre * s.worldScale / 100.0f;
        std::array<float, kSlots> distanceCm;
        distanceCm.fill(NAN);
        body::Anchors anchors;
        const bool onBody = body::LastAnchors(anchors);
        m::Vec3 bones[kBones]{};
        bool has[kBones]{};
        Facing facing;
        if (onBody) {
            facing = FacingOf(m::Vec3{ anchors.forward[0], anchors.forward[1], anchors.forward[2] }, ngvr::PlayHeading());
            for (int b = 0; b < kBones; ++b) {
                has[b] = anchors.has[b];
                bones[b] = { anchors.bone[b][0], anchors.bone[b][1], anchors.bone[b][2] };
            }
        } else if (auto* const cam = RE::PlayerCamera::GetSingleton(); cam && cam->cameraRoot) {
            facing = FacingOf(ngvr::PlayHeading());
            const auto& t = cam->cameraRoot->world.translate;
            const m::Vec3 eyes{ t.x, t.y, t.z };
            const float eyeHeight = t.z - player->data.location.z;
            if (eyeHeight > 10) {
                for (int b = 0; b < kBones; ++b) { bones[b] = BoneFromHead(b, eyes, eyeHeight, facing); has[b] = true; }
            }
        }
        // sLayout=Two: from the eyes, the neck fNeckBackCm behind them along the way the head looks (the headset's forward, in the game's
        // axes as the hands turn it), so the slots stay put as the head pitches to look at them.
        bool eyesOk = false;
        m::Vec3 eyesAt{}, look{ 0, 1, 0 };
        if (auto* const cam = RE::PlayerCamera::GetSingleton(); cam && cam->cameraRoot && frame.head.valid) {
            const auto& t = cam->cameraRoot->world.translate;
            eyesAt = m::Add(m::Vec3{ t.x, t.y, t.z }, hands::ViewShift());   // where they're drawn, as the hand is ([Physics] bHandsAtView)
            m::Mat3 hmd;
            std::memcpy(hmd.m, frame.head.rot, sizeof hmd.m);
            const m::Gaze gaze = m::GazeOf(m::Mul(m::RotY(ngvr::PlayYaw()), hmd));
            look = m::Normalized(m::Mul(m::RotZ(-ngvr::PlayHeading()), gaze.forward));
            eyesOk = true;
        }
        const auto placed = [&](int i) { return slots[i].on && (slots[i].fromEyes ? eyesOk : has[slots[i].bone]); };
        std::array<m::Vec3, kSlots> centre{};
        for (int i = 0; i < kSlots; ++i) {
            if (!placed(i)) continue;
            centre[i] = slots[i].fromEyes ? FromEyes(eyesAt, look, facing, slots[i], s.holstersNeckBackCm, unitsPerCm) : Centre(bones[slots[i].bone], facing, slots[i], unitsPerCm);
            if (handOk) distanceCm[i] = m::Length(m::Sub(hand.t, centre[i])) / unitsPerCm;
        }
        {
            // Where a weapon shown in a slot from the eyes goes (ShowOnBody): its middle, turned as the slot says from the body's facing.
            const m::Mat3 body = m::FromColumns(facing.right, facing.forward, facing.up);
            std::scoped_lock l(g_postMutex);
            for (int i = 0; i < kSlots; ++i) {
                g_postedPlace[i] = {};
                g_postedPlace[i].s = 0;   // none
                if (!placed(i) || !slots[i].fromEyes) continue;
                g_postedPlace[i].s = 1;
                g_postedPlace[i].t = centre[i];
                g_postedPlace[i].r = m::Mul(body, hands::FromEulerDegrees(slots[i].pitch, slots[i].yaw, slots[i].roll));
            }
        }

        // What's equipped: a slot whose weapon was equipped another way, or is no longer carried, is emptied.
        const auto weapon = Equipped(player);
        for (int i = 0; i < kSlots; ++i) {
            auto& h = g_held[i];
            if (!h.form) continue;
            if (weapon && weapon->object->GetFormID() == h.form && reinterpret_cast<std::uintptr_t>(weapon->instance.get()) == h.instance) {
                REX::INFO("holsters: the {}'s '{}' was equipped another way: the slot's emptied", SlotName(i), h.name);
                h = {};
                Post(i);
            }
        }
        const auto state = static_cast<RE::WEAPON_STATE>(static_cast<std::uint32_t>(player->weaponState));
        const bool still = state == RE::WEAPON_STATE::kDrawn || state == RE::WEAPON_STATE::kSheathed;
        const bool drawn = weapon && player->GetWeaponMagicDrawn() && state == RE::WEAPON_STATE::kDrawn;

        if (g_sheatheUntil != std::chrono::steady_clock::time_point{}) {
            const auto now = std::chrono::steady_clock::now();
            const auto st = static_cast<RE::WEAPON_STATE>(static_cast<std::uint32_t>(player->weaponState));
            const bool down = st == RE::WEAPON_STATE::kSheathed || st == RE::WEAPON_STATE::kWantToSheathe || st == RE::WEAPON_STATE::kSheathing;
            if (weapon || now > g_sheatheUntil || (now >= g_sheatheFrom && down)) {
                if (s.holstersLog) REX::INFO("holsters: the fists after the holster: weapon state {} after {} tries{}", static_cast<int>(st), g_sheatheTries,
                    weapon ? ", a weapon's equipped" : now > g_sheatheUntil ? ", given up after 2 s" : "");
                g_sheatheUntil = {};
            } else if (now >= g_sheatheFrom) {
                player->DrawWeaponMagicHands(false);
                ++g_sheatheTries;
            }
        }
        // [Holsters] fSideRetrySeconds: the side's holster asked again while the game keeps the weapon drawn, its copy at the side kept
        // meanwhile (g_sideActedAt). Done once it starts going, or it's unequipped, or the time's up.
        if (g_sideRetryUntil != std::chrono::steady_clock::time_point{}) {
            const auto now = std::chrono::steady_clock::now();
            const bool going = !player->GetWeaponMagicDrawn() || state != RE::WEAPON_STATE::kDrawn;
            if (going || !weapon || now > g_sideRetryUntil) {
                if (g_sideRetries > 0 || !going)
                    REX::INFO("holsters: the side's holster asked {} more times: weapon state {}{} ([Holsters] fSideRetrySeconds)", g_sideRetries, static_cast<int>(state),
                        going ? ", on its way" : !weapon ? ", nothing equipped" : ", given up: the game kept it drawn");
                g_sideRetryUntil = {};
            } else if (now >= g_sideRetryNext) {
                player->DrawWeaponMagicHands(false);
                ++g_sideRetries;
                g_sideRetryNext = now + std::chrono::milliseconds(150);
                g_sideActedAt = now;
            }
        }
        const bool menu = Blocked();
        const bool blocked = menu || grab::Holding(side) || !still;
        // [Holsters] bZones (sLayout=Two): the hand's place from the eyes along the body's facing, the gun hand's side right; the zone
        // it's in; the drawn weapon's barrel (or the hand's line, with no muzzle seen) and how far below level it points.
        const bool zones = two && s.holstersZones;
        float handR = NAN, handF = NAN, handU = NAN, down = NAN;
        if (zones && handOk && eyesOk) {
            const m::Vec3 d = m::Scale(m::Sub(hand.t, eyesAt), 1.0f / unitsPerCm);
            handR = m::Dot(d, facing.right) * (side == 0 ? -1.0f : 1.0f);
            handF = m::Dot(d, facing.forward);
            handU = m::Dot(d, facing.up);
        }
        if (zones && drawn) {
            m::Vec3 from, along;
            if (hands::WorldMuzzle(from, along) || hands::WorldPointing(side, from, along)) down = DownDegrees(along.z);
        }
        int at = -1;
        if (zones) {
            Zones z;
            z.sideFrom = s.holstersZoneSideCm;
            z.top = s.holstersZoneTopCm;
            z.chestAcross = s.holstersZoneChestAcrossCm;
            z.chestBottom = s.holstersZoneChestBottomCm;
            z.chestBack = s.holstersZoneChestBackCm;
            z.front = s.holstersZoneFrontCm;
            const int zone = blocked ? -1 : ZoneAt(handR, handF, handU, z, g_zoneWas, s.holstersMarginCm);
            g_zoneWas = zone;
            at = zone >= 0 && slots[zone].on ? zone : -1;
            for (int i = 0; i < kSlots; ++i) g_inside[i] = i == at;
        } else {
            at = blocked ? -1 : SlotAt(distanceCm, slots, g_inside, s.holstersMarginCm);
        }
        const bool pointsDown = zones && drawn && PointsDown(down, s.holstersDownDegrees, g_downWas, 5.0f);
        g_downWas = pointsDown;
        // sLayout=Two: the side slot is the game's holstering of what's equipped, the chest a pistol's (HolstersLogic.h).
        const bool sheathed = weapon && !player->GetWeaponMagicDrawn() && state == RE::WEAPON_STATE::kSheathed;
        // [Holsters] bSideShowWhenAway: the side's copy shown once the game has the weapon put away; dropped if it never does, or another
        // weapon's equipped meanwhile.
        if (g_sidePending.model) {
            const auto now = std::chrono::steady_clock::now();
            const bool same = weapon && weapon->object->GetFormID() == g_sideForm;
            if (sheathed && same) {
                REX::INFO("holsters: the weapon put away {:.2f} s after the press{} ([Holsters] bSideShowWhenAway)",
                    std::chrono::duration<float>(now - g_sidePending.from).count(), g_sidePending.shown ? ", its copy at the side since the press" : ": the side's copy shown");
                if (!g_sidePending.shown) Post(0, std::move(g_sidePending.model), g_sidePending.scale);
                g_sidePending.hidGun.reset();   // the game's now: it culls the node itself while the weapon's put away, and shows it on the draw
                g_sidePending = {};
            } else if (!same || now > g_sidePending.until) {
                REX::INFO("holsters: the side's copy dropped: {} ([Holsters] bSideShowWhenAway)", !same ? "another weapon or none equipped" : "the game didn't put the weapon away");
                if (g_sidePending.shown) Post(0);
                UnhideSideGun(g_sidePending);
                g_sidePending = {};
            }
        }
        const auto actAt = [&](int a_slot) {
            if (a_slot < 0) return Act::None;
            if (!two) return Decide(drawn, g_held[a_slot].form != 0);
            if (a_slot == 0) return DecideSide(drawn, sheathed);
            return DecideChest(drawn, weapon && IsPistol(*weapon), s.holstersChestPistolsOnly, g_held[a_slot].form != 0);
        };
        Act act = actAt(at);
        // bZones: a drawn weapon goes in only pointing down; an empty hand draws only if the grab has nothing marked for it, as the grab
        // takes that press.
        m::Vec3 marked;
        const bool grabMarked = zones && act == Act::Draw && grab::Marked(side, marked);
        if (zones && ((act == Act::Holster && !pointsDown) || grabMarked)) act = Act::None;
        // [Holsters] bZoneDrawAtSlot: an empty hand draws only at the slot itself, within its radius (fMarginCm more once it's acted
        // there), not anywhere in the zone: a grip near the body for something the grab hadn't marked drew the gun (the user's play test
        // of 27 November, item 6).
        bool farFromSlot = false;
        if (zones && act == Act::Draw && s.holstersZoneDrawAtSlot && at >= 0) {
            static bool s_nearWas = false;
            const bool near = distanceCm[at] <= slots[at].radius + (s_nearWas ? s.holstersMarginCm : 0.0f);
            s_nearWas = near;
            if (!near) act = Act::None;
            farFromSlot = !near;
        }
        // [Throw] bBeforeHolsters: a hand where a throwable comes from, with one to take, is the throw's. The user's play test of
        // 2026-11-24: the side zone has no limit behind, and reaching for the grenade put the rifle away.
        const bool throwsHere = act != Act::None && throwing::Claims(side);
        if (throwsHere) act = Act::None;

        // [Holsters] iShowSlots: which slots are drawn, and where.
        {
            static_assert(kShown == kSlots);
            static int s_shownCount = -1;
            int count = 0;
            std::scoped_lock l(g_shownMutex);
            for (int i = 0; i < kSlots; ++i) {
                auto& out = g_shown[i];
                out = {};
                if (menu || !placed(i)) continue;
                // bZones: a square at the slot, near meaning the hand is in its zone.
                const bool handNear = zones ? at == i : handOk && distanceCm[i] <= slots[i].radius + s.holstersShowNearCm;
                out.on = s.holstersShowSlots == 3 || (s.holstersShowSlots == 2 && handNear) || (s.holstersShowSlots == 1 && at == i && (!zones || act != Act::None));
                if (!out.on) continue;
                ++count;
                out.at[0] = centre[i].x - player->data.location.x;
                out.at[1] = centre[i].y - player->data.location.y;
                out.at[2] = centre[i].z - player->data.location.z;
                out.radiusCm = zones ? s.holstersSquareCm * 0.5f : slots[i].radius;
                out.square = zones;
                out.acts = at == i && act != Act::None;
            }
            if (s.holstersLog && count != s_shownCount) {
                REX::INFO("holsters: {} slots shown ([Holsters] iShowSlots {})", count, s.holstersShowSlots);
                s_shownCount = count;
            }
        }

        // A pulse coming into a slot that acts.
        if (at != g_at || act != g_act) {
            if (at >= 0 && act != Act::None && (at != g_at || g_act == Act::None) && s.holstersHapticStrength > 0)
                if (auto* const headset = GetHeadset()) headset->Haptic(side, s.holstersHapticSeconds, s.holstersHapticStrength);
            if (s.holstersLog && at != g_saidAt)
                REX::INFO("holsters: the {} hand {} ({}){}", side == 1 ? "right" : "left", at >= 0 ? std::string("in the ") + std::string(SlotName(at)) : std::string("out of the slots"),
                    two ? "from the eyes" : onBody ? "on the body" : "under the headset, no body", at >= 0 ? std::string(", a press would ") + Name(act) : std::string());
            g_saidAt = at;
            g_at = at;
            g_act = act;
        }

        // The press: its start, at a slot that acts. bLog says whose each press is: Input.cpp keeps the holsters' from the game.
        if (pressed && !g_wasDown && s.holstersLog)
            REX::INFO("holsters: {} pressed {}{}", s.holstersButton, g_owner.owns && act != Act::None ? "at a slot that acts: the holsters', not the game's" :
                throwsHere ? "at [Throw]'s place for a throwable: not the holsters' ([Throw] bBeforeHolsters)" : "not at a slot that acts: the game's",
                zones ? std::format("; the hand at ({:.0f} {:.0f} {:.0f}) from the eyes, {}{}{} ([Holsters] bZones)", handR, handF, handU,
                            at >= 0 ? std::string("in the ") + std::string(SlotName(at)) + "'s zone" : std::string("in no zone"),
                            drawn ? std::format(", the barrel {:.0f} degrees down", down) : std::string(), grabMarked ? ", the grab has something marked" :
                            farFromSlot ? std::format(", {:.0f} cm from the slot, too far to draw (its radius {:.0f}, [Holsters] bZoneDrawAtSlot)", distanceCm[at], slots[at].radius) : std::string()) : std::string());
        if (pressed && !g_wasDown && g_owner.owns && act != Act::None) {
            if (two && at == 0) {
                if (act == Act::Holster) SideHolster(player, *weapon);
                else SideDraw(player, *weapon);
            } else if (act == Act::Holster) Holster(player, at, *weapon);
            else Draw(player, at);
        }
        // sLayout=Two, bShow: the side slot shows what's equipped while it's put away. Equipped another way while away (the Pip-Boy, a load),
        // its model's copied from the body's Weapon node if it's there, else loaded from its record. Drawn, or nothing equipped: none.
        // Not for a second after the side's own holster or draw: the weapon's still drawn for some frames after the holster, still put away
        // for some after the draw.
        if (two && s.holstersShow && std::chrono::steady_clock::now() - g_sideActedAt > std::chrono::seconds(1)) {
            if (!weapon || drawn) {
                if (g_sideForm) { Post(0); g_sideForm = 0; g_sideInstance = 0; }
            } else if (sheathed && (g_sideForm != weapon->object->GetFormID() || g_sideInstance != reinterpret_cast<std::uintptr_t>(weapon->instance.get()))) {
                // Copied from the body's Weapon node, or the first person's; neither has it yet, tried again each second, said once.
                static auto s_triedAt = std::chrono::steady_clock::time_point{};
                static std::uint32_t s_saidNone = 0;
                if (const auto now = std::chrono::steady_clock::now(); now - s_triedAt >= std::chrono::seconds(1)) {
                    s_triedAt = now;
                    float scale = 1;
                    auto model = Copy(player, 0, scale, true, s_saidNone == weapon->object->GetFormID(), weapon->object->GetFormID());
                    if (model) {
                        REX::INFO("holsters: '{}' equipped while put away: shown at the side", weapon->name);
                        Post(0, std::move(model), scale);
                        g_sideForm = weapon->object->GetFormID();
                        g_sideInstance = reinterpret_cast<std::uintptr_t>(weapon->instance.get());
                        s_saidNone = 0;
                    } else if (s_saidNone != weapon->object->GetFormID()) {
                        s_saidNone = weapon->object->GetFormID();
                        Post(0);
                        REX::INFO("holsters: '{}' equipped while put away, and no Weapon node has its model yet: nothing at the side till one does, tried each second", weapon->name);
                    }
                }
            }
        }
        g_wasDown = pressed;
        Own(g_owner, pressed, act != Act::None);
        g_readySide = act != Act::None ? side : -1;
        g_ownsSide = g_owner.owns ? side : -1;
        g_ownsBit = bit;

        // bLog: once a second, the hand's distance from each slot that's on.
        if (s.holstersLog) {
            static auto s_said = std::chrono::steady_clock::time_point{};
            if (const auto now = std::chrono::steady_clock::now(); now - s_said >= std::chrono::seconds(1)) {
                s_said = now;
                // and each slot's middle from the eyes, centimetres right, forward and up along the body's facing
                m::Vec3 eyes{};
                if (auto* const cam = RE::PlayerCamera::GetSingleton(); cam && cam->cameraRoot)
                    eyes = m::Add(m::Vec3{ cam->cameraRoot->world.translate.x, cam->cameraRoot->world.translate.y, cam->cameraRoot->world.translate.z }, hands::ViewShift());
                std::string line;
                for (int i = 0; i < kSlots; ++i) {
                    if (!slots[i].on) continue;
                    const m::Vec3 d = m::Scale(m::Sub(centre[i], eyes), 1.0f / unitsPerCm);
                    const Facing view = FacingOf(ngvr::PlayHeading());
                    line += std::format(" {} {:.0f} cm{} (at {:.0f} {:.0f} {:.0f}; in the view's axes {:.0f} {:.0f} {:.0f})", SlotName(i), distanceCm[i], g_held[i].form ? " (full)" : "",
                        m::Dot(d, facing.right), m::Dot(d, facing.forward), m::Dot(d, facing.up), m::Dot(d, view.right), m::Dot(d, view.forward), m::Dot(d, view.up));
                }
                const m::Vec3 h = m::Scale(m::Sub(hand.t, eyes), 1.0f / unitsPerCm);
                const float facingHeading = std::atan2(facing.forward.x, facing.forward.y);
                const Facing view = FacingOf(ngvr::PlayHeading());
                REX::INFO("holsters: the hand from the slots ({}):{}; the hand at ({:.0f} {:.0f} {:.0f}; in the view's {:.0f} {:.0f} {:.0f}){}; the body faces {:.1f} degrees from the view; weapon {} drawn {} state {}; "
                          "the hand tracked but not placed in {} of {} updates{}",
                    two ? "from the eyes" : onBody ? "on the body" : "under the headset", line, m::Dot(h, facing.right), m::Dot(h, facing.forward), m::Dot(h, facing.up), m::Dot(h, view.right), m::Dot(h, view.forward), m::Dot(h, view.up), handOk ? "" : frame.hand[side].tracked ? " (not placed)" : " (not tracked)",
                    m::Deg(m::WrapPi(facingHeading - ngvr::PlayHeading())), weapon ? weapon->name : std::string("none"), drawn, static_cast<int>(state), s_refused, s_updates,
                    !zones ? std::string() : drawn ? std::format("; bZones: the {} zone, the barrel {:.0f} degrees down{}", at == 0 ? "side" : at == 1 ? "chest" : "no", down, pointsDown ? " (enough)" : "")
                                                   : std::format("; bZones: the {} zone, nothing drawn", at == 0 ? "side" : at == 1 ? "chest" : "no"));
                s_refused = 0;
                s_updates = 0;
            }
        }
    }

    void ShowOnBody(RE::NiAVObject* a_third, const body::Anchors& a_bones)
    {
        Age();
        const auto& s = GetSettings();
        auto* const root = a_third ? a_third->IsNode() : nullptr;
        std::array<Posted, kSlots> posted;
        std::array<Slot, kSlots>   slots;
        std::array<hands::Xform, kSlots> places;
        {
            std::scoped_lock l(g_postMutex);
            posted = g_posted;
            slots = g_postedSlots;
            places = g_postedPlace;
        }
        const float unitsPerCm = m::kUnitsPerMetre * s.worldScale / 100.0f;
        const Facing facing = FacingOf(m::Vec3{ a_bones.forward[0], a_bones.forward[1], a_bones.forward[2] }, 0.0f);
        const m::Mat3 body = m::FromColumns(facing.right, facing.forward, facing.up);
        const hands::Xform toRoot = root ? hands::Inverse(hands::ToXform(root->world)) : hands::Xform{};
        for (int i = 0; i < kSlots; ++i) {
            auto& on = g_onBody[i];
            if (on.serial != posted[i].serial || !posted[i].model) {
                for (auto& c : on.copies) Retire(root, c);
                on.copies.clear();
                on.serial = posted[i].serial;
            }
            const Slot& slot = slots[i];
            const bool want = root && s.holstersEnabled && s.holstersShow && posted[i].model && slot.on &&
                (slot.fromEyes ? places[i].s > 0 : slot.bone >= 0 && a_bones.has[slot.bone]);
            RE::NiAVObject* shown = nullptr;
            for (auto& c : on.copies) {
                if (want && !shown && Under(root, c.get())) shown = c.get();
                else c->SetAppCulled(true);
            }
            if (!want) continue;
            if (!shown) {
                // A root it isn't on yet: the body's first frame since the holster, or a new skeleton. The oldest copy left on a root
                // that's gone or not drawn is let go of past three.
                auto* const copy = static_cast<RE::NiAVObject*>(posted[i].model->Clone());
                if (!copy) continue;
                if (on.copies.size() >= 3) {
                    Retire(nullptr, on.copies.front());
                    on.copies.erase(on.copies.begin());
                }
                on.copies.emplace_back(copy);
                NoteCopy(copy);   // before it's on the root, where the game's thread may look
                root->AttachChild(copy, true);
                shown = copy;
                if (s.holstersLog) REX::INFO("holsters: the {}'s weapon shown on the body ({} copies)", SlotName(i), on.copies.size());
                on.checkIn = 90;
            }
            hands::Xform place;
            if (slot.fromEyes) {
                place = places[i];   // sLayout=Two: from the eyes, as the game's thread last placed it
            } else {
                const m::Vec3 bone{ a_bones.bone[slot.bone][0], a_bones.bone[slot.bone][1], a_bones.bone[slot.bone][2] };
                place.t = Centre(bone, facing, slot, unitsPerCm);
                place.r = m::Mul(body, hands::FromEulerDegrees(slot.pitch, slot.yaw, slot.roll));
            }
            place.s = posted[i].scale;
            hands::FromXform(hands::Compose(toRoot, place), shown->local);
            shown->SetAppCulled(false);
            RE::NiUpdateData data;
            shown->UpdateDownwardPass(data, 0);
            // 90 frames on (0.29 s in hpd5), each shape's place in the world against where the copy's transforms put it: a shape the update
            // passed over stays where the gun was as it was copied (the user's 2056 F10 had the side's 10mm in pieces).
            if (on.checkIn > 0 && --on.checkIn == 0) {
                const hands::Xform toCopy = hands::Inverse(hands::ToXform(shown->world));
                std::string off;
                int shapes = 0;
                float worst = 0;
                const auto check = [&](auto&& a_self, RE::NiAVObject* a_object, const hands::Xform& a_parent) -> void {
                    if (!a_object) return;
                    const hands::Xform here = hands::Compose(a_parent, hands::ToXform(a_object->local));
                    if (a_object->IsGeometry()) {
                        ++shapes;
                        const hands::Xform world = hands::Compose(toCopy, hands::ToXform(a_object->world));
                        const float d = m::Length(m::Sub(world.t, here.t));
                        worst = std::max(worst, d);
                        if (d > 1.0f) off += std::format(" '{}' {:.1f} off", a_object->name.c_str(), d);
                    }
                    if (auto* const n = a_object->IsNode())
                        for (auto& child : n->children) a_self(a_self, child.get(), here);
                };
                if (auto* const n = shown->IsNode())
                    for (auto& child : n->children) check(check, child.get(), hands::Xform{});
                REX::INFO("holsters: the {}'s copy on the body, its {} shapes in the world as its transforms put them: {} (the worst {:.1f} units)",
                    SlotName(i), shapes, off.empty() ? "all" : "not" + off, worst);
            }
        }
    }

    bool IsBodyCopy(const RE::NiAVObject* a_object)
    {
        std::scoped_lock l(g_copyMutex);
        return a_object && std::ranges::find(g_copyList, a_object) != g_copyList.end();
    }

    void HideOnBody()
    {
        Age();
        for (auto& on : g_onBody)
            for (auto& c : on.copies)
                if (c && !c->GetAppCulled()) c->SetAppCulled(true);
    }

    void ShownSlots(Shown (&a_out)[kShown])
    {
        std::scoped_lock l(g_shownMutex);
        for (int i = 0; i < kShown; ++i) a_out[i] = g_shown[i];
    }

    bool OwnsButton(int a_side, unsigned a_bit) { return g_ownsSide.load() == a_side && (g_ownsBit.load() & a_bit) != 0; }
    bool AtSlotThatActs(int a_side) { return g_readySide.load() == a_side; }
}
