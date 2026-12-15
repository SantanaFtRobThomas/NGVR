# Comments from src/TreeGuard.h

Every comment taken out of `src/TreeGuard.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <atomic>`:

TreeGuard.h - [Camera] bTreeEditsBetweenRenders. Throw and Reload attach, detach and cull parts of the first-person tree from the
camera's update, on a game job thread, and that update sometimes runs while the render thread draws the world (Stereo's "placed the
camera during N of the last 600 world renders"; mrg6 23 of 7800). With the key on, the camera's update skips those modules for a
frame while a world render is under way, and a world render waits for one already editing to finish, so the two never overlap.
A Dekker pair on sequentially consistent atomics: each side writes its own flag, then reads the other's.

**Line 22**, before `inline bool BeginEdit(bool a_on)`:

The camera's update, before the modules that edit the tree: true if they may run this frame. EndEdit after them, either way.

**Line 28**, before `const bool rendering = since != 0 && Now() - since < std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::milliseconds(50)).co`:

A render that started over 50 ms ago and never said it ended doesn't hold edits off, and none is held off more than three
frames in a row, whatever the render does: a wait, never a stop.

**Line 43**, before `inline void RenderStarts(bool a_on)`:

The render thread, at the world render's start and end.
