# Comments from src/GetUp.cpp

The comments taken out of `src/GetUp.cpp` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#include "GetUp.h"`:

GetUp.cpp - [Melee] bGetUpOnGround. See GetUp.h and GetUpLogic.h.

kgu1 (batch-1891, Sanctuary's road, the game's own pushactoraway): the root followed the ragdoll 13 units over the road while it lay
(knock state 1); the frame the state went to 5 it dropped 68 units, 55 under the road, and stayed there through 5 (0.5 s), then climbed
back as 6 played (2.5 s): the body out of sight, then rising out of the road (the window stills kgs3, and kgs5 with no plugin ticked).
On the test cell's thin floor it stayed under for seconds (kgs2). Here, in 5, 6 and 8 a root more than 2 units under the ground under
it is put on the ground, by the actor's own SetPosition with its character controller, so the game's climb has nothing left to do.
Why it's under (kgu4): in state 5 the game puts the character controller's centre, 64 units over its foot, where the ragdoll lies
(7.7 units up), every frame; the root is the controller's foot, so 56 under. From state 6 the controller is its own and stays where
it was last put.

**Line 96**, before `if (auto* const root = actor->Get3D(); root && std::abs(hit.point.z - root->world.translate.z) > 0.5f) {`:

In state 5 the game sets the root again each frame, after its 3D's update; SetPosition moves the 3D's local but
not its world (kgu4: the world stayed 56 under), so the body would be drawn there for that frame. Its world and the
skeleton's under it are made again from the locals (kgu5: adding the lift to the local as well put it 56 over).
