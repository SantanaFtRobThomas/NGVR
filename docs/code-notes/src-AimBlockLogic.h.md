# Comments from src/AimBlockLogic.h

The comments taken out of `src/AimBlockLogic.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr::aimblock`:

AimBlockLogic.h - which of the game's SecondaryAttack button events [Input] bBlockAim keeps from it. Tested in tests/AimBlockTests.cpp.

A press is kept or passed whole: once a press is swallowed, everything up to its release is too, so the game never sees half of one
(a release with no press, or a hold that starts mid-way). A fresh press always starts again, in case a menu ate a release.

**Line 15**, before `inline bool Swallow(Gate& a_gate, bool a_down, bool a_fresh, bool a_gun, bool a_enabled)`:

a_down: the button's value isn't 0. a_fresh: it went down this event (held for 0 s). a_gun: a gun is drawn. a_enabled: the setting.
True: the game mustn't see this event.
