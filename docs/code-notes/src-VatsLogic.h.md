# Comments from src/VatsLogic.h

Every comment taken out of `src/VatsLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

VatsLogic.h - [VATS] bGunPick: VATS's target is the one the gun points at, as in FO4VR, whose VatsMenuObj picks it along the gun
every fVATSTargetUpdateSec:VATS (0.1 s there, 1 s in the flat game) and changes it only once the gun has stayed on another for
fVATSTargetChangeDelay:VATS (0.25 s, FO4VR's alone). Its code isn't used, only those two numbers. No game types, so it's tested.

**Line 14**, before `struct Candidate`:

A target as the line sees it: the middle of its bound and its radius, in units.

**Line 21**, before `inline float DegreesOff(const math::Vec3& a_from, const math::Vec3& a_along, const Candidate& a_c)`:

How far, in degrees, the line from a_from along the unit a_along passes outside a_c's bound, as seen from a_from: 0 through it,
and a large number for one behind or on top of a_from.

**Line 36**, before `inline int Pick(const math::Vec3& a_from, const math::Vec3& a_along, const std::vector<Candidate>& a_candidates, float a_maxDegrees)`:

The candidate the line passes nearest, within a_maxDegrees of its bound; -1 if none. Of those it passes through, the nearest
one wins, as the shot would meet it first: a target in front of a bigger one behind it is still pickable.

**Line 55**, before `inline int PickPart(const math::Vec3& a_from, const math::Vec3& a_along, const std::vector<math::Vec3>& a_parts, const std::vector<bool>& a_have,`:

[VATS] bGunPart: the part the gun points at, of a target's parts at a_parts (their nodes' places): the one the line from a_from
along the unit a_along passes nearest in angle; -1 if none is ahead of a_from. A part with no place is skipped (a_have false).
[VATS] fGunPartKeepDegrees: a_current, the part selected now, stays the pick unless another is nearer the line by more than
a_keepDegrees. [VATS] fGunPartKeepShare: nor unless the other is nearer by a_keepShare of the selected one's angle. Degrees kept
the head from taking over at range, where a target's parts are a degree or two apart (the user's play test, 2026-11-19); a share
of the angle keeps the same piece of the body at any range.

**Line 83**, before `struct Placed`:

Across threads. The main thread finds each target's place (its skeleton's COM: a walk of its scene graph) and publishes it by
form ID; the menu's thread, which has the targets in its own order, only looks the IDs up. The candidates for a_ids in their
order: each one's published place, or, for an ID with none (0, or not published yet), a point behind the gun, never picked.

**Line 104**, before `struct Hold`:

The change delay. Each look: a_best the target the gun picks now (-1 none), a_current the one selected. Returns the one to
select now, or -1 to leave it: a new one only after the gun has picked it for a_delay seconds running. Nothing picked leaves
the selection as it is.
