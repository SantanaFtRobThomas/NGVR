# Comments from src/MeleeLogic.h

Every comment taken out of `src/MeleeLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

MeleeLogic.h - the sums for a swing landing on someone. No game types, so it's tested off the game.

**Line 13**, before `struct Segment`:

What strikes, as a line from where it's held to its far end.

**Line 24**, before `inline Segment Carried(const Segment& a_was, const math::Vec3& a_playerMoved, const math::Vec3& a_pivot, float a_turned)`:

Where a line would be now if the hand had stayed put in the room: carried along by the player's walking and by a turn, which goes round the
camera. Speeds and rays go from here, so running with a bat held out or a snap turn with one isn't a swing.

**Line 33**, before `inline float TipSpeed(const Segment& a_carried, const Segment& a_now, float a_dt)`:

How fast the far end has moved from where it was carried to, in units a second.

**Line 40**, before `inline float DamageScale(float a_speed, float a_slowest, float a_fastest, float a_atSlowest, float a_atFastest)`:

How much of the game's damage a swing does: a_atSlowest at the slowest that counts, a_atFastest from a_fastest up.

**Line 48**, before `class Cooldowns`:

One blow to one target for each swing: a line through a body takes many frames to pass.

**Line 52**, before `bool Take(std::uint32_t a_target, float a_now, float a_seconds)`:

True, and starts it again, if this target can be struck now.

**Line 65**, before `inline constexpr float kJointSizeLeast = 0.01f;   // a size within this of 1 is 1, as the soft body's pose scaling takes it`:

[Melee] bSoftBodyFitJoints: a ragdoll's joints are a grown-up's, so on a skeleton of size a_size each joint's two pivots, each held
from its body's origin (the bone), want multiplying by the size. That's done only where the joints show it: the middle joint's gap,
as a share of its longer pivot, at least half what an unsized ragdoll's would be, |1 - a_size|. Not the widest joint's, since a
shoulder's gap goes with the clavicle's pose (13 to 29 % on a raider of size 1, sbj9); and not where the joints are sized already,
by NGVR or by a ragdoll made for that size. a_gaps: each joint's, as drs::JointGap gives it.
