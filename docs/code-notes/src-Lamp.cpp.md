# Comments from src/Lamp.cpp

Every comment taken out of `src/Lamp.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 8**, before `namespace ngvr::lamp`:

The game keeps the light as PlayerCharacter::niPipboyLight, a light of its own with no parent (" PtLight"), and each frame copies a
node's rotation onto it that follows the player's heading alone: in power armor (phc0) its first row lay along the heading, its last
straight up, whichever way the head looked, as NGVR keeps the player's pitch level. The armor's headlamp, which takes the Pip-Boy
light's place (PipboyLightOverride_DO; defaultPowerArmorHeadlampLight, 0B48A0, is a spotlight without shadows, 70 degrees across),
shines along that row, so it followed the head left and right but not up and down (the user's play test, 2026-11-13). The game's copy is in the player's UpdateActor3DPosition (Actor's virtual 0x12A, 0x140d7c430 in 1.11.240,
the store at 0x140d7d16b), on a job thread: a hardware write watch on the light's world y.y found it (phw0), 315 writes in 3 s,
one a frame, besides NGVR's own. A write from the render thread alone was lost to it (phc2). So the axes are worked out on the
render thread and put on the light right after the game's copy, each frame: along the gaze, upright as the head is.

**Line 59**, before `const auto forward = math::Normalized(at.gazeForward);`:

Its rows are its axes, as the game's camera's are (RowsToMat in Stereo.cpp): with the game's own, level, row 0 lay along the
heading, row 1 to the left and row 2 straight up (phc3), and the light shines along row 0. Laid out as columns, the first
build tipped that row up as the head went down, and the lamp lit nothing (phc8 against phc9, no lamp: 0 added anywhere).

**Line 69**, after `r.entry[1] = { -right.x, -right.y, -right.z, 0 };`: left

**Line 78**, before `static REL::THookVFT<void(RE::PlayerCharacter*)> hook{ "PlayerCharacter::UpdateActor3DPosition", REL::Offset{ RE::VTABLE::PlayerCharacter[0].offset() `:

Actor's virtual 0x12A, UpdateActor3DPosition (RE/A/Actor.h), in the player's own table only.
