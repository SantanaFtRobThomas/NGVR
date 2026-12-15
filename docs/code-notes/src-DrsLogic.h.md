# Comments from src/DrsLogic.h

Every comment taken out of `src/DrsLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 30**, before `inline constexpr float kFootHeight = 0.1f;`:

In Havok units above the lowest of the ragdoll's bodies: a body this near is a foot, driven at full strength (kFootBodyHeight); this
near, at floor level, it isn't pushed down (kFloorBodyHeight).

**Line 35**, before `inline float GainForStep(float a_gain, float a_dt, float a_referenceRate = 30.0f)`:

The engine's rigid-body controller corrects a fraction of the error at each update. DRS's gains are tuned at a_referenceRate
updates a second; at a_dt a step, this is the fraction that gives the same correction each second.

**Line 43**, before `inline float Stiffness(float a_sinceHit, float a_softness, float a_recoverSeconds)`:

How stiff the body is a_sinceHit seconds after the hit: a_softness at once, back to 1 at a_recoverSeconds, eased in and out.

**Line 51**, before `inline float Weight(float a_untilEnd, float a_blendOut)`:

How much the controls count, a_untilEnd seconds before the reaction ends: fading to nothing over the last a_blendOut.

**Line 58**, before `inline float PushScale(float a_damage, float a_reference, float a_least, float a_most)`:

The push's scale from the hit's damage: a_reference damage gives 1, kept within a_least and a_most. No reference: 1.

**Line 64**, before `inline float PushSpeed(int a_joints, float a_hitPush, float a_bodyPush, int a_rings = 3)`:

The speed a body is pushed at, a_joints from the body struck: that body a_hitPush, the next a_bodyPush, halved for each joint after,
none past a_rings. -1 joints (not linked, or too far): none.

**Line 73**, before `inline int JointsBetween(const std::vector<std::pair<std::uint32_t, std::uint32_t>>& a_bodyParent, std::uint32_t a_hit, std::uint32_t a_id, int a_ring`:

Joints between body a_id and the struck body a_hit along the ragdoll's tree, given each body and its parent; -1 past a_rings.

**Line 90**, before `struct Control`:

One entry of the rigid-body controls the engine's ragdoll controller reads (0x40 bytes), with DRS's defaults.

**Line 110**, before `inline Control Soften(float a_stiffness, float a_dt, float a_catchUp, float a_keepDamping = 0)`:

The controls at a_stiffness (every gain scaled: at full strength the velocity gain cancels a push within a few steps), each gain
made per step for a_dt (GainForStep), and allowed to catch up at a_catchUp a second (the default 1.4 is below running speed).
a_keepDamping of the velocity gain's softening is held back: it brings the body's speed to the animation's, so it's what stops a
body swinging back past its pose ([Melee] fSoftBodyDamping; 0, the velocity gain as soft as the rest).

**Line 127**, before `inline float KeepOffFloor(float a_pushZ, float a_aboveLowest, float a_floorHeight)`:

A body whose centre is less than a_floorHeight above the lowest body's isn't pushed down, or it goes through the ground: only the
push's horizontal and upward part is kept, not made up to full length.

**Line 134**, before `inline constexpr float kJointGapFit = 0.08f;`:

A joint whose pivots are further apart than this share of the longer pivot is fitted: an adult's meet within the keyframes' lag,
a child-sized skeleton's were about 12 %. Further than kJointGapWrong it isn't a resized skeleton but a ragdoll that doesn't match.

**Line 140**, before `struct Frame`:

A body's place: its axes as columns, and where it is.

**Line 157**, before `struct JointGapOf`:

A joint between two bodies: pivot a_a on a_first, a_b on a_second, each in its body's own axes. How far apart they are as a share of
the longer pivot (gap), whether they meet the other way round, a_a on the second (swapped), and whether that's past a_least (apart).
