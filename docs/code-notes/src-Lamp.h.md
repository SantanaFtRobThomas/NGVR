# Comments from src/Lamp.h

Every comment taken out of `src/Lamp.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `namespace ngvr::lamp`:

Lamp.h - [Pipboy] bLightFollowsHead: the Pip-Boy light, and power armor's headlamp that takes its place, turned to where the head looks.

**Line 5**, before `void Update();`:

Before the eyes, on the render thread, after hands::Update has this frame's head: works out the light's axes from it.

**Line 7**, before `void Install();`:

At plugin load: a hook after the game's own placing of the light each frame, which puts the axes on it.
