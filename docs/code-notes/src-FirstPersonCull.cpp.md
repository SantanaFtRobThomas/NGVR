# Comments from src/FirstPersonCull.cpp

Every comment taken out of `src/FirstPersonCull.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "FirstPersonCull.h"`:

FirstPersonCull.cpp - the first person's root (the hands and the held gun) kept culled or shown as the game last set it, and who
hides it and shows it again, logged.

[Game] bGuardFirstPersonCull. Each frame, on the render's thread, the game decides whether the first person is drawn (0x140c38e30,
ID 2228974, called from Main's draw at 0x140c3342a): only while the root isn't culled (0x140c38eaa), MainMenu isn't open and the
camera isn't the free one (state 3), into the switch at 0x142f97b40. Each world render starts by showing the root, bringing it up
to date and culling it again if that switch is off (0x1421f0e90, its last SetAppCulled a tail call), hides it for the world's
passes (0x1421f2397), shows it for the first person's own (0x1421f2b3e) and at the end (0x1421f823e) only while the switch is on.
So a root culled as a frame starts stays culled: the decision turns the switch off, and then each render culls it again. NGVR's
scope render turns the switch off for itself and always puts it back. The root's flags word is written by three threads at once,
each a read, a change and a write with no lock (batch-1264, a hardware write watch over 3 s with a scoped rifle drawn): the
render's SetAppCulled on the render thread, the game's update on its own (0x14217e063, 0x14217ed3e, 0x14217ed9b), and a job on the
job threads (0x140c5652d). One that read the word while a render had the root hidden and wrote it back after the render showed it
again would leave the root culled, and the game keep it so (inferred: under a dozen instructions from read to write, so only a
thread switch between them; the end state reproduced by ngvr.cullfpraw, such a write never caught). That may be item 82: the hands
and gun went for a second, 0.28 s after a magazine was seated in a scoped rifle (2026-11-24 18:58:42), until [Scope]
fUnstickFirstPersonSeconds showed them again; and 2026-11-22 23:08:39 and 23:47:20, scoped too. The game hides and shows the root
through SetAppCulled (0x1416c86c0, one body, its one direct caller 0x1417c5c75, the rest through the table), so the value it last
gave is the one the game meant. Bit 0 is written outside it too: NiAVObject's constructor (0x1416c91f0) clears it, and hundreds of
whole-word writes from registers can't be told apart in the code. So the guard only shows: as each frame starts, before the
decision, in first person, a root culled though the game's last SetAppCulled showed it has bit 0 cleared, with SetAppCulled's own
mark of a change (bit 29, on it and up its parents), by interlocked writes, so no other bit another thread is writing is lost. A
root shown though the game last culled it is only a WARN. The next time the hands go, the log says which way: a put-back WARN
(another thread's write), a line naming the SetAppCulled that culled it, or a WARN that the game chose not to draw a root that was
shown.

[Debug] bLogFirstPersonCull: each of the game's nine queued hides and shows of the player's roots (its task queue, 0x140c4af90:
ScopeMenu's, VATSMenu's, the zoom to a scope's sights and the camera's) with its place and the gun, weapon and camera states; and
each time the root is found culled or shown as a frame starts when it wasn't as the last one started, the SetAppCulled that last
changed it, with the thread and the return addresses above it. The put-backs and the WARN are logged either way.

**Line 50**, after `constexpr int        kMostQueueLines = 100;`: [Debug] bLogFirstPersonCull's lines a session for the game's queued hides and shows

**Line 51**, after `constexpr int        kMostTurnLines = 200;`: and for the root's turns as frames start, apart, so neither starves the other

**Line 67**, before `std::string Where(std::uintptr_t a_address)`:

An address as the game's own (as re/text.asm has it at the preferred base), or as a module's name and offset.

**Line 84**, before `std::string States()`:

The player's states, read as plain values: safe on any thread, unlike the menus (their lock may be the caller's).

**Line 93**, before `using QueueFn = void(void*, bool, bool);`:

---- The game's task queue for a root of the player's, hidden or shown (0x140c4af90) ----

**Line 140**, before `using SetCulledFn = void(RE::NiAVObject*, bool);`:

---- The root's class's SetAppCulled (NiAVObject's virtual 0x2D): what the game last meant for the root ----

**Line 144**, after `std::atomic<RE::NiAVObject*> g_root{ nullptr };`: the root whose meant value is kept

**Line 147**, before `constexpr std::uintptr_t kRenderSites[] = { 0x1421f0ea6, 0x1421f9f5e, 0x1421f23a9, 0x1421f2b69, 0x1421f2bb5, 0x1421f8259 };`:

The render's own hides and shows of the root (return addresses in 1.11.240): no return addresses kept for them.

**Line 150**, before `struct Change`:

The last SetAppCulled that changed the root, for the frame's start to name.

**Line 155**, after `std::uintptr_t from = 0;`: the return address

**Line 181**, before `using FrameFn = void(void*, std::uint32_t);`:

---- The frame's start, on the render's thread, before the game decides whether the first person is drawn ----

**Line 192**, after `int             g_frameCulled = -1;`: the root's bit as the last frame started, after any put-back

**Line 201**, before `int PutBack(RE::NiAVObject* a_root)`:

Returns the root's bit for the game's decision to read. Only a root culled though the game's last SetAppCulled showed it, in
first person, is shown again: bit 0 is also written outside SetAppCulled (the constructor 0x1416c91f0 clears it, and whole-word
writes from registers can't be told apart in the code), so the guard never culls. The other way is only a WARN.

**Line 215**, before `constexpr __int64 kChanged = static_cast<__int64>(1) << 29;`:

SetAppCulled's mark of a change, bit 29, on the root and up its parents until one has it.

**Line 232**, before `void LogTurn(int a_culled)`:

[Debug] bLogFirstPersonCull: the root culled or shown as this frame starts when it wasn't as the last one did.

**Line 262**, before `static auto* const s_switch = reinterpret_cast<const volatile std::uint8_t*>(REL::Offset{ 0x2f97b40 }.address());`:

The game's other two reasons not to draw the first person, MainMenu and the free camera, aren't play: a shown root left
undrawn in first person is a way the hands go that the guard doesn't cover.

**Line 305**, before `static REL::THookVFT<SetCulledFn> s_hook{ "the first person root's SetAppCulled", REL::Offset{ table - GameBase() }, 0x2D, &HookedSetAppCulled };`:

Hooked on the game's thread as the root first shows up, in its class's table: every object of that class goes through it.
