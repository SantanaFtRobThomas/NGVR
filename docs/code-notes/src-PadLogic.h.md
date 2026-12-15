# Comments from src/PadLogic.h

Every comment taken out of `src/PadLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include <array>`:

PadLogic.h - [Input] sPadRegions: a touchpad's click counted by where the thumb is on it, so wands with no A (the Vive's) have one.
The user, 2026-12-07, on item 16's pictures (TAKE showed A and TAKE ALL X, which the wands don't have): split the pad, "Look how
F4VR handles vive controllers". Fallout 4 VR's way, read from its exe (1.2.72's pad classifier and the per-menu layouts it's called
with) and its help pages for the wands:
- A press within half the pad's radius of its middle is the centre (FO4VR's centre size for its favourites and Pip-Boy, 0.5); past
  it, the quarter the thumb is in: right or left where its direction is within 45 degrees of that side, else up or down.
- Each region is its own button per hand: the right pad's centre activates and talks, its left and right turn; the left pad's touch
  moves, pressed at its top it sprints, its centre is the Pip-Boy.
NGVR keeps its own controls (the Quest's layout) and gives each region one of the same hand's: by default the turning pad's centre
is that hand's A and the rest of it the stick pushed that way, only while pressed; the moving pad's centre is its A (X on the left)
and the rest of it its stick click, its touch moving as before.
Pure logic: tests/PadTests.cpp.

**Line 25**, before `enum class Does : std::uint8_t { None, A, B, Menu, StickClick, Push };`:

What a region's press does: a control of the same hand (its A, B, menu button or stick click, as [Input] routes that control),
the stick pushed fully that way while it's held, or nothing.

**Line 30**, before `inline Region RegionOf(float a_x, float a_y, float a_centre)`:

Where the thumb is, x right and y up, -1 to 1: within a_centre of the middle the centre, else FO4VR's four quarters (the unit
direction's x against cos 45 degrees: right at or past it, left at or past its negative, else up or down by y's sign).

**Line 43**, before `struct Map`:

One pad's regions: what each does (by Region), and whether its touch alone moves the stick (pressOnly: no, only a press does).

**Line 65**, before `inline Map ParseMap(std::string_view a_text, Map a_base, int* a_bad = nullptr)`:

[Input] sTurnPad and sMovePad: "Region:Does, ...", comma-separated, over a_base. Region is Centre, Up, Down, Left, Right, or Edge
(all four of those); Does one of kDoesNames ("Centre" may be spelt "Center"). An entry it can't read is left out and counted in
a_bad.

**Line 101**, before `inline Map MapFrom(std::string_view a_text, bool a_pressOnly, int* a_bad = nullptr)`:

A pad's map from its INI list alone (no region does anything it doesn't name), and whether its touch alone moves the stick.

**Line 109**, before `inline unsigned RegionsDoing(const Map& a_m, Does a_d)`:

The regions whose press is a_d, as bits (1 << Region): the hints' mark for that control (Prompts' PadMarks).

**Line 120**, before `struct Hand`:

One pad through one frame. The region is the one the press started in, kept till it's let go, so a thumb sliding while it's held
doesn't change the button; the click's job after it's let go is the last press's (lastClick), as a tap shorter than [Input]
fStickClickWaitSeconds reaches the game after it's up (InputLogic.h's StepSticks).

**Line 132**, after `float x = 0, y = 0;`: the stick, as everything after reads it

**Line 133**, after `Does  click = Does::StickClick;`: what the pad's click is while it's down, and its last press's once it's up

**Line 135**, before `inline Out Step(Hand& a_h, bool a_click, float a_x, float a_y, const Map& a_m, float a_centre, bool a_pass)`:

a_click the pad pressed; a_x, a_y the thumb; a_pass the click as StepSticks passes it (alone past the wait, or a tap's pulse after),
so a push waits for the other pad as a click does: both pressed is NGVR's two-stick hold (recentre, its menu, adjust mode).

**Line 162**, before `} else if (a_click && a_h.region == Region::Centre && a_h.lastClick != Does::StickClick) {`:

A press-only pad's touch moves nothing, nor its press that's a button.

**Line 164**, before `} else {`:

A centre press that's a button: the thumb near the middle doesn't walk while it's held.

**Line 172**, before `inline Map DefaultTurnMap()`:

The defaults: the turning pad (FO4VR's right) and the moving pad (its left).
