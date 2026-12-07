#pragma once
// Stereo.h - what reaches the headset. Phase 1: the game's back buffer, copied once a frame at Present and shown to
// both eyes (mono), with the runtime's pose fetched afterwards for the next frame's camera.
namespace ngvr
{
    bool InstallPresentHook();
    bool MenuDrawHooked();   // [Scope] bGameReticle: the menus' draw hooked (Stereo.cpp's OwnMenuRender)
}
