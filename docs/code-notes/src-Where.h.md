# Comments from src/Where.h

Every comment taken out of `src/Where.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr::where`:

Where.h - [Debug] bWhereOnF10: where the player, the head and the controllers are, logged with the harness input that puts them back.

**Line 5**, before `void Log(const char* a_why);`:

Two log lines: the state (cell, place, heading, game hour, weather, weapon, menus, the poses as read), and a "where: again" line
with the console commands and sFakeInput entries for a run that recreates it. a_why says what asked (F10, the console).

**Line 8**, before `void PollKey();`:

Once a frame on the render thread: with bWhereOnF10, an F10 press (the game's window has the keyboard) logs.
