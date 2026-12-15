# Comments from src/HiggsLogic.h

Every comment taken out of `src/HiggsLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 26**, before `inline float PullSeconds(float a_metres, float a_a, float a_b, float a_c)`:

How long a pull takes from a_metres away: a_a + a_b * e^(-a_c * a_metres). HIGGS's own are 0.715619, -0.415619 and 0.656256, so a
pull from the hand takes 0.3 s and a long one tends to 0.716 s.

**Line 33**, before `inline void PullVelocity(const float a_from[3], const float a_to[3], float a_seconds, float a_gravity, float a_out[3])`:

The velocity that flies a pulled thing from a_from to a_to in a_seconds, with a_gravity pulling it down the third axis: across, the
distance over the time; up, the climb over the time and what gravity takes back over it, half of g t. HIGGS sets it each frame for
its pullApplyVelocityTime (0.2 s) after the pull, with what's left of the pull's time, and the thing flies on its own after.

**Line 44**, before `inline float HeavySlowPercent(float a_kg, float a_perKg, float a_exponent, float a_most)`:

How much slower a_kg held makes you, in percent of your speed: a_perKg * a_kg^a_exponent, up to a_most. HIGGS's own are 0.675, 1 and
75, so 10 kg is 6.75 % and 111 kg or more is 75 %.

**Line 52**, before `inline float FadedSlow(float a_start, float a_elapsed, float a_fade)`:

Once nothing's held, the slowing a_start fades to nothing in a straight line over a_fade seconds (HIGGS's 5).

**Line 59**, before `inline float GrabHapticStrength(float a_kg, float a_base, float a_perKg, float a_exponent)`:

How hard the pulse is when a_kg is picked up: a_base + a_perKg * a_kg^a_exponent, up to 1. HIGGS's own are 0.25, 0.06 and 0.6, so a
1 kg can is 0.31, 10 kg 0.49 and 40 kg 0.80.

**Line 66**, before `inline int SoundLevelByMass(float a_kg, float a_silent, float a_normal, float a_loud)`:

The noise a dropped thing makes when it lands, by its mass: the game's sound levels, 0 silent, 50 normal, 100 loud, 200 very loud.
Under a_silent kg it's silent, under a_normal normal, under a_loud loud, and very loud from there. HIGGS's own are 5, 10 and 50.

**Line 76**, before `inline float ThrowSpinShare(float a_spin, float a_distance, float a_scale, float a_most)`:

How much of a held thing's spin, a_spin rad/s, a throw keeps: a_scale of it, and less if then its centre of mass, a_distance metres
off the spin's axis through the palm, would go round faster than a_most m/s (0: no limit). HIGGS's own are 0.6 and 5
(angularVelocityMultiplier, tangentialVelocityLimit); it takes the controller's spin, NGVR the held thing's.

**Line 85**, before `inline bool DamagesWhatItHits(float a_droppedKg, float a_hitKg)`:

What a dropped thing lands on is damaged only if the dropped one is at least as heavy, so a bottle on a bottle breaks both.
