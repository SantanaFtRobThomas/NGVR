# Comments from src/Debug.h

Every comment taken out of `src/Debug.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr`:

Debug.h - [Debug] helpers for unattended runs: console commands run once the main menu is up, a self-quit timer.

**Line 5**, before `void DebugFrame();`:

Called every presented frame (any thread); schedules work on the game thread through F4SE's task interface.

**Line 7**, before `bool InstallHarnessPresentHook();`:

[General] bHarnessOnly: hooks the swap chain's Present to call DebugFrame and nothing else. Call once the renderer exists.

**Line 9**, before `void DebugGameLoaded();`:

Called from the F4SE message listener when a game has loaded (new or saved): starts the [Debug] sLoadedCommands timer.

**Line 11**, before `void InstallConsoleLog();`:

[Debug] bLogConsole: what the game's console prints goes to the log too. Call once, at plugin load.

**Line 13**, before `void InstallListenerLog();`:

[Debug] bLogListener and bLogExplosions: the game's sound listener's place, and each explosion against it, logged. Call once, at
plugin load.

**Line 16**, before `bool QueueMenuMessage(const char* a_menu, int a_type);`:

A message for a menu through the game's UI message queue, as the game opens and closes them (a_type: UI_MESSAGE_TYPE, 1 show,
2 reshow). False if there's no queue yet.

**Line 19**, before `float DebugSecondsSinceLoad();`:

Seconds since the game loaded (new or saved), or -1 before that.

**Line 21**, before `bool DryPresses();`:

[Debug] fDryPressesAfterSeconds: on, and that long since the load.

**Line 23**, before `bool DryClick(bool a_down, const char* a_where);`:

The laser's click into a movie (a_where) with dry presses: logged as it goes down and up, and never down. a_down otherwise.
