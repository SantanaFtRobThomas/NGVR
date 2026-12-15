# Comments from src/PostureLogic.h

The comments taken out of `src/PostureLogic.h` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 29**, before `inline float BodyPitch(float a_drop, float a_standing, float a_lookDown, bool a_powerArmor, const Settings& a_s)`:

How far the torso pitches forward, in radians, for a head a_drop below a_standing (both in units), looking a_lookDown radians below
level. A head above standing doesn't pitch it (FRIK's takes the drop's size, so standing taller than set bends it too).

**Line 39**, before `struct Hips`:

Where the hips go for that pitch, against where they'd be standing as they were: back behind and down below, for a head a_drop down
and the torso from the pivot to the neck a_forward ahead and a_up above, at rest. The torso turns a_pitch forward about the neck: an
upright one puts the pivot back by its length times sin(pitch), and up by its length times (1 - cos(pitch)) from a plain drop. A
torso leaning back at rest, as the game's does, puts the pivot a little lower again.
