# Base building: findings and plan

Status: step 1, the object limit, is done and tested, and so is the world in view in workshop mode, part of step 2 (2026-11-06). The rest is a plan. The user asked for a plan first and to hold off building it while other work remains.

The goal, in the user's words: FO4VR's base building is "OK, and probably a decent enough starting point", but it'd be better with a PALM-style menu for quickly turning things like place in red and snapping on and off, with the settlement object limit removal baked in.

Everything below marked **read** comes from the disassembly of Fallout4.exe 1.11.240.0 and hasn't been run. Addresses are for that version. As with every other address here, each needs a second source before use, and each behaviour needs checking in the running game. `FUN_` names are Ghidra's.

## What the FO4VR setup has

Read from the files in the user's FO4VR install, not from their code, none of which may be copied (see "Licences").

| Mod | What it gives |
|---|---|
| `placeinred_vr.dll` with `PlaceInRedVR.toml` | Four switches read at startup: `EnableRedPlacement`, `EnableGroundSnap`, `EnableObjectSnap`, `EnableOutlines` |
| `place.dll` with `place.ini` | The same switches with hotkeys, plus: rotate, move and scale with step lists (rotate 0.1 to 90 degrees, move 0.1 to 100 units, scale 1 to 50%), mouse-wheel rotation, slowing time while building (`buildTimescale`, default 0.01), moving without snapping to the cell |
| `wheelmenu.dll` (RobCo PALM 1.2) | The wheel: click the right stick to open, point and click to select. It needs RPS UI, which exists only for FO4VR |

The user's complaint is that changing any of those means editing a file or reaching for a hotkey a headset can't reach. That's the gap to fill.

## What the game does

### The object limit: one function (read)

`FUN_14037d6c0` returns how full the budget is:

```
max(currentDraws / maxDraws, currentTriangles / maxTriangles), capped at 1.0
```

The four values are globals, 0x1430f6f20 and 0x1430f76cc for draws, 0x1430f6f24 and 0x1430f76dc for triangles. `FUN_140390330` fills them from the workshop's actor values, and the maxima fall back to `uWorkshopBudgetDrawCount` and `uWorkshopBudgetTriangleCount` only if the actor value's zero. So changing those settings wouldn't reach a settlement with its own values.

Six call sites use it, all in `WorkshopMenu`'s code, and nothing stores its address: 0x140b2d771, 0x140b2d811 and 0x140b2d8a3 (the menu's input, the first of which plays the refusal), 0x140b2e98f (`CheckAndSetItemForPlacement`, Address Library 2224991) and 0x140b2ed39 (`UpdateButtonText`, 2224992), each comparing the result with 1.0, and 0x140b336d4, which keeps it as a double in `WorkshopMenu::lastBudget` (+0x420 in CommonLibF4) for the meter. The function is Address Library 2194881; that its result lands in CommonLibF4's `lastBudget` is the second source.

**Done:** with `[Workshop] bNoObjectLimit=1`, the default, `Workshop.cpp` overwrites the function's first bytes with `xorps xmm0,xmm0; ret` at load, on 1.11.240 only and only if they're the expected `mov eax,[rip+...]`. Every gate passes and the meter reads empty. The game's bookkeeping carries on: the workshop's draws and triangles still rise with each thing built, so turning it off later puts the real numbers back. An empty meter loses the hint that a settlement's getting heavy, so the setting could later grow a scale that keeps the meter meaningful. Not needed for a first version.

The test is `tools/t/ws.sh` (local): Sanctuary from `coc SanctuaryExt`, `StartWorkshop` from the console, the pad's A pressed to go down Structures, Wood and Prefabs and then twice to build, with `[Workshop] bLog=1`. That logs the game's own `Workshop::ItemPlacedEvent` and `WorkshopModeEvent`, the meter (`WorkshopMenu::lastBudget`), the item being placed with its status, the workshop's counts and the menu's sounds. Sanctuary has 2,222 draws built of its 3,000. Setting its maximum to 1,000 puts it over:

| Run | bNoObjectLimit | Maximum | Meter | Item picked | Two build presses | Draws after |
|---|---|---|---|---|---|---|
| ws13 | 0 | 3,000 | 0.741, 0.742, 0.743 | Floor and Roof | both built | 2,228 |
| ws17 | 0 | 1,000 | 1.000 | none | `UIWorkshopModeItemPutDownFail` twice | 2,222 |
| ws18 | 1 | 1,000 | 0.000 | Floor and Roof | both built | 2,228 of 1,000 |

In ws18's stills the size bar is empty, and the first Floor and Roof stands behind the preview of the next.

Three things learned on the way, for the steps after this one:

- **A press longer than 0.25 s doesn't build.** `WorkshopMenu`'s input (0x140b2c170, its Accept branch) starts a hold action when Accept is held past the constant at 0x14292942c (0.25 s) with an item in hand, and the release then only ends the hold. The test's 0.3 s presses built nothing; 0.1 s presses build. A natural press on a VR controller can easily last that long, so step 7's controls need to take this into account: a short tap, or Accept sent on the press and not the release.
- **The console doesn't know the budget's actor values by name.** `setav WorkshopMaxDraws` answers "Item 'WorkshopMaxDraws' not found for parameter Actor Value." Their form ids work: 34A current draws, 34B maximum draws, 348 current triangles, 349 maximum triangles (from CommonLibF4's `ActorValue` singleton, logged by `bLog`). So `250FE.setav 34B 1000` lowers Sanctuary's maximum. The game counts the current values itself.
- **In mouse mode the right A sends E,** which moves through the menu but doesn't build. Its hint is Enter. The test uses the pad, with `[Laser] bMouseMode=0`, which is what workshop mode will want anyway, since the world has to be visible and pointed at.

### Red or green: one status byte (read)

The placement solver is `FUN_14037e6a0`, 2,400 decompiled lines, run each frame from `FUN_140bd5660`. It takes a `Workshop::ContextData`.

The status is the byte at 0x1430f6ee6, with the values of `RE::Workshop::PlacementStatusValue`. 1 is valid. The solver's decision comes down to a local that picks the highlight, `FUN_1403c5280(valid ? 1 : 3)`, and then sends a `PlacementStatusEvent` if the status changed. Its writes are few and close together:

| Site | Status | Meaning |
|---|---|---|
| 0x140381d19 | 1 | valid |
| 0x140381bc8 from 0x140381c60, 0x140381d9e | 3 | intersecting: the solver's flag at 0x1430f6ee1 is up, or `FUN_140394930` refused while the status still read valid |
| 0x140381ccb | 0xa | unsupported |
| 0x140381ce8 | 0xb | must snap |
| 0x140381d0d | 0xc | radius overlap, when `FUN_1403909a0` says no |
| 0x140381c3a | 0xd | timer |
| 0x140381c26, 0x140381bc8 | from a register | floating (2, with the flag at 0x1430f6ee0 set at 0x140381c78), outside the build area (7), others |

`FUN_14038ced0` handles wires (6, 8 and 2), and `FUN_140395221` writes 5, the water restriction. `PlaceCurrentReference` is `FUN_140398cb0` and needs reading in full to see which of these it reads for itself.

**The first plan, not taken:** place in red as a set of reasons, not one switch. Intercept the two tests, `FUN_140394930` and `FUN_1403909a0`, at their call sites to answer yes for the reasons turned on, and handle the build area and floating at the branches around 0x140381c03. If that leaves a stubborn case, overwriting the status after the solver returns (its two callers are `FUN_140bd5660` and `FUN_1403a1a40`) is the fallback, though the highlight would then need setting too. Wires are a separate case: leave them to the game at first.

**Done, place in red (2026-11-08):** two hooks, both checked to be `E8` calls to the function the Address Library names. The first is at solver+0x386b (0x140381f0b), a call on every path with an item, after the last status write and before the publish at 0x140381fef. There a status in `sPlaceInRedReasons` becomes Valid, so the published status, the menu and `PlacementStatusEvent` all see a good spot. The highlight was already chosen, so the outline stays red. The second is PlaceCurrentReference's own test, at +0x298. That test writes 7, 4 or 5 itself. It also refuses the item being placed while the solver's floating or intersecting flag is up. When it refuses for a reason in the list, the hook says yes. The default list is Floating, Intersecting, Unsupported, MustSnap and RadiusOverlap; OutsideBuildArea, TerrainOnly and Water can be added. Wires and the timer can't be.

| Run | bPlaceInRed | Status held | A pressed | Result |
|---|---|---|---|---|
| wq4 | 0 | 3 Intersecting | yes | `UIWorkshopModeItemPutDownFail`, nothing placed |
| wq4 | 0 | 10 Unsupported | yes | `UIWorkshopModeItemPutDownFail`, nothing placed |
| wq5 | 1 | 3, given as Valid | yes | the test said no, Intersecting, let through; placed FF00101B |
| wq5 | 1 | 10, given as Valid | yes | the test said yes; placed FF001025 |

Measured, from the game's placed event and its menu sounds. wq5 logged no put-down sound on success, though wq4 logged the fail sound, so the success sound goes another way. The placed event is the proof.

### Snapping and outlines (read)

| Setting | Value at | Default |
|---|---|---|
| `bWorkshopEnableGridBasedSnapping:Workshop` | 0x142edf7c0 | 0 |
| `fSnapVerticalUnits`, `fSnapRotationDegrees:Workshop` | 0x142edf370, 0x142edf3a0 | 32, 45 |
| `uWorkshopSnapTargetOnlyThreshold:Workshop` | 0x142edf070 | 75 |
| `bWorkshopShaderOutlineByDefault:Workshop` | 0x142edf148 | 1 |
| `bWorkshopForceGreenDefaultShader:Workshop` | 0x142edf130 | 0 |
| `fItemPlacementRadius:Workshop` | 0x142edf400 | 5000 |

Grid snap and outlines look like settings to flip at run time, if they're read live and not cached, which each needs testing. Object snap and ground snap have no setting. Both are branches in the solver, around 0x14037ed46 and 0x14037f570 (`DAT_1430f6ee9`) and the snap candidate search that uses the threshold (line 1002 of the decompile). They'll take a closer read at implementation.

**What the snap flags are:** the block at 0x1430f7700 is CommonLibF4's `Workshop::PlacementItemData`, the current item's (Address Library 4797261, `CurrentPlacementItemData`). So 0x1430f7780 is its `sinkDepth`, 0x1430f77b5 `clampUp`, 0x1430f77b6 `forwardCast`, 0x1430f77ba `isSet` and 0x1430f77bb `mustSnap`; 0x1430f7730 is the size of its `body` array and 0x1430f7748 the size of the array after it, the one compared with `uWorkshopSnapTargetOnlyThreshold`. The setting names come from the executable's own Setting objects: the solver also reads `fDropModeCastDist` (eight times), `fWorkshopSnapIntersectAdjust`, `fMaxPushAwayDistance` and `fPlayerOutsideBuildAreaTimerDuration`.

**Done, ground snap (2026-11-08):** the solver holds the item along the look ray (lookPos plus lookDir times the holding distance at 0x1430f76e4, plus two offsets), then drops it with one function, Address Library 2195553 (0x1403b9e30), called at solver+0xd98 before the snap search and at solver+0x2631 when nothing snapped and the item doesn't clamp up or cast forward. Both write the dropped position over the held one. `[Workshop] bGroundSnap=0` skips both calls in workshop mode and answers "not dropped", the game's own answer when nothing's under the item.

| Run | bGroundSnap | Hand | Item's origin above the player's feet | Status | Drops skipped |
|---|---|---|---|---|---|
| wq8 | 1 | 10 degrees up | 60 | 1 Valid | 0 |
| wq9 | 0 | 10 degrees up | 76 | 2 Floating | 128 |
| wq10 | 0 | 35 degrees up | 309 | 2 Floating | 130 |

Measured. With it off the item stays on the hand's ray. The game holds its middle there, not its origin, which is why a tall prefab's origin sits a little over 100 units below the ray. Floating items go down only with place in red letting `Floating` through, which its default list does.

**Done, object snap (2026-11-08):** the snap search runs only while the item's count at 0x1430f7748 is under `uWorkshopSnapTargetOnlyThreshold` (re/text.asm 0x14037f59d to the jae at 0x14037f5b2, which jumps to grid snap at 0x140380ce1), and nothing else reads that setting. `[Workshop] bObjectSnap=0` sets it to 0, kept out of `Fallout4Prefs.ini`, so the search never runs and grid snap, if on, still does; 1 puts back the value it had.

| Run | bObjectSnap | The second floor, once the first was down | Snap sound | Status |
|---|---|---|---|---|
| wq11 | 1 | jumped 256 units to the first's far edge, turned 180 degrees; snapped flag up | yes | 1 |
| wq12 | 0 | stayed where it was held, on the first; snapped flag down | no | 3 Intersecting |

Measured, from the game's snap sound, its snapped flag (0x1430f6ed0, set with the sound after 0x140380e58 and cleared at 0x140380bea) and the item's position.

**Done, grid snap and outlines (2026-11-08):** both are read live. `[Workshop] bGridSnap` and `bOutlines` go onto the two settings as each changes, through `hands::KeepOutOfPrefs`, so `Fallout4Prefs.ini` keeps the user's own values. The game reads grid snap in the solver (0x140380ce1) and the outline in seven places, among them the highlight's own function (0x1403c52a9), so nothing's cached. Run wq1: the wheel's Grid snap went 0 to 1 and Outlines 1 to 0, each in the config and the game setting at once.

### The look ray: where placement points (read)

`FUN_1403897f0` is `ContextData`'s constructor. It fills `lookPos` and `lookDir` by calling the player's virtual at +0x738 (`GetEyeVector`). It has 17 callers, including the per-frame solver and the place and scrap paths, so they all agree on where you're looking.

**The plan:** hook the constructor's 17 call sites with one template: call the original, then in workshop mode overwrite `lookPos` and `lookDir` (offsets 0 and 0xC) with the chosen controller's ray. In VR, pointing with the hand is the whole point of the change, and this moves placing, picking and scrapping together. Hooking the virtual itself would be one hook, but it'd also redirect everything else that asks for the player's eye ray while in workshop mode, such as activation and line of sight. `WorkshopModeEvent` says when workshop mode is on.

`Rays.cpp` already casts from a controller. `[Workshop] sPointer=right|left|head` makes it a setting.

**Done (2026-11-08):** the 17 call sites are hooked, each checked to be an `E8` call to the constructor, which is checked by its first bytes. The constructor's code matches CommonLibF4's `ContextData` field for field (`lookPos` at 0, `lookDir` at 0xC, `zAngle` at 0x18, the cell at 0x20, the worldspace at 0x28), which is the second source. With `sPointer` a hand, in workshop mode and for the player only, the hook writes `hands::WorldPointing`'s ray over the eye's. The default is `head`, the game's own ray.

| Run | sPointer | Hand | Item's bearing from the player | Ray's bearing | Contexts pointed |
|---|---|---|---|---|---|
| wq2 | right | 50 degrees right | 166 | 172 | 3,511 rising |
| wq2 | right | swung to 50 degrees left | -76 | -82 | 5,941 at the end |
| wq3 | head | 50 degrees right | 45 | the player's heading, 45 | 0 |

Measured. The item follows the hand's ray, a few degrees off it because the ray starts at the hand and not the player, and with `head` it stays ahead of the player whatever the hand does. The fake pose's ray points steeply down, so its bearing swings further than the pose's yaw; a real controller's laser should be gentler. In wq3 the item's position log looked as if it stopped after two lines: `shots/work/wsq.sh` prints a line only when it differs from the one before, and the item didn't move. `NGVR.log` has every line.

### Getting in and out (read and from `HANDOFF.md`)

`StartWorkshop` is 0x1403960a0, `RequestExitWorkshop` 0x140396770, `ToggleEditMode` 0x140395420. `StartWorkshop` pushes a "Workshop Input Layer". Today workshop mode needs the pad's Back button, which no VR control presses, and `WorkshopMenu` isn't on `sNoBackdropMenus`, so the world's hidden behind its backdrop. Both are known gaps.

**The plan:** the quick menu gets an entry that calls `StartWorkshop` on the nearest workshop (`FindNearestValidWorkshop` is 0x140385720) or exits, so it needs no spare button. `sLeftMenu`-style binding of `Back` stays available.

**Done, from the wheel (2026-11-08):** the quick menu's Workshop section says Enter workshop near a workshop, calling `StartWorkshop` on `FindNearestValidWorkshop`'s answer, and Leave workshop in workshop mode, calling `RequestExitWorkshop`. In workshop mode the wheel shows `[Quick] sWorkshopSections` instead of `sSections`. Run wq1: entered on 000250FE, the wheel opened in workshop mode, and Leave ended it.

**Done, the world in view (2026-11-06):** `WorkshopMenu` is in `[UI] sWorldMenus`, not `sNoBackdropMenus` as planned. As a world menu it brings no panel, so the laser's mouse mode stays off and the controllers stay a gamepad, which is what builds (the mouse mode's E only works the lists). Its bars go on the overlay with the HUD. Run wr1, with the repo's defaults and nothing else changed: the help box on entry comes up on the panel and the first A closes it, three more go down Structures, Wood and Prefabs, and two build, each with the game's placed event. In the stills the preview and what's built stand in the stereo world, and the top bar, the item's name and costs, the path and the button hints read clearly on the overlay. The other route, a panel with no backdrop, would need a new setting to keep the mouse mode off; it isn't needed.

**Not settled, getting in:** the console's `StartWorkshop` works from anywhere in Sanctuary. Activating the workbench from the console (`250FE.activate player`) started nothing, with Sanctuary unowned (wb1) and with its `WorkshopPlayerOwned` actor value (33C) set to 1 (wb2). A test game from `coc` hasn't been through the quest that gives Sanctuary, so this doesn't show whether pointing at the workbench and pressing A enters workshop mode in a real save. That's the user's check in the headset. A control to enter from anywhere is the user's choice too: every VR control already has a job (the left grip is VATS, the stick clicks sneak, sprint and recentre, the left menu pauses), and `Back`, the game's own hold-to-enter, toggles third person on a tap.

## The design

### The quick menu

A wheel in the room, in reach of the hand, like PALM: click the right stick, or another control chosen in the INI, then point and click with the laser. Used in workshop mode only at first. Its entries:

| Entry | Kind | Default | Setting |
|---|---|---|---|
| Place in red | on or off | on | `bPlaceInRed` |
| Ground snap | on or off | on | `bGroundSnap` |
| Object snap | on or off | off | `bObjectSnap` |
| Grid snap | on or off | off | `bGridSnap` |
| Outlines | on or off | on | `bOutlines` |
| Slow time | on or off | off | `bSlowTime`, `fBuildTimescale` |
| Rotate step | cycle | 15 degrees | `sRotateSteps` |
| Move step | cycle | none | `sMoveSteps` |
| Exit or enter workshop | action | | |

The defaults follow the user's `PlaceInRedVR.toml`, except that the two step cycles and slow time are new here. All live under a new `[Workshop]` section, along with `bNoObjectLimit`, `sPointer` and `sMenuButton`, per the rule that everything's configurable. What's flipped in the wheel lasts for the session and, with `bRememberMenu=1`, is written to a small separate file so the INI's documented defaults stay untouched.

Later entries could include the rest of `place.ini`'s ideas (scale, moving by steps). `[dangerous] deleteEnabled` and the `duplicate` cheat stay out at first.

### How to draw it

**As built:** the wheel is drawn with ImGui into the settings menu's picture, which is the route NGVR's settings menu had already taken, so routes 1 and 2 below weren't needed. See `HANDOFF.md`, the quick menu.

Three routes, with a recommendation:

1. **NGVR's own quad and text, drawn in `Panel`'s pass.** Needs a small font atlas (an open font through stb_truetype, which is public domain) and a shader. It needs no game UI, works in any game state and is entirely ours to style. **Recommended.** A settings menu is planned for phase 8 and could use the same code.
2. **A Scaleform movie through the game's own UI.** Looks native, but it needs an SWF authored with tools of its own, and the UI pipeline here has already been the awkward part.
3. **Porting PALM.** It's GPL-3.0, so that would be allowed with attribution, but it's built on RPS UI, which needs FO4VR. Only the design carries over: where it sits, click to open, point to select.

### Controls in workshop mode

NGVR presents the controllers as a gamepad, so the game's workshop pad controls arrive already: A accepts, B cancels, and so on. Three things need more, all as settings:

- **Rotating. Done (wq14 to wq20).** The game rotates on the pad's triggers, not its shoulder buttons. `WorkshopMenu`'s handler (re/text.asm 0x140b2c267 to 0x140b2c320) calls the rotate, 0x1403a1f80, with the direction and the event's value. That value is how far the trigger is pressed. The turn goes into 0x1430f6efc, which is added to the facing the solver gives, and it stays after the trigger is let go (wq17). With a full trigger every facing seen was a multiple of 5, which fits the value times `fItemRotationSpeed` (5) added each frame; that's inferred, not read. 0x1403a1a80 zeroes the angle (at 0x1403a1b6b), and the solver calls it at its start when 0x1430f6ee3 is set. What sets that flag hasn't been read. `bStickRotates` (default 0) turns the stick's x into those trigger values while something's held, so a stick pushed further rotates faster. It also stops the snap turn and smooth turn while it does. `bStickRotatesReversed` (default 0) swaps the direction. The shoulder buttons do nothing in workshop mode (wq14). Twisting the hand while holding the grip is still an idea.
- **Distance.** The right stick up and down moves the object along the ray. What `fWorkshopForwardCastMaxXYBound` allows needs checking. Done as `bStickPushPull` (wsk2), and on the moving stick with the pointing grip held as `bGripMoveStick` (below).
- **Snap turn and locomotion.** Done for rotating: the stick doesn't turn the player while it's rotating something held, and turns them as ever with nothing held.

The facing below is the item's angle z, the engine's heading, clockwise from north. Each tap was 0.1 s. wq15's 2 s holds looked like the right trigger turned clockwise, but the angle went round more than once between the half-second samples, so the short taps are the ones to read.

| Run | Input | Facing before | After | Measured |
|---|---|---|---|---|
| wq18, `bStickRotates=1` | stick right 0.3 | 45.0 | 36.3 | -8.7 |
| wq18 | right trigger, full | 36.3 | -13.7 | -50.0 |
| wq18 | left trigger, full | -13.7 | 46.3 | +60.0 |
| wq18 | stick left 0.3 | 46.3 | 54.3 | +8.0 |
| wq19, `bStickRotatesReversed=1` | stick right 0.3 | 45.0 | 53.7 | +8.7 |
| wq19 | right trigger, full | 53.7 | 13.7 | -40.0 |
| wq17, `bStickRotates=1` | stick right 0.5 for 0.6 s | 45.0 | -101.9, held for 5 s after | |
| wq20, `bStickRotates=0`, the control | stick right 0.9 for 0.3 s | 45.0 | 90.0 | +45.0, the player's 45-degree snap turn: the hand's bearing 45 to 90, the item carried round with the view |

So the right trigger, and stick right, turn the item anticlockwise seen from above: the side nearest you goes right. A full trigger turns it 400 to 600 degrees a second. That's inferred from the two 0.1 s taps; the frame rate moves it. wq16 pushed the stick right and then left for 2 s each. The facing ended at 45.0 again, because the two pushes cancelled. The player's heading stayed at 45 through every run with `bStickRotates=1`.

### Other points to settle while building

- The HUD's budget meter and prompts are on the hands, so the workshop's widgets need looking at in that layout.
- Outlines are the first thing to check on real objects with the z-prepass off, since the highlight relies on depth tests that have just changed.
- Sim Settlements 2 is item 35 on the fo4-vr-plus `WISHLIST.md`. It builds through Papyrus and its own framework, so `bNoObjectLimit` should reach it, but nothing here's been tried with it.

## The off-hand palette and nudge mode (plan, 2026-11-11)

The user, 2026-11-11, for workshop mode: a menu that's always open round the off hand, switching place in red, coarse or fine
turning, snap, and nudge mode; and a nudge mode in which a selected object stays lit, a PALM-style menu shows, an XYZ marker shows which
way each nudge goes (relative to the player, the object or the world), the nudge's size can be set, a press moves it by that much, and it
can be dropped to the floor. Nothing below is built.

**Decided by the user (2026-11-11):**
- Nudging turns things too: pitch, yaw and roll.
- The off-hand palette is pressed by poke.
- Nudges are buttons on a PALM-style wheel.
- The steps are INI settings. Moves default to 1, 5, 10, 25 and 50 units. Turns need their own list; proposed: 1, 5, 15, 45 and 90
  degrees.

**The workshop turns a held thing about up only.** ContextData has only `zAngle`, and the only turn in the held state is 0x1430f6efc. So
pitch and roll have to be written to the reference itself. Two runs asked what such a write survives. Both used `shots/work/wsq.sh` with
the user's INI as base and `wsk.path`'s menu steps:
1. A Wall built at 19 s and B at 20 s.
2. `ngvr.prid 03054591`, a new test command that selects the nearest reference of a base form in the console.
3. A at 24 s, which picks the wall up with the game's Select.
4. The trigger at 27 or 28 s, which puts it down.

The angles are the console's `getangle`, logged with `bLogConsole`; stills at 23, 26 and 29 s.

| Run | Written | Placed | Held | Put down again | Source |
|---|---|---|---|---|---|
| tilt1 | `setangle x 30` on the placed wall, at 21.5 s | x 30, z 45 | x 30, z 45; the green preview leans | x 30, z 45; leaning | measured |
| tilt2 | `setangle x 30`, `y 20`, `z 90` on the held wall, at 25 s | x 0 | x 30, y 20, z 45 | x 30, y 20, z 45; leaning | measured |

So a pitch or roll written to the reference holds while the game holds it and is kept when the game puts it down. That works whether it
was written before the pick-up or during it. The game puts its own z back every frame (90 read as 45), so yaw stays the game's: its rotate,
or the turn at 0x1430f6efc. That makes (A) below work for everything asked: moving by the frozen ray, yaw by the game's turn, pitch and roll
by a write to the held reference, and the game's own put-down for the bookkeeping. The wire test is only needed for (B), which nothing now
needs. A wired thing nudged and put down is one of the runs for the finished feature instead.

### What's there already

- **Every switch the palette names.** The quick menu's Workshop section (`Quick.cpp` `kSwitches`, each through `ApplySetting`) has
  Place in red (`bPlaceInRed`), Grid snap, Object snap, Ground snap, Outlines and Fine turning (`bRotateFine`). Nudge mode would be one
  more.
- **Fine turning works only with `fRotateSpeed` above 0.** It picks between NGVR's two speeds (`fRotateSpeed`, `fRotateFineSpeed`).
  The game's own turn, on the triggers, has no fine speed. So the palette's button should turn NGVR's turning on with it, or show that
  it does nothing.
- **"Snap" is three settings**: object, ground and grid. Object snap is the one that pulls pieces together, so it would be the palette's
  Snap; the button list is a setting, so the others can go on too.
- **Where a held thing goes (read, the solver at 0x14037ed46 to 0x14037ee1c):** `lookPos` plus `lookDir` times the hold distance
  (0x1430f76e4), plus two offsets along two more axes (0x1430f76e0, 0x1430f76e8). Then the ground drop (2195553) and the snap search may
  move it. NGVR's hook on ContextData's constructor (`Workshop.cpp` `HookedContext`, 17 callers) already writes `lookPos` and `lookDir` in
  workshop mode. So a point NGVR writes there moves the held thing one for one, before the drop and the snap.
- **Selecting.** With nothing held, a placed thing pointed at is outlined with Select, Store and Scrap (`wsp4`), and Select (A) picks it
  up. Inferred, not read: that a thing picked up goes through the same solver as a new one.
- **Drawing in the world.** `ui::BeamCorners` and `blit::DrawSolid` draw the laser: a beam facing the eye, in a colour, in each eye, over
  the world. `hands::TrackFromWorld` turns a world point into the room's, as `[HandHud]`'s `sOn=target` does.
- **The trigger as A** (`bTriggerAccepts`, `Input.cpp`) holds A for as long as the trigger's held. Held past 0.25 s with an item in hand,
  that's the game's move mode, not a build.

### 1. The palette on the off hand

A small panel, up for as long as workshop mode is, mounted on the off hand as the HandHud pieces are and facing the head. Its buttons come
from a setting (`[Workshop] sPaletteButtons`, say `bPlaceInRed,bRotateFine,bObjectSnap,Nudge`), each lit while it's on.

- **A second surface in `Menu.cpp`.** Today there's one menu at a time (`g_open`: the settings or the wheel). It's placed once when it
  opens, hit-tested as one quad and drawn only while open. The palette needs:
  - ImGui to run while any surface is up.
  - Its own region of the picture. The wheel takes the 900-pixel square of the 1100 by 900 picture; the 200 by 900 strip beside it holds a
    column of four or five buttons, or `menuPixelsWide` grows (read at the start).
  - Its own pose each frame from the off hand's, through a mount offset as `[HandHud]`'s `sMount`.
  - Its own quad in `Draw`.
  - Not to set `hands::Adjusting()`, which gives the game an idle pad for as long as the wheel's open.
- **Where it sits.** `[HandHud.Workshop*]` already puts the workshop's item card, row and hints on the left hand. The palette has to sit
  clear of them, along the forearm or on the hand's far side.
- **How a button's pressed: a choice.**
  - **Poke, recommended.** A point at the pointing hand's tip (along the laser's line, or the drawn forefinger's tip) crossing the
    panel inside a button presses it once, with a tick, and has to leave before it presses again. One test; nothing else changes. The
    trigger stays the workshop's Accept and the held thing goes on following the hand.
  - **Laser.** The pointing hand's ray on the palette, the trigger to press. Two things to settle: `Input.cpp` mustn't press A from the
    trigger while the ray's on the palette. And the ContextData hook has to keep the ray it had before the palette, or the held thing
    swings in to the off hand a few decimetres away.
  - `[Workshop] sPalettePress=poke|laser`, poke by default.

### 2. Nudge mode

**(A) The game's held state with the ray frozen. Recommended.** With nudge mode on, the trigger on a placed thing selects it as the game
does (Select, A). The game holds it and outlines it green or red, and places it later with its own code: the wire's end, the navmesh,
`OnWorkshopObjectMoved`, and B's put-back. When it's picked up, NGVR keeps the ray it was picked up along. From then on the hook writes that
ray, not the hand's, with the nudges so far added to `lookPos`. So the thing stays put while the hand and head move, and each nudge moves it
by exactly that much:

| Frame | x | y | z |
|---|---|---|---|
| World | the world's x | the world's y | up |
| Player | right of the player's heading | the heading | up |
| Object | the held thing's own x | its own y | up |

The object's facing is the solver's angle plus the turn at 0x1430f6efc. Its z is kept as up: the game turns things about up only.

What it costs:
- **Object snap and ground snap off while nudging,** or the next frame drops or snaps it back. NGVR turns them off at selection and puts
  the user's values back at Place or Cancel: the game settings, not the INI.
- **The game's pick and prompts freeze too,** as they use the same ray. Nothing needs them while something's held.
- **Things that clamp up or cast forward** (`clampUp`, `forwardCast` in `PlacementItemData`: things hung on walls) go through the solver's
  forward cast, which may not follow `lookPos` one for one. That needs reading before nudging them is promised.
- **Selection has to be a tap,** or A has to be sent as a short pulse on the press. A trigger held past 0.25 s with something held falls
  into the game's move mode.

**(B) Moving the placed thing directly.** No pick-up: NGVR selects a placed reference, lights it, moves it with SetPosition, updates its
3D, and drops it with a cast of its own. It's simpler to picture and would work on things the game won't pick up. But it goes round the
workshop's bookkeeping: a wire's end, the navmesh cut, the workshop scripts' moved event. And `Highlight.cpp` stands down while the
workshop lights things, so (B) needs a highlight of its own. The run that decides between them: a generator wired to a light, the light
nudged. Does the wire follow?

**Drop to floor.** Under (A), ground snap on for one solver frame. The solver drops the thing (2195553), NGVR reads where it went, adds the
difference to the frozen `lookPos`, and turns ground snap off again. No new address. Calling 2195553 directly is the other way; its
arguments need reading first.

**The nudge wheel.** A quick-menu section (`quick::Add`), opened by itself when something's selected, beside it or by the off hand.
- **Its controls.** Six directions on the ring (+X, -X, +Y, -Y, +Z, -Z), coloured to match the axes. Then Step, a cycle through
  `[Workshop] sNudgeSteps` (say `1,5,10,25,50` units; a unit is 1.43 cm). Then Frame (World, Player, Object), Drop to floor and Place,
  with Cancel in the middle. That's 10 round a ring of 8, so Drop and Place would go on a second page or an inner ring.
- **It has to stay up until Place or Cancel.** Today it closes on right B, its stick click, any game menu, and a choice with
  `bCloseOnSelect`.
- **Place can't be the trigger's A.** While the wheel's open the game gets an idle pad. So the wheel's Place either calls the game's own
  place, PlaceCurrentReference (0x140398cb0, still to read in full), or closes the wheel and sends one A.
- **A cheaper way to aim nudges:** the stick, each push one step, x and y in the frame, the grip with the stick for z. The wheel then keeps
  only Step, Frame, Drop, Place and Cancel.

**The axes.** Three beams from the held thing's origin along the frame's axes (`ui::BeamCorners`, `blit::DrawSolid`, the origin through
`hands::TrackFromWorld`), 0.25 m long: red x, green y, blue z, as the wheel's buttons. Drawn over the world, as the laser is. Letters at
their ends can come later.

### The settings it would add

All in `[Workshop]`, each documented:
- **The palette:** `bPalette`, `sPaletteButtons`, `sPalettePress`, its mount and width.
- **Nudging:** `sNudgeSteps`, `sNudgeFrame` (World by default), `bNudgeStopsSnaps` (on, in NGVR-dev.ini since 28 November), `fNudgeAxisMetres`.
- **The wheel's Nudge section:** goes in `sWorkshopSections`.

### Runs to prove it (fake headset, with the slot)

1. A on a placed wall: the held state (`CurrentPlacementItemData`'s `isSet`, the solver running for it).
2. The ray frozen and the hand swung 50 degrees: the thing doesn't move.
3. +X by 10 in each frame: the measured move against the predicted.
4. Drop to floor from 100 units up.
5. Place: the placed event and the new position. Cancel: the old one.
6. The wire test, under (A), and under (B) if it's built. Wiring itself works with bTwoModes from 74b5ec2 (`[Workshop] bOffTriggerWires`:
   the off hand's trigger is the game's Attach Wire; HANDOFF has the runs). A wired thing nudged is still to run.
7. A 0.4 s trigger on a held thing: does it fall into the move mode?
8. The palette: a poke on each button flips its setting (the log) and doesn't move what's held.

### Nudge mode's core: done (nudge1, nudge2)

`[Workshop] bNudge` and its settings, `workshop::Nudge` (the nudges by name) and the console's `ngvr.nudge name` for tests. The wheel,
the axes and the palette are still to build. How it works:
- **Held, not pointed at:** the status isn't NoEditItem, and `CurrentPlacementItemData` is set for the item the game has. The status
  alone isn't enough. After a put-down it stays Valid while the item handle follows what's pointed at, so nudge1 froze Codsworth.
- **The freeze:** the first ContextData after that keeps its `lookPos`, `lookDir` and `zAngle`. Every later one gets them back, with
  the nudges' offset added to `lookPos`.
- **Where it stays:** the freeze's frame puts it where the game had it the frame before. With the drop skipped, it would sit at the
  line's raw point instead; a placed wall jumped 46 units up in nudge1. The offset takes the difference.
- **Yaw:** written to the game's turn (4797155) as its rotate writes it, plus the step, then fmod 2π. Calling the rotate is wrong
  here: it also keeps its last step (0x1430f6f00), and the facing carries that too. In nudge1 three 5-degree calls turned the wall
  20 degrees, and three back turned it 25.
- **Pitch and roll:** `SetAngleOnReference` on the held reference, with z left as it is.
- **Drop:** the solver's own drop, let run once; what it moved goes into the offset.
- **Snaps:** with `bNudgeStopsSnaps`, ground, object and grid snap are off while nudging.

nudge2 (`shots/work/nudge.sh`): a Wall selected with A at 24 s, the hand swung 30 degrees away at 25 s, nudges from 26 s, the trigger
at 33 s.

| Nudge | Asked | Measured |
|---|---|---|
| Select | stays where it stood | held at z 7818.2, its place before; the line's point was 7864.0 |
| Hand swung away | doesn't move | no change logged until the first nudge |
| +x, World, 10 | x +10 | x +10.0, z +0.4 |
| +z, 10 | z +10 | z 7828.2 (+10.0 from where it stood) |
| +yaw, 15 | facing +15 | 45.0 to 60.0; it turns about its own pivot, so x and y move under 1 unit |
| +pitch, 15 | pitch 15 | 15.0 |
| drop | down to the ground | z -7.5, to 7820.8: pitched, its low edge meets the ground higher |
| frame, then +y, 10 | along the player's heading (45 degrees) | the axis (0.707 0.707 0); x and y +7.1 each |
| step, then -x, 25 | 25 along the player's right | the axis (0.707 -0.707 0) |
| -yaw, 15 | facing back to 45 | 45.0 |
| Put down | kept | getangle x 15, z 45; getpos matches the last held place |
| Codsworth walks under the pointer | not held | "not held"; nothing frozen |

On the ground a sideways nudge also lifts it 0.4 to 1.5 units. The game seems to push it out of the ground; this wasn't read. It
doesn't add up: -yaw put z back to 7820.8, so it depends on the pose, not on how many nudges there were. In the air (nudge1) the same
nudges moved it exactly.

### The nudge wheel and the axes: done (nudge3 to nudge6)

- **Only placed things.** Nudge mode takes a thing linked to its workshop by WorkshopItemKeyword (00054BA6), as the game links what it
  places. The build menu's preview isn't linked, so browsing and building go on as ever. `bNudgeNew=1` takes new ones too.
- **The wheel.** A quick-menu section, Nudge, with the buttons of `sNudgeButtons`, seven a page. The default puts each + opposite its -:
  the moves and Step, then the turns and Turn step, then Frame, Drop and Place. Each shows what it does now ("10 World", "15 deg"), and
  the axes are tinted. With `bNudgeWheel` it opens by itself when a thing is taken, ahead of `[Quick] sOpen`'s hand, and closes when
  it's let go. A choice doesn't close it.
- **Place.** It closes the wheel, then presses A for 0.12 s once every button is let go: the game places on A's release, through its
  own Accept.
- **The axes.** Three beams from the drawn origin along the frame's axes: X red, Y green, Z blue. They're `fNudgeAxisMetres` long and
  `fNudgeAxisWidthDegrees` wide as seen, drawn over the world.

| Run | What | Result | Source |
|---|---|---|---|
| nudge3 | the wheel opening for anything held | it opened at the build menu's preview, so the trigger at 19 s clicked the wheel and B closed it | measured |
| nudge4 | the link test; +X, +Z, page, +Yaw, page, Place, all from the wheel by the laser | the build went through; the wheel opened at the selection; getpos x +10.0, z +10.0, getangle z 60 after Place | measured |
| nudge5 | `bNudgeNew=1` | the copy after the build kept status 13 with the wheel open, though its timer ran out, so its Place failed | measured |
| nudge6 | nudge4 again, with angular widths | the same numbers; the axes in the stills: blue up, red east, green north | measured |

### The off-hand palette (`bPalette`, off): done (pal1 to pal6)

- **One ImGui context, a strip of the menu's picture.** The picture grew by 320 pixels to the right of the menu's 1100 by 900. The palette
  draws there with the wheel's look (`quick::DrawLabel`, `quick::Look`), in the wheel's frame when the wheel's open and in a frame of its
  own when nothing is. It isn't `menu::IsOpen()`, so the pad isn't blocked and right B, the laser and the game's menus go on as before.
  The settings menu takes the whole picture, so the palette hides while it's open.
- **Where it is.** On the off hand (not `[Laser] iHand`'s) by `sPaletteMount`, as HandHud's pieces are, mirrored on the right hand. It's
  drawn with the UI's overlay, after the nudge axes.
- **The poke** (`PaletteLogic.h`, `tests/PaletteTests.cpp`). It presses the button where the fingertip crosses the panel from the front,
  found on the line between two frames, then disarms until it's `fPaletteReleaseMetres` back out or off the palette. From behind it
  presses nothing. A press flips the setting through `ApplySetting`, as the Workshop section does, and ticks the poking hand.
- **The fingertip is the drawn forefinger's** (`sPaletteTip=finger`). `PoseFingers` keeps the index's tip in the hand bone's frame
  (`hands::FingerTipInHand`, `[Grab] fFingerTipUnits` past its last joint). Each frame the palette puts it on the hand bone by `WorldHand`,
  into the room by `TrackFromWorld`, and against the poking controller, so it's an offset in that controller's axes like the setting's
  "x,y,z". In pal3 it was (-0.002, -0.067, -0.079) m: 4.7 cm lower than the guessed offset of pal1 and pal2, whose dot sat clear of the
  drawn fingers. Where a gun's animation has the fingers there's no drawn tip, and the offset `0,-0.02,-0.07` is used.
- **The test.** `[Debug] sFakeInput`'s `RP<label>@depth` places the poking controller so its fingertip is that far in front of a button,
  pointing in. Nothing held, so what's held can't move: (a) each poke's setting flips once, in the log, and resting or a shallow back-out
  doesn't flip it again; (b) no Accept or A from a poke; (c) the stills show the palette on the left hand, clear of HandHud's workshop
  pieces, the button lit after its poke.

| Run | What | Result | Source |
|---|---|---|---|
| pal1 | the pokes, nothing held | the palette went down at once and stayed down: the workshop's first message box (MessageBoxMenu) is a game menu, so `panel::Up()` | measured |
| pal2 | pal1 with A at 5 s for the box; mount 0.09,0,0.04,-25,60 | Place in red 1 to 0 at 9 s; Object snap 0 to 1 at 12 s, nothing from the shallow back-out (0.008 m) and push at 12.7 and 13.2 s, 1 to 0 at 15 s; no Accept; the palette on the left hand below HandHud's row, seen nearly edge on | measured |
| pal3 | the drawn forefinger; mount 0.1,-0.01,0.03,-43,32, 0.08 by 0.032 | the same three flips; the tip from the forefinger at (-0.002 -0.067 -0.079) m; the labels read and the palette faces the eye; on the jump into the poke the tip came through from behind and pressed nothing | measured |
| pal4 | nudge mode: a placed wall selected, the wheel open, then a poke | Place in red 1 to 0; the wall's getpos (-80080.14 89852.05 7818.25) the same before and after; the wheel stayed open; both drawn, the wheel over the palette where they meet | measured |
| pal5 | pal3 with `[Physics] bHandsAtView=0` (the user's INI has 1) | the forefinger's offset the same to the millimetre, so `WorldHand` and `TrackFromWorld` agree either way; but twice, as the hand jumped into the poke, the tip fell back to the offset for a frame, 4.7 cm higher | measured |
| pal6 | pal3 with the finger's last offset kept through a gap under 0.25 s | the tip from the forefinger throughout; the same three flips | measured |

Not tried: the headset (where the default mount sits on a real hand, how the poke feels), left-handed (the mount mirrored onto the
right hand), and the palette under the quick wheel when the two meet in front of you.

### The pointing grip works the moving stick (`bGripMoveStick`, off): done (gms1, gms0)

The user's ask (2026-11-11), as FO4VR has it: while placing, the primary hand's grip held stops walking and gives the left stick to what's
held, up and down push it off and bring it near, left and right turn it, and the trigger places.

- **Only while something's held to place**, not nudged and not in the game's move mode (`workshop::GripMoveStick`). The grip is the
  pointing hand's (`sPointer`, or the primary trigger's hand with `sPointer=head`), and the pad doesn't get it then.
- **The stick's two axes** go through `SplitStick` (the longer wins) into the same `SetStick` the turning stick uses with `bStickRotates`
  and `bStickPushPull`, so the speeds are `fRotateSpeed` (or the game's triggers at 0) and `fPushPullSpeed`. Off the middle, it wins over
  the turning stick. `bStickRotatesReversed` turns it the other way too.
- **No walking** while the grip works it, nor till the stick's back near the middle (`StepStickKept`): a grip let go with the stick
  still up doesn't walk you off.
- **The trigger** (`bTriggerAccepts`): a pull begun with the grip working is a 0.12 s tap of A, so the game places on its release and
  its move mode (A held 0.25 s) never starts. A pull begun without the grip is the hold of A as before.
- With the user's INI the pointing grip is also `bStickBrowses`' grip, so while it's held both sticks work what's held.

`shots/work/gms.sh`: a Wall held at 17.8 s (wsk.path), the user's settings, the right grip from 19 s; the left stick right 19.2 to
21.2 s, up 21.5 to 22.5, down 23 to 23.5; the trigger with the grip at 24.5; the grip with the stick up at 27, let go at 28 with the stick
still up, the stick back at 29; the stick up without the grip 30 to 31. The player's place by `player.getpos`.

| Run | Setting | Turn and distance | The player (getpos x, y) | Trigger | Source |
|---|---|---|---|---|---|
| gms1 | `bGripMoveStick=1` | -179.6 degrees in 2.00 s (angle 0 to 180.4); hold distance 369 to 569 in 1.03 s, then 569 to 470 in 0.50 s | -80351.99, 89600.00 at 18.5, 23.8 and 29.5 s (grip let go with the stick up: still); -80114.60, 89836.40 at 31.5 after the stick up without the grip | "taps A, the grip held"; placed Wall at -80005 89927 7824, 477 from the player | measured |
| gms0 | `bGripMoveStick=0`, the control | no turn, no push | -79727.02, 89232.72 by 23.8 s: walked on the stick | "presses A", "lets go of A" at 0.17 s; placed | measured |

gms1's stills: the wall's wooden face at 18.5 s, its back and crossbars, further off, at 22.5, the view unmoved.

Not tried: the headset.

### How big

- **The palette is the most work,** because `Menu.cpp` assumes one menu.
- **Nudging under (A) is moderate:** most of it rides on hooks that are in already.
- **The wheel's section and the axes are small.**

## Licences

RobCo PALM is GPL-3.0, so it can be read and ported with attribution, though there's little to port. Place in Red VR and Place Everywhere: no licence checked, so no code from them. The switches they offer are ideas, not code, and every address above was found in the flat game independently.

## Steps

Each is small enough to test by itself with the fake-input harness.

1. `bNoObjectLimit`. Done: an item the game refused goes down, with the meter empty (the table above).
2. Entering and leaving. The world in view is done (`WorkshopMenu` a world menu, above). Left for the user: whether the workbench enters workshop mode in a real save, and which control, if any, enters it from anywhere.
3. Done (wq2, wq3). The look ray. Test: the placement reference's position from a known fake controller pose, predicted against measured, with the head turned the other way as the control.
4. Done (wq4, wq5). Place in red, one reason at a time, reading the status byte and the highlight. Test: an item inside a wall and one outside the build area, on and off.
5. Done: grid snap and outlines (wq1), ground snap (wq8 to wq10), object snap (wq11, wq12). Snap and outline switches, the same way.
6. The wheel. Done for what exists: entering, leaving, grid snap, outlines (wq1).
7. Rotation on the stick, keeping it from turning the player: done (wq14 to wq20). Distance on the stick is left.
8. The user's check in the headset, then Sim Settlements 2.
9. The off-hand palette, by poke (above, 2026-11-11). Done (pal1 to pal4): each button flips its setting once a poke and leaves what's
   held alone. Left: the user's check in the headset.
10. Nudge mode by the frozen ray, with pitch and roll written to the held reference (tilt1, tilt2) and yaw by the game's turn, then its
    wheel and the axes. Done: the core, the wheel and the axes (nudge1 to nudge6). Left: a wired thing nudged and put down, things
    that clamp up or cast forward, and the user's check in the headset.

Steps 1 to 5 can reach a working setup, driven by the INI, before the wheel exists. That's useful in itself, since it's already what FO4VR offers.

## What could go wrong

- **Place in red has more paths than the table shows.** `PlaceCurrentReference` may repeat some tests, and the game may refuse at more than one layer. Likely, and manageable: `FUN_140398cb0` is the next thing to read.
- **Settings read once.** If grid snap or outlines are cached, they need a call or a patch, not a write.
- **Objects off the navmesh or out of bounds.** Placing in red can put settlers' furniture somewhere they can't reach. It's what the user's asking for, and FO4VR's setup has the same trade.
- **Saves.** The objects placed are ordinary references, so saves stay loadable with NGVR removed, but things placed in red stay where they are. `bNoObjectLimit` stores nothing.
