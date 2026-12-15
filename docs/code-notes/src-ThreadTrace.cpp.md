# Comments from src/ThreadTrace.cpp

Every comment taken out of `src/ThreadTrace.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "ThreadTrace.h"`:

ThreadTrace.cpp - see ThreadTrace.h.

Waits: the game's imports of the kernel's wait functions, timed on the render thread only and grouped by return address, so each wait can
be found in the disassembly. Calls: one small generated thunk per slot of the immediate context's vtable, which adds one to a counter and
jumps on, so it needs no knowledge of a method's arguments. Map gets a typed hook on top, as how it's mapped decides whether a call could
be queued for another thread.

**Line 43**, before `std::atomic<int> g_path{ 0 };`:

Waits
[Debug] bTraceWaits, iSampleRenderThread: whether the render thread is on the frame's path now, from the pose wait's end to the
right eye's last copy (SetPath): what it does then is what a frame's time is made of, while its time outside can go to the pose wait.

**Line 142**, before `constexpr int kSlots = 115;`:

Calls

**Line 171**, before `using UnmapFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*, UINT);`:

[Debug] bTraceSameDiscards: each constant buffer the render thread maps with discard is written by the game into a copy of
NGVR's, filled with kFill first so bytes it leaves alone match too; at the unmap the copy is compared with what the buffer
last took, then copied into the buffer. Unwritten bytes of a discarded buffer are undefined in D3D11, so a buffer whose copy
matches could have kept its last contents without the discard.

**Line 183**, before `struct FloatRange { float lo, hi; };`:

[Debug] sFindConstantFloats: where floats in the ranges asked turn up in those buffers.

**Line 257**, after `if (a_type == D3D11_MAP_WRITE_NO_OVERWRITE) {`: each no-overwrite buffer described once, the first 16

**Line 272**, before `using SetDepthFn = void (STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11DepthStencilState*, UINT);`:

Depth states: which one each stage's draws use, for [Debug] bTraceDepth.

**Line 427**, before `namespace`:

[Debug] iSampleRenderThread: a thread of its own suspends the render thread at the rate asked, reads its instruction pointer and
lets it go. Each sample counts against its module and its 64-byte block there. Under Wine a thread inside a system call is seen at
the call's entry (ntdll, win32u), so waits show as those.

**Line 452**, before `struct Other { DWORD id; HANDLE handle; ULONGLONG cpu; };`:

[Debug] iSampleOtherThreads: the threads, other than the render thread and this one, that used the most processor time since the
last look, at most a_count, opened to sample.

**Line 482**, before `bool AfterCall(std::uintptr_t a_address)`:

Whether a_address follows a call instruction: E8 rel32, or FF /2 with no displacement, an 8-bit one or a 32-bit one (a REX
or SIB byte before them allowed for by the longer forms). Enough to tell a return address from data on the stack.

**Line 500**, after `std::unordered_map<std::uintptr_t, std::uint32_t> blocks;`: 64-byte block's address, samples

**Line 501**, after `std::unordered_map<std::uintptr_t, std::uint32_t> callers;`: NGVR's samples: the word at the stack's top, a leaf's caller

**Line 502**, before `std::uintptr_t ucrtBase = 0, ucrtEnd = 0;`:

The path's samples inside ucrtbase (Wine's memmove and the like, leaves): the first word up the stack that is a return
address into another module, read while the thread is held.

**Line 506**, after `std::map<std::pair<std::uintptr_t, std::uintptr_t>, std::uint32_t> ucrtCallers;`: the first two return addresses outside it

**Line 516**, after `std::unordered_map<std::uintptr_t, std::uint32_t> pathBlocks;`: the samples taken on the frame's path (SetPath)

**Line 607**, before `const std::size_t shown = static_cast<std::size_t>(GetSettings().sampleBlocks);`:

[Debug] iSampleBlocks: the busiest this many, a line for each 100 after the first's
