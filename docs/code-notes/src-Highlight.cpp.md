# Comments from src/Highlight.cpp

Every comment taken out of `src/Highlight.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 44**, before `struct Target : RE::BSIntrusiveRefCounted`:

The game's VatsEffectTarget: only its size, its refcount at 0 and the count of roots it lights at 0x30 are read here.

**Line 71**, before `bool Reaches(std::uintptr_t a_at, std::initializer_list<int> a_bytes, int a_disp, int a_length, const void* a_global)`:

The instruction at a_at is these bytes (-1 for any) and its rip-relative operand, a_disp bytes in, reaches a_global.

**Line 169**, before `bool GameMode()`:

Workshop mode or VATS: the game runs the effect then. It empties the list on entering and lights its own as it picks them.

**Line 177**, before `void AfterLast(bool a_mayTurnOff)`:

The last of ours out: the colour back if it's still ours, and the effect off if the list is empty. Not when the game took ours
out itself, nor in its own modes: it turned the effect on for itself then (gh3: the workshop emptied the list on entering, and
turning it off after undid the workshop's own enable).

**Line 214**, before `g_saved = Read();`:

The order is ROCK's: on (which may clear the override), then the colour, then in the list.

**Line 237**, before `std::uint32_t oursIn = 0;`:

Ours the game took out (VATS clears the list) are let go; anything else in the list is the game's.

**Line 244**, before `const bool gameHas = *g_game.count > oursIn || GameMode();`:

In workshop mode and VATS nothing's lit even with the list empty (gh3: the bear relit in workshop mode, the workshop's pointer
elsewhere).

**Line 274**, before `const auto* b = reinterpret_cast<const std::uint8_t*>(g_game.list) - 7;`:

1.11.240: the enable (0x140378d60) writes 0x1430f6dc1, dc2 and dc4, just before the list at dc8, and sets the effect's active
byte only when the list isn't empty then.
