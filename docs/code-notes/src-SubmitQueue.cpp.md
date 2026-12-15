# Comments from src/SubmitQueue.cpp

Every comment taken out of `src/SubmitQueue.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "SubmitQueue.h"`:

SubmitQueue.cpp - [Game] iSubmitThread: the immediate context's calls queued for a thread of NGVR's own (SubmitQueue.h).

The render thread is the one that presents. Its calls that only set state, copy or draw are written into a command buffer as records,
their arguments copied and their objects held for the frame, and replayed in order on DXVK by whoever holds the context's lock: NGVR's
thread (stage 3), or the render thread itself when it next needs the queue empty (stage 2, for proving the replay). Calls that return
something empty the queue first and go straight to DXVK under the lock. So do calls from any other thread.

Buffers mapped with DISCARD get memory of the queue's own, copied into DXVK's fresh memory when the queue reaches the unmap. A buffer
mapped with NO_OVERWRITE (the game's ring of vertices) is mapped on DXVK once, the queue empty, and DXVK's pointer is handed out after
that, as DXVK's own NO_OVERWRITE does; its DISCARD empties the queue and maps on DXVK, which moves the pointer.

**Line 27**, after `constexpr int kSlots = 149;`: ID3D11DeviceContext4's vtable, d3d11_3.h's order

**Line 61**, before `constexpr GUID kIIDDxvkExtContext{ 0xfd0bca13, 0x5cb6, 0x4c3a, { 0x98, 0x7e, 0x47, 0x50, 0xde, 0x2c, 0xa7, 0x91 } };`:

DXVK's extension context (d3d11_interfaces.h in DXVK, zlib licence): answers QueryInterface only on DXVK.

**Line 67**, after `DWORD g_render = 0;`: the thread that presents

**Line 73**, after `std::string Where(void* a_at);`: a code address as module+offset, the game's as its address

**Line 78**, before `enum : int { kCostPlain, kCostArray, kCostShader, kCostBuffers1, kCostMap, kCostUnmap, kCostVb, kCostOm, kCostBlend, kCostHold, kCosts };`:

The render thread's time in the queued calls by kind: every 16th call of each timed with the processor's counter, in the log.

**Line 94**, before `std::uint64_t g_calls[kWhys]{};           // a call to each slot, queued or not`:

---- counts, the render thread's unless said

**Line 95**, after `std::uint64_t g_calls[kWhys]{};`: a call to each slot, queued or not

**Line 103**, after `std::uint64_t g_behind = 0, g_behindBy[kWhys]{}, g_drainWaitTicks = 0;`: NGVR's thread at a drain: bytes of records not made yet, the wait for it to stop

**Line 105**, after `std::uint64_t g_seg[7]{}, g_segCalls[7]{};`: stretches between drains of 0, 1-15, 16-63, 64-255, 256-1023, 1024-4095, more calls

**Line 141**, before `struct Rec`:

---- the queue

**Line 161**, before `struct alignas(64) ReadLine { std::uint64_t gen = 1, pos = 0; };   // under the lock: how far the queue's been made`:

What both threads write sits on lines of its own, so neither thread's writes take the other's lines away on every record.

**Line 164**, after `struct alignas(64) LockLine { SRWLOCK lock = SRWLOCK_INIT; std::atomic<DWORD> owner{ 0 }; };`: owner: DXVK's calls on itself from there go straight to it

**Line 166**, after `struct alignas(64) ConsumerLine { std::atomic<std::uint64_t> ticks{ 0 }, batches{ 0 }, sleeps{ 0 }; };`: NGVR's thread's counts

**Line 204**, before `void Consume(bool a_yield)`:

Under the lock: the records published so far, in order. a_yield: NGVR's thread, which stops early when the render thread wants them.

**Line 228**, after `alignas(64) Pending g_pending[16]{};`: buffers mapped with DISCARD into the arena, not unmapped yet

**Line 230**, before `struct Ring { ID3D11Resource* res; D3D11_MAPPED_SUBRESOURCE m; std::uint64_t used; };`:

The game maps a few big rings so and a buffer of its own for each of some hundreds of things it draws (241 at Diamond City). Each is
held while in the table, so its address can't come back as another buffer's; one not mapped for 600 frames is let go.

**Line 280**, before `void CheckRing()`:

Under the lock with the queue empty, now and then: a ring's pointer as DXVK has it, against the one handed out.

**Line 297**, before `void DrainLocked(int a_why, void* a_at)`:

The render thread: the queue emptied, by NGVR's thread or this one, and left locked.

**Line 325**, after `++g_gen;`: empty: the buffers again from their start

**Line 334**, before `struct HoldSlot { IUnknown* p; std::uint32_t epoch; };`:

---- holding the objects records name, once a frame each

**Line 388**, before `inline bool Queue(ID3D11DeviceContext* a_c) { return g_stage >= 2 && Tid() == g_render && !g_directDepth && a_c == g_ctx; }`:

The render thread's call, to be queued: stage 2 or 3, not in a Direct scope.

**Line 391**, before `struct Outside`:

A call that goes straight to DXVK: counted; the render thread's empties the queue first, another thread's takes what's published
to DXVK first; both under the lock until the call returns. a_drainKind (the census): a call that will empty the queue.

**Line 400**, after `if (t == g_lockLine.owner.load(std::memory_order_relaxed)) return;`: DXVK calling itself: OMGetRenderTargets is its OMGetRenderTargetsAndUAVs

**Line 435**, before `template <class T> constexpr bool kValueOrObject = std::is_arithmetic_v<T> || std::is_enum_v<T> || (std::is_pointer_v<T> && std::is_base_of_v<IUnknown`:

---- hooks by kind

**Line 442**, before `template <int S, class M> struct Plain;`:

Every argument a number or an object.

**Line 466**, before `template <int S, class M> struct Array;`:

(start slot, count, objects)

**Line 492**, before `template <int S, class M> struct Shader;`:

(shader, class instances, count): queued without class instances

**Line 515**, before `template <int S, class M> struct Buffers1;`:

(start slot, count, buffers, first constants, constant counts)

**Line 543**, before `template <int S, class M> struct Drain;`:

Straight to DXVK, the queue emptied first.

**Line 556**, before `bool IsBuffer(ID3D11Resource* a_r)`:

---- the rest, one by one

**Line 635**, before `if (ring) ++g_ringDiscards;`:

A ring's first map or its DISCARD: DXVK's pointer, the queue empty, kept for the NO_OVERWRITE maps after.

**Line 660**, before `if (SUCCEEDED(hr) && a_r && a_out && write && Tid() == g_render)`:

A ring mapped in a Direct scope still moves DXVK's pointer.

**Line 696**, before `struct EndSlot { ID3D11Asynchronous* a; std::uint64_t seq; };`:

End and GetData: with NGVR's thread, a query whose End the queue hasn't reached isn't ready, without emptying the queue.

**Line 748**, before `using DiscardFn = void(STDMETHODCALLTYPE*)(ID3D11DeviceContext*, ID3D11Resource*);`:

DiscardResource can move a ring's memory on DXVK.

**Line 877**, before `template <int S, class T>`:

(count, items): viewports 44, scissor rectangles 45

**Line 899**, before `template <int S, bool Flags>`:

CopySubresourceRegion 46, and 115 with its flags

**Line 948**, before `template <int S, bool Flags>`:

UpdateSubresource 48, and 116 with its flags: buffers queued with their bytes, textures straight to DXVK

**Line 1008**, before `template <int S, class V, class T>`:

(view, four values): ClearRenderTargetView 50, ClearUnorderedAccessViewUint 51, ClearUnorderedAccessViewFloat 52

**Line 1089**, before `template <int S>`:

SetMarkerInt 141, BeginEventInt 142: the label copied

**Line 1111**, before `struct EpochRec : Rec { std::uint32_t list; };`:

The previous frame's held objects let go once the queue reaches this frame's start.

**Line 1124**, before `DWORD WINAPI ConsumerMain(void*)`:

---- NGVR's thread
