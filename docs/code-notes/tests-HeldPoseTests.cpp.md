# Comments from tests/HeldPoseTests.cpp

Every comment taken out of `tests/HeldPoseTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "HeldPoseLogic.h"`:

HeldPoseTests.cpp - magpose's holds: the right hand's own, the fingers, a magazine mod's set, and where the adjust mode saves.

**Line 21**, after `{`: the fingers' text: 15 curls, held to 0 to 1, nothing else

**Line 32**, after `{`: a section's kept lines, as magpose writes them: the gun's right hold and fingers, a round's, and a mod's four

**Line 57**, before `std::string mod = "stale";`:

the set in use: the fitted mod's when it has one, else the gun's

**Line 63**, after `{`: a hand's hold: the right's own as it is, else the left's mirrored; none is the zero grip

**Line 75**, after `{`: the adjust mode: what it changes is what's shown, and it's saved where that came from

**Line 106**, after `{`: the sticks change the grip as it's kept: the right's own, else the left's, so left-handed they act mirrored as before

**Line 117**, after `{`: the fingers: a hand's own, else the left's as they are

**Line 135**, after `{`: a kept line set: its key spelled as it was, its comment dropped; added only when asked

**Line 143**, after `{`: a thing's saved holds: read as written, the right's own or none, names kept, a section with nothing that reads dropped

**Line 151**, after `CHECK(HoldFor(bottle, 1).from == HoldFrom::kLeftMirrored);`: the right hand takes the left's mirrored

**Line 154**, before `std::map<std::string, std::string> again;`:

Written and read again, the same.
