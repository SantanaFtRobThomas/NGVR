# Comments from src/SeatLogic.h

Every comment taken out of `src/SeatLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

SeatLogic.h - [Camera] bSeatMovesView: the view's feet in a seat, eased over the game's jumps. Pure, for the tests.

**Line 8**, before `constexpr float kJumpUnits = 10.0f;`:

A step of the target (where the body's head puts the feet, or the player's place) further than this in one update is a jump of
the game's, not the body moving: the way in moved the player and the body 48 units in one frame (fur0), and the way out's first
frame had the seated head left stale 38 units off. The body's own walk and turn move the head about a unit an update.

**Line 15**, after `math::Vec3 target{};`: the last target

**Line 20**, before `inline math::Vec3 Step(Glide& a_g, const math::Vec3& a_target, const math::Vec3& a_from, float a_dt, float a_speed, bool* a_jumped = nullptr)`:

One update: a_target this update, a_from where the view was as the seat began (used on the first update only), a_dt seconds since
the last, a_speed units a second the offset eases out at. Returns the feet to show. A jump goes into the offset, so the feet shown
don't move with it; the offset then shrinks along its length at a_speed.

**Line 39**, before `inline float FadeAlpha(int a_phase, float a_seconds, float a_fade)`:

bFadeIntoSitting: how black, from the phase and the seconds in it. 1 and 3 fade out (into the seat, out of it), 2 and 4 back in.
