// Highlight.h - [Grab] bHighlight: what a press of the grip would take is lit with the game's own VATS highlight. See HANDOFF, "Grabbing".
#pragma once

#include <string>

namespace RE { class TESObjectREFR; }

namespace ngvr::highlight
{
    // Each frame on the game's update thread: light what each hand would take, a_want[0] the left's and a_want[1] the right's (null for
    // nothing). Everything's stopped with the setting off, and while the game lights things of its own (VATS, the workshop).
    void Update(RE::TESObjectREFR* const (&a_want)[2]);

    // Stop lighting everything and give the colour back. On the update thread, or at a load.
    void DropAll();

    // How many things the game's VATS highlight list holds now, which the workshop's outline uses too; -1 if it wasn't found.
    int GameListed();

    // The game's highlight state beside that list, for the workshop log: its on byte, its image-space byte and its rollover byte (each
    // set by its enable), whether ImageSpaceManager's VATS target effect, which draws the outline, is active, and the colour override
    // (the workshop's own colours go through it).
    std::string GameFlags();
}
