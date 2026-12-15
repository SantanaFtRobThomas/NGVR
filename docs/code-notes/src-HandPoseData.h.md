# Comments from src/HandPoseData.h

Every comment taken out of `src/HandPoseData.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 10**, before `struct FingerBonePose { float closed[9], open[9]; };`:

Three rows of the game's NiMatrix3 each: closed is a fist, open a flat hand.

**Line 13**, before `inline constexpr FingerBonePose kFingerPoses[2][5][3] = {`:

[0 left, 1 right][0 thumb to 4 little finger][0 knuckle to 2 tip]. The bones are {L,R}Arm_Finger{1-5}{1-3}.
