#pragma once
// an open LockpickingMenu is a lock the player can pick: TryPickLock (0x140d69ff0) checks level, pin and perk first

namespace ngvr::minigames
{
    void Install();
    bool SkipsLocks();
    // the game opens its tutorial box 1.05 to 1.15 s after the menu, even with it gone; FixLockBox answers it
    bool LockSkippedRecently();
    void LockTutorialAnswered();
}
