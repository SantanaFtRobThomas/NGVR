# Comments from src/GameReticle.h

The comments taken out of `src/GameReticle.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

GameReticle.h - [Scope] bGameReticle: a scope's reticle from the game's own scope overlay. The flat game draws a scope whose instance
has kHasScope with ScopeMenu over the screen: ScopeMenu.swf's ScopeMenu clip, at the frame the zoom data's overlay picks (SetOverlay,
gotoAndStop(overlay + 1); 21 frames, Default, Fine, Duplex, German, Dot, MilDot and on). The real ScopeMenu also culls the gun and
narrows the camera, so NGVR opens a menu of its own that loads the same movie, draws it with the HUD's renderer and keeps its picture apart, putting the HUD's target back
(Stereo.cpp's OwnMenuRender), and PSScope draws it in the scope's picture in place of the crosshair.

**Line 12**, before `void Register();`:

Registers the menu with the game's UI. GameDataReady, once.

**Line 15**, before `void Want(int a_frame);`:

The game's thread, each time Scope's Update runs: the overlay frame the drawn scope wants (the zoom data's overlay, or [Scope]
iGameReticleFrame), -1 for none. Opens the menu when one is wanted and closes it after a while with none.

**Line 19**, before `int Shown();`:

The frame the menu's movie shows now, -1 before any: set as the menu advances, read where its picture is kept.

**Line 22**, before `bool Cycling();`:

[Debug] bDumpGameReticles: the menu steps through every frame, one each half second, whatever the scope wants.
