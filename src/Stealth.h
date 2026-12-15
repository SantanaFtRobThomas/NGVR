#pragma once

// no crosshair in NGVR, so a weapon the stealth refraction hides can't be aimed
namespace ngvr::stealth
{
    // at load
    void Install();

    // main thread, each frame after the camera's update, for a weapon drawn or swapped while the refraction is on
    void Update();
}
