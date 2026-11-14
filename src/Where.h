#pragma once
// Where.h - [Debug] bWhereOnF10: where the player, the head and the controllers are, logged with the harness input that puts them back.
namespace ngvr::where
{
    // Two log lines: the state (cell, place, heading, game hour, weather, weapon, menus, the poses as read), and a "where: again" line
    // with the console commands and sFakeInput entries for a run that recreates it. a_why says what asked (F10, the console).
    void Log(const char* a_why);
    // Once a frame on the render thread: with bWhereOnF10, an F10 press (the game's window has the keyboard) logs.
    void PollKey();
}
