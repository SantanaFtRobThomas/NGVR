#pragma once
// learnt from FO4VR's LockpickingMenu handlers, not any mod's code; RotatePick 0x14106cdf0, TurnLock 0x14106d740; bVR read at load

#include <string>

namespace RE
{
    class IMenu;
}

namespace ngvr::lockpick
{
    void Install();
    void OnAdvance(RE::IMenu* a_menu); // each frame of LockpickingMenu, before the game's own
    bool Active();
    bool BoxUp();
    std::string TutorialText();

    // lock at +0x168, pick at +0x170, each handle's node at +0x20, as 0x14106b790 loads them; copies hang in the world
    void AfterAdvance(RE::IMenu* a_menu);   // each frame of LockpickingMenu, after the game's own
    // lock and pick culled, as their UI layer would cover the eyes; freeze flags off or the eyes go black
    void HideForSkip(RE::IMenu* a_menu);
    void ShowAfterSkip(RE::IMenu* a_menu);
    // at each present on the menu's thread, never mid-render: the camera update's job thread can overlap the render
    void WorldTick();
    bool WorldShown();                      // any thread: the copies are up (not when the world never drew them: the panel has it)
    int  LockHand();                   // 0 left, 1 right
}
