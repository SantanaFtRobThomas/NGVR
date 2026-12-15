# Comments from src/Minigames.cpp

Every comment taken out of `src/Minigames.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 17**, before `struct Known { std::uint64_t id; std::uintptr_t offset; const char* what; };`:

Each game function used here, by its Address Library ID, at the offset read in text.asm: none is called unless all match.

**Line 30**, before `constexpr std::uintptr_t kLockAdvance = 0x106b200;     // LockpickingMenu::AdvanceMovie, IMenu slot 4`:

---- Lockpicking ----

**Line 31**, after `constexpr std::uintptr_t kLockAdvance = 0x106b200;`: LockpickingMenu::AdvanceMovie, IMenu slot 4

**Line 33**, after `constexpr std::uintptr_t kLockTarget = 0x33130a8;`: the locked reference

**Line 35**, after `bool                      g_lockSkipHooked = false;`: [Lockpick] bSkip with the hook in

**Line 36**, after `std::atomic<std::int64_t> g_lockSkippedAt{ 0 };`: the last skip, steady ms; 0 once its tutorial box is answered

**Line 37**, after `std::int64_t              g_lockStampedAt = 0;`: this menu's unlock stamped, steady ms (the menu's thread)

**Line 38**, after `std::atomic<bool>         g_lockGaveUp{ false };`: this menu never closed after its stamp: shown as without bSkip

**Line 48**, before `auto& unlockTime = *reinterpret_cast<std::uint64_t*>(REL::Offset{ kUnlockTime }.address());`:

[Lockpick] bSkip: the menu opens only for a lock the player can pick, its target set first (OpenLockpickingMenu,
0x14106b740), so none of it is shown or worked: no bVR, no bWorld copy (made the frame before the skip and left 250 ms in
the world: the play log of 2 December, item 61), its picture and lock hidden, the world drawn behind it (HideForSkip).

**Line 54**, before `if (skip && unlockTime != 0 && g_lockStampedAt && NowMs() - g_lockStampedAt > 2000) {`:

The success runs the frame after the stamp. Should the menu still be up 2 s on, it's shown as without bSkip, not left
invisible, modal and pausing.

**Line 63**, after `lockpick::OnAdvance(a_menu);`: [Lockpick] bVR, bLog

**Line 74**, after `if (skip) lockpick::HideForSkip(a_menu);`: [Lockpick] bSkip

**Line 75**, after `else lockpick::AfterAdvance(a_menu);`: [Lockpick] bWorld

**Line 78**, before `constexpr std::uintptr_t kTerminalActivate = 0x4424e0;   // BGSTerminal::Activate, slot 0x40`:

---- Hacking ----

**Line 79**, after `constexpr std::uintptr_t kTerminalActivate = 0x4424e0;`: BGSTerminal::Activate, slot 0x40

**Line 82**, after `constexpr std::uintptr_t kHackEventIndex = 0x2f29ba0;`: BGSHackTerminal's story event index, as hack success reads it

**Line 89**, before `void Hack(const Activation& a_a)`:

The game's hack success (0x140b124f0's), for the terminal just activated, before its menu is up.

**Line 132**, before `if (result && done.gatePassed && GetSettings().terminalSkipHacking) {`:

After Activate, not at the gate: its crime check for hacking (0x140442928 on) reads the lock after the gate, and the menu is
only queued here, set up hacked or not as the UI opens it (0x140b0ba14).

**Line 150**, after `const bool lockFrames = s.lockpickSkip || s.lockpickVR || s.lockpickLog || s.lockpickWorld;`: the menu's frames: the skip, and Lockpick.cpp's
