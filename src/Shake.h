// Shake.h - [Camera] bNoCameraShake, a comfort option: the game's camera shakes taken out of the view. Every shake (Game.ShakeCamera,
// an explosion, a creature's step or rise, a scene) sets the shake's strength and time, and each camera state's update has the shake
// turn the camera from them; with the option the strength is zero before that turn is worked out.
#pragma once

namespace ngvr::shake
{
    void Install();
}
