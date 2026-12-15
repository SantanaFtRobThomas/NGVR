# Comments from src/BipodLogic.h

The comments taken out of `src/BipodLogic.h` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 29**, before `inline Xform Shifted(const Rest& a_rest, Xform a_wanted)`:

The controllers' gun moved as it was drawn when it latched.

**Line 36**, before `inline bool Latch(Rest& a_rest, const Xform& a_wanted, const math::Vec3& a_shift, const math::Vec3& a_anchor, const math::Vec3& a_grip, float a_least)`:

Latch the gun as drawn, the controllers' a_wanted moved by a_shift, resting on a_anchor. Not with the palm nearer the point than
a_least: it gives no aim.

**Line 48**, before `inline Xform Rested(Rest& a_rest, const Xform& a_wanted, float a_least)`:

Where the latched gun is, with the controllers wanting it at a_wanted: turned from as it latched the least that lays the line from
the point it rests on to its palm along the line to where a_wanted, shifted as it latched, has the palm, and moved so the point it
rests on stays put. The palm nearer the point than a_least, it stays where it was last.

**Line 62**, before `inline float PulledOff(const Rest& a_rest, const Xform& a_wanted, const Xform& a_rested)`:

How far the palm where the controllers have it, shifted as it latched, is from the palm on the rested gun: the hand pulled back or
pushed on along the line to the point it rests on, as walking away does. A wall's push as it latched isn't pulling off.

**Line 69**, before `inline Xform DeltaOf(const Xform& a_free, const Xform& a_rested) { return hands::Compose(hands::Inverse(a_free), a_rested); }`:

The rested gun in the frame of the gun as the controllers have it, so any frame that differs from that one by a move only can put it
on its own: rested = Compose(free, DeltaOf(free, rested)).

**Line 73**, before `inline Xform EaseOff(const Xform& a_delta, float a_share)`:

Back from a_delta to none, a_share of the way, eased at both ends.

**Line 85**, before `struct Under`:

What a ray down from a point on the barrel found: the surface's point, and the gap from the barrel's underside to it, negative in it.

**Line 93**, before `template <std::size_t N>`:

The one it rests on: the least gap from a_least to a_most. -1 if none.
