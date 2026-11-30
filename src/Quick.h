#pragma once
// Quick.h - the quick menu ([Quick]): a wheel ahead of the hand for what you carry, after RobCo PALM's design (Bruno Catani,
// GPL-3.0-or-later, https://github.com/brunocatani/RobCo_PALM). Cancel in the middle, the sections round it, the chosen section's
// things round those, eight at a time. Menu.cpp opens it, places it and draws it; this file has the sections, what they show and
// what choosing one does. A section is a module: Add puts one on the wheel, and the ammo section takes switchers the same way, so a
// mod's own switching (Loads of Ammo, say) is one more switcher.
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

struct ImDrawList;
namespace RE { class TESObjectWEAP; }

namespace ngvr::quick
{
    // One thing on the wheel.
    struct Item
    {
        std::string   name;
        std::string   detail;            // a smaller line under the name, if any
        std::uint32_t count = 0;         // shown as "x N" when more than one
        bool          active = false;    // equipped, the gun's ammo now, a switch that's on: drawn lit
        std::uint32_t form = 0;          // what it is, for its section's Choose
        std::uint32_t stack = 0;         // which of the form's stacks, for equipment
        std::string   key;               // anything else its section needs to find it again
        std::uint32_t tint = 0;          // its name's colour, as ImGui's IM_COL32; 0, the wheel's own
    };

    // A section of the wheel. Read and Choose run on the game's main thread (F4SE's tasks), so they may use the game freely; Choose's
    // text, if any, goes to the HUD and the log.
    struct Section
    {
        std::string id;     // as [Quick] sSections names it
        std::string name;   // as the wheel shows it
        std::function<void(std::vector<Item>&)>  read;
        std::function<std::string(const Item&)> choose;
        bool keepOpen = false;   // a choice doesn't close the wheel, whatever [Quick] bCloseOnSelect says
        int  slots = 0;          // its things round the wheel at once; 0, eight, as PALM has
        bool fixed = false;      // its read gives one item a slot, in order, an unnamed one for an empty slot; no pages
        bool button = false;     // on the sections' ring a button: a click does its read's one item, shown under its name; never the section shown
    };
    // Adds a section, or replaces the one with its id. [Quick] sSections says which are on the wheel and in what order.
    void Add(Section a_section);

    // An ammo switcher for the Ammo section. Options, given the gun in hand (its form ID), fills the ammo it can switch the gun to and
    // returns true, or returns false if it doesn't switch this gun; Choose switches it. Both on the game's main thread. The first in
    // [Quick] sAmmoSwitchers order that takes the gun has the section; with none, the section lists the ammo carried and says so.
    // A compatibility patch's (NGVR's API, AddAmmoSwitcher; its id the patch's name) is tried before those sAmmoSwitchers names, unless
    // that names it; its off says whether [Patches] turns it off now.
    struct AmmoSwitcher
    {
        std::string id;   // as [Quick] sAmmoSwitchers names it
        std::function<bool(std::uint32_t, std::vector<Item>&)>   options;
        std::function<std::string(std::uint32_t, const Item&)> choose;
        bool                  patch = false;
        std::function<bool()> off;
    };
    void AddAmmoSwitcher(AmmoSwitcher a_switcher);
    // The ammo kinds the first switcher that takes a_gun offers it, as the Ammo section would list them with [Quick] bAmmoNoneCarried:
    // those carried or not, each with its form and a patch's with how many are carried. Empty with none. Main thread (the weapon
    // test's desk gives them).
    std::vector<Item> AmmoKindsFor(RE::TESObjectWEAP* a_gun);

    // The next opening shows this section, put on the wheel if [Quick] sSections doesn't have it; "" for none. Any thread.
    void Prefer(std::string_view a_section);
    // The wheel is open at this section. Any thread.
    bool Showing(std::string_view a_section);

    // The built-in sections and switchers: Favourites, Weapons, Grenades, Aid, Food, Armor, Ammo. Once, at the start.
    void Start();

    // [Quick] bFavouriteWheel. On the render thread, each frame: watches the Pip-Boy's inventory for its favourites cross and opens the
    // wheel over it on Favourites, to pick the quick key for the item (menu::OpenQuickOver); hides the cross meanwhile, and puts it
    // back, or closes the wheel, as either goes.
    void WatchFavouriting();
    bool Assigning();   // the wheel is open to favourite the Pip-Boy's item; any thread
    // The Pip-Boy's inventory, on show with an item picked in its list, shows its favourites cross for that item, as its $FAV button
    // does: RShoulder let go, to the page's ProcessUserEvent (its own onFavButtonPress is private to the SWF). On the UI thread, later;
    // a_why is for the log. Any thread.
    void OpenFavouritesCross(std::string_view a_why);

    // From Menu.cpp, on the render thread.
    void Opened();   // the wheel has opened: the sections from [Quick] sSections, and a fresh reading of them
    struct Place { float u0 = 0, v0 = 0, u1 = 0, v1 = 0; };   // fractions of the wheel's square from its top left
    struct Wheel
    {
        bool        close = false;
        std::string hovered;                                   // the label under the laser, "" for none
        std::vector<std::pair<std::string, Place>> places;     // every label on show and where it is, for [Debug] sFakeInput's RM entries
    };
    // Draws the wheel into ImGui's background draw list, in the a_side pixel square at the picture's top left, inside an ImGui frame.
    // a_at: the laser's point on that square, 0..1 from its top left, when it's on it; a_click: the trigger's press this frame.
    Wheel Build(float a_side, std::optional<std::pair<float, float>> a_at, bool a_click);

    // The wheel's look, for the off-hand palette (Palette.cpp), inside an ImGui frame: text centred on a_x, a_y in one line or two, made
    // smaller to fit a_width if it must, in the wheel's font; and the wheel's colours, as IM_COL32.
    void DrawLabel(ImDrawList* a_dl, float a_x, float a_y, float a_width, float a_size, std::string_view a_text, std::uint32_t a_colour);
    // [Quick] bHudStyle picks them: the HUD's colour on black, or NGVR's green. textHover is for text on fillHover.
    // glass: with [Quick] bHudStyleOneGlass, one sheet of it under the whole wheel or palette, the gaps between its parts included, and
    // fill and cancelFill clear on it; 0 = none, each part its own glass.
    struct Colours { std::uint32_t fill, fillHover, fillOn, edge, edgeOn, text, textDim, textHover, cancelFill, cancelHover, glass = 0; };
    Colours Look();
    // [Workshop]'s switch with this key (workshop::kSwitchNames's) is on now. Any thread.
    bool SwitchOn(std::string_view a_key);
}
