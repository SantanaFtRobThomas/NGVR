# Comments from src/Quick.cpp

Every comment taken out of `src/Quick.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 26**, before `std::mutex                g_registryMutex;`:

The sections and switchers, and which are on the wheel: changed on the render thread as it opens, read on the main thread.

**Line 30**, after `std::vector<std::string>  g_order;`: [Quick] sSections as it opened

**Line 33**, before `struct Shown`:

What the sections read last, on the main thread; drawn on the render thread.

**Line 38**, after `int               slots = 0;`: the section's

**Line 47**, before `std::string g_section;   // the section on show, by id`:

The wheel as the render thread has it.

**Line 48**, after `std::string g_section;`: the section on show, by id

**Line 50**, before `std::mutex  g_preferMutex;`:

Prefer's section for the next opening, and the section on show while open, for Showing: any thread.

**Line 62**, before `std::vector<Shown> ReadAll()`:

The section's items, on the main thread.

**Line 88**, before `void AskForReading()`:

A fresh reading on the main thread, unless one is already on its way.

**Line 129**, before `enum class Kind { Weapons, Grenades, Aid, Food, Armor, Ammo };`:

---- The inventory, after PALM's Inventory.cpp and Equipment.cpp ----

**Line 151**, before `std::string NameOf(RE::TESBoundObject* a_object, const RE::BGSInventoryItem::Stack* a_stack)`:

A stack's own name, as the game gives a renamed or modded one, else its form's.

**Line 161**, before `std::vector<RE::TESBoundObject*> AmmoItems()`:

[Quick] sAmmoItems as forms in the game now, those not in it left out; empty unless the Items switcher is on.

**Line 174**, before `std::uint32_t CountOf(const RE::TESForm* a_form)`:

How many of a form the player carries.

**Line 189**, before `void ReadKind(Kind a_kind, std::vector<Item>& a_out)`:

Weapons and armour by stack, those alike by name taken together, the equipped one's stack kept; the rest by form, counted.

**Line 195**, after `const auto skip = a_kind == Kind::Aid || a_kind == Kind::Food ? AmmoItems() : std::vector<RE::TESBoundObject*>{};`: the Ammo section's

**Line 233**, before `struct Found`:

The stack of a_item now, by its form, its name and, of those, the equipped one first; and its instance. Under the inventory's
lock, which the equip manager mustn't be called under.

**Line 265**, before `std::string Toggle(const Item& a_item)`:

Weapons and armour: equip it, or take it off if it's on (PALM's toggleEquipment, without ROCK).

**Line 274**, before `const bool answered = found->equipped`:

What these answer isn't whether it happened: an unequip answered false and the 10mm was off (qk5), as PALM found for
ROCK's. The wheel's next reading, lit or not, says.

**Line 283**, before `std::string Use(const Item& a_item)`:

Aid, food and grenades: use it, or take the grenade in hand (PALM's useInventoryItem).

**Line 292**, before `const bool answered = manager->EquipObject(player, instance, found->stack, 1, nullptr, false, false, true, false, false);`:

Not applied now, so its answer isn't whether it was used: a Stimpak used this way answered false and was used (qk2). The
count read again says.

**Line 299**, before `void ReadFavourites(std::vector<Item>& a_out)`:

---- Favourites: the game's quick keys ----

**Line 301**, before `void ReadFavourites(std::vector<Item>& a_out)`:

Each quick key's stack: the one whose favourite extra holds that key, in the wheel's order (kFavouriteAt). An empty key is an
item with no name and its index, so it keeps its place.

**Line 331**, before `enum class Assign { kIdle, kOpen, kDone };   // no cross; the wheel open over it; the wheel gone and the cross not yet`:

---- [Quick] bFavouriteWheel: the Pip-Boy's favouriting on the wheel ----

**Line 333**, before `enum class Assign { kIdle, kOpen, kDone };   // no cross; the wheel open over it; the wheel gone and the cross not yet`:

The inventory page shows its cross by giving it the stage's focus (Pipboy_InvPage.ShowHotkeys: stage.focus =
_FavoritesMenu.Cross_mc), in the game's SWF and FallUI's alike; the cross's index is the quick key's (FS_LEFT_3 0 to
FS_DOWN_3 11, as FAVORITE_SLOT). The page passes its events on to the cross while it shows: "QuickkeyN" picks key N - 1
and presses it, which favourites the list's item there ("SetQuickkey") and hides the cross 0.45 s later; "Cancel" hides it.

**Line 337**, after `enum class Assign { kIdle, kOpen, kDone };`: no cross; the wheel open over it; the wheel gone and the cross not yet

**Line 341**, after `std::atomic<bool>   g_assignChose{ false };`: the wheel closed on a pick, not Cancel

**Line 348**, before `void LookAtCross(bool a_hide)`:

On the UI thread: is the cross up, and what's queued for it. While it's up, each look hides it (its menu's alpha 0) as the
wheel takes its place, or shows it with the setting off; nothing of the movie is kept between looks, as it may go meanwhile.

**Line 390**, before `std::string ChooseFavourite(const Item& a_item)`:

The game's own use of a quick key, as its cross does it: a weapon drawn, armour put on, aid used, a grenade readied.

**Line 402**, before `using equipped::GunIndex;`:

---- Ammo ----

**Line 404**, before `using equipped::GunIndex;`:

The gun in the hand and the ammo it fires now. The equip index the game's fire and reload paths pass: 0x1430f9f80, as
Reload.cpp has it.

**Line 411**, before `bool SwitcherOptions(RE::TESObjectWEAP* gun, std::vector<Item>& a_out, std::string& a_by, bool& a_patch)`:

The first switcher, in the order below, that takes a_gun: its options into a_out (a patch's with how many are carried), its id
into a_by, and whether it's a patch's into a_patch. False with none.

**Line 421**, before `std::vector<std::string> order;`:

The patches' switchers sAmmoSwitchers doesn't name first, in the order they came, then those it names in its order.

**Line 436**, before `if (at->patch)`:

A patch names its ammo; how many you carry is NGVR's to count.

**Line 458**, before `if (patch && !GetSettings().quickAmmoNoneCarried) std::erase_if(options, [](const Item& i) { return i.form && i.count == 0 && !i.active; });`:

Those you carry none of are left out unless bAmmoNoneCarried (the one loaded now stays), for a patch's.

**Line 463**, before `ReadKind(Kind::Ammo, a_out);`:

No switcher has this gun: the ammo carried, the gun's own lit.

**Line 488**, before `bool ItemsOptions(std::uint32_t, std::vector<Item>& a_out)`:

---- The Items switcher: a mod's own aid items that switch the gun's ammo, Loads of Ammo's from NGVR-LoadsOfAmmo.dll ----

**Line 513**, before `struct Switch`:

---- Workshop: into and out of workshop mode, and the [Workshop] switches ----

**Line 532**, before `auto* near = player ? RE::Workshop::FindNearestValidWorkshop(*player) : nullptr;`:

The game's own search for the workshop to enter: Address Library 2194970, 0x140385720 in 1.11.240, as the disassembly
found it (docs/BASE-BUILDING.md).

**Line 545**, before `RE::Workshop::RequestExitWorkshop(false);`:

Address Library 2195135, 0x140396770: it only asks, setting the two flags the workshop's update acts on.

**Line 554**, after `RE::Workshop::StartWorkshop(near);`: Address Library 2195134, 0x1403960a0, as the console's StartWorkshop

**Line 559**, before `if (a_item.key == "Workshop.bNudge" && !a_item.active && GetSettings().workshopNudgeOnClosesWheel) menu::CloseQuick("nudge mode on ([Workshop] bNudgeO`:

[Workshop] bNudgeOnClosesWheel: nudge mode switched on, the wheel goes, the hands free to take something (the user's play
test, 2026-11-19, item 7).

**Line 565**, before `Item NudgeItem(const std::string& a_name)`:

---- Nudge ([Workshop] bNudge, sNudgeButtons; Workshop.h Nudge) ----

A nudge button as the wheel shows it, with what it does now under its name.

**Line 589**, before `std::vector<std::string> RingButtons()`:

[Workshop] sNudgeRingButtons: the nudge buttons on the middle ring, each its own button section "Nudge.<name>" after Nudge (the
user, 2026-11-17: the frame was on the third page). Only names sNudgeButtons has.

**Line 601**, before `void ReadNudge(std::vector<Item>& a_out)`:

The buttons while something's held in nudge mode, each with what it does now; otherwise nudge mode's switch.

**Line 618**, before `menu::CloseQuick("Place");`:

The game puts it down on its own Accept: the wheel closes, and A is pressed once the pad's free (Input.cpp).

**Line 634**, before `constexpr ImU32 kFill = IM_COL32(16, 28, 20, 215), kFillHover = IM_COL32(40, 96, 60, 235), kFillOn = IM_COL32(28, 70, 44, 230);`:

---- Drawing ----

**Line 641**, before `void Sector(ImDrawList* a_dl, ImVec2 a_c, float a_side, float a_inner, float a_outer, int a_index, int a_count, ImU32 a_fill, ImU32 a_edge, float a_ed`:

An annular sector of the wheel: sector a_index of a_count from a_inner to a_outer, fractions of a_side, gaps at its edges.
a_glass, if not 0, is filled under it first ([Quick] fSegmentGap's sheet under each part).

**Line 650**, before `const float gapHalf = GetSettings().quickSegmentGap * a_side / 2;`:

[Quick] fSegmentGap: each edge a_gap/2 from the spoke, parallel to it, so the gap is as wide in as out, as the rings' gaps
(the user's play test, 2026-11-19, item 4). At radius r that's asin(gap/2 / r) of angle. 0: kGap of the part's angle.

**Line 668**, before `if (GetSettings().quickWholeParts) {`:

[Quick] bWholeParts: the part filled as one shape. As n quads each got its own anti-aliased edge, so where two met the
fringes left a faint line from the middle out, a fan of them in each part, plainest on the lit one (the user's F10 of 18
November 18:25, item 5).

**Line 673**, after `a_dl->AddCircle(a_c, (ri + ro) / 2, a_fill, 96, ro - ri);`: the whole ring: one stroke round it

**Line 692**, before `void Label(ImDrawList* a_dl, ImVec2 a_at, float a_width, float a_size, std::string_view a_text, ImU32 a_colour)`:

Text centred on a_at, in one line or two, made smaller to fit a_width if it must.

**Line 794**, before `if (auto nudge = std::find(order.begin(), order.end(), std::string("Nudge")); nudge != order.end()) {`:

[Workshop] sNudgeRingButtons: each after Nudge, wherever Nudge is.

**Line 815**, after `if (g_choosing == 0 && now >= g_readAt) {`: twice a second while it's open, and at once after a choice

**Line 835**, before `const bool fixed = current && current->fixed;`:

Eight, as PALM has, so a thing keeps its place; a section of fixed slots (the favourites' twelve) has its own, all on show.

**Line 839**, before `const bool assigning = Assigning() && fixed;`:

[Quick] bFavouriteWheel: a pick gives that key to the Pip-Boy's item, empty or not, and the wheel goes.

**Line 848**, after `const bool hud = GetSettings().quickHudStyle;`: its pick has black words; NGVR's green keeps its own

**Line 856**, before `const ImU32 partGlass = look.glass && GetSettings().quickHudGlassPerRing && GetSettings().quickSegmentGap > 0 ? look.glass : 0;`:

[Quick] fSegmentGap with bHudStyleGlassPerRing: the sheet under each part, not each ring.

**Line 858**, after `if (look.glass) {`: [Quick] bHudStyleOneGlass

**Line 860**, before `dl->AddCircleFilled(c, kCancel * a_side, look.glass, 48);`:

[Quick] bHudStyleGlassPerRing: one disc left the gaps between the rings dark too, one big circle (the user, 2026-11-17,
item 9). A sheet per ring: the spokes within a ring stay filled, the gaps between rings clear. With fSegmentGap, a sheet
per part instead, under each in Sector, so the spokes are clear gaps too (2026-11-19, item 4).

**Line 873**, before `dl->AddCircleFilled(c, kCancel * a_side, hit.cancel ? look.cancelHover : look.cancelFill, 48);`:

Cancel in the middle.

**Line 880**, before `const float sectionMiddle = (kSectionsInner + kSectionsOuter) / 2;`:

The sections round it.

**Line 885**, before `const Item* button = sec && sec->button && !sec->items.empty() ? &sec->items.front() : nullptr;`:

[Workshop] sNudgeRingButtons: a button among the sections, its one item's name and what it does now.

**Line 904**, before `const float itemMiddle = (kItemsInner + kItemsOuter) / 2;`:

The section's things round those, a page at a time.

**Line 910**, after `const bool empty = fixed && k < page.count && !current->items[k].form;`: a fixed slot with nothing in it

**Line 920**, after `else Choose(g_section, current->items[k]);`: says it's empty

**Line 942**, after `if (const int n = ++seen[label]; n > 1) label += " #" + std::to_string(n);`: two alike: the second's label has its number

**Line 988**, before `if ((on || g_everHid) && now >= g_lookAt && !g_looking.exchange(true)) {`:

Ten looks a second, while it's on or since it last hid a cross (one may need showing again).

**Line 1009**, after `if (!g_assignChose) g_assignCancel = true;`: Cancel or B: the cross goes too

**Line 1034**, before `std::function<void(GV&, int)> look = [&](GV& a_at, int a_depth) {`:

The inventory page: the one with the list, the item card and the components' list (Pipboy_InvPage's own clips), on show.

**Line 1084**, before `const float* hud = panel::HudShows();`:

As the game's menus: a list's lines and words in the HUD's colour on dark glass, its pick a bar of that colour, black words on it.

**Line 1092**, before `const auto quarter = [&](int i) { return static_cast<int>(std::clamp(hud[i], 0.0f, 1.0f) * 0.25f * 255.0f + 0.5f); };`:

What's on (the section shown, the thing in use): the glass tinted with a quarter of the colour, as dark, so its words read.

**Line 1095**, before `if (s.quickHudOneGlass) {`:

[Quick] bHudStyleOneGlass: each part on its own glass left the gaps between them clear, light spokes and rings over a bright
world (the user's F10 of 23:44:26). One sheet under it all: the parts clear on it, what's on its tint, now over the sheet.
