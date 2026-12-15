# Comments from src/PostureLogic.h

Every comment taken out of `src/PostureLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 24**, after `float degrees = 105.3f;`: the torso's pitch for a head all the way down, scaled by the share of the height it's down

**Line 25**, after `float lookDownShare = 0.1f;`: and this many degrees more for each degree the head looks down

**Line 26**, after `float outsidePowerArmor = 1.2f;`: out of power armor the pitch is divided by this

**Line 29**, before `inline float BodyPitch(float a_drop, float a_standing, float a_lookDown, bool a_powerArmor, const Settings& a_s)`:

How far the torso pitches forward, in radians, for a head a_drop below a_standing (both in units), looking a_lookDown radians below
level. A head above standing doesn't pitch it (FRIK's takes the drop's size, so standing taller than set bends it too).

**Line 39**, before `struct Hips`:

Where the hips go for that pitch, against where they'd be standing as they were: back behind and down below, for a head a_drop down
and the torso from the pivot to the neck a_forward ahead and a_up above, at rest. The torso turns a_pitch forward about the neck: an
upright one puts the pivot back by its length times sin(pitch), and up by its length times (1 - cos(pitch)) from a plain drop. A
torso leaning back at rest, as the game's does, puts the pivot a little lower again.
