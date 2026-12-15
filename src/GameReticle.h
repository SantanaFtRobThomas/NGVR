// the game's ScopeMenu culls the gun and narrows the camera, so NGVR opens its own menu loading the same movie
#pragma once

namespace ngvr::gamereticle
{
    // at GameDataReady, once
    void Register();

    // game's thread, each time Scope's Update runs; -1 for none, and the menu closes after a while with none
    void Want(int a_frame);

    // -1 before any; set as the menu advances, read where its picture is kept
    int Shown();
}
