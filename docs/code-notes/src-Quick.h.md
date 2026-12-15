# Comments from src/Quick.h

Every comment taken out of `src/Quick.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 20**, before `struct Item`:

One thing on the wheel.

**Line 24**, after `std::string   detail;`: a smaller line under the name, if any

**Line 25**, after `std::uint32_t count = 0;`: shown as "x N" when more than one

**Line 26**, after `bool          active = false;`: equipped, the gun's ammo now, a switch that's on: drawn lit

**Line 27**, after `std::uint32_t form = 0;`: what it is, for its section's Choose

**Line 28**, after `std::uint32_t stack = 0;`: which of the form's stacks, for equipment

**Line 29**, after `std::string   key;`: anything else its section needs to find it again

**Line 33**, before `struct Section`:

A section of the wheel. Read and Choose run on the game's main thread (F4SE's tasks), so they may use the game freely; Choose's
text, if any, goes to the HUD and the log.

**Line 38**, after `std::string name;`: as the wheel shows it

**Line 42**, after `int  slots = 0;`: its things round the wheel at once; 0, eight, as PALM has

**Line 44**, after `bool button = false;`: on the sections' ring a button: a click does its read's one item, shown under its name; never the section shown

**Line 46**, before `void Add(Section a_section);`:

Adds a section, or replaces the one with its id. [Quick] sSections says which are on the wheel and in what order.

**Line 49**, before `struct AmmoSwitcher`:

An ammo switcher for the Ammo section. Options, given the gun in hand (its form ID), fills the ammo it can switch the gun to and
returns true, or returns false if it doesn't switch this gun; Choose switches it. Both on the game's main thread. The first in
[Quick] sAmmoSwitchers order that takes the gun has the section; with none, the section lists the ammo carried and says so.
A compatibility patch's (NGVR's API, AddAmmoSwitcher; its id the patch's name) is tried before those sAmmoSwitchers names, unless
that names it; its off says whether [Patches] turns it off now.

**Line 63**, before `std::vector<Item> AmmoKindsFor(RE::TESObjectWEAP* a_gun);`:

The ammo kinds the first switcher that takes a_gun offers it, as the Ammo section would list them with [Quick] bAmmoNoneCarried:
those carried or not, each with its form and a patch's with how many are carried. Empty with none. Main thread (the weapon
test's desk gives them).

**Line 68**, before `void Prefer(std::string_view a_section);`:

The next opening shows this section, put on the wheel if [Quick] sSections doesn't have it; "" for none. Any thread.

**Line 70**, before `bool Showing(std::string_view a_section);`:

The wheel is open at this section. Any thread.

**Line 73**, before `void Start();`:

The built-in sections and switchers: Favourites, Weapons, Grenades, Aid, Food, Armor, Ammo. Once, at the start.

**Line 76**, before `void WatchFavouriting();`:

[Quick] bFavouriteWheel. On the render thread, each frame: watches the Pip-Boy's inventory for its favourites cross and opens the
wheel over it on Favourites, to pick the quick key for the item (menu::OpenQuickOver); hides the cross meanwhile, and puts it
back, or closes the wheel, as either goes.

**Line 81**, before `void OpenFavouritesCross(std::string_view a_why);`:

The Pip-Boy's inventory, on show with an item picked in its list, shows its favourites cross for that item, as its $FAV button
does: RShoulder let go, to the page's ProcessUserEvent (its own onFavButtonPress is private to the SWF). On the UI thread, later;
a_why is for the log. Any thread.

**Line 86**, before `void Opened();   // the wheel has opened: the sections from [Quick] sSections, and a fresh reading of them`:

From Menu.cpp, on the render thread.

**Line 87**, after `void Opened();`: the wheel has opened: the sections from [Quick] sSections, and a fresh reading of them

**Line 92**, after `std::string hovered;`: the label under the laser, "" for none

**Line 95**, before `Wheel Build(float a_side, std::optional<std::pair<float, float>> a_at, bool a_click);`:

Draws the wheel into ImGui's background draw list, in the a_side pixel square at the picture's top left, inside an ImGui frame.
a_at: the laser's point on that square, 0..1 from its top left, when it's on it; a_click: the trigger's press this frame.

**Line 99**, before `void DrawLabel(ImDrawList* a_dl, float a_x, float a_y, float a_width, float a_size, std::string_view a_text, std::uint32_t a_colour);`:

The wheel's look, for the off-hand palette (Palette.cpp), inside an ImGui frame: text centred on a_x, a_y in one line or two, made
smaller to fit a_width if it must, in the wheel's font; and the wheel's colours, as IM_COL32.

**Line 102**, before `struct Colours { std::uint32_t fill, fillHover, fillOn, edge, edgeOn, text, textDim, textHover, cancelFill, cancelHover, glass = 0; };`:

[Quick] bHudStyle picks them: the HUD's colour on black, or NGVR's green. textHover is for text on fillHover.
glass: with [Quick] bHudStyleOneGlass, one sheet of it under the whole wheel or palette, the gaps between its parts included, and
fill and cancelFill clear on it; 0 = none, each part its own glass.

**Line 107**, before `bool SwitchOn(std::string_view a_key);`:

[Workshop]'s switch with this key (workshop::kSwitchNames's) is on now. Any thread.
