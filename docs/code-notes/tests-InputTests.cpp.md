# Comments from tests/InputTests.cpp

Every comment taken out of `tests/InputTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "InputLogic.h"`:

InputTests.cpp - the stick clicks: alone the game's, both together NGVR's hold, and a quick tap still reaching the game.

**Line 13**, before `void Run(Sticks& a_s, bool a_left, bool a_right, int a_frames, int a_passed[2], float a_wait = kWait)`:

Runs a_frames polls with the clicks as given, and counts the polls on which each reached the game.

**Line 25**, after `{`: a hold of 0.4 s: a click held 0.3 s never counts; held 0.5 s it counts from 0.4 s on, once let go it stops; 0 counts at once

**Line 38**, after `{`: bHandStickSteps: the laser's hand steps, the other turns; no laser, no hand

**Line 43**, after `{`: the left 0.1 s before the right, held 2 s, the right let go 0.3 s before the left: nothing reaches the game

**Line 52**, after `{`: the left alone, held half a second: the game sees it from the wait on, until it's let go

**Line 61**, after `{`: a quick tap of the right: shown to the game after it's let go, for the wait, then not

**Line 82**, after `{`: no wait: as before, each alone at once, both together nothing

**Line 92**, after `{`: what a stick is for, as the INI writes it

**Line 96**, after `{`: a flick up: on past the threshold, held while it stays past half of it, off below; then down

**Line 136**, after `{`: Pad names, and the game's codes for them.

**Line 146**, after `{`: fVatsNearHeadMetres: a press begun near the head passes until let go, wherever the hand goes; one begun far never does

**Line 148**, after `CHECK(StepNearGate(g, true, 0.2f, 0.3f));`: pressed by the head

**Line 150**, after `CHECK(!StepNearGate(g, false, 0.9f, 0.3f));`: let go

**Line 151**, after `CHECK(!StepNearGate(g, true, 0.5f, 0.3f));`: pressed far off

**Line 158**, after `CHECK(StepNearGate(g, true, 5.0f, 0.0f));`: 0: every press, as before

**Line 161**, after `{`: [Workshop] bHoldToEnter: a gated tap reaches the game on release for the tap's length; a hold fires once and never reaches it

**Line 164**, after `for (int f = 0; f < 20; ++f) { const auto st = StepHoldOrTap(g, true, true, kDt, 0.5f, 0.1f); toGame += st.toGame; fired += st.fire; }`: 0.2 s

**Line 169**, after `for (int f = 0; f < 200; ++f) { const auto st = StepHoldOrTap(g, true, f == 0, kDt, 0.5f, 0.1f); toGame += st.toGame; fired += st.fire; }`: 2 s hold

**Line 178**, after `{`: fPowerArmorOnHandTapSeconds: a capped press passes for the cap and then not, until let go; an uncapped one all the way
