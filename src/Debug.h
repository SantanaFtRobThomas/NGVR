#pragma once
// Debug.h - [Debug] helpers for unattended runs: console commands run once the main menu is up, a self-quit timer.
namespace ngvr
{
    // Called every presented frame (any thread); schedules work on the game thread through F4SE's task interface.
    void DebugFrame();
    // [General] bHarnessOnly: hooks the swap chain's Present to call DebugFrame and nothing else. Call once the renderer exists.
    bool InstallHarnessPresentHook();
    // Called from the F4SE message listener when a game has loaded (new or saved): starts the [Debug] sLoadedCommands timer.
    void DebugGameLoaded();
    // [Debug] bLogConsole: what the game's console prints goes to the log too. Call once, at plugin load.
    void InstallConsoleLog();
    // [Debug] bLogListener and bLogExplosions: the game's sound listener's place, and each explosion against it, logged. Call once, at
    // plugin load.
    void InstallListenerLog();
    // [Debug] bLogTextInput: each time the game asks for on-screen text input (BSPCVirtualKeyboardDevice: Steam's keyboard on a Steam
    // Deck, nobody elsewhere), logged.
    void InstallTextInputLog();
    // A message for a menu through the game's UI message queue, as the game opens and closes them (a_type: UI_MESSAGE_TYPE, 1 show,
    // 2 reshow). False if there's no queue yet.
    bool QueueMenuMessage(const char* a_menu, int a_type);
    // Seconds since the game loaded (new or saved), or -1 before that.
    float DebugSecondsSinceLoad();
    // [Debug] fDryPressesAfterSeconds: on, and that long since the load.
    bool DryPresses();
    // The laser's click into a movie (a_where) with dry presses: logged as it goes down and up, and never down. a_down otherwise.
    bool DryClick(bool a_down, const char* a_where);
}
