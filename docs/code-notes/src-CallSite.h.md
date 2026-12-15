# Comments from src/CallSite.h

Every comment taken out of `src/CallSite.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <cstdint>`:

CallSite.h - the one check that a call site in the game's code is what a hook expects: a rel32 call (E8, or a jmp's E9) at an
address, and where it goes. Every call-site hook checks this before it goes in, so a game update that moves either is refused,
not hooked with the wrong signature.

**Line 11**, before `inline std::uintptr_t Target(std::uintptr_t a_at)`:

Where the 5-byte rel32 call or jump at a_at goes.

**Line 19**, before `inline bool Is(std::uintptr_t a_at, std::uintptr_t a_to, std::uint8_t a_op = 0xE8)`:

a_at is an a_op (E8: call) to a_to.

**Line 25**, before `inline bool CallsTo(std::uint64_t a_id, std::ptrdiff_t a_offset, std::uint64_t a_to, std::uint8_t a_op = 0xE8)`:

The function a_id, a_offset bytes in, calls the function a_to (Address Library IDs both).
