#pragma once
// GunMods.h - a mod attached to, or taken off, the copy of the gun in hand, whatever other copies are carried. The game's own way
// to change a carried item's mods (Papyrus's ObjectReference.AttachModToInventoryItem, 2254249) changes the first stack and
// refuses an item carried more than once ("contains too many ...; Can only mod singular items"), so Loads of Ammo's switches
// refuse a gun carried twice (the user's play test of 29 November, 17: "The function this script uses cannot use multiple copies
// in inventory"). This does what that does, on the stack the player has equipped.

#include <cstdint>
#include <string>
#include <vector>

namespace ngvr::gunmods
{
    struct Result
    {
        bool        done = false;
        std::string why;   // what happened, or why not, for the log and the HUD
    };

    // On the game's main thread: a_mod attached to (or, a_attach false, taken off) the equipped copy of the gun in hand, then that
    // copy equipped again as the game's own attach does, so its ammo, magazine and scope are the new ones.
    Result Change(RE::BGSMod::Attachment::Mod* a_mod, bool a_attach);

    // The mods on the equipped copy of the gun in hand now, as form ids; empty with none drawn or none on it. The game's main thread.
    std::vector<std::uint32_t> ModsInHand();

    // Each carried stack of the gun in hand's form, for the log: its index, count, whether it's equipped, and its mods. Main thread.
    std::string StacksInHand();
}
