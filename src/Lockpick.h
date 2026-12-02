#pragma once
// Lockpick.h - [Lockpick] bVR: lockpicking as FO4VR has it, learnt from the game (its LockpickingMenu's input handlers), not from any
// mod's code. In FO4VR the pick hand's stick sets the pick's angle outright: the stick's direction on its upper half, from -90 degrees
// at the right to 90 at the left, held where it was once the stick is let go (under a quarter of the way out); the other hand's stick,
// either way, or its trigger turns the lock, the pick held still meanwhile; a grip squeezed and let go leaves the lock; the controllers
// shake as the flat game's pad would (the lock turning in the lock's hand, the pick's strain in both). The flat game turns the pick by
// the pad's left stick, a little each frame by how far it's pushed (0x14106b3d0, x cubed), and the lock by its right stick (TurnLock,
// 0x14106d740, which takes the push either way).
//
// Here each frame of the menu (LockpickingMenu::AdvanceMovie, hooked in Minigames.cpp) reads the hands from the latest frame and turns
// the pick (RotatePick, 0x14106cdf0, by the pick's angle less the stick's) and the lock (TurnLock) as FO4VR's handlers do, and the
// menu's own thumbstick handler (its input vtable's slot 4) drops the pad's sticks, so they don't turn them as well. The pick is on the
// off hand (bPickInGunHand swaps). The lock stays on the panel, where the game's renderer draws it into the menu's picture (with
// LockpickingMenu in [UI] sWorldMenus there's no lock at all, run lvr1), and the laser stands down while it's up (Panel.cpp). The
// game's rumble for the lock (0x142f3ac68, set at 0x14106d602) and the pick's strain (0x142f3ac6c, at 0x14106cda1) is read at those
// calls and pulsed in the hands each frame it's on. [Lockpick] bLog logs the pick's and the lock's angles as they change, bVR or not.
// Only for 1.11.240; bVR read at load.

#include <string>

namespace RE
{
    class IMenu;
}

namespace ngvr::lockpick
{
    void Install();                    // the thumbstick handler and the rumble calls, with [Lockpick] bVR
    void OnAdvance(RE::IMenu* a_menu); // each frame of LockpickingMenu, before the game's own
    bool Active();                     // bVR with LockpickingMenu open: its lock hand's trigger turns the lock (RouteLogic.h)
    // bVR with a message box over the lock (its tutorial, the first time): the hands leave the lock alone, the laser's back for the box.
    bool BoxUp();
    // [Lockpick] bTutorialText: the lock's tutorial as NGVR's hands work it, for that box (Prompts.cpp writes it).
    std::string TutorialText();

    // [Lockpick] bWorld: the game's lock and pick in the world ahead, as FO4VR's WSLockpickingModel. The flat menu loads them
    // (Interface/Lockpicking/LockPickLock01.nif into +0x168, LockPick01.nif or the skeleton key into +0x170, each handle's node at
    // +0x20, 0x14106b790) and moves them in its own scene each frame; copies of them hang in the world under the node the player's
    // body hangs from, the menu's scene placed as FO4VR places it as the menu opened, each frame given the game's own's transforms. The
    // game's own are hidden (its flat picture of them, the same in both eyes) and the panel stays away meanwhile.
    void AfterAdvance(RE::IMenu* a_menu);   // each frame of LockpickingMenu, after the game's own
    // [Lockpick] bSkip: in AfterAdvance's place for a menu Minigames.cpp skips. Nothing of it drawn: its movie's root hidden, its lock and
    // pick culled (it draws them into the UI's layer, which goes over the eyes with the panel away), shown again by WorldTick once it's
    // gone; its freeze flags off as bWorld takes them, so the world is drawn behind it, not the eyes black.
    void HideForSkip(RE::IMenu* a_menu);
    void ShowAfterSkip(RE::IMenu* a_menu);   // the skip gave up (Minigames.cpp): the menu's movie, lock and pick shown again
    // At each present, on the thread that advances the menu and draws the world, so never mid-render (the camera's update is a job
    // thread, which can overlap the render; the game's task queue ran on another again, lkw5 and lkw7): the copies taken away once
    // the menu's gone.
    void WorldTick();
    bool WorldShown();                      // any thread: the copies are up (not when the world never drew them: the panel has it)
    int  LockHand();                   // that hand, 0 left, 1 right
}
