#pragma once

#include "MathLogic.h"

#include <cstdint>
#include <string>

namespace RE { class TESObjectREFR; }

// not through [Grab]: holotape references have no physics, so the grab can't hold them
namespace ngvr::holotape
{
    // main thread, each frame after the camera's update
    void Update();
    bool OwnsGrip(int a_side);
    // call on Update's thread
    RE::TESObjectREFR* Lit(int a_side);
    // safe from any thread
    bool Marked(int a_side, math::Vec3& a_world);
    // any thread; -1 seconds and a 0 stamp before the first load
    float SinceLoad(std::int64_t& a_load);
    // render thread after the arms are posed, as the game's animation sets the deck after Update
    void PoseDeck();
    // only on the thread that draws the world
    std::string DescribePipboyModels();
}
