# Comments from src/WetAo.h

Every comment taken out of `src/WetAo.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `struct ID3D11DeviceContext;`:

WetAo.h - [Stereo] bAoForRain: with the game's ambient occlusion and its screen-space reflections both off, rain draws right.

While surfaces are wet (the renderer's wetness is above 0) the game's composite picks a wet shader, with or without a picture of the
ambient occlusion; without one it turns every wet surface white, the flat game too. So in the wet the AO effect is switched on, and
where it would draw, its picture is only cleared to nothing occluded: no AO is seen or paid for. The picture is the half-size target; with
the full-size one the effect is called with cleared instead, every wet surface came out black (batches 2300 to 2302). [Stereo]
bAoRunsInWet lets the effect draw in the wet instead.

**Line 13**, before `void Watch();`:

From the game data on: AO is off by [Stereo] bAmbientOcclusion and the wet needs watching. Only for 1.11.240.

**Line 15**, before `void BeforeWorld(bool a_rightEye);`:

Before each eye's world is drawn, and before the scope's: the effect on while it's wet, off while it's dry.

**Line 17**, before `bool DrawBlank(ID3D11DeviceContext* a_ctx);`:

In place of the AO effect's render: true if its picture was cleared and there's nothing more to do. Without this hook, or if it
can't, the effect draws.
