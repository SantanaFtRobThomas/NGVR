#pragma once
// Debug.h - [Debug] helpers for unattended runs: console commands run once the main menu is up, a self-quit timer.
namespace ngvr
{
    // Called every presented frame (any thread); schedules work on the game thread through F4SE's task interface.
    void DebugFrame();
    // Called from the F4SE message listener when a game has loaded (new or saved): starts the [Debug] sLoadedCommands timer.
    void DebugGameLoaded();
    // Seconds since the game loaded (new or saved), or -1 before that.
    float DebugSecondsSinceLoad();
}
