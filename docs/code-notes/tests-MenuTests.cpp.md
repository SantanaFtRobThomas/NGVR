# Comments from tests/MenuTests.cpp

Every comment taken out of `tests/MenuTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "ActionsLogic.h"`:

MenuTests.cpp - the menu's hold, the presses it counts, the laser on its picture, its numbers, why a setting is idle, the calibration's
sums, and that the Quick page's switches are in NGVR.ini.

**Line 23**, after `{`: fires once, on the frame the hold reaches its time, and again only after a release

**Line 26**, after `for (int f = 0; f < 300; ++f) {`: 3 s at 100 frames a second, held throughout

**Line 35**, before `Hold s;`:

let go just short of the time: nothing, and the next hold starts from nothing

**Line 40**, before `Hold n;`:

0 seconds: never

**Line 45**, after `{`: a button down as the menu opens is nothing until let go and pressed again

**Line 59**, after `CHECK(s.pressed[1] == kTrigger && s.held[1] == kTrigger);`: pressed again: a click

**Line 61**, after `CHECK(s.pressed[1] == 0 && s.held[1] == kTrigger);`: held: no second press

**Line 67**, after `{`: the hit in the picture's pixels, kept on it

**Line 74**, after `{`: the stick as the wheel

**Line 80**, after `{`: numbers on the page of every setting

**Line 98**, after `{`: grouped by section, in reading order, Debug last, each setting once

**Line 107**, before `r[0].dev = r[3].dev = true;`:

developers' settings: listed only when asked for, and a section left with none goes

**Line 118**, after `{`: why a setting does nothing now

**Line 126**, after `CHECK(IdleBecause("Laser", "fSmoothing", isOn).empty());`: With: never idle

**Line 141**, after `{`: calibration

**Line 165**, after `{`: every switch on the Quick page is in the shipped NGVR.ini, as a switch, and off: the repo's defaults stay off until proven

**Line 180**, after `for (const auto& c : kCalibrated) {`: and every setting the Calibrate page names

**Line 184**, after `for (const auto& r : kRelations) {`: and every setting a relation names is in it too

**Line 188**, before `const auto has = [&](std::string_view a_section, std::string_view a_key) {`:

The Controls page: every setting it shows is in the file, and a list's value there is one of its items.

**Line 205**, after `{`: a list's items, which one a setting is, and what choosing one writes

**Line 212**, before `const auto items = ItemsOf(trigger->values);`:

A control's list: None, every action of ActionsLogic's in its order, then every pad button.

**Line 222**, before `const auto* mode = ChoicesOf("Pipboy", "sMode");`:

The Pip-Boy's mode, picked in the menu and live (play-test item 10 of 2026-11-20).
