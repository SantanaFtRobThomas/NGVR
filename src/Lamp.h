#pragma once
// Lamp.h - [Pipboy] bLightFollowsHead: the Pip-Boy light, and power armor's headlamp that takes its place, turned to where the head looks.
namespace ngvr::lamp
{
    // Before the eyes, on the render thread, after hands::Update has this frame's head: works out the light's axes from it.
    void Update();
    // At plugin load: a hook after the game's own placing of the light each frame, which puts the axes on it.
    void Install();
}
