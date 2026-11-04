#pragma once
// HandHud.h - pieces of the game's HUD on the hands and around the head, cut from the UI layer by where the HUD movie
// has them, so a UI mod that moves them moves the cut with them.
namespace ngvr::handhud
{
    void DumpMovie();   // [Debug] bDumpHudMovie: the HUD movie's display tree into the log, on the UI thread
}
