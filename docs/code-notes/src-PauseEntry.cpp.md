# Comments from src/PauseEntry.cpp

The comments taken out of `src/PauseEntry.cpp` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "PauseEntry.h"`:

PauseEntry.cpp - see PauseEntry.h. The pause menu is MainMenu.swf with PauseMode set, the MainMenu object at root.Menu_mc. Its list
is Menu_mc.MainPanel_mc.List_mc, a BSScrollingList whose entryList holds { text, index } objects, filled by MainMenu.InitList as the
menu opens and again as it comes back from its panels. A press dispatches "BSScrollingList::itemPress", which the menu's onMainListItemPress answers by the selected
entry's index; an index it doesn't know only updates the buttons. So the entry is put back whenever it's missing, and a listener
of NGVR's on the list answers its index: the game resumed as the menu's own cancel does (BGSCodeObj.onContinuePress), and NGVR's
menu opened when the pause menu has gone, since it won't open over a game menu.

**Line 38**, before `class Pressed : public Scaleform::GFx::FunctionHandler`:

The listener: the selected entry's index is the entry's, so it was the press.

**Line 65**, after `g_pressed->AddRef();`: NGVR's own reference, never let go

**Line 76**, before `void Put(Scaleform::GFx::Movie* a_movie, GV& a_list)`:

The entry put in the list if it isn't there.
