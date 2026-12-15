# Comments from src/AimLog.h

Every comment taken out of `src/AimLog.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 10**, before `namespace ngvr::aimlog`:

[Debug] bLogAim: each shot the player fires, where it was aimed, and where it landed against that. For the scope's
aim (play-test item 33) and anything else that sends a shot somewhere it wasn't pointed. The test cell's range (tools/testcell,
coc NGVRTestCell) is where to run it: the dummies there take hits at known distances.

**Line 15**, before `void Fired(const RE::AimModel* a_cone, const math::Vec3& a_from, const math::Vec3& a_way, const math::Vec3* a_eye, const math::Vec3* a_eyeWay,`:

A shot of the player's leaving: a_from along a_way (world units), and with a scope, the line through its eyepiece (a_eye along
a_eyeWay); a_how says whose aim it is (NGVR's from the muzzle, or the game's own). a_cone, the player's copy of the gun's aim model,
for the cone the game spreads the shot in; null if there's none.

**Line 21**, before `void OnGameData();`:

GameDataReady: with bLogAim on, the hooks on the projectiles' impacts.
