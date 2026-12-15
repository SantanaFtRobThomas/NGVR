#pragma once

#include <cstdint>

namespace RE { class NiAVObject; class PlayerCharacter; }

namespace ngvr::laser
{
    // at the plugin's load: gives the gun stick menu its laser and torch action
    void Install();

    // hands' thread, each frame; the gun is looked up only while some gun has it off or its own laser
    bool OwnSightOn(RE::PlayerCharacter* a_player);

    // each frame from hands::Update, nulls with no gun: lasers with no off mod are switched by hiding their mesh nodes
    void Beams(RE::NiAVObject* a_weapon, std::uint32_t a_gun);
}
