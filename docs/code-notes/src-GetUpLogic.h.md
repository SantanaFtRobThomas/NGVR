# Comments from src/GetUpLogic.h

Every comment taken out of `src/GetUpLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

GetUpLogic.h - [Melee] bGetUpOnGround's choices, apart from the game, so they can be tested.

**Line 9**, before `inline constexpr std::uint32_t kExplode = 1, kOut = 3, kOutLeadIn = 4, kQueued = 5, kGetUp = 6, kDown = 7, kWaitForTaskQueue = 8;`:

The game's KNOCK_STATE_ENUM, as kgu1 (batch-1891) saw a push go: 2, 1 while the ragdoll lies (the root 13 units over the ground),
5 for half a second (the root dropped 68 units in one frame, 55 under the ground), 6 for 2.5 s (climbing back out), 0.

**Line 13**, before `inline bool Lying(std::uint32_t a_knock) { return a_knock == kExplode || a_knock == kOut || a_knock == kOutLeadIn || a_knock == kDown; }`:

Its ragdoll is in the world, lying where it fell.

**Line 16**, before `inline bool GettingUp(std::uint32_t a_knock) { return a_knock == kQueued || a_knock == kGetUp || a_knock == kWaitForTaskQueue; }`:

On its way up from the ragdoll: where the game has the root under the ground.

**Line 19**, after `inline constexpr float kBelowUnits = 2.0f;`: under the ground by more than this is lifted

**Line 20**, after `inline constexpr float kAboveLyingUnits = 30.0f;`: the ground is looked for from this far over where the root lay

**Line 21**, after `inline constexpr float kAboveRootUnits = 60.0f;`: or over the root, the higher of the two

**Line 23**, before `inline float RayFrom(float a_root, bool a_lain, float a_lay)`:

Where the ray for the ground under the root starts: over the root's last height while it lay (a_lay, if a_lain), or over the root.

**Line 29**, before `inline bool Lifts(std::uint32_t a_knock, float a_root, float a_ground) { return GettingUp(a_knock) && a_root < a_ground - kBelowUnits; }`:

Whether a root at a_root in knock state a_knock, with the ground at a_ground under it, is put on the ground.
