# Comments from src/UiLists.h

Every comment taken out of `src/UiLists.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr::uilists`:

UiLists.h - the game's 3D menu renderers' lists of glass shapes (Interface3D::Renderer's displayGeometry, +0x90), read and
emptied on different threads. The user's crash of 2026-11-20 18:10 (logs/play/NGVR-20261120-180854-crash): the game's own
image-space pass walked FlatScreenModel's renderer (0x140a3ce30, the walk at 0x140a3d054, its visitor 0x140a3bd10) and read
the list with a count of 2 and no storage, the state the game's emptying (0x140a3ec30) leaves between freeing the storage
(0x141659df0) and zeroing the count. FlatScreenModel turns its renderer off (0x140a3a6f0, which empties the list) from its
UIAdvanceMenusFunctionCompleteEvent sink (0x1409aa070), sent at the end of UI::AdvanceMenus (0x141a81b14), in the UI's frame
job; NGVR's left-eye pass draws the menus without waiting for that job unless [Stereo] bWaitForUiJob is on.

[Debug] bTraceUiLists logs each emptying of a list that had something in it (the renderer, the thread, the caller) and counts
emptyings that ran while another thread walked a list. [Stereo] bGuardUiLists keeps them apart: a lock around the walk and
around each emptying (the game's Disable, Create and destructor, and the render's own), each side waiting a bounded time.
Only for 1.11.240; both read at load.
