#pragma once
// the game's AttachModToInventoryItem (2254249) changes the first stack and refuses items carried twice, so this writes the equipped stack

#include <cstdint>
#include <string>
#include <vector>

namespace ngvr::gunmods
{
    struct Result
    {
        bool        done = false;
        std::string why;
    };

    // game's main thread; the copy is equipped again so its ammo, magazine and scope are the new ones
    Result Change(RE::BGSMod::Attachment::Mod* a_mod, bool a_attach);

    // form ids, empty with no gun drawn; game's main thread
    std::vector<std::uint32_t> ModsInHand();

    // main thread, for the log
    std::string StacksInHand();
}
