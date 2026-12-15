#pragma once
namespace ngvr
{
    // any thread, every presented frame; game-thread work goes through F4SE's task interface
    void DebugFrame();
    // call once the renderer exists
    bool InstallHarnessPresentHook();
    void DebugGameLoaded();
    // call once, at plugin load
    void InstallConsoleLog();
    // call once, at plugin load
    void InstallListenerLog();
    // type values are the game's UI_MESSAGE_TYPE: 1 show, 2 reshow
    bool QueueMenuMessage(const char* a_menu, int a_type);
    float DebugSecondsSinceLoad();
    bool DryPresses();
    bool DryClick(bool a_down, const char* a_where);
}
