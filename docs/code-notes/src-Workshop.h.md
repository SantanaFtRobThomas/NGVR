# Comments from src/Workshop.h

Every comment taken out of `src/Workshop.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 10**, before `void InstallPatches();`:

Applies [Workshop]'s load-time patches. Call once, at plugin load.

**Line 12**, before `void OnGameData();`:

Once the game's data is loaded: the log's event sinks, with [Workshop] bLog=1.

**Line 14**, before `void Update();`:

Each frame on the game's update thread: [Workshop] bGridSnap and bOutlines onto the game's settings, and the log's look at the
budget meter.

**Line 17**, before `bool InMode();`:

Whether workshop mode is on, from the game's WorkshopModeEvent; any thread.

**Line 19**, before `void OnSaving(bool a_before);`:

F4SE's PreSaveGame (a_before) and PostSaveGame, and PreLoadGame: [Workshop] fBuildTimescale's clock goes back for the save or the
load, so the save keeps the game's own. Any thread.

**Line 23**, before `bool StickRotates();`:

[Workshop] bStickRotates is on, workshop mode is, and something's held to place: the turning stick rotates it (Input.cpp) and
doesn't turn the player (Camera.cpp). From the last Update; any thread.

**Line 26**, before `bool StickBrowses();`:

[Workshop] bStickBrowses is on and workshop mode is: the turning stick is the menu's d-pad (Input.cpp) and doesn't turn the player
(Camera.cpp). Any thread.

**Line 29**, before `void SetBrowseGripHeld(bool a_held);`:

With bStickBrowses: the grip of the turning stick's hand is held, so the stick's x rotates what's held (bStickRotates) instead of
stepping the row. Input.cpp sets it each poll.

**Line 32**, before `bool GripMoveStick();`:

[Workshop] bGripMoveStick is on, workshop mode is, and something's held to place, not nudged (bNudge) and not in the game's move
mode: the pointing hand's grip held gives the moving stick to what's held (Input.cpp). From the last Update; any thread.

**Line 35**, before `bool Holding();`:

Workshop mode is on and something's held to place (a new piece or one taken to move), as of the last Update; any thread.

**Line 37**, after `bool HoldingWire();`: what's held to place is a wire the game's Attach Wire began ([Workshop] bOffTriggerWires)

**Line 38**, after `bool PointedTakesWire();`: in General, what's pointed at takes a wire's end, by the game's own test

**Line 39**, before `bool Taken();`:

Something's really held to place, not only pointed at: the game's placement item is also set while a placed thing is pointed at
(status NoEditItem, run wtr2), which Holding counts. As bNudge tells it (UpdateNudge), as of the last Update; any thread.

**Line 42**, before `std::string HeldName();`:

What's held to place, by its name ("(no name)" without one), as of the last Update; empty with nothing. Any thread.

**Line 44**, before `bool Pointing();`:

The game's pick has something (what its A would take up, its X scrap, its B store), as of the last Update; any thread.

**Line 46**, before `bool TwoModes();`:

[Workshop] bTwoModes is on and workshop mode is; any thread.

**Line 48**, before `TwoMode CurrentTwoMode();`:

With bTwoModes: the mode now, from whether the menu's wanted (reset to General as workshop mode starts or ends, and on a load) and
whether something's taken (WorkshopLogic.h TwoModeOf). Any thread.

**Line 51**, before `ModeTap TapTwoMode();`:

The off hand's upper button tapped in bTwoModes (Input.cpp): the next mode is set, and whether the pad's B goes too is returned.

**Line 53**, before `bool HidesSpawnPieces();`:

A piece of the hand HUD with bInGeneralMode=0 isn't drawn now: bTwoModes is on and the mode isn't Spawn. Any thread.

**Line 55**, before `void SetStick(float a_turn, float a_push);`:

What the stick asks of what's held this poll (Input.cpp): a_turn, -1 to 1, stick right as the right trigger turns it; a_push, up
is further off. Update turns it with the game's rotate when TurnsByStep, and pushes or pulls it with bStickPushPull.

**Line 58**, before `bool TurnsByStep();`:

fRotateSpeed (or fRotateFineSpeed, with bRotateFine) isn't 0 and the game's rotate was found: Update turns what's held, not the
pad's triggers.

**Line 61**, before `bool Adjusting();`:

The game's own move mode is on (Accept held past a quarter of a second, in workshop mode): the left stick moves what's held. Any thread.

**Line 63**, before `void SetMoveStick(float a_x, float a_y, bool a_up);`:

With fMoveSpeed: the left stick in the game's move mode, after the dead zone (Input.cpp), and whether LB (bOffGripRaises) is held:
Update moves what's held with the game's own steps at that speed.

**Line 66**, before `bool Nudging();`:

[Workshop] bNudge is on and something's held: what's held stays where it was taken, moved only by nudges. From the last Update;
any thread.

**Line 69**, before `std::string Nudge(std::string_view a_name);`:

One nudge, by its name (WorkshopLogic.h NudgeActionOf: +x -x +y -y +z -z, +pitch -pitch +roll -roll +yaw -yaw, drop, step,
turnstep, frame). Step, turnstep and frame change their setting at once; the rest go to the next Update, which does them to
what's held, if nudging. What was asked, for the log or a label ("+X 10", "25 units", "Player"); empty if no such nudge. Any thread.

**Line 73**, before `void AskPlace();`:

The nudge wheel's Place: Input.cpp presses A once (TakePlace), when the pad is next free, so the game puts what's held down as it
does. Asked more than 3 s ago and not yet taken, it's dropped. Any thread.

**Line 77**, before `bool NudgeAxes(math::Vec3& a_origin, math::Vec3 a_axes[3]);`:

While nudging, with [Workshop] fNudgeAxisMetres: where what's held is drawn, and the frame's X, Y and Z (unit vectors), in the
game's world. False otherwise. Any thread.

**Line 80**, before `bool PointerBeam(math::Vec3& a_from, math::Vec3& a_to);`:

With [Workshop] bPointerBeam in workshop mode: the hand's line as the game was handed it, from the hand to what it meets, in the
game's world. False otherwise. Any thread.

**Line 83**, before `float PointerReach();`:

How far that line may go, in game units: the hold distance while something's held, else fPointerBeamUnits. Any thread.
