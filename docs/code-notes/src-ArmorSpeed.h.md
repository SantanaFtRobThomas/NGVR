# Comments from src/ArmorSpeed.h

Every comment taken out of `src/ArmorSpeed.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr::armorspeed`:

ArmorSpeed.h - [Camera] fPowerArmorTransitionSpeed: the way into and out of power armor played faster.

**Line 5**, before `void Update(const RE::PlayerCamera* a_cam);`:

Each camera update (Camera.cpp): starts and ends the faster clock with camera state 9 in a power armor frame.

**Line 7**, before `bool Active();`:

The player is on the way into or out of power armor and it's being played faster: the camera holds the view where the player
stood rather than following the body (Camera.cpp), as a sped-up follow would lurch.

**Line 10**, before `float FadeAlpha();`:

[Camera] fPowerArmorFadeSeconds: how black the eyes are now, 0 to 1, for the way into or out of power armor. Any thread.

**Line 12**, before `void NoteActivateHeld(bool a_held);`:

[Camera] fPowerArmorFadeHoldSeconds: Activate is held to the game in power armor, in play, this poll (Input.cpp). Any thread.

**Line 14**, before `void DrawFaster(bool a_on, const char* a_why);`:

[Hands] fEquipAnimationSpeed: a draw begins (a_on) or is done; a_why for the log. The player's animation that much faster in
between, at most a second of real time. Any thread.
