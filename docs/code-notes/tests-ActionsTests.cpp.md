# Comments from tests/ActionsTests.cpp

Every comment taken out of `tests/ActionsTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "ActionsLogic.h"`:

ActionsTests.cpp - [Input] bSendActions: a button's events as the game's own pad makes them.

**Line 21**, after `{`: Up: nothing. Down: an event each frame, the first at 0 held. Let go: one event, value 0, the whole time. Up again: nothing.

**Line 33**, after `const Step e = StepTrack(t, true, 3.0);`: a second press starts its own count

**Line 36**, after `{`: The actions a control can be: each once, and none of them a pad button's name or None, which the INI reads first.

**Line 45**, after `{`: bFlightActions: the flight's pad buttons are A (Land) and Y (BailOut); the trigger, the Pip-Boy's B and an action with no pad

**Line 46**, before `constexpr std::uint32_t kLandAndBailOut = 0x1000 | 0x8000;`:

button of its own go as actions, Activate (A) and Jump (Y) on the pad. The context's map not read yet (0): all as actions.

**Line 55**, after `{`: bJetpackOnHold: a held Jump on the ground shows down; once off the ground, one frame up, then down for good; let go, up; the

**Line 56**, before `Repress r;`:

next hold gets its own. A hold begun in the air shows up for its first frame, then down: a fresh press either way.

**Line 64**, after `CHECK(StepRepress(r, true, false));`: landed, still held: no second one

**Line 70**, after `CHECK(!StepRepress(r, true, true));`: pressed in the air

**Line 72**, before `Track t;`:

Through StepTrack: the frame up is a let-go event, the next a press at 0 held.

**Line 81**, after `{`: bStepEachReceiver: two receivers' own views of one control. P misses the headset frame the press began in (M ran then): P's

**Line 82**, before `Seen p, m;`:

first step is still a press at 0 held. P misses the let-go's frame too: its next turn is the let-go, the whole hold long.

**Line 84**, after `CHECK(StepSeen(m, true, false, false, 1.000).held == 0.0f);`: M at the press's frame

**Line 85**, after `const Step pFirst = StepSeen(p, true, false, false, 1.007);`: P a frame later

**Line 91**, after `const Step pUp = StepSeen(p, false, false, false, 1.507);`: P's let-go a frame late, not lost

**Line 94**, before `Seen idle;`:

A receiver not called for many frames: a press held all the while comes as a press at 0 held at its next turn; one let go
meanwhile comes as a let-go.

**Line 100**, before `Seen pj, mj;`:

The jetpack's frame up and its press again, each receiver its own: P was away for the airborne frame M had its up in, and
still gets its own up, then the press at 0 held.

**Line 110**, after `const Step pjUp = StepSeen(pj, true, true, true, 2.307, &up);`: P's first airborne turn

**Line 114**, after `CHECK(StepSeen(pj, true, true, true, 2.321, &up).value == 1.0f && !up);`: once a hold

**Line 115**, before `Seen off;`:

With the jetpack off its state resets, so turning it on later starts clean.
