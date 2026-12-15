// Quick.cpp - the quick menu's sections and its wheel ([Quick]). See Quick.h.
//
// The built-in sections and how they read the inventory and equip or use what's chosen are ported from RobCo PALM (Bruno Catani,
// GPL-3.0-or-later, https://github.com/brunocatani/RobCo_PALM, src/Inventory.cpp classify and readInventory, src/Equipment.cpp
// toggleEquipment and useInventoryItem) to the flat game's CommonLibF4. PALM keeps eight favourites a section, chosen in its
// settings; here a section shows everything it has, seven a page and More when there are more than eight.
#include "Quick.h"
#include "MenuRef.h"
#include "EquippedWeapon.h"
#include "GfxValue.h"
#include "Config.h"
#include "Menu.h"
#include "Panel.h"
#include "QuickLogic.h"
#include "Workshop.h"

#include "RE/W/Workshop.h"

#include <imgui.h>
#undef ERROR

namespace ngvr::quick
{
    namespace
    {
        // The sections and switchers, and which are on the wheel: changed on the render thread as it opens, read on the main thread.
        std::mutex                g_registryMutex;
        std::vector<Section>      g_sections;
        std::vector<AmmoSwitcher> g_switchers;
        std::vector<std::string>  g_order;     // [Quick] sSections as it opened
        bool                      g_started = false;

        // What the sections read last, on the main thread; drawn on the render thread.
        struct Shown
        {
            std::string       id, name;
            std::vector<Item> items;
            int               slots = 0;      // the section's
            bool              fixed = false;
            bool              button = false;
        };
        std::mutex             g_shownMutex;
        std::vector<Shown>     g_shown;
        std::atomic<bool>      g_reading{ false };
        std::atomic<int>       g_choosing{ 0 };   // choices queued and not yet done: a reading waits for them

        // The wheel as the render thread has it.
        std::string g_section;   // the section on show, by id
        int         g_page = 0;
        // Prefer's section for the next opening, and the section on show while open, for Showing: any thread.
        std::mutex  g_preferMutex;
        std::string g_prefer, g_showing;
        std::chrono::steady_clock::time_point g_readAt{};

        void Tell(const std::string& a_text)
        {
            if (a_text.empty()) return;
            REX::INFO("quick: {}", a_text);
            if (auto* task = F4SE::GetTaskInterface()) task->AddUITask([text = a_text] { RE::SendHUDMessage::ShowHUDMessage(text.c_str(), nullptr, false, false); });
        }

        // The section's items, on the main thread.
        std::vector<Shown> ReadAll()
        {
            std::vector<Section> sections;
            std::vector<std::string> order;
            {
                std::scoped_lock l(g_registryMutex);
                sections = g_sections;
                order = g_order;
            }
            std::vector<Shown> out;
            for (const auto& id : order) {
                const auto at = std::find_if(sections.begin(), sections.end(), [&](const Section& s) { return s.id == id; });
                if (at == sections.end()) continue;
                Shown shown{ at->id, at->name, {}, at->slots, at->fixed, at->button };
                try {
                    if (at->read) at->read(shown.items);
                } catch (...) {
                    REX::ERROR("quick: reading the {} section failed", at->id);
                    shown.items.clear();
                }
                out.push_back(std::move(shown));
            }
            return out;
        }

        // A fresh reading on the main thread, unless one is already on its way.
        void AskForReading()
        {
            if (g_reading.exchange(true)) return;
            auto* task = F4SE::GetTaskInterface();
            if (!task) { g_reading = false; return; }
            task->AddTask([] {
                auto shown = ReadAll();
                {
                    std::scoped_lock l(g_shownMutex);
                    g_shown = std::move(shown);
                }
                g_reading = false;
            });
        }

        void Choose(const std::string& a_section, const Item& a_item)
        {
            auto* task = F4SE::GetTaskInterface();
            if (!task) return;
            if (GetSettings().quickLog) REX::INFO("quick: chose '{}' ({:08X} stack {}) in {}", a_item.name, a_item.form, a_item.stack, a_section);
            ++g_choosing;
            task->AddTask([a_section, a_item] {
                std::function<std::string(const Item&)> choose;
                {
                    std::scoped_lock l(g_registryMutex);
                    for (const auto& s : g_sections) if (s.id == a_section) choose = s.choose;
                }
                std::string said;
                try {
                    if (choose) said = choose(a_item);
                } catch (...) {
                    said = "That didn't work";
                    REX::ERROR("quick: choosing '{}' in {} failed", a_item.name, a_section);
                }
                Tell(said);
                --g_choosing;
            });
            g_readAt = {};   // read again at once: what's equipped has changed
        }

        // ---- The inventory, after PALM's Inventory.cpp and Equipment.cpp ----

        enum class Kind { Weapons, Grenades, Aid, Food, Armor, Ammo };

        std::optional<Kind> KindOf(RE::TESBoundObject* a_object)
        {
            if (!a_object) return std::nullopt;
            if (a_object->Is(RE::ENUM_FORM_ID::kAMMO)) return Kind::Ammo;
            if (!a_object->GetPlayable(nullptr)) return std::nullopt;
            if (a_object->Is(RE::ENUM_FORM_ID::kALCH)) {
                auto* aid = static_cast<RE::AlchemyItem*>(a_object);
                if (aid->IsPoison()) return std::nullopt;
                return aid->IsFood() ? Kind::Food : Kind::Aid;
            }
            if (a_object->Is(RE::ENUM_FORM_ID::kWEAP)) {
                const auto type = static_cast<RE::TESObjectWEAP*>(a_object)->weaponData.type.get();
                return type == RE::WEAPON_TYPE::kGrenade || type == RE::WEAPON_TYPE::kMine ? Kind::Grenades : Kind::Weapons;
            }
            if (a_object->Is(RE::ENUM_FORM_ID::kARMO)) return Kind::Armor;
            return std::nullopt;
        }

        // A stack's own name, as the game gives a renamed or modded one, else its form's.
        std::string NameOf(RE::TESBoundObject* a_object, const RE::BGSInventoryItem::Stack* a_stack)
        {
            if (a_stack && a_stack->extra)
                if (const auto* text = a_stack->extra->GetByType<RE::ExtraTextDisplayData>(); text && !text->displayName.empty()) return std::string(text->displayName.c_str());
            return std::string(RE::TESFullName::GetFullName(*a_object, false));
        }

        constexpr std::size_t kMaxItems = 256, kMaxStacks = 4096;

        // [Quick] sAmmoItems as forms in the game now, those not in it left out; empty unless the Items switcher is on.
        std::vector<RE::TESBoundObject*> AmmoItems()
        {
            std::vector<RE::TESBoundObject*> out;
            const std::string_view items[]{ "Items" };
            if (SectionsOf(GetSettings().quickAmmoSwitchers, items).empty()) return out;
            auto* handler = RE::TESDataHandler::GetSingleton();
            if (!handler) return out;
            for (const auto& key : FormKeysOf(GetSettings().quickAmmoItems))
                if (auto* item = handler->LookupForm<RE::AlchemyItem>(key.id, key.plugin)) out.push_back(item);
            return out;
        }

        // How many of a form the player carries.
        std::uint32_t CountOf(const RE::TESForm* a_form)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !player->inventoryList || !a_form) return 0;
            std::uint64_t count = 0;
            const RE::BSAutoReadLock lock{ player->inventoryList->rwLock };
            for (auto& entry : player->inventoryList->data) {
                if (entry.object != a_form) continue;
                std::size_t stacks = 0;
                for (auto* stack = entry.stackData.get(); stack && ++stacks <= kMaxStacks; stack = stack->nextStack.get()) count += stack->GetCount();
            }
            return static_cast<std::uint32_t>(std::min<std::uint64_t>(count, UINT32_MAX));
        }

        // Weapons and armour by stack, those alike by name taken together, the equipped one's stack kept; the rest by form, counted.
        void ReadKind(Kind a_kind, std::vector<Item>& a_out)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !player->inventoryList) return;
            const bool equipment = a_kind == Kind::Weapons || a_kind == Kind::Armor;
            const auto skip = a_kind == Kind::Aid || a_kind == Kind::Food ? AmmoItems() : std::vector<RE::TESBoundObject*>{};   // the Ammo section's
            const RE::BSAutoReadLock lock{ player->inventoryList->rwLock };
            for (auto& entry : player->inventoryList->data) {
                if (a_out.size() >= kMaxItems) break;
                if (KindOf(entry.object) != a_kind) continue;
                if (std::find(skip.begin(), skip.end(), entry.object) != skip.end()) continue;
                if (equipment) {
                    std::uint32_t index = 0;
                    for (auto* stack = entry.stackData.get(); stack && index < kMaxStacks; stack = stack->nextStack.get(), ++index) {
                        if (!stack->GetCount()) continue;
                        auto name = NameOf(entry.object, stack);
                        if (name.empty()) continue;
                        const auto same = std::find_if(a_out.begin(), a_out.end(), [&](const Item& i) { return i.form == entry.object->GetFormID() && i.name == name; });
                        if (same == a_out.end()) {
                            if (a_out.size() >= kMaxItems) break;
                            a_out.push_back({ std::move(name), {}, stack->GetCount(), stack->IsEquipped(), entry.object->GetFormID(), index, {} });
                        } else {
                            same->count += stack->GetCount();
                            if (stack->IsEquipped()) { same->active = true; same->stack = index; }
                        }
                    }
                    continue;
                }
                std::uint64_t count = 0;
                bool equipped = false;
                std::size_t stacks = 0;
                for (auto* stack = entry.stackData.get(); stack && ++stacks <= kMaxStacks; stack = stack->nextStack.get()) {
                    count += stack->GetCount();
                    equipped = equipped || stack->IsEquipped();
                }
                if (count == 0) continue;
                auto name = NameOf(entry.object, nullptr);
                if (name.empty()) continue;
                a_out.push_back({ std::move(name), {}, static_cast<std::uint32_t>(std::min<std::uint64_t>(count, UINT32_MAX)), equipped, entry.object->GetFormID(), 0, {} });
            }
            std::sort(a_out.begin(), a_out.end(), [](const Item& a, const Item& b) { return a.name == b.name ? a.form < b.form : a.name < b.name; });
        }

        // The stack of a_item now, by its form, its name and, of those, the equipped one first; and its instance. Under the inventory's
        // lock, which the equip manager mustn't be called under.
        struct Found
        {
            RE::TESBoundObject*                       object = nullptr;
            std::uint32_t                             stack = 0;
            bool                                      equipped = false;
            RE::BSTSmartPointer<RE::TBO_InstanceData> instance;
        };
        std::optional<Found> FindStack(const Item& a_item, bool a_byName)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* object = RE::TESForm::GetFormByID<RE::TESBoundObject>(a_item.form);
            if (!player || !player->inventoryList || !object) return std::nullopt;
            std::optional<Found> out;
            const RE::BSAutoReadLock lock{ player->inventoryList->rwLock };
            for (auto& entry : player->inventoryList->data) {
                if (entry.object != object) continue;
                std::uint32_t index = 0;
                for (auto* stack = entry.stackData.get(); stack && index < kMaxStacks; stack = stack->nextStack.get(), ++index) {
                    if (!stack->GetCount()) continue;
                    if (a_byName && NameOf(object, stack) != a_item.name) continue;
                    if (out && (out->equipped || !stack->IsEquipped())) continue;
                    out = Found{ object, index, stack->IsEquipped(), {} };
                    if (stack->extra)
                        if (const auto* extra = stack->extra->GetByType<RE::ExtraInstanceData>()) out->instance = extra->data;
                }
                break;
            }
            return out;
        }

        // Weapons and armour: equip it, or take it off if it's on (PALM's toggleEquipment, without ROCK).
        std::string Toggle(const Item& a_item)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* manager = RE::ActorEquipManager::GetSingleton();
            const auto found = FindStack(a_item, true);
            if (!player || !manager) return "Equipping isn't available";
            if (!found) return a_item.name + " isn't carried now";
            const RE::BGSObjectInstance instance(found->object, found->instance.get());
            // What these answer isn't whether it happened: an unequip answered false and the 10mm was off (qk5), as PALM found for
            // ROCK's. The wheel's next reading, lit or not, says.
            const bool answered = found->equipped
                ? manager->UnequipObject(player, &instance, 1, nullptr, found->stack, false, false, true, true, nullptr)
                : manager->EquipObject(player, instance, found->stack, 1, nullptr, false, false, true, true, false);
            REX::INFO("quick: {} {:08X} stack {} '{}' (answered {})", found->equipped ? "unequip" : "equip", a_item.form, found->stack, a_item.name, answered);
            return {};
        }

        // Aid, food and grenades: use it, or take the grenade in hand (PALM's useInventoryItem).
        std::string Use(const Item& a_item)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* manager = RE::ActorEquipManager::GetSingleton();
            const auto found = FindStack(a_item, false);
            if (!player || !manager) return "Using things isn't available";
            if (!found) return a_item.name + " isn't carried now";
            const RE::BGSObjectInstance instance(found->object, found->instance.get());
            // Not applied now, so its answer isn't whether it was used: a Stimpak used this way answered false and was used (qk2). The
            // count read again says.
            const bool answered = manager->EquipObject(player, instance, found->stack, 1, nullptr, false, false, true, false, false);
            REX::INFO("quick: use {:08X} stack {} '{}' (answered {})", a_item.form, found->stack, a_item.name, answered);
            return {};
        }

        // ---- Favourites: the game's quick keys ----

        // Each quick key's stack: the one whose favourite extra holds that key, in the wheel's order (kFavouriteAt). An empty key is an
        // item with no name and its index, so it keeps its place.
        void ReadFavourites(std::vector<Item>& a_out)
        {
            a_out.assign(kFavourites, Item{});
            for (int s = 0; s < kFavourites; ++s) a_out[s].key = std::to_string(kFavouriteAt[s]);
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !player->inventoryList) return;
            const RE::BSAutoReadLock lock{ player->inventoryList->rwLock };
            for (auto& entry : player->inventoryList->data) {
                std::uint32_t index = 0;
                for (auto* stack = entry.stackData.get(); stack && index < kMaxStacks; stack = stack->nextStack.get(), ++index) {
                    const auto* fav = stack->extra ? stack->extra->GetByType<RE::ExtraFavorite>() : nullptr;
                    if (!fav || !stack->GetCount()) continue;
                    const int sector = FavouriteSector(fav->quickkeyIndex);
                    if (sector < 0 || a_out[sector].form) continue;
                    auto& item = a_out[sector];
                    item.name = NameOf(entry.object, stack);
                    item.form = entry.object->GetFormID();
                    item.stack = index;
                    item.active = stack->IsEquipped();
                    std::uint64_t count = 0;   // all of it, as the game's cross counts aid and grenades
                    std::uint32_t counted = 0;
                    for (auto* each = entry.stackData.get(); each && ++counted <= kMaxStacks; each = each->nextStack.get()) count += each->GetCount();
                    item.count = KindOf(entry.object) == Kind::Weapons || KindOf(entry.object) == Kind::Armor ? 0 : static_cast<std::uint32_t>(std::min<std::uint64_t>(count, UINT32_MAX));
                    item.detail = FavouriteName(fav->quickkeyIndex);
                }
            }
        }

        // ---- [Quick] bFavouriteWheel: the Pip-Boy's favouriting on the wheel ----

        // The inventory page shows its cross by giving it the stage's focus (Pipboy_InvPage.ShowHotkeys: stage.focus =
        // _FavoritesMenu.Cross_mc), in the game's SWF and FallUI's alike; the cross's index is the quick key's (FS_LEFT_3 0 to
        // FS_DOWN_3 11, as FAVORITE_SLOT). The page passes its events on to the cross while it shows: "QuickkeyN" picks key N - 1
        // and presses it, which favourites the list's item there ("SetQuickkey") and hides the cross 0.45 s later; "Cancel" hides it.
        enum class Assign { kIdle, kOpen, kDone };   // no cross; the wheel open over it; the wheel gone and the cross not yet
        std::atomic<Assign> g_assign{ Assign::kIdle };   // the render thread's
        std::atomic<bool>   g_crossShown{ false };       // the UI thread's last look
        std::atomic<int>    g_assignKey{ -1 };           // a key picked on the wheel, for the UI thread to send
        std::atomic<bool>   g_assignChose{ false };      // the wheel closed on a pick, not Cancel
        std::atomic<bool>   g_assignCancel{ false };     // the UI thread to send Cancel
        std::atomic<bool>   g_looking{ false };
        std::chrono::steady_clock::time_point g_lookAt{};

        std::atomic<bool>   g_everHid{ false };      // a cross was hidden: keep looking, to give the next one back if the setting goes off

        // On the UI thread: is the cross up, and what's queued for it. While it's up, each look hides it (its menu's alpha 0) as the
        // wheel takes its place, or shows it with the setting off; nothing of the movie is kept between looks, as it may go meanwhile.
        void LookAtCross(bool a_hide)
        {
            using GV = Scaleform::GFx::Value;
            auto* ui = RE::UI::GetSingleton();
            auto menu = menus::Get(ui, RE::BSFixedString("PipboyMenu"));
            auto* movie = menu ? menu->uiMovie.get() : nullptr;
            GV root, stage, focus, page, holder;
            if (movie && movie->GetVariable(&root, "root") && root.IsObject() && root.GetMember("stage", &stage) && stage.IsObject() &&
                stage.GetMember("focus", &focus) && focus.IsObject()) {
                GV name;
                if (focus.GetMember("name", &name) && name.IsString() && std::string_view(name.GetString()) == "Cross_mc") {
                    focus.GetMember("parent", &holder);
                    GV at = focus;
                    for (int up = 0; up < 6; ++up) {   // the cross, its menu, the modal fade rectangle, the page
                        GV parent, list;
                        if (!at.GetMember("parent", &parent) || !parent.IsObject()) break;
                        if (parent.GetMember("List_mc", &list) && list.IsObject()) { page = parent; break; }
                        at = parent;
                    }
                }
            }
            const bool shown = page.IsObject();
            if (shown && holder.IsObject()) {
                holder.SetMember("alpha", GV(a_hide ? 0.0 : 1.0));
                if (a_hide) g_everHid = true;
            }
            if (const int key = g_assignKey.exchange(-1); key >= 0 && shown) {
                const std::string event = "Quickkey" + std::to_string(key + 1);
                GV args[2]{ GV(event.c_str()), GV(false) };
                page.Invoke("ProcessUserEvent", nullptr, args, 2);
                REX::INFO("quick: the Pip-Boy's item favourited as {} ({})", FavouriteName(key), event);
            }
            if (g_assignCancel.exchange(false) && shown) {
                GV args[2]{ GV("Cancel"), GV(false) };
                page.Invoke("ProcessUserEvent", nullptr, args, 2);
                if (GetSettings().quickLog) REX::INFO("quick: the Pip-Boy's favourites cross cancelled");
            }
            if (shown != g_crossShown.exchange(shown) && GetSettings().quickLog) REX::INFO("quick: the Pip-Boy's favourites cross {}", shown ? "up" : "gone");
        }

        // The game's own use of a quick key, as its cross does it: a weapon drawn, armour put on, aid used, a grenade readied.
        std::string ChooseFavourite(const Item& a_item)
        {
            auto* manager = RE::FavoritesManager::GetSingleton();
            const int index = a_item.key.empty() ? -1 : std::atoi(a_item.key.c_str());
            if (!manager || index < 0 || index >= kFavourites) return "Favourites aren't available";
            if (!a_item.form) return FavouriteName(index) + " has nothing in it: favourite something in the Pip-Boy";
            const bool used = manager->UseQuickkeyItem(static_cast<std::uint32_t>(index));
            REX::INFO("quick: favourite {} ({}) '{}' used (answered {})", index, FavouriteName(index), a_item.name, used);
            return {};
        }

        // ---- Ammo ----

        // The gun in the hand and the ammo it fires now. The equip index the game's fire and reload paths pass: 0x1430f9f80, as
        // Reload.cpp has it.
        using equipped::GunIndex;
        RE::TESObjectWEAP* GunInHand(RE::PlayerCharacter* a_player) { return equipped::InHand(a_player).form; }

        std::string g_ammoBy;   // which switcher has the section now; main thread only

        // The first switcher, in the order below, that takes a_gun: its options into a_out (a patch's with how many are carried), its id
        // into a_by, and whether it's a patch's into a_patch. False with none.
        bool SwitcherOptions(RE::TESObjectWEAP* gun, std::vector<Item>& a_out, std::string& a_by, bool& a_patch)
        {
            {
                std::vector<AmmoSwitcher> switchers;
                {
                    std::scoped_lock l(g_registryMutex);
                    switchers = g_switchers;
                }
                // The patches' switchers sAmmoSwitchers doesn't name first, in the order they came, then those it names in its order.
                std::vector<std::string> order;
                const auto named = SectionsOf(GetSettings().quickAmmoSwitchers, [&] {
                    std::vector<std::string_view> ids;
                    for (const auto& s : switchers) ids.emplace_back(s.id);
                    return ids;
                }());
                for (const auto& s : switchers)
                    if (s.patch && std::find(named.begin(), named.end(), s.id) == named.end()) order.push_back(s.id);
                for (const auto& id : named) order.emplace_back(id);
                for (const auto& id : order) {
                    const auto at = std::find_if(switchers.begin(), switchers.end(), [&](const AmmoSwitcher& s) { return s.id == id; });
                    if (at == switchers.end() || !at->options || (at->off && at->off())) continue;
                    std::vector<Item> options;
                    if (at->options(gun->GetFormID(), options)) {
                        // A patch names its ammo; how many you carry is NGVR's to count.
                        if (at->patch)
                            for (auto& item : options)
                                if (item.form) item.count = CountOf(RE::TESForm::GetFormByID(item.form));
                        a_by = at->id;
                        a_patch = at->patch;
                        a_out = std::move(options);
                        return true;
                    }
                }
            }
            return false;
        }

        void ReadAmmo(std::vector<Item>& a_out)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* gun = GunInHand(player);
            g_ammoBy.clear();
            std::vector<Item> options;
            bool patch = false;
            if (gun && SwitcherOptions(gun, options, g_ammoBy, patch)) {
                // Those you carry none of are left out unless bAmmoNoneCarried (the one loaded now stays), for a patch's.
                if (patch && !GetSettings().quickAmmoNoneCarried) std::erase_if(options, [](const Item& i) { return i.form && i.count == 0 && !i.active; });
                a_out = std::move(options);
                return;
            }
            // No switcher has this gun: the ammo carried, the gun's own lit.
            ReadKind(Kind::Ammo, a_out);
            const auto* now = player && gun ? player->GetCurrentAmmo(GunIndex()) : nullptr;
            for (auto& item : a_out) {
                item.active = now && item.form == now->GetFormID();
                item.key = "carried";
            }
        }

        std::string ChooseAmmo(const Item& a_item)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* gun = GunInHand(player);
            if (a_item.key == "carried") return gun ? "Nothing here switches this gun's ammo ([Quick] sAmmoSwitchers)" : "Draw a gun to switch its ammo";
            if (!gun) return "Draw a gun to switch its ammo";
            std::vector<AmmoSwitcher> switchers;
            {
                std::scoped_lock l(g_registryMutex);
                switchers = g_switchers;
            }
            for (const auto& s : switchers)
                if (s.id == g_ammoBy && s.choose) return s.choose(gun->GetFormID(), a_item);
            return "That ammo switcher has gone";
        }

        // ---- The Items switcher: a mod's own aid items that switch the gun's ammo, Loads of Ammo's from NGVR-LoadsOfAmmo.dll ----

        bool ItemsOptions(std::uint32_t, std::vector<Item>& a_out)
        {
            const auto items = AmmoItems();
            if (items.empty()) return false;
            auto* player = RE::PlayerCharacter::GetSingleton();
            const auto* now = player ? player->GetCurrentAmmo(GunIndex()) : nullptr;
            a_out.push_back({ now ? std::string(RE::TESFullName::GetFullName(*now, false)) : std::string("No ammo"), "in the gun", now ? CountOf(now) : 0, true, now ? now->GetFormID() : 0, 0, "now" });
            for (auto* item : items) {
                std::string name(RE::TESFullName::GetFullName(*item, false));
                if (name.size() > 2 && name.front() == '[' && name.back() == ']') name = name.substr(1, name.size() - 2);   // "[Ammunition - Next Type]"
                const auto count = CountOf(item);
                a_out.push_back({ std::move(name), count ? std::string{} : std::string("none carried"), count, false, item->GetFormID(), 0, "item" });
            }
            return true;
        }

        std::string ItemsChoose(std::uint32_t, const Item& a_item)
        {
            if (a_item.key != "item") return {};   // the gun's ammo now: nothing to do
            if (CountOf(RE::TESForm::GetFormByID(a_item.form)) == 0) return a_item.name + ": none carried";
            return Use(a_item);
        }

        // ---- Workshop: into and out of workshop mode, and the [Workshop] switches ----

        struct Switch
        {
            const char* key;
            const char* name;
            bool Settings::*value;
        };
        constexpr Switch kSwitches[]{ { "bPlaceInRed", "Place in red", &Settings::workshopPlaceInRed }, { "bGridSnap", "Grid snap", &Settings::workshopGridSnap },
            { "bObjectSnap", "Object snap", &Settings::workshopObjectSnap }, { "bGroundSnap", "Ground snap", &Settings::workshopGroundSnap },
            { "bOutlines", "Outlines", &Settings::workshopOutlines }, { "bRotateFine", "Fine turning", &Settings::workshopRotateFine },
            { "bNudge", "Nudge mode", &Settings::workshopNudge } };

        void ReadWorkshop(std::vector<Item>& a_out)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (workshop::InMode()) {
                a_out.push_back({ "Leave workshop", {}, 0, false, 0, 0, "leave" });
            } else {
                // The game's own search for the workshop to enter: Address Library 2194970, 0x140385720 in 1.11.240, as the disassembly
                // found it (docs/BASE-BUILDING.md).
                auto* near = player ? RE::Workshop::FindNearestValidWorkshop(*player) : nullptr;
                if (near) a_out.push_back({ "Enter workshop", {}, 0, false, near->GetFormID(), 0, "enter" });
                else a_out.push_back({ "No workshop near", {}, 0, false, 0, 0, "none" });
            }
            const auto& s = GetSettings();
            for (const auto& w : kSwitches) a_out.push_back({ w.name, {}, 0, s.*(w.value), 0, 0, std::string("Workshop.") + w.key });
        }

        std::string ChooseWorkshop(const Item& a_item)
        {
            if (a_item.key == "leave") {
                // Address Library 2195135, 0x140396770: it only asks, setting the two flags the workshop's update acts on.
                RE::Workshop::RequestExitWorkshop(false);
                return {};
            }
            if (a_item.key == "enter") {
                auto* player = RE::PlayerCharacter::GetSingleton();
                auto* near = player ? RE::Workshop::FindNearestValidWorkshop(*player) : nullptr;
                if (!near) return "No workshop near";
                REX::INFO("quick: entering workshop mode at {:08X}", near->GetFormID());
                RE::Workshop::StartWorkshop(near);   // Address Library 2195134, 0x1403960a0, as the console's StartWorkshop
                return {};
            }
            if (a_item.key == "none") return "No workshop near";
            if (a_item.key.rfind("Workshop.", 0) == 0) ApplySetting("Workshop", a_item.key.substr(9), a_item.active ? "0" : "1");
            // [Workshop] bNudgeOnClosesWheel: nudge mode switched on, the wheel goes, the hands free to take something (the user's play
            // test, 2026-11-19, item 7).
            if (a_item.key == "Workshop.bNudge" && !a_item.active && GetSettings().workshopNudgeOnClosesWheel) menu::CloseQuick("nudge mode on ([Workshop] bNudgeOnClosesWheel)");
            return {};
        }

        // ---- Nudge ([Workshop] bNudge, sNudgeButtons; Workshop.h Nudge) ----
        //
        // A nudge button as the wheel shows it, with what it does now under its name.
        Item NudgeItem(const std::string& a_name)
        {
            const auto& s = GetSettings();
            const auto move = workshop::NudgeStep(s.workshopNudgeSteps, workshop::kNudgeStepsDefault, s.workshopNudgeStep);
            const auto turn = workshop::NudgeStep(s.workshopNudgeTurnSteps, workshop::kNudgeTurnStepsDefault, s.workshopNudgeTurnStep);
            constexpr std::uint32_t kAxis[3]{ IM_COL32(255, 110, 100, 255), IM_COL32(110, 240, 120, 255), IM_COL32(120, 170, 255, 255) };
            Item item{ workshop::NudgeButtonLabel(a_name), {}, 0, false, 0, 0, a_name };
            using K = workshop::NudgeAction::Kind;
            if (const auto action = workshop::NudgeActionOf(a_name)) {
                switch (action->kind) {
                case K::Move: item.detail = std::format("{} {}", move, s.workshopNudgeFrame); item.tint = kAxis[action->axis]; break;
                case K::Turn: item.detail = std::format("{} deg", turn); item.tint = kAxis[action->axis]; break;   // pitch about X, roll about Y, yaw about Z
                case K::Step: item.detail = std::format("{} units", move); break;
                case K::TurnStep: item.detail = std::format("{} deg", turn); break;
                case K::Frame: item.detail = s.workshopNudgeFrame; break;
                case K::Drop: break;
                }
            }
            return item;
        }

        // [Workshop] sNudgeRingButtons: the nudge buttons on the middle ring, each its own button section "Nudge.<name>" after Nudge (the
        // user, 2026-11-17: the frame was on the third page). Only names sNudgeButtons has.
        std::vector<std::string> RingButtons()
        {
            const auto& s = GetSettings();
            const auto all = workshop::NudgeButtons(s.workshopNudgeButtons);
            std::vector<std::string> out;
            for (const auto& name : workshop::NudgeButtons(s.workshopNudgeRingButtons))
                if (std::find(all.begin(), all.end(), name) != all.end()) out.push_back(name);
            return s.workshopNudgeRingButtons.empty() ? std::vector<std::string>{} : out;
        }

        // The buttons while something's held in nudge mode, each with what it does now; otherwise nudge mode's switch.
        void ReadNudge(std::vector<Item>& a_out)
        {
            const auto& s = GetSettings();
            if (!workshop::Nudging()) {
                a_out.push_back({ "Nudge mode", s.workshopNudge ? "take something to nudge" : "", 0, s.workshopNudge, 0, 0, "Workshop.bNudge" });
                return;
            }
            const auto ring = RingButtons();
            for (const auto& name : workshop::NudgeButtons(s.workshopNudgeButtons))
                if (std::find(ring.begin(), ring.end(), name) == ring.end()) a_out.push_back(NudgeItem(name));
        }

        std::string ChooseNudge(const Item& a_item)
        {
            if (a_item.key == "Workshop.bNudge") return ChooseWorkshop(a_item);
            if (a_item.key == "place") {
                // The game puts it down on its own Accept: the wheel closes, and A is pressed once the pad's free (Input.cpp).
                menu::CloseQuick("Place");
                workshop::AskPlace();
                return {};
            }
            workshop::Nudge(a_item.key);
            return {};
        }

        bool KeepsOpen(const std::string& a_section)
        {
            std::scoped_lock l(g_registryMutex);
            for (const auto& s : g_sections) if (s.id == a_section) return s.keepOpen;
            return false;
        }

        // ---- Drawing ----

        constexpr ImU32 kFill = IM_COL32(16, 28, 20, 215), kFillHover = IM_COL32(40, 96, 60, 235), kFillOn = IM_COL32(28, 70, 44, 230);
        constexpr ImU32 kEdge = IM_COL32(70, 160, 100, 255), kEdgeOn = IM_COL32(140, 255, 170, 255);
        constexpr ImU32 kText = IM_COL32(190, 255, 205, 255), kTextDim = IM_COL32(120, 180, 135, 255);
        constexpr ImU32 kCancelFill = IM_COL32(60, 22, 22, 220), kCancelHover = IM_COL32(120, 40, 40, 240);

        // An annular sector of the wheel: sector a_index of a_count from a_inner to a_outer, fractions of a_side, gaps at its edges.
        // a_glass, if not 0, is filled under it first ([Quick] fSegmentGap's sheet under each part).
        void Sector(ImDrawList* a_dl, ImVec2 a_c, float a_side, float a_inner, float a_outer, int a_index, int a_count, ImU32 a_fill, ImU32 a_edge, float a_edgeWidth,
                    ImU32 a_glass = 0)
        {
            const float step = 2 * math::kPi / static_cast<float>(a_count);
            const float mid = -math::kPi / 2 + static_cast<float>(a_index) * step;
            const int   n = std::max(8, static_cast<int>(48.0f / static_cast<float>(a_count)));
            const float ri = a_inner * a_side, ro = a_outer * a_side;
            // [Quick] fSegmentGap: each edge a_gap/2 from the spoke, parallel to it, so the gap is as wide in as out, as the rings' gaps
            // (the user's play test, 2026-11-19, item 4). At radius r that's asin(gap/2 / r) of angle. 0: kGap of the part's angle.
            const float gapHalf = GetSettings().quickSegmentGap * a_side / 2;
            const auto edges = [&](float a_r) {
                if (a_count == 1) return std::pair{ mid - math::kPi, mid + math::kPi };
                if (gapHalf <= 0) return std::pair{ mid - step * (0.5f - kGap), mid + step * (0.5f - kGap) };
                const float h = std::max(0.0f, step / 2 - std::asin(std::min(1.0f, gapHalf / a_r)));
                return std::pair{ mid - h, mid + h };
            };
            const auto [a0, a1] = edges(ro);
            const auto [b0, b1] = edges(ri);
            if (a_glass && a_count > 1) {
                a_dl->PathArcTo(a_c, ro, a0, a1, n);
                a_dl->PathArcTo(a_c, ri, b1, b0, n);
                a_dl->PathFillConcave(a_glass);
            } else if (a_glass) {
                a_dl->AddCircle(a_c, (ri + ro) / 2, a_glass, 96, ro - ri);
            }
            // [Quick] bWholeParts: the part filled as one shape. As n quads each got its own anti-aliased edge, so where two met the
            // fringes left a faint line from the middle out, a fan of them in each part, plainest on the lit one (the user's F10 of 18
            // November 18:25, item 5).
            if (GetSettings().quickWholeParts) {
                if (a_count == 1) {
                    a_dl->AddCircle(a_c, (ri + ro) / 2, a_fill, 96, ro - ri);   // the whole ring: one stroke round it
                } else {
                    a_dl->PathArcTo(a_c, ro, a0, a1, n);
                    a_dl->PathArcTo(a_c, ri, b1, b0, n);
                    a_dl->PathFillConcave(a_fill);
                }
            }
            for (int k = 0; k < n && !GetSettings().quickWholeParts; ++k) {
                const float f0 = static_cast<float>(k) / static_cast<float>(n), f1 = static_cast<float>(k + 1) / static_cast<float>(n);
                const float t0 = a0 + (a1 - a0) * f0, t1 = a0 + (a1 - a0) * f1, u0 = b0 + (b1 - b0) * f0, u1 = b0 + (b1 - b0) * f1;
                const ImVec2 o0{ a_c.x + std::cos(t0) * ro, a_c.y + std::sin(t0) * ro }, o1{ a_c.x + std::cos(t1) * ro, a_c.y + std::sin(t1) * ro };
                const ImVec2 i0{ a_c.x + std::cos(u0) * ri, a_c.y + std::sin(u0) * ri }, i1{ a_c.x + std::cos(u1) * ri, a_c.y + std::sin(u1) * ri };
                a_dl->AddQuadFilled(o0, o1, i1, i0, a_fill);
            }
            a_dl->PathArcTo(a_c, ro, a0, a1, n);
            a_dl->PathArcTo(a_c, ri, b1, b0, n);
            a_dl->PathStroke(a_edge, a_count == 1 ? 0 : ImDrawFlags_Closed, a_edgeWidth);
        }

        // Text centred on a_at, in one line or two, made smaller to fit a_width if it must.
        void Label(ImDrawList* a_dl, ImVec2 a_at, float a_width, float a_size, std::string_view a_text, ImU32 a_colour)
        {
            ImFont* font = menu::QuickFont();
            const auto width = [&](std::string_view t, float size) { return font->CalcTextSizeA(size, FLT_MAX, 0, t.data(), t.data() + t.size()).x; };
            std::vector<std::string_view> lines{ a_text };
            if (width(a_text, a_size) > a_width) {
                std::size_t best = std::string_view::npos;
                float bestWidth = FLT_MAX;
                for (std::size_t i = 0; i < a_text.size(); ++i) {
                    if (a_text[i] != ' ') continue;
                    const float w = std::max(width(a_text.substr(0, i), a_size), width(a_text.substr(i + 1), a_size));
                    if (w < bestWidth) { bestWidth = w; best = i; }
                }
                if (best != std::string_view::npos) lines = { a_text.substr(0, best), a_text.substr(best + 1) };
            }
            float size = a_size, widest = 0;
            for (const auto line : lines) widest = std::max(widest, width(line, size));
            if (widest > a_width) size = std::max(a_size * 0.55f, a_size * a_width / widest);
            const float height = size * static_cast<float>(lines.size());
            float y = a_at.y - height / 2;
            for (const auto line : lines) {
                const float w = width(line, size);
                a_dl->AddText(font, size, ImVec2(a_at.x - w / 2, y), a_colour, line.data(), line.data() + line.size());
                y += size;
            }
        }

        Place PlaceAt(math::Vec3 a_middle)
        {
            const float u = 0.5f + a_middle.x, v = 0.5f + a_middle.y;
            return { u - 0.01f, v - 0.01f, u + 0.01f, v + 0.01f };
        }
    }

    void Add(Section a_section)
    {
        std::scoped_lock l(g_registryMutex);
        const auto at = std::find_if(g_sections.begin(), g_sections.end(), [&](const Section& s) { return s.id == a_section.id; });
        if (at != g_sections.end()) *at = std::move(a_section);
        else g_sections.push_back(std::move(a_section));
    }

    void AddAmmoSwitcher(AmmoSwitcher a_switcher)
    {
        std::scoped_lock l(g_registryMutex);
        const auto at = std::find_if(g_switchers.begin(), g_switchers.end(), [&](const AmmoSwitcher& s) { return s.id == a_switcher.id; });
        if (at != g_switchers.end()) *at = std::move(a_switcher);
        else g_switchers.push_back(std::move(a_switcher));
    }

    std::vector<Item> AmmoKindsFor(RE::TESObjectWEAP* a_gun)
    {
        std::vector<Item> out;
        std::string by;
        bool patch = false;
        if (a_gun) SwitcherOptions(a_gun, out, by, patch);
        std::erase_if(out, [](const Item& i) { return !i.form; });
        return out;
    }

    void Start()
    {
        {
            std::scoped_lock l(g_registryMutex);
            if (g_started) return;
            g_started = true;
        }
        Add({ "Favourites", "Favourites", ReadFavourites, ChooseFavourite, false, kFavourites, true });
        Add({ "Weapons", "Weapons", [](std::vector<Item>& a_out) { ReadKind(Kind::Weapons, a_out); }, Toggle });
        Add({ "Grenades", "Grenades", [](std::vector<Item>& a_out) { ReadKind(Kind::Grenades, a_out); }, Use });
        Add({ "Aid", "Aid", [](std::vector<Item>& a_out) { ReadKind(Kind::Aid, a_out); }, Use });
        Add({ "Food", "Food", [](std::vector<Item>& a_out) { ReadKind(Kind::Food, a_out); }, Use });
        Add({ "Armor", "Apparel", [](std::vector<Item>& a_out) { ReadKind(Kind::Armor, a_out); }, Toggle });
        Add({ "Ammo", "Ammo", ReadAmmo, ChooseAmmo });
        Add({ "Workshop", "Workshop", ReadWorkshop, ChooseWorkshop });
        Add({ "Nudge", "Nudge", ReadNudge, ChooseNudge, true });
        AddAmmoSwitcher({ "Items", ItemsOptions, ItemsChoose });
    }

    void Opened()
    {
        Start();
        const auto ring = RingButtons();
        for (const auto& name : ring)
            Add({ "Nudge." + name, workshop::NudgeButtonLabel(name), [name](std::vector<Item>& a_out) { a_out.push_back(NudgeItem(name)); }, ChooseNudge, true, 0, false, true });
        std::vector<std::string_view> known;
        std::vector<std::string>      order;
        {
            std::scoped_lock l(g_registryMutex);
            for (const auto& s : g_sections) known.emplace_back(s.id);
            order = SectionsOf(workshop::InMode() ? GetSettings().quickWorkshopSections : GetSettings().quickSections, known);
            std::string prefer;
            {
                std::scoped_lock p(g_preferMutex);
                prefer.swap(g_prefer);
            }
            if (!prefer.empty() && std::find(known.begin(), known.end(), prefer) != known.end()) {
                if (std::find(order.begin(), order.end(), prefer) == order.end()) order.push_back(prefer);
                if (g_section != prefer) { g_section = prefer; g_page = 0; }
            }
            if (Assigning()) { order = { std::string("Favourites") }; g_section = order.front(); g_page = 0; }   // the key to give the Pip-Boy's item
            // [Workshop] sNudgeRingButtons: each after Nudge, wherever Nudge is.
            if (auto nudge = std::find(order.begin(), order.end(), std::string("Nudge")); nudge != order.end()) {
                auto at = nudge + 1;
                for (const auto& name : ring) at = order.insert(at, "Nudge." + name) + 1;
            }
            g_order = order;
        }
        if (std::find(order.begin(), order.end(), g_section) == order.end()) { g_section = order.empty() ? std::string{} : order.front(); g_page = 0; }
        {
            std::scoped_lock l(g_shownMutex);
            g_shown.clear();
        }
        g_readAt = {};
        if (Assigning()) REX::INFO("quick: open over the Pip-Boy's favourites cross, on Favourites alone");
        else REX::INFO("quick: open{}, sections {}", workshop::InMode() ? " in workshop mode" : "", workshop::InMode() ? GetSettings().quickWorkshopSections : GetSettings().quickSections);
    }

    Wheel Build(float a_side, std::optional<std::pair<float, float>> a_at, bool a_click)
    {
        Wheel out;
        const auto now = std::chrono::steady_clock::now();
        if (g_choosing == 0 && now >= g_readAt) {   // twice a second while it's open, and at once after a choice
            AskForReading();
            g_readAt = now + std::chrono::milliseconds(500);
        }
        std::vector<Shown> shown;
        {
            std::scoped_lock l(g_shownMutex);
            shown = g_shown;
        }
        std::vector<std::string> order;
        {
            std::scoped_lock l(g_registryMutex);
            order = g_order;
        }
        const int sections = static_cast<int>(order.size());
        int active = -1;
        for (int i = 0; i < sections; ++i) if (order[i] == g_section) active = i;
        const Shown* current = nullptr;
        for (const auto& s : shown) if (s.id == g_section) current = &s;
        const int total = current ? static_cast<int>(current->items.size()) : 0;
        // Eight, as PALM has, so a thing keeps its place; a section of fixed slots (the favourites' twelve) has its own, all on show.
        const bool fixed = current && current->fixed;
        const int slots = current && current->slots > 0 ? current->slots : kSlots;
        const Page page = fixed ? Page{ 0, std::min(total, slots), false } : PageOf(total, g_page, slots);
        // [Quick] bFavouriteWheel: a pick gives that key to the Pip-Boy's item, empty or not, and the wheel goes.
        const bool assigning = Assigning() && fixed;
        const auto assign = [&](const Item& a_item) {
            g_assignKey = std::atoi(a_item.key.c_str());
            g_assignChose = true;
            out.close = true;
        };

        const Colours look = Look();
        const bool hud = GetSettings().quickHudStyle;   // its pick has black words; NGVR's green keeps its own
        Hit hit;
        if (a_at) hit = HitWheel(a_at->first - 0.5f, a_at->second - 0.5f, sections, slots);

        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        const ImVec2 c{ a_side / 2, a_side / 2 };
        const float size = ImGui::GetFontSize();

        // [Quick] fSegmentGap with bHudStyleGlassPerRing: the sheet under each part, not each ring.
        const ImU32 partGlass = look.glass && GetSettings().quickHudGlassPerRing && GetSettings().quickSegmentGap > 0 ? look.glass : 0;
        if (look.glass) {   // [Quick] bHudStyleOneGlass
            if (GetSettings().quickHudGlassPerRing) {
                // [Quick] bHudStyleGlassPerRing: one disc left the gaps between the rings dark too, one big circle (the user, 2026-11-17,
                // item 9). A sheet per ring: the spokes within a ring stay filled, the gaps between rings clear. With fSegmentGap, a sheet
                // per part instead, under each in Sector, so the spokes are clear gaps too (2026-11-19, item 4).
                dl->AddCircleFilled(c, kCancel * a_side, look.glass, 48);
                const auto ring = [&](float a_in, float a_out) { dl->AddCircle(c, (a_in + a_out) / 2 * a_side, look.glass, 96, (a_out - a_in) * a_side); };
                if (partGlass == 0) {
                    ring(kSectionsInner, kSectionsOuter);
                    ring(kItemsInner, kItemsOuter);
                }
            } else {
                dl->AddCircleFilled(c, kItemsOuter * a_side, look.glass, 96);
            }
        }
        // Cancel in the middle.
        dl->AddCircleFilled(c, kCancel * a_side, hit.cancel ? look.cancelHover : look.cancelFill, 48);
        dl->AddCircle(c, kCancel * a_side, look.edge, 48, 2);
        Label(dl, c, kCancel * a_side * 1.6f, size, "Cancel", hit.cancel && hud ? look.textHover : look.text);
        out.places.push_back({ "Cancel", PlaceAt({}) });
        if (hit.cancel) out.hovered = "Cancel";

        // The sections round it.
        const float sectionMiddle = (kSectionsInner + kSectionsOuter) / 2;
        for (int i = 0; i < sections; ++i) {
            const Shown* sec = nullptr;
            for (const auto& s : shown) if (s.id == order[i]) sec = &s;
            // [Workshop] sNudgeRingButtons: a button among the sections, its one item's name and what it does now.
            const Item* button = sec && sec->button && !sec->items.empty() ? &sec->items.front() : nullptr;
            const bool on = i == active, over = hit.section == i;
            Sector(dl, c, a_side, kSectionsInner, kSectionsOuter, i, sections, over ? look.fillHover : on ? look.fillOn : look.fill, on ? look.edgeOn : look.edge, on ? 3.0f : 1.5f, partGlass);
            const std::string name = sec ? sec->name : order[i];
            const auto m = SectorMiddle(i, sections, sectionMiddle);
            const float arc = 2 * math::kPi * sectionMiddle * a_side / static_cast<float>(sections);
            const float wide = std::min(arc * 0.85f, (kSectionsOuter - kSectionsInner) * a_side * 1.9f);
            const ImVec2 at{ c.x + m.x * a_side, c.y + m.y * a_side };
            if (button && !button->detail.empty()) {
                Label(dl, ImVec2(at.x, at.y - size * 0.3f), wide, size * 0.8f, name, over && hud ? look.textHover : look.text);
                Label(dl, ImVec2(at.x, at.y + size * 0.5f), wide, size * 0.6f, button->detail, over && hud ? look.textHover : look.textDim);
            } else {
                Label(dl, at, wide, size * 0.8f, name, over && hud ? look.textHover : on || button ? look.text : look.textDim);
            }
            out.places.push_back({ name, PlaceAt(m) });
            if (over) out.hovered = name;
        }

        // The section's things round those, a page at a time.
        const float itemMiddle = (kItemsInner + kItemsOuter) / 2;
        const float itemArc = 2 * math::kPi * itemMiddle * a_side / static_cast<float>(slots);
        std::map<std::string, int> seen;
        for (int k = 0; k < slots; ++k) {
            const bool more = page.more && k == slots - 1;
            const bool empty = fixed && k < page.count && !current->items[k].form;   // a fixed slot with nothing in it
            if (empty) {
                Sector(dl, c, a_side, kItemsInner, kItemsOuter, k, slots, hit.slot == k && hud ? look.fillHover : look.fill, look.edge, 1.0f, partGlass);
                const auto m = SectorMiddle(k, slots, itemMiddle);
                Label(dl, ImVec2(c.x + m.x * a_side, c.y + m.y * a_side), std::min(itemArc * 0.82f, (kItemsOuter - kItemsInner) * a_side * 2.2f), size * 0.6f,
                      FavouriteName(std::atoi(current->items[k].key.c_str())), hit.slot == k && hud ? look.textHover : look.textDim);
                out.places.push_back({ FavouriteName(std::atoi(current->items[k].key.c_str())), PlaceAt(m) });
                out.places.push_back({ "slot " + std::to_string(k + 1), PlaceAt(m) });   // for tests
                if (hit.slot == k && a_click) {
                    if (assigning) assign(current->items[k]);
                    else Choose(g_section, current->items[k]);   // says it's empty
                }
                continue;
            }
            const bool real = more || k < page.count;
            const Item* item = real && !more ? &current->items[page.first + k] : nullptr;
            const bool over = hit.slot == k && real;
            Sector(dl, c, a_side, kItemsInner, kItemsOuter, k, slots, over ? look.fillHover : item && item->active ? look.fillOn : look.fill, item && item->active ? look.edgeOn : look.edge, item && item->active ? 3.0f : 1.5f, partGlass);
            const auto m = SectorMiddle(k, slots, itemMiddle);
            const ImVec2 at{ c.x + m.x * a_side, c.y + m.y * a_side };
            const float width = std::min(itemArc * 0.82f, (kItemsOuter - kItemsInner) * a_side * 2.2f);
            if (!real) {
                if (k == 0) Label(dl, at, width, size * 0.8f, !current ? "Reading..." : "Nothing", look.textDim);
                continue;
            }
            std::string label;
            if (more) {
                label = "More";
                Label(dl, at, width, size, "More", over && hud ? look.textHover : look.text);
                Label(dl, ImVec2(at.x, at.y + size * 0.9f), width, size * 0.6f, std::to_string((((g_page % PageCount(total, slots)) + PageCount(total, slots)) % PageCount(total, slots)) + 1) + " of " + std::to_string(PageCount(total, slots)), over && hud ? look.textHover : look.textDim);
            } else {
                label = item->name;
                if (const int n = ++seen[label]; n > 1) label += " #" + std::to_string(n);   // two alike: the second's label has its number
                Label(dl, ImVec2(at.x, at.y - (item->count > 1 || !item->detail.empty() ? size * 0.3f : 0)), width, size * 0.85f, item->name, over && hud ? look.textHover : item->tint ? item->tint : item->active ? look.text : look.textDim);
                std::string under = item->detail;
                if (item->count > 1) under = (under.empty() ? "" : under + "  ") + "x " + std::to_string(item->count);
                if (!under.empty()) Label(dl, ImVec2(at.x, at.y + size * 0.6f), width, size * 0.6f, under, over && hud ? look.textHover : look.textDim);
            }
            out.places.push_back({ label, PlaceAt(m) });
            out.places.push_back({ "slot " + std::to_string(k + 1), PlaceAt(m) });   // for tests, whatever's in it: names change with a weapon's mods
            if (over) out.hovered = label;
            if (over && a_click) {
                if (more) {
                    ++g_page;
                    if (GetSettings().quickLog) REX::INFO("quick: page {} of {}", (g_page % PageCount(total, slots)) + 1, PageCount(total, slots));
                } else if (assigning) {
                    assign(*item);
                } else {
                    Choose(g_section, *item);
                    if (GetSettings().quickCloseOnSelect && !KeepsOpen(g_section)) out.close = true;
                }
            }
        }

        if (a_click && hit.cancel) out.close = true;
        if (a_click && hit.section >= 0 && hit.section < sections && order[hit.section] != g_section) {
            const Shown* sec = nullptr;
            for (const auto& s : shown) if (s.id == order[hit.section]) sec = &s;
            if (sec && sec->button) {
                if (!sec->items.empty()) Choose(sec->id, sec->items.front());   // a button: it acts, the section shown stays
            } else {
                g_section = order[hit.section];
                g_page = 0;
                if (GetSettings().quickLog) REX::INFO("quick: section {}", g_section);
            }
        }
        {
            std::scoped_lock l(g_preferMutex);
            g_showing = g_section;
        }
        return out;
    }

    void WatchFavouriting()
    {
        const auto& s = GetSettings();
        const bool on = s.quickFavouriteWheel && s.quickEnabled;
        const auto now = std::chrono::steady_clock::now();
        // Ten looks a second, while it's on or since it last hid a cross (one may need showing again).
        if ((on || g_everHid) && now >= g_lookAt && !g_looking.exchange(true)) {
            g_lookAt = now + std::chrono::milliseconds(100);
            if (auto* task = F4SE::GetTaskInterface()) task->AddUITask([on] { LookAtCross(on); g_looking = false; });
            else g_looking = false;
        }
        const bool shown = on && g_crossShown;
        switch (g_assign.load()) {
        case Assign::kIdle:
            if (!shown || menu::QuickOpen()) break;
            g_assignChose = false;
            g_assign = Assign::kOpen;   // before it opens: Opened shows only Favourites
            Prefer("Favourites");
            menu::OpenQuickOver(s.laserHandAt);
            if (!menu::QuickOpen()) g_assign = Assign::kIdle;   // something else of NGVR's is open: try again
            break;
        case Assign::kOpen:
            if (!shown) {
                g_assign = Assign::kIdle;
                menu::CloseQuick("the Pip-Boy's favourites cross went");
            } else if (!menu::QuickOpen()) {
                if (!g_assignChose) g_assignCancel = true;   // Cancel or B: the cross goes too
                g_assign = Assign::kDone;
            }
            break;
        case Assign::kDone:
            if (!shown) g_assign = Assign::kIdle;
            break;
        }
    }

    bool Assigning() { return g_assign == Assign::kOpen; }

    void OpenFavouritesCross(std::string_view a_why)
    {
        auto* task = F4SE::GetTaskInterface();
        if (!task) return;
        task->AddUITask([why = std::string(a_why)] {
            using GV = Scaleform::GFx::Value;
            const auto num = [](const GV& a) { return gfx::Num(a, -1.0); };
            const auto shows = [](GV& a) { GV v; return !a.GetMember("visible", &v) || !v.IsBoolean() || v.GetBoolean(); };
            auto* ui = RE::UI::GetSingleton();
            auto menu = menus::Get(ui, RE::BSFixedString("PipboyMenu"));
            GV root;
            std::string said = "no inventory page on show";
            bool sent = false;
            // The inventory page: the one with the list, the item card and the components' list (Pipboy_InvPage's own clips), on show.
            std::function<void(GV&, int)> look = [&](GV& a_at, int a_depth) {
                if (sent || !shows(a_at)) return;
                GV list, card, components, count;
                if (a_at.GetMember("List_mc", &list) && list.IsObject() && a_at.GetMember("ItemCard_mc", &card) && card.IsObject() &&
                    a_at.GetMember("ComponentList_mc", &components) && components.IsObject()) {
                    GV picked, focus, stage, name;
                    list.GetMember("selectedIndex", &picked);
                    if (num(picked) < 0) { said = "nothing picked in the inventory's list"; return; }
                    if (a_at.GetMember("stage", &stage) && stage.IsObject() && stage.GetMember("focus", &focus) && focus.IsObject() &&
                        focus.GetMember("name", &name) && name.IsString() && std::string_view(name.GetString()) == "Cross_mc") { said = "the cross is up already"; sent = true; return; }
                    GV args[2]{ GV("RShoulder"), GV(false) }, handled;
                    sent = a_at.Invoke("ProcessUserEvent", &handled, args, 2);
                    said = sent ? std::format("sent the inventory RShoulder for item {} (handled {})", num(picked), handled.IsBoolean() && handled.GetBoolean()) : "the inventory's ProcessUserEvent failed";
                    return;
                }
                if (a_depth > 8 || !a_at.GetMember("numChildren", &count)) return;
                for (int i = 0; i < static_cast<int>(num(count)) && !sent; ++i) {
                    GV child, index(static_cast<double>(i));
                    if (a_at.Invoke("getChildAt", &child, &index, 1) && child.IsObject()) look(child, a_depth + 1);
                }
            };
            if (auto* movie = menu ? menu->uiMovie.get() : nullptr; movie && movie->GetVariable(&root, "root") && root.IsObject()) look(root, 0);
            else said = "the Pip-Boy isn't open";
            REX::INFO("quick: the favourites cross ({}): {}", why, said);
        });
    }

    void Prefer(std::string_view a_section)
    {
        std::scoped_lock l(g_preferMutex);
        g_prefer = a_section;
    }

    bool Showing(std::string_view a_section)
    {
        if (!menu::QuickOpen()) return false;
        std::scoped_lock l(g_preferMutex);
        return g_showing == a_section;
    }

    void DrawLabel(ImDrawList* a_dl, float a_x, float a_y, float a_width, float a_size, std::string_view a_text, std::uint32_t a_colour)
    {
        Label(a_dl, ImVec2(a_x, a_y), a_width, a_size, a_text, a_colour);
    }

    Colours Look()
    {
        const auto& s = GetSettings();
        if (!s.quickHudStyle) return { kFill, kFillHover, kFillOn, kEdge, kEdgeOn, kText, kTextDim, kText, kCancelFill, kCancelHover };
        // As the game's menus: a list's lines and words in the HUD's colour on dark glass, its pick a bar of that colour, black words on it.
        const float* hud = panel::HudShows();
        const auto in = [&](float a_alpha) {
            const auto byte = [](float v) { return static_cast<int>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
            return IM_COL32(byte(hud[0]), byte(hud[1]), byte(hud[2]), byte(a_alpha));
        };
        const int glass = static_cast<int>(s.quickHudBackground * 255.0f + 0.5f);
        const ImU32 black = IM_COL32(0, 0, 0, glass);
        // What's on (the section shown, the thing in use): the glass tinted with a quarter of the colour, as dark, so its words read.
        const auto quarter = [&](int i) { return static_cast<int>(std::clamp(hud[i], 0.0f, 1.0f) * 0.25f * 255.0f + 0.5f); };
        const ImU32 tint = IM_COL32(quarter(0), quarter(1), quarter(2), glass);
        // [Quick] bHudStyleOneGlass: each part on its own glass left the gaps between them clear, light spokes and rings over a bright
        // world (the user's F10 of 23:44:26). One sheet under it all: the parts clear on it, what's on its tint, now over the sheet.
        if (s.quickHudOneGlass) {
            const ImU32 clear = IM_COL32(0, 0, 0, 0);
            const ImU32 onSheet = IM_COL32(quarter(0) * 4 / 3, quarter(1) * 4 / 3, quarter(2) * 4 / 3, glass / 2);
            return { clear, in(0.9f), onSheet, in(0.7f), in(1.0f), in(1.0f), in(0.65f), IM_COL32(0, 0, 0, 255), clear, in(0.9f), black };
        }
        return { black, in(0.9f), tint, in(0.7f), in(1.0f), in(1.0f), in(0.65f), IM_COL32(0, 0, 0, 255), black, in(0.9f) };
    }

    bool SwitchOn(std::string_view a_key)
    {
        const auto& s = GetSettings();
        for (const auto& w : kSwitches)
            if (a_key == w.key) return s.*(w.value);
        return false;
    }
}
