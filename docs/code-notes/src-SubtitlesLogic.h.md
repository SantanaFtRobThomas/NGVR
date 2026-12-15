# Comments from src/SubtitlesLogic.h

Every comment taken out of `src/SubtitlesLogic.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "MathLogic.h"`:

SubtitlesLogic.h - [Subtitles] bOwn's pure parts: the panel's turn, following the head with a lag as FO4VR's info panel does, and when
a line can be skipped. No game or D3D: tests/SubtitlesTests.cpp.

**Line 11**, before `struct Lag`:

FO4VR hangs its subtitles on UprightHmdLagNode: level, turned as the head turns but behind it. Its VRUI settings name the lag:
fHmdRotationLagMinDistance 2.5, fHmdRotationLagMaxDistance 45, fHmdRotationLagRecoveryAcceleration 20, RecoveryMaxSpeed 45 (their
values read from Fallout4VR.exe; their meaning, degrees and seconds, inferred). Here: the panel's yaw stays put while the head is
within a_min of it; past that it sets off towards the head, speeding up by a_accel a second up to a_maxSpeed, till it's there; it's
never more than a_max behind. Radians and seconds.

**Line 19**, after `float speed = 0;`: radians a second, while catching up

**Line 48**, before `inline bool Skippable(bool a_conversation, bool a_lineShown, std::uint8_t a_choicesFlag)`:

A line can be skipped while a conversation is open and its line is showing, but not once the choices are up: the right A then
picks the bottom choice. MenuTopicManager's +0x4E (CommonLibF4's canSkip) was 0 through each line, the player's and the speaker's,
and 1 with the choices up (skp1, skp2); the press skipped each line, even the greeting, where the flag stayed 0 (skp2).
