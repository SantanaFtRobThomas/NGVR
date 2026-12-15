# Comments from src/Shake.h

The comments taken out of `src/Shake.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

Shake.h - [Camera] bNoCameraShake, a comfort option: the game's camera shakes taken out of the view. Every shake (Game.ShakeCamera,
an explosion, a creature's step or rise, a scene) sets the shake's strength and time, and each camera state's update has the shake
turn the camera from them; with the option the strength is zero before that turn is worked out.
