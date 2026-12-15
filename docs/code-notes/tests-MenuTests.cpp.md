# Comments from tests/MenuTests.cpp

The comments taken out of `tests/MenuTests.cpp` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "ActionsLogic.h"`:

MenuTests.cpp - the menu's hold, the presses it counts, the laser on its picture, its numbers, why a setting is idle, the calibration's
sums, and that the Quick page's switches are in NGVR.ini.

**Line 59**, after `CHECK(s.pressed[1] == kTrigger && s.held[1] == kTrigger);`: pressed again: a click

**Line 61**, after `CHECK(s.pressed[1] == 0 && s.held[1] == kTrigger);`: held: no second press

**Line 126**, after `CHECK(IdleBecause("Laser", "fSmoothing", isOn).empty());`: With: never idle

**Line 165**, after `{`: every switch on the Quick page is in the shipped NGVR.ini, as a switch, and off: the repo's defaults stay off until proven

**Line 188**, before `const auto has = [&](std::string_view a_section, std::string_view a_key) {`:

The Controls page: every setting it shows is in the file, and a list's value there is one of its items.

**Line 212**, before `const auto items = ItemsOf(trigger->values);`:

A control's list: None, every action of ActionsLogic's in its order, then every pad button.

**Line 222**, before `const auto* mode = ChoicesOf("Pipboy", "sMode");`:

The Pip-Boy's mode, picked in the menu and live (play-test item 10 of 2026-11-20).
