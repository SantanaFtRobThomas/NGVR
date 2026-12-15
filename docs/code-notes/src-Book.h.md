# Comments from src/Book.h

Every comment taken out of `src/Book.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

Book.h - [Book] bWorld: the book menu's model, a comic or magazine you've activated or a note, in the world ahead with the world drawn
behind it, as FO4VR has it, not the flat game's frozen picture on the panel (the user's play test of 2026-11-22c, 2101: "taking the
comic book puts the game into projection mode"). The flat menu makes its model on its first update (0x141034b50: the book's own model,
or Interface's Note01/Note01.nif for a note) and keeps it at +0x118, moving it in the UI's own scene each update as it flies in, turns
and grows over fBookOpenTime (0x1410331e0). Its freeze-frame flags stop the world being drawn behind it (the user's log of 21:00:50:
"presents with no world render: the eyes black with the panel"). With bWorld the flags come off as it opens, as [Lockpick] bWorld
does for the lock, and a copy of its model hangs in the world under the node the player's body hangs from, placed as FO4VR places
its book ([VRUI] fBookModelY 41.8 and Z -7 from the headset, fBookModelScale 1.4), turned and grown as the menu has its own, which is
hidden. The panel keeps the menu's buttons. Only for 1.11.240; read at load.

**Line 18**, after `void Install();`: BookMenu's AdvanceMovie, with [Book] bWorld

**Line 20**, after `bool WorldShown();`: the copy's in the world

**Line 22**, before `bool NoteTextWanted();`:

[Book] bNoteText: a note's copy is in the world and its text is wanted: the menu's movie, which the game draws into render target 19
for the note's page. NoteQuad: the page's corners in the world, top left, top right, bottom left, bottom right as its texture has
them, and the part of the texture the page shows (u0, v0, u1, v1); false with none.

**Line 28**, before `bool NoteOnUi(ID3D11Texture2D*& a_paper, float (&a_uv)[4], float& a_aspect);`:

[Book] bNoteOnUi: a note on the panel, as a projected terminal's screen is: its paper, the page's own texture with no light on it,
and its text over it, the part of each the page spans (a_uv: u0, v0, u1, v1), a_aspect the page's width over its height. The paper
may be null (its texture not found): the text alone then. Present thread. NoteOnUiShown: such a note is up (any thread).
