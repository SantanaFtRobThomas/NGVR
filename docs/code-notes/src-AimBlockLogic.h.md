# Comments from src/AimBlockLogic.h

Every comment taken out of `src/AimBlockLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr::aimblock`:

AimBlockLogic.h - which of the game's SecondaryAttack button events [Input] bBlockAim keeps from it. Tested in tests/AimBlockTests.cpp.

A press is kept or passed whole: once a press is swallowed, everything up to its release is too, so the game never sees half of one
(a release with no press, or a hold that starts mid-way). A fresh press always starts again, in case a menu ate a release.
