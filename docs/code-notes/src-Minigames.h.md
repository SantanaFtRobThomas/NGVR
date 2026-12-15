# Comments from src/Minigames.h

Every comment taken out of `src/Minigames.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr::minigames`:

Minigames.h - the lockpicking and hacking minigames, skipped when the player could do them ([Lockpick] bSkip, [Terminal]
bSkipHacking). Both only for 1.11.240, both read at load, each hook checked against the bytes it expects first.

Lockpicking. The game opens LockpickingMenu only once TryPickLock (0x140d69ff0) has let the player try: the lock level is 0 to 3
(not "needs a key", not a terminal's), the player has a bobby pin, and the perk gate (CanPickLockGateCheck, entry point 0x3E)
passes. So an open menu is a lock the player has the skill for. The menu's AdvanceMovie (0x14106b200, IMenu slot 4) goes to the
game's own success (0x14106c3b0: XP for the lock's level, the LocksPicked event, the crime check by who sees the player, the story
event, the unlock, the key perk, the teardown, and the door or container opened) once the unlock time (0x1433130a0) is stamped
and fUnlockDoorDelay has passed. With bSkip the time is stamped long ago as soon as the lock's 3D is up (+0x1b0), so that success
runs on the next frame: no pin turned, none broken.

Hacking. BGSTerminal::Activate (0x1404424e0, its vtable's slot 0x40) checks the hacking gate (CanHackGateCheck, entry point 0x62,
the call at 0x1404428ea) for a locked terminal after its own bail-outs (in use, locked out, key only). With bSkipHacking, once that
gate has passed for the player and Activate has returned (its crime check for hacking reads the lock after the gate), the game's
hack success (0x140b124f0's) is done: XP by GetExperienceReward(1, the hacking
difficulty + 1, the base it passes), UITerminalPasswordGood, the unlock (0x140563650), the BGSHackTerminal story event and the
TerminalHacked event. TerminalMenu then opens on its pages, as it does for an unlocked terminal (0x140b0ba14).

**Line 23**, before `bool SkipsLocks();`:

[Lockpick] bSkip with its hook in: every LockpickingMenu is a lock skipped, never on the panel (Terminal.cpp WorldMenus).

**Line 25**, before `bool LockSkippedRecently();`:

A lock skipped in the last 5 s whose tutorial box hasn't been answered: the game opens it 1.05 to 1.15 s after the menu, even with
the menu gone 25 to 45 ms after it opened (skl1, the play log of 2 December; lkb0 and lkb1 with it up). What opens it isn't
known: the menu's own call at its intro's end (0x14106c92c) goes to a bare return. Prompts.cpp FixLockBox answers it.
