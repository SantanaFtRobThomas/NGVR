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
    struct Item
    {
        std::string   name;
        std::string   detail;
        std::uint32_t count = 0;
        bool          active = false;
        std::uint32_t form = 0;
        std::uint32_t stack = 0;
        std::string   key;
        std::uint32_t tint = 0;          // its name's colour, as ImGui's IM_COL32; 0, the wheel's own
    };

    // read and choose run on the game's main thread (F4SE's tasks), so they may use the game freely
    struct Section
    {
        std::string id;     // as [Quick] sSections names it
        std::string name;
        std::function<void(std::vector<Item>&)>  read;
        std::function<std::string(const Item&)> choose;
        bool keepOpen = false;   // a choice doesn't close the wheel, whatever [Quick] bCloseOnSelect says
        int  slots = 0;          // 0 means eight, as PALM has
        bool fixed = false;      // its read gives one item a slot, in order, an unnamed one for an empty slot; no pages
        bool button = false;     // a button on the sections' ring: a click does its read's one item, never shows the section
    };
    void Add(Section a_section);

    // options and choose both run on the game's main thread
    struct AmmoSwitcher
    {
        std::string id;   // as [Quick] sAmmoSwitchers names it
        std::function<bool(std::uint32_t, std::vector<Item>&)>   options;
        std::function<std::string(std::uint32_t, const Item&)> choose;
        bool                  patch = false;
        std::function<bool()> off;
    };
    void AddAmmoSwitcher(AmmoSwitcher a_switcher);
    // main thread only
    std::vector<Item> AmmoKindsFor(RE::TESObjectWEAP* a_gun);

    // any thread
    void Prefer(std::string_view a_section);
    // any thread
    bool Showing(std::string_view a_section);

    void Start();

    // on the render thread, each frame
    void WatchFavouriting();
    bool Assigning();   // the wheel is open to favourite the Pip-Boy's item; any thread
    // sends RShoulder's release to ProcessUserEvent, as the SWF's onFavButtonPress is private; any thread, runs later on the UI thread
    void OpenFavouritesCross(std::string_view a_why);

    // render thread, called from Menu.cpp
    void Opened();
    struct Place { float u0 = 0, v0 = 0, u1 = 0, v1 = 0; };   // fractions of the wheel's square from its top left
    struct Wheel
    {
        bool        close = false;
        std::string hovered;
        std::vector<std::pair<std::string, Place>> places;     // every label on show and where it is, for [Debug] sFakeInput's RM entries
    };
    // call inside an ImGui frame; a_at is the laser's point, 0..1 from the square's top left
    Wheel Build(float a_side, std::optional<std::pair<float, float>> a_at, bool a_click);

    // shared with the off-hand palette (Palette.cpp); call inside an ImGui frame
    void DrawLabel(ImDrawList* a_dl, float a_x, float a_y, float a_width, float a_size, std::string_view a_text, std::uint32_t a_colour);
    // with glass 0 each part has its own glass, else one sheet lies under the whole wheel or palette
    struct Colours { std::uint32_t fill, fillHover, fillOn, edge, edgeOn, text, textDim, textHover, cancelFill, cancelHover, glass = 0; };
    Colours Look();
    // any thread; a_key is one of workshop::kSwitchNames
    bool SwitchOn(std::string_view a_key);
}
