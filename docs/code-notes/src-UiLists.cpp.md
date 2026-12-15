# Comments from src/UiLists.cpp

Every comment taken out of `src/UiLists.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 15**, before `constexpr std::uintptr_t kWalkSite = 0xa3d054;      // in 0x140a3ce30: the walk of the renderer's attached root, its visitor adding glass shapes`:

The sites, each a call (or Disable's tail jump) whose target is checked before it's hooked.

**Line 19**, after `constexpr std::uintptr_t kDisableEmptySite = 0xa3a759;`: Renderer::Disable's tail jump to the emptying

**Line 21**, after `constexpr std::uintptr_t kCreateResetSite = 0xa3c1c0;`: Renderer::Create's reset (0x140a3c930: emptying, names, roots let go)

**Line 28**, after `std::atomic<std::uint32_t> g_walkThread{ 0 };`: the thread inside a walk now, 0 for none

**Line 29**, after `std::atomic<std::uint32_t> g_emptyThread{ 0 };`: the thread inside an emptying now

**Line 45**, before `struct Guard`:

Held for the walk or an emptying when [Stereo] bGuardUiLists is on; a bounded wait, so neither side can hang the game.
