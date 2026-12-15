# Comments from src/GetUp.h

Every comment taken out of `src/GetUp.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 1**, before `#pragma once`:

GetUp.h - [Melee] bGetUpOnGround: an NPC knocked down sinks under the ground as it starts to get up, and climbs back out of it (the
game's own, with no plugin ticked: kgs5, batch-1890). Its root is held on the ground under it instead.

**Line 7**, before `void Update();`:

Each frame, on the game's update thread.

**Line 10**, before `void OnLoadStarting();`:

A load starting: everything watched is forgotten.
