# Comments from src/EffectClears.cpp

Every comment taken out of `src/EffectClears.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "EffectClears.h"`:

EffectClears.cpp - see EffectClears.h.

BSEffectShader::SetupGeometry (ID 2318786, 0x1422261b0 in 1.11.240) fills twelve arrays of four 4-byte values for the lights that
touch a draw. With fewer than four lights (ecx, 0 to 3) it clears what's left of each array, from 0x142226b89:
  mov edx,ecx; mov r8d,4; sub r8d,ecx; shl r8,2
  twelve times: mov rax,[the array's pointer on the stack]; mov rcx,r8; shr rcx,2; lea rdi,[rax+rdx*4]; xor eax,eax; rep stos dword
  (the eleventh stores 0x3a83126f, 0.001, not 0; r8 is shifted back before it), then jmp 0x142226c8c
A rep stos of one to four values pays its microcode's start each time: the four 64-byte blocks of those clears were 2.4% of the
render thread's samples at the user's settings in Diamond City (prh1). Here the same values go in with plain stores: one branch
on the count, then each array's last 4 - count values. The registers are left as the game's code leaves them (rdx the count,
r8 4 - count, rcx and eax 0, rdi 16 past the last array), and rbx and the flags aren't touched or are dead (set again at 0x142226c9f).
The block is entered at 0x142226b89 from two places (the fall-through and 0x1422267d2), so the jump goes there.

**Line 24**, after `constexpr std::uint64_t kBlockHash = 0xc22b544ddcd7c487;`: FNV-1a of the 0x103 bytes from kAt to kBack as 1.11.240 has them

**Line 48**, before `void LoadPointer(Code& c, const Array& a)`:

The array's pointer into rax: mov rax,[rsp+d8] or mov rax,[rbp+d8].

**Line 55**, before `std::vector<std::uint8_t> Make(std::uintptr_t a_base, std::uintptr_t a_back)`:

The cave, laid out to run at a_base and go back to a_back.

**Line 93**, before `constexpr std::size_t kOriginalLength = 0xfa;   // to the jmp at 0x142226c83 (eb 07), which the copy replaces with its own`:

Before the patch goes in, the game's own block (copied from its code as it is in memory, from kAt up to its closing jump) and
the cave run side by side on the same arrays and counts, outside the game's draw: a thunk points rbp and rsp at a buffer that
stands in for the function's frame, puts the count in ecx, jumps to the code under test, and records rdx, r8, rcx, rax and
rdi where it comes back. The whole buffer, arrays and frame, must come out the same, and the five registers too.

**Line 152**, before `for (int k = 0; k < 12; ++k) {`:

the twelve pointers where the function's frame keeps them, each to a 16-byte array in the buffer

**Line 194**, before `auto* own = new REL::Trampoline("NGVR effect clears");`:

Its own space near the game's code, never freed (the game may still draw while NGVR unloads): the cave is about 1 KB, an
eighth of the shared trampoline the call-site hooks use.
