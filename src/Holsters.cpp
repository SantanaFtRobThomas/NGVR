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
        std::array<bool, kSlots> g_inside{};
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
        RE::NiPointer<RE::NiAVObject> Copy(RE::PlayerCharacter* a_player, int a_slot, float& a_scale)
        {
            static const RE::BSFixedString& kWeaponNode = Forever<RE::BSFixedString>("Weapon");
            auto* const third = a_player->Get3D(false);
            auto* const bone = third ? third->GetObjectByName(kWeaponNode) : nullptr;
            auto* const node = bone ? bone->IsNode() : nullptr;
            RE::NiAVObject* source = nullptr;
            int count = 0;
            std::string names;
            if (node)
                for (auto& child : node->children) {
                    if (!child) continue;
                    ++count;
                    if (!source) source = child.get();
                    names += std::format(" '{}'", child->name.c_str());
                }
            if (!source) {
                REX::INFO("holsters: {}: nothing shown in the {}", node ? "the third-person Weapon node is empty" : "no third-person Weapon node", kSlotNames[a_slot]);
                return {};
            }
            auto* const copy = static_cast<RE::NiAVObject*>(source->Clone());
            if (!copy) {
                REX::INFO("holsters: the weapon's model didn't copy: nothing shown in the {}", kSlotNames[a_slot]);
                return {};
            }
            RE::NiPointer<RE::NiAVObject> held{ copy };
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
            REX::INFO("holsters: for the {}, the weapon's model copied from the Weapon node's{} ({} under it): {} shapes, {} skinned and hidden, size {:.2f}",
                kSlotNames[a_slot], names, count, shapes, skinned, a_scale);
            return held;
        }

        // The render thread's own: each slot's copies on the body's roots (one, unless that root's changed since: power armor), the post
        // they're of, and copies let go of, kept a second and a half before they're released.
        struct OnBody
        {
            std::uint64_t                              serial = 0;
            std::vector<RE::NiPointer<RE::NiAVObject>> copies;
        };
        std::array<OnBody, kSlots>& g_onBody = Forever<std::array<OnBody, kSlots>>();
        struct Retired
        {
            RE::NiPointer<RE::NiAVObject> copy;
            int                           frames = 0;
        };
        std::vector<Retired>& g_retired = Forever<std::vector<Retired>>();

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
            for (auto& r : g_retired) --r.frames;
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
            REX::INFO("holsters: '{}' ({:08X}, stack {}) into the {} (answered {})", a_w.name, a_w.object->GetFormID(), a_w.stack, kSlotNames[a_slot], answered);
        }

        void Draw(RE::PlayerCharacter* a_player, int a_slot)
        {
            auto* const manager = RE::ActorEquipManager::GetSingleton();
            const Held held = g_held[a_slot];
            const auto found = Find(a_player, held);
            if (!found) {
                REX::INFO("holsters: the {}'s '{}' ({:08X}) isn't carried now: the slot's emptied", kSlotNames[a_slot], held.name, held.form);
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
                same ? "the same instance" : "found by its name or form", kSlotNames[a_slot], answered);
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
        for (int i = 0; i < kSlots; ++i)
            if (const auto parsed = ParseSlot(s.holstersSlots[i], s.holstersRadiusCm)) slots[i] = *parsed;
        {
            std::scoped_lock l(g_postMutex);
            g_postedSlots = slots;
        }
        hands::Xform hand;
        const bool handOk = frame.hand[side].tracked && hands::WorldHand(side, hand);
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
        std::array<m::Vec3, kSlots> centre{};
        for (int i = 0; i < kSlots; ++i) {
            if (!slots[i].on || !has[slots[i].bone]) continue;
            centre[i] = Centre(bones[slots[i].bone], facing, slots[i], unitsPerCm);
            if (handOk) distanceCm[i] = m::Length(m::Sub(hand.t, centre[i])) / unitsPerCm;
        }

        // What's equipped: a slot whose weapon was equipped another way, or is no longer carried, is emptied.
        const auto weapon = Equipped(player);
        for (int i = 0; i < kSlots; ++i) {
            auto& h = g_held[i];
            if (!h.form) continue;
            if (weapon && weapon->object->GetFormID() == h.form && reinterpret_cast<std::uintptr_t>(weapon->instance.get()) == h.instance) {
                REX::INFO("holsters: the {}'s '{}' was equipped another way: the slot's emptied", kSlotNames[i], h.name);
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
        const bool menu = Blocked();
        const bool blocked = menu || grab::Holding(side) || !still;
        const int at = blocked ? -1 : SlotAt(distanceCm, slots, g_inside, s.holstersMarginCm);
        const Act act = at >= 0 ? Decide(drawn, g_held[at].form != 0) : Act::None;

        // [Holsters] iShowSlots: which slots are drawn, and where.
        {
            static_assert(kShown == kSlots);
            static int s_shownCount = -1;
            int count = 0;
            std::scoped_lock l(g_shownMutex);
            for (int i = 0; i < kSlots; ++i) {
                auto& out = g_shown[i];
                out = {};
                if (menu || !slots[i].on || !has[slots[i].bone]) continue;
                const bool handNear = handOk && distanceCm[i] <= slots[i].radius + s.holstersShowNearCm;
                out.on = s.holstersShowSlots == 3 || (s.holstersShowSlots == 2 && handNear) || (s.holstersShowSlots == 1 && at == i);
                if (!out.on) continue;
                ++count;
                out.at[0] = centre[i].x - player->data.location.x;
                out.at[1] = centre[i].y - player->data.location.y;
                out.at[2] = centre[i].z - player->data.location.z;
                out.radiusCm = slots[i].radius;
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
                REX::INFO("holsters: the {} hand {} ({}){}", side == 1 ? "right" : "left", at >= 0 ? std::string("in the ") + std::string(kSlotNames[at]) : std::string("out of the slots"),
                    onBody ? "on the body" : "under the headset, no body", at >= 0 ? std::string(", a press would ") + Name(act) : std::string());
            g_saidAt = at;
            g_at = at;
            g_act = act;
        }

        // The press: its start, at a slot that acts. bLog says whose each press is: Input.cpp keeps the holsters' from the game.
        if (pressed && !g_wasDown && s.holstersLog)
            REX::INFO("holsters: {} pressed {}", s.holstersButton, g_owner.owns && act != Act::None ? "at a slot that acts: the holsters', not the game's" : "not at a slot that acts: the game's");
        if (pressed && !g_wasDown && g_owner.owns && act != Act::None) {
            if (act == Act::Holster) Holster(player, at, *weapon);
            else Draw(player, at);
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
                if (auto* const cam = RE::PlayerCamera::GetSingleton(); cam && cam->cameraRoot) eyes = { cam->cameraRoot->world.translate.x, cam->cameraRoot->world.translate.y, cam->cameraRoot->world.translate.z };
                std::string line;
                for (int i = 0; i < kSlots; ++i) {
                    if (!slots[i].on) continue;
                    const m::Vec3 d = m::Scale(m::Sub(centre[i], eyes), 1.0f / unitsPerCm);
                    const Facing view = FacingOf(ngvr::PlayHeading());
                    line += std::format(" {} {:.0f} cm{} (at {:.0f} {:.0f} {:.0f}; in the view's axes {:.0f} {:.0f} {:.0f})", kSlotNames[i], distanceCm[i], g_held[i].form ? " (full)" : "",
                        m::Dot(d, facing.right), m::Dot(d, facing.forward), m::Dot(d, facing.up), m::Dot(d, view.right), m::Dot(d, view.forward), m::Dot(d, view.up));
                }
                const m::Vec3 h = m::Scale(m::Sub(hand.t, eyes), 1.0f / unitsPerCm);
                const float facingHeading = std::atan2(facing.forward.x, facing.forward.y);
                const Facing view = FacingOf(ngvr::PlayHeading());
                REX::INFO("holsters: the hand from the slots ({}):{}; the hand at ({:.0f} {:.0f} {:.0f}; in the view's {:.0f} {:.0f} {:.0f}){}; the body faces {:.1f} degrees from the view; weapon {} drawn {} state {}",
                    onBody ? "on the body" : "under the headset", line, m::Dot(h, facing.right), m::Dot(h, facing.forward), m::Dot(h, facing.up), m::Dot(h, view.right), m::Dot(h, view.forward), m::Dot(h, view.up), handOk ? "" : " (not tracked)",
                    m::Deg(m::WrapPi(facingHeading - ngvr::PlayHeading())), weapon ? weapon->name : std::string("none"), drawn, static_cast<int>(state));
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
        {
            std::scoped_lock l(g_postMutex);
            posted = g_posted;
            slots = g_postedSlots;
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
            const bool want = root && s.holstersEnabled && s.holstersShow && posted[i].model && slot.on && slot.bone >= 0 && a_bones.has[slot.bone];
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
                root->AttachChild(copy, true);
                shown = copy;
                if (s.holstersLog) REX::INFO("holsters: the {}'s weapon shown on the body ({} copies)", kSlotNames[i], on.copies.size());
            }
            const m::Vec3 bone{ a_bones.bone[slot.bone][0], a_bones.bone[slot.bone][1], a_bones.bone[slot.bone][2] };
            hands::Xform place;
            place.t = Centre(bone, facing, slot, unitsPerCm);
            place.r = m::Mul(body, hands::FromEulerDegrees(slot.pitch, slot.yaw, slot.roll));
            place.s = posted[i].scale;
            hands::FromXform(hands::Compose(toRoot, place), shown->local);
            shown->SetAppCulled(false);
            RE::NiUpdateData data;
            shown->UpdateDownwardPass(data, 0);
        }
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
