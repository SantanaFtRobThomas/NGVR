# Comments from tests/WorkshopTests.cpp

Every comment taken out of `tests/WorkshopTests.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "WorkshopLogic.h"`:

WorkshopTests.cpp - [Workshop]'s pure logic (WorkshopLogic.h).

**Line 11**, after `{`: The names follow PlacementStatusValue's order.

**Line 20**, after `{`: The list: case and spaces don't matter; what can't be let through is set aside.

**Line 31**, after `{`: The solver's status at the end of its frame.

**Line 43**, after `{`: PlaceCurrentReference's test: its own write first, then the solver's reason.

**Line 51**, after `{`: One call of the game's rotate or push and pull, for a speed a second.

**Line 64**, after `{`: The longer axis wins with push and pull; without it the stick's x always turns.

**Line 68**, after `CHECK(SplitStick(0.5f, 0.5f, true).turn == 0.5f);`: a tie turns

**Line 70**, after `{`: Kept from the d-pad while it works what's held, and till it's back in the middle.

**Line 75**, after `CHECK(!StepStickKept(kept, false, 0.1f, 0.1f, 0.25f) && !kept);`: back in the middle

**Line 77**, after `CHECK(StepStickKept(kept, true, 0, 0, 0.25f) && !kept);`: working what's held, centred

**Line 79**, after `{`: The line averaged over a time; a frame's second caller adds nothing; a still hand adds each frame; a jump starts again.

**Line 83**, after `for (int k = 0; k < 10; ++k) m.Step(k + 1, o, ahead, 300, 0.011 * k, 0.1f, 6);`: held still

**Line 95**, after `CHECK(std::fabs(m.outAlong.x - std::sin(a)) < 1e-4f);`: caught up

**Line 106**, after `{`: Nudge steps: the list in its own order, spaces allowed, the bad ones left out, the fallback for nothing usable.

**Line 123**, after `{`: Nudge frames: by name in any case, and round in order.

**Line 129**, after `{`: Nudge axes. World: its own. Player and Object: X right of the heading, Y along it; headings clockwise from north (+Y).

**Line 141**, after `const float h = 0.7f;`: X and Y stay square to each other and level

**Line 145**, after `{`: Nudge actions by name.

**Line 159**, after `{`: The nudge wheel's buttons.

**Line 162**, after `CHECK((b == std::vector<std::string>{ "+x", "drop", "place", "-yaw" }));`: lower case, each once, order kept

**Line 169**, after `{`: [Workshop] sPaletteButtons: switch keys in any case, with or without the b, each once, eight at most; the default when none.

**Line 181**, after `{`: bPushAlongGround: gmr3's case, the line 20 degrees down from 87 above the Wall, the hold point 369 along it 39 under.

**Line 187**, before `const float level = std::sqrt(1 - 0.34f * 0.34f);`:

The line 20 degrees down toward +x+y, lifted by that: its point 369 along is 10 over the Wall.

**Line 197**, after `{`: sFacing=pointer: the line's heading, clockwise from +y as the engine's, 0 to 2 pi, whatever its length or pitch.

**Line 207**, after `{`: bTwoModes: the menu wanted is Spawn; something held without it is Carry; else General.

**Line 212**, after `{`: General: the pointing hand's trigger and A only with something pointed at; the sticks walk and turn; no menu.

**Line 217**, before `r = TwoModeRouteOf(TwoMode::Spawn, true, false, true);`:

Spawn: the off hand's stick browses, the pointing hand's works what's held, the off trigger places, the menu shows.

**Line 222**, before `r = TwoModeRouteOf(TwoMode::Spawn, true, true, false);`:

A grip gives both sticks back; the trigger still places.

**Line 225**, before `r = TwoModeRouteOf(TwoMode::Carry, true, false, true);`:

Carry: Spawn's controls, no menu and no browsing.

**Line 228**, before `r = TwoModeRouteOf(TwoMode::Spawn, true, false, true, true);`:

bPlaceOnPointingTrigger: Spawn and Carry place with the pointing hand's trigger; General is as it was.

**Line 236**, after `{`: The tap: General to Spawn; Spawn to General, letting go of what's held; Carry to General, putting it back.

**Line 246**, after `{`: A tap as it's let go before the hold; a hold once as it passes; with no hold, a tap as it goes down.

**Line 253**, after `{`: The pointed actions by name.

**Line 259**, after `{`: A stick changes hands only near the middle; kept from both till then.

**Line 261**, after `CHECK(!StickHandOver(ours, false, 0.9f, 0, 0.25f) && !ours);`: walking
