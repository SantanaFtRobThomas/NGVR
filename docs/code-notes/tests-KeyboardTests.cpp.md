# Comments from tests/KeyboardTests.cpp

Every comment taken out of `tests/KeyboardTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "KeyboardLogic.h"`:

KeyboardLogic.h: [Input] bKeyboard's hold on the controllers, and [Debug] sFakeKeyboard's answer.

**Line 15**, before `Hold h;`:

Up: nothing reaches the game, whatever's pressed; a touch bit (not a press) is left.

**Line 22**, before `Pad q{ Trigger, 1.0f, 0.0f, 0.9f, 0.0f };`:

Gone, the trigger (that pressed Done) still held: still held back, and so is the stick still out.

**Line 27**, before `Pad r{ 0, 0.0f, 0.0f, 0.1f, 0.0f };`:

Let go and back to the middle: free, and a fresh press after that reaches the game.

**Line 35**, before `Hold h2;`:

A button not held while it was up isn't held back after.

**Line 48**, before `Hold h3;`:

The other hand is its own.

**Line 57**, before `CHECK(!ParseFake("").on);`:

[Debug] sFakeKeyboard.

**Line 74**, before `{`:

[Input] fKeyboardDistance: ahead of the head along its heading, below it by the drop, facing it.

**Line 80**, after `CHECK(std::fabs(m[0][0] - 1) < 1e-5f && std::fabs(m[2][2] - 1) < 1e-5f && std::fabs(m[1][1] - 1) < 1e-5f);`: unturned

**Line 84**, before `const float co = std::cos(0.5236f), si = std::sin(0.5236f);`:

Turned 90 degrees left (looking along -X) and pitched 30 degrees: still level, ahead along -X, facing back along +X.

**Line 94**, before `const float head[3][4]{ { 1, 0, 0, 0 }, { 0, 0, 1, 1.5f }, { 0, -1, 0, 0 } };`:

Looking straight down (its -Z is -Y): its top (+Y) points ahead, and that is the heading.

**Line 102**, before `{`:

[Input] bOwnKeyboard: typing, shift for one key, caps for letters, Back by whole characters, the limit in characters.

**Line 135**, before `float widest = 0, narrowest = 1e9f;`:

Every key has both faces, and the rows' widths are near each other, the space bar's row too.
