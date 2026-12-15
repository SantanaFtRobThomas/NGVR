# Comments from src/SubmitQueue.h

The comments taken out of `src/SubmitQueue.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

SubmitQueue.h - [Game] iSubmitThread: the game's D3D11 calls on the immediate context handed to a thread of NGVR's own, so DXVK's
D3D11 front end (36 to 40% of the render thread's frame path at Diamond City, sqs1) runs beside the render thread, not inside it.

Every slot of the immediate context's vtable through ID3D11DeviceContext4 is hooked, before any other hook on it. A call that only
sets state or draws is written into a queue with its arguments copied and its objects held, and the queue's thread makes it on DXVK
in the same order. A call that returns something (a getter, GetData, a read map) or is rare empties the queue first and is made at
once. Code that reaches the GPU other than through the vtable (Streamline, the headset's Submit, Present, DXVK's extension
interfaces) empties it first too (Direct), or is put in the queue (Run).

iSubmitThread: 0 off (the vtable untouched), 1 census (every call counted by slot and thread, the direct ones by caller, made at
once), 2 queued and made on the render thread itself when the queue empties (for proving the replay), 3 queued for NGVR's thread.

**Line 23**, before `void Install(ID3D11Device* a_device, ID3D11DeviceContext* a_context);`:

Before any other hook on a_context's vtable. Refuses (a warning) when a slot already points outside DXVK's d3d11.dll.

**Line 26**, before `void OnPresent();`:

From HookedPresent's start: the render thread, the one the queue serves, is the one that presents. Every 600 frames, the log.

**Line 29**, before `class Direct`:

A scope in which this thread's calls go straight to DXVK, the queue emptied first and left empty.

**Line 41**, before `void* RunSlot(void (*a_call)(void*), std::size_t a_size);`:

a_fn in the calls' order: on the queue's thread when queued, at once otherwise. Space for a callable of a_size bytes, or
nullptr to call it now; RunCommit once it's in place.
