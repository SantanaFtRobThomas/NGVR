# Comments from src/GameSpeed.cpp

Every comment taken out of `src/GameSpeed.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 32**, before `const auto site = REL::Relocation<std::uintptr_t>{ REL::ID{ 2267969 } }.address() + 0x5F;`:

The frame timer (CommonLibF4 has no name; Address Library 2267969, 0x14165ba10 in 1.11.240; High FPS Physics
Fix's AID::Untie) computes the frame's delta in ms and clamps it: `mov eax,0xa6` (166 ms max), then
`mov r10d,0x8` at +0x5F (8 ms min), `cmp rcx,r10; cmovb rax,r10`. The immediate's low byte is at +0x61.

**Line 52**, before `struct StepPatch`:

The three patches of InstallPhysicsStepPatches, kept with the game's own bytes so [Game] bPhysicsStepGameInVats can put the
game's back while VATS is up and NGVR's again after.

**Line 61**, after `bool      g_stepPatched = false;`: NGVR's bytes are in; the main thread only after the install

**Line 80**, before `bool InstallPhysicsStepPatches()`:

Havok's step: the engine keeps an adaptive fixed step (0x143d87e90, between 1/60 and 1/30 s), takes
floor(frame delta / step) substeps (at most 6) and carries the remainder (0x143d87e94). At 72 Hz that is 0 or 1
substeps on alternating frames: physics judder. High FPS Physics Fix (MIT, "FixStuttering") makes it one
substep of the frame's own length; these are its three patches, at the same offsets in 1.11.240 (re/text.asm):
  2277709+0x122  minss xmm4,[1/30]      ->  movss xmm4,xmm6 (the frame time), nop
  2277709+0x169  cvttss2si rcx,xmm5     ->  mov ecx,1 (one substep)
  2277710+0x19B  movss [remainder],xmm1 ->  nop (no remainder carried)

**Line 92**, after `const std::uint8_t minss[]{ 0xF3, 0x0F, 0x5D, 0x25 };`: minss xmm4, [rip+disp32]

**Line 122**, before `namespace`:

[Game] bPhysicsStepFractional: Havok's step from the frame's real length, not the game's whole milliseconds. The step function
(2277709, 0x141874260, the one bPhysicsStepPerFrame patches) takes the frame's time as its one float, then two bools. Main::OnIdle
(2228917, CommonLibF4's name) calls it at +0xEB, and 2228926 at +0x92, each with BSTimer's delta (2703181, CommonLibF4's
QGameDeltaTime): the timer's +0x10, its whole-ms delta times the time multiplier, beside +0x14, the delta before it (CommonLibF4's
realTimeDelta; BSTimer's update, 2267969, writes both). The hook times the calls itself and hands on that, times the same multiplier
(gamespeed::FractionalStep, tested). The other three calls, on loads, keep the game's.

**Line 134**, before `void StepGameWhileVats()`:

[Game] bPhysicsStepGameInVats. With NGVR's one step a frame, VATS's slowed world (x0.04) gave Havok a step of a fraction of a
millisecond every frame, and the NPCs' hair cloth (Hair_Cloth_Root, Ponytail_C_Cloth) drifted further from their heads each
second VATS was up: 778 to 2680 units in batch-506's three runs with the patch, 11 throughout its three without (the user's
play test, 2026-11-16, F10 2332 to 2336: hair stretched into the sky). While VATS is up the game's bytes go back, its 60 Hz
substeps with the remainder carried; as it goes NGVR's come back, the remainder (ID 2704760) cleared, as it never carries one.

**Line 199**, before `namespace`:

What Havok did: substeps and the step length, from the engine's globals (Address Library 2704764, 2704758 and
2704760: 0x143d87ea4, 0x143d87e8c, 0x143d87e94 in 1.11.240, written by the step code above). HIGGS's row 14
(docs/HIGGS.md) asks how long a step is at the headset's rate, and how many a frame: so every frame is counted.

**Line 211**, after `int   counts[4]{};`: frames with 0, 1, 2, and 3 or more substeps

**Line 212**, after `int   stepped = 0;`: frames with any

**Line 213**, after `float least = 1e9f, most = 0, sum = 0;`: the step's length on those, s
