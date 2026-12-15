# Comments from src/BenchExit.cpp

Every comment taken out of `src/BenchExit.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 11**, before `constexpr std::uintptr_t kSitCall = 0xa5e31b;`:

In ExamineMenu's AdvanceMovie (0x140a5e1c0's body): mov rcx,[player]; add rcx,0x128; mov rax,[rcx]; call [rax+0x120].

**Line 13**, before `constexpr std::uintptr_t kStandCall = 0xb27774;`:

In the menu's teardown (0x140b276e0), called right after: the same call, then, at 3, the furniture's Activate (0x14044ca40) by the
player, which stands them up. Without it an early exit leaves the player seated at the bench with no menu until they move.

**Line 22**, before `std::uint32_t HookedSitState(void* a_state)`:

rcx: the player's ActorState. The game's own answer, read as sitting while the sit is under way.

**Line 34**, before `std::uint32_t HookedStandState(void* a_state)`:

The teardown's: read as sitting only right after an early exit, so the game stands the player up there and then.

**Line 51**, before `const REL::ASM::CALL6 call(at, REL::GetTrampoline().allocate_branch6(a_fn));`:

FF 90 disp32 is as long as FF 15 through a trampoline slot (as Melee.cpp's eye call), so it goes in place; rcx is unchanged.
