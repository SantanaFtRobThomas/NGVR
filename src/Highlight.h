#pragma once

#include <string>

namespace RE { class TESObjectREFR; }

namespace ngvr::highlight
{
    // each frame on the game's update thread; a_want[0] the left hand's, [1] the right's, null for nothing
    void Update(RE::TESObjectREFR* const (&a_want)[2]);

    // on the update thread, or at a load; gives the colour back
    void DropAll();

    // the workshop's outline uses the same list; -1 if it wasn't found
    int GameListed();

    std::string GameFlags();
}
